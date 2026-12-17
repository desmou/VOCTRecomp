// SPDX-License-Identifier: GPL-3.0-only
#define WIN32_LEAN_AND_MEAN
#include "WindowsInstall.h"
#include "WindowsBundle.h"
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdexcept>

namespace fs = std::filesystem;
namespace install {
namespace {
constexpr auto kName = L"Virtual On Cyber Troopers Recomp";

// A folder of the user's: from the environment where it is set (as a test sets it), else from Windows
fs::path known(const wchar_t* variable, const KNOWNFOLDERID& id) {
    wchar_t value[32768];
    const DWORD size = GetEnvironmentVariableW(variable, value, 32768);
    if (size && size < 32768 && fs::path(value).is_absolute()) return value;
    PWSTR found = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &found)))
        throw std::runtime_error("Windows could not say where this user's programs go.");
    fs::path path = found;
    CoTaskMemFree(found);
    return path;
}

// The program at `from` put in the place of `to`, whole or not at all. A program that is running cannot be written
// over, but it can be moved aside: the old one is then removed when it can be.
void put(const fs::path& from, const fs::path& to) {
    fs::create_directories(to.parent_path());
    const fs::path pending = to.wstring() + L".new";
    if (!CopyFileW(from.c_str(), pending.c_str(), FALSE))
        throw std::runtime_error("Windows could not copy the launcher into " + to.parent_path().string() + ".");
    if (MoveFileExW(pending.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return;
    const fs::path aside = to.wstring() + L".old";
    DeleteFileW(aside.c_str());
    if (MoveFileExW(to.c_str(), aside.c_str(), MOVEFILE_REPLACE_EXISTING) &&
        MoveFileExW(pending.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH)) {
        if (!DeleteFileW(aside.c_str())) MoveFileExW(aside.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        return;
    }
    DeleteFileW(pending.c_str());
    throw std::runtime_error("Windows could not replace " + to.string() + ". Close Virtual On Cyber Troopers Recomp and try again.");
}

void shortcut(const fs::path& program) {
    const fs::path menu = known(L"APPDATA", FOLDERID_RoamingAppData) / L"Microsoft/Windows/Start Menu/Programs";
    fs::create_directories(menu);
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IShellLinkW* link = nullptr;
    IPersistFile* file = nullptr;
    HRESULT made = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&link));
    if (SUCCEEDED(made)) {
        link->SetPath(program.c_str());
        link->SetWorkingDirectory(program.parent_path().c_str());
        link->SetDescription(L"Virtual On Cyber Troopers Recomp: the Sega Saturn game, built on this PC from your own disc");
        made = link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file));
        if (SUCCEEDED(made)) made = file->Save((menu / (std::wstring(kName) + L".lnk")).c_str(), TRUE);
    }
    if (file) file->Release();
    if (link) link->Release();
    if (SUCCEEDED(com)) CoUninitialize();
    if (FAILED(made)) throw std::runtime_error("Windows could not make the Start menu shortcut.");
}

bool same(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    return fs::equivalent(a, b, ec);
}
} // namespace

fs::path standard_folder() { return known(L"LOCALAPPDATA", FOLDERID_LocalAppData) / L"Programs" / kName; }
fs::path standard_data() { return known(L"LOCALAPPDATA", FOLDERID_LocalAppData) / kName; }
fs::path standard_program() { return standard_folder() / (std::wstring(kName) + L".exe"); }
bool is_standard(const fs::path& program) { return same(program.parent_path(), standard_folder()); }

fs::path install_standard() {
    const fs::path program = standard_program();
    if (!same(bundle::executable(), program)) put(bundle::executable(), program);
    shortcut(program);
    return program;
}

void replace(const fs::path& target, DWORD launcher_pid, DWORD worker_pid) {
    for (DWORD pid : {launcher_pid, worker_pid}) {
        HANDLE old = OpenProcess(SYNCHRONIZE, FALSE, pid);
        if (!old) {
            if (GetLastError() == ERROR_INVALID_PARAMETER) continue; // (it has ended already)
            throw std::runtime_error("Windows could not wait for the open launcher to close.");
        }
        const DWORD waited = WaitForSingleObject(old, 30000);
        CloseHandle(old);
        if (waited != WAIT_OBJECT_0) throw std::runtime_error("Close Virtual On Cyber Troopers Recomp, then try the update again.");
    }
    put(bundle::executable(), target);
}

void open(const fs::path& program, const std::wstring& argument) {
    std::wstring line = bundle::quote(program.wstring());
    if (!argument.empty()) line += L" " + bundle::quote(argument);
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, program.parent_path().c_str(), &si, &pi))
        throw std::runtime_error("Windows could not start " + program.string() + ".");
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}
} // namespace install
