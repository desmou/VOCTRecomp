// SPDX-License-Identifier: GPL-3.0-only
// Adapted from Command Mission Recomp's release/WindowsUpdates.cpp (github.com/desmou/MMXCMRecomp, GPL-3.0-only), by
// the same maintainer.
#define WIN32_LEAN_AND_MEAN
#include "WindowsUpdates.h"
#include "WindowsBundle.h"
#include "channel.h"
#include <ctime>
#include <fstream>
#include <stdexcept>
#include <string>
#include <winsparkle.h>

namespace fs = std::filesystem;
namespace updates {
namespace {
HANDLE check_process, cancel_event, finished;
HWND parent;
bool quiet, visible_check, externally_managed;
fs::path ini, folder;
DWORD sequence_number = 0;

std::wstring event_name(DWORD pid, DWORD sequence) {
    return L"Local\\VirtualOnRecompUpdate." + std::to_wstring(pid) + L"." + std::to_wstring(sequence);
}
DWORD setting(const wchar_t* name, DWORD fallback) { return GetPrivateProfileIntW(L"Launcher", name, fallback, ini.c_str()); }
void record(const wchar_t* name, DWORD value) {
    fs::create_directories(ini.parent_path());
    if (!WritePrivateProfileStringW(L"Launcher", name, std::to_wstring(value).c_str(), ini.c_str()))
        throw std::runtime_error("Could not save the update settings.");
}

// WinSparkle's callbacks, in the check's process
void dismissed() { SetEvent(finished); }
void no_update() {
    if (quiet) dismissed();
}
int may_install() {
    DWORD_PTR allowed = 0;
    return SendMessageTimeoutW(parent, reserve_install, GetCurrentProcessId(), 0, SMTO_ABORTIFHUNG, 4000, &allowed) && allowed;
}
void installed() {
    PostMessageW(parent, installer_started, GetCurrentProcessId(), 0);
    dismissed();
}
std::wstring config_name(const char* name) { return std::wstring(name, name + std::char_traits<char>::length(name)); }
int config_read(const char* name, wchar_t* value, size_t length, void*) {
    return GetPrivateProfileStringW(L"WinSparkle", config_name(name).c_str(), L"", value, static_cast<DWORD>(length), ini.c_str()) != 0;
}
void config_write(const char* name, const wchar_t* value, void*) {
    WritePrivateProfileStringW(L"WinSparkle", config_name(name).c_str(), value, ini.c_str());
}
void config_delete(const char* name, void*) { config_write(name, nullptr, nullptr); }
// The new launcher, downloaded and its signature checked by WinSparkle: it waits for this launcher and this process
// to close, takes this launcher's place and starts (main's --apply-update)
int apply_update(const wchar_t* verified_exe) {
    DWORD pid = 0;
    if (!GetWindowThreadProcessId(parent, &pid)) return -1;
    std::wstring line = bundle::quote(verified_exe) + L" --apply-update " + bundle::quote(bundle::executable().wstring()) + L" " +
                        std::to_wstring(pid) + L" " + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(verified_exe, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return -1;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}
// WinSparkle.dll and its licenses beside the settings, written from the copies this program carries (resources 202
// and 203)
bool unpack(int id, const fs::path& dll) {
    HMODULE app = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(app, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    const DWORD size = res ? SizeofResource(app, res) : 0;
    auto bytes = res ? static_cast<const char*>(LockResource(LoadResource(app, res))) : nullptr;
    if (!bytes || !size) return false;
    std::error_code ec;
    if (fs::file_size(dll, ec) == size) {
        std::ifstream have(dll, std::ios::binary);
        std::string now(size, '\0');
        if (have.read(now.data(), size) && now.compare(0, size, bytes, size) == 0) return true;
    }
    fs::create_directories(folder);
    const fs::path pending = dll.wstring() + L".new";
    {
        std::ofstream out(pending, std::ios::binary);
        out.write(bytes, size);
        if (!out) return false;
    }
    return MoveFileExW(pending.c_str(), dll.c_str(), MOVEFILE_REPLACE_EXISTING);
}
bool unpack_updater() { return unpack(203, folder / L"WinSparkle-license.txt") && unpack(202, folder / L"WinSparkle.dll"); }
} // namespace

void set_location(const fs::path& data, bool managed) {
    externally_managed = managed;
    folder = data / L"Updater";
    ini = folder / L"updates.ini";
}
bool configured() { return !externally_managed && sizeof(VOCT_FEED) > 1 && sizeof(VOCT_KEY) > 1; }
bool automatic() { return configured() && setting(L"AutomaticChecks", 1) != 0; }
void set_automatic(bool enabled) { record(L"AutomaticChecks", enabled); }

void cancel() {
    if (cancel_event) {
        SetEvent(cancel_event);
        CloseHandle(cancel_event);
        cancel_event = nullptr;
    }
    if (check_process) {
        CloseHandle(check_process);
        check_process = nullptr;
    }
}

void check(HWND owner, bool manual) {
    if (!configured()) return;
    const auto now = static_cast<DWORD>(std::time(nullptr));
    const DWORD last = setting(L"LastCheck", 0);
    if (!manual && (!automatic() || (last <= now && now - last < 86400))) return;
    if (running() && (!manual || visible_check)) return;
    cancel();
    const fs::path exe = bundle::executable();
    ++sequence_number;
    cancel_event = CreateEventW(nullptr, TRUE, FALSE, event_name(GetCurrentProcessId(), sequence_number).c_str());
    if (!cancel_event) throw std::runtime_error("Cannot start an update check.");
    std::wstring line = bundle::quote(exe.wstring()) + L" --check-release " + std::to_wstring(reinterpret_cast<UINT_PTR>(owner)) +
                        (manual ? L" manual " : L" scheduled ") + std::to_wstring(sequence_number);
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        cancel();
        throw std::runtime_error("Cannot start the update check.");
    }
    CloseHandle(pi.hThread);
    check_process = pi.hProcess;
    visible_check = manual;
    record(L"LastCheck", now);
}

int worker(HWND owner, bool manual, DWORD sequence) {
    DWORD pid = 0;
    wchar_t type[80]{};
    GetClassNameW(owner, type, 80);
    if (!configured() || std::wstring(type).rfind(L"VirtualOnRecompLauncher.", 0) != 0 || !GetWindowThreadProcessId(owner, &pid))
        return 2;
    parent = owner;
    quiet = !manual;
    HANDLE host = OpenProcess(SYNCHRONIZE, FALSE, pid);
    HANDLE stop = OpenEventW(SYNCHRONIZE, FALSE, event_name(pid, sequence).c_str());
    finished = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!host || !stop || !finished) return 2;
    const fs::path dll = folder / L"WinSparkle.dll";
    if (!unpack_updater() || !LoadLibraryExW(dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        if (manual)
            MessageBoxW(owner, L"Windows could not open the updater. Download the launcher again from the project's releases.",
                        L"Virtual On Cyber Troopers Recomp", MB_ICONERROR);
        return 2;
    }
    win_sparkle_config_methods_t config{config_read, config_write, config_delete, nullptr};
    win_sparkle_set_config_methods(&config);
    win_sparkle_set_app_details(L"Virtual On Cyber Troopers Recomp", L"Virtual On Cyber Troopers Recomp", VOCT_VERSION_W);
    win_sparkle_set_app_build_version(VOCT_BUILD_W);
    win_sparkle_set_appcast_url(VOCT_FEED);
    if (!win_sparkle_set_eddsa_public_key(VOCT_KEY)) return 2;
    // (the launcher keeps the daily schedule and the player's choice)
    win_sparkle_set_automatic_check_for_updates(0);
    win_sparkle_set_can_shutdown_callback(may_install);
    win_sparkle_set_shutdown_request_callback(installed);
    win_sparkle_set_user_run_installer_callback(apply_update);
    win_sparkle_set_did_not_find_update_callback(no_update);
    win_sparkle_set_error_callback(no_update);
    win_sparkle_set_update_dismissed_callback(dismissed);
    win_sparkle_init();
    if (manual) win_sparkle_check_update_with_ui();
    else win_sparkle_check_update_without_ui();
    HANDLE waits[]{host, stop, finished};
    WaitForMultipleObjects(3, waits, FALSE, INFINITE);
    win_sparkle_cleanup();
    CloseHandle(host);
    CloseHandle(stop);
    CloseHandle(finished);
    return 0;
}

bool owns_check(DWORD pid) { return check_process && GetProcessId(check_process) == pid; }
bool running() { return check_process && WaitForSingleObject(check_process, 0) == WAIT_TIMEOUT; }
} // namespace updates
