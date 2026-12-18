// SPDX-License-Identifier: GPL-3.0-only
// Virtual On Cyber Troopers Recomp's Windows launcher: one program that carries the port's sources, has the game built
// from the player's own disc on their PC (scripts/prepare_windows.ps1), and starts it. Nothing of the game is in it.
//
// Everything it writes is in one folder: Data beside the program (Portable), %LOCALAPPDATA%\Virtual On Cyber Troopers
// Recomp for the program installed for this Windows user (Standard: WindowsInstall.h), or the folder RecompLauncher
// names. A new launcher with no Data beside it asks which on its Home page.
//
//   Data/Source/<16 digits>/         the sources, unpacked (the digits: of the archive this program carries)
//   Data/Tools/                      the build tools, if this PC had none to share
//   Data/Installations/<16 digits>/  what is built from the disc (the digits: of what a build is made from),
//                                    with MK-81042/native/virtualon.exe and MK-81042/ready in it
//   Data/launcher.ini                the disc chosen and the options of the Options page
//   Data/settings.ini, Data/saves/   the game's own settings and its saves
//   Data/logs/                       setup.log and play.log
//   Data/Updater/                    WinSparkle.dll, its license and updates.ini (WindowsUpdates.h)
//
// With no arguments it opens its window. For RecompLauncher and for scripts:
//
//   --prepare-content [--game=DISC] [--rebuild]   build; `progress <0..1> <text>` lines on standard output
//   --play [--game=DISC] [--fullscreen|--windowed] [--aspect=16:9|4:3] [--vsync=off|on]
//          [--scaling=menu|sharp|whole|smooth] [--smooth-motion=menu|off|60|120]
//                                                 start the game and wait for it
//   --screenshot PREFIX [PERCENT] [building]      draw each page into PREFIX-<page>.png; no window is shown
//   --selftest PREFIX DISC                        set the game up from DISC as a click on Choose disc does, with
//                                                 no window shown, and draw PREFIX-building.png and PREFIX-done.png
//   DISC                                          open the window and set the game up from this disc image
//   --install                                     install for this Windows user (Standard), with no window
//   --check-release, --apply-update               the launcher's own update check and install (not under RecompLauncher)
//
// Adapted from the launcher of Mega Man 8 Recomp (github.com/desmou/MM8Recomp, GPL-3.0-only), itself from Command
// Mission Recomp's (github.com/desmou/MMXCMRecomp), by the same maintainer.
#define WIN32_LEAN_AND_MEAN
#include "LauncherView.h"
#include "WindowsBundle.h"
#include "WindowsInstall.h"
#include "WindowsUpdates.h"
#include "channel.h"
#include <algorithm>
#include <commdlg.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <shellapi.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <windows.h>

namespace fs = std::filesystem;
namespace view = launcher_view;
using view::Page;
namespace {
constexpr int id_readme = 101, id_log = 102, id_rebuild = 107, id_folder = 108, id_smooth = 113, id_widescreen = 114, id_fullscreen = 115,
              id_other_disc = 151, id_update = 122, id_auto_update = 123;

struct Options {
    fs::path disc;
    bool widescreen = false, fullscreen = false;
    // (for --play alone, not kept; -1: as settings.ini has it) VSync: 0 off, 1 on. Scaling: 0 sharp, 1 whole pixels, 2 smooth.
    int vsync = -1, scaling = -1;
    int smooth = -1; // smooth motion: -1 as the game's menu has it, 0 off, 1 60 pictures a second, 2 120
};
// The last lines of a setup's log.
struct Tail {
    double fraction = -1;
    std::wstring label, last, wrong;
};

fs::path data, source, installations, root, region, logs, log_path, pending_disc;
bool managed, previous, pretend_building, cancelled, quiet;
// (choosing: a new launcher with no Data beside it, which asks where it is to live; reserved: an update may close it)
bool standard_mode, choosing, reserved;
Options options;
Tail latest;
HWND main_window, status, play_button, choose_disc, build_button, cancel_button;
HWND widescreen, fullscreen, smooth;
HWND rebuild, other_disc, log_button, disc_label, data_label, update_button, auto_update, update_note, folder_button, readme_button;
HANDLE child = nullptr, setup_job = nullptr;
bool preparing = false;

using bundle::quote;

std::wstring env(const wchar_t* key) {
    DWORD size = GetEnvironmentVariableW(key, nullptr, 0);
    if (!size) return {};
    std::wstring value(size, L'\0');
    DWORD used = GetEnvironmentVariableW(key, value.data(), size);
    value.resize(used);
    return value;
}
std::wstring wide(const std::string& text) {
    if (text.empty()) return {};
    std::wstring out(text.size(), L'\0');
    out.resize(MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), out.data(), int(out.size())));
    return out;
}
std::string utf8(const std::wstring& text) {
    if (text.empty()) return {};
    std::string out(text.size() * 3, '\0');
    out.resize(WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), out.data(), int(out.size()), nullptr, nullptr));
    return out;
}
bool sixteen_digits(const std::wstring& name) {
    return name.size() == 16 && name.find_first_not_of(L"0123456789abcdef") == std::wstring::npos;
}

void paths() {
    const fs::path app = bundle::executable().parent_path();
    const std::wstring digits = std::wstring(VOCT_SUPPORT_SHA_W).substr(0, 16);
    const fs::path library = env(L"RECOMPLAUNCHER_DATA");
    managed = env(L"RECOMPLAUNCHER") == L"1" || !library.empty();
    fs::path tools;
    if (managed) {
        if (!library.empty() && !library.is_absolute())
            throw std::runtime_error("RecompLauncher must supply an absolute data folder.");
        data = library.empty() ? app / L"recompdata" : library;
        // (what RecompLauncher may clear away is kept under cache)
        source = data / L"cache/support" / digits;
        tools = data / L"cache/tools";
    } else {
        const fs::path chosen = env(L"VOCT_DATA"); // (a test's own folder)
        standard_mode = chosen.empty() && install::is_standard(bundle::executable());
        data = !chosen.empty() ? fs::absolute(chosen).make_preferred() : standard_mode ? install::standard_data() : app / L"Data";
        choosing = chosen.empty() && !standard_mode && !fs::exists(data);
        source = data / L"Source" / digits;
        tools = data / L"Tools";
    }
    installations = data / L"Installations";
    root = installations / VOCT_RUNTIME_ID_W;
    region = root / VOCT_DISC_PRODUCT_W;
    logs = data / L"logs";
    if (env(L"VOCT_TOOL_CACHE").empty() && !SetEnvironmentVariableW(L"VOCT_TOOL_CACHE", tools.c_str()))
        throw std::runtime_error("Cannot set the build tools folder.");
    if (fs::is_regular_file(logs / L"setup.log")) log_path = logs / L"setup.log";
    updates::set_location(data, managed);
}

fs::path game_program(const fs::path& where) { return where / L"native" / VOCT_GAME_EXE_W; }

bool built(const fs::path& where) {
    std::string marker;
    std::ifstream file(where / L"ready");
    std::getline(file, marker);
    return marker.rfind(VOCT_DISC_PRODUCT, 0) == 0 && fs::is_regular_file(game_program(where));
}

// Builds made by other versions of this launcher: found, to say the game needs building again, and cleared
// away once this version's is made.
bool other_builds(bool remove) {
    std::error_code ec;
    std::vector<fs::path> found;
    for (const auto& entry : fs::directory_iterator(installations, fs::directory_options::skip_permission_denied, ec))
        if (entry.is_directory(ec) && sixteen_digits(entry.path().filename().wstring()) && entry.path() != root &&
            (remove || built(entry.path() / VOCT_DISC_PRODUCT_W)))
            found.push_back(entry.path());
    if (remove)
        for (const auto& path : found) fs::remove_all(path, ec);
    return !found.empty();
}

void write_setting(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    auto temp = path;
    temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    std::ofstream stream(temp, std::ios::binary | std::ios::trunc);
    stream << text;
    stream.close();
    DWORD failure = stream ? ERROR_SUCCESS : ERROR_WRITE_FAULT;
    if (stream) {
        for (int i = 0; i < 6; ++i) {
            if (MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return;
            failure = GetLastError();
            if (failure != ERROR_SHARING_VIOLATION && failure != ERROR_ACCESS_DENIED) break;
            Sleep(20);
        }
    }
    std::error_code ec;
    fs::remove(temp, ec);
    throw std::system_error(failure, std::system_category(), "Windows could not save the setting to the Data folder");
}

Options read_options() {
    Options o;
    std::ifstream file(data / L"launcher.ini", std::ios::binary);
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t equals = line.find('=');
        if (equals == std::string::npos) continue;
        const std::string key = line.substr(0, equals), value = line.substr(equals + 1);
        if (key == "disc") o.disc = wide(value);
        else if (key == "fullscreen") o.fullscreen = value == "1";
        else if (key == "widescreen") o.widescreen = value == "1";
        else if (key == "smooth_motion") o.smooth = std::clamp(std::atoi(value.c_str()), -1, 2);
    }
    return o;
}
void save_options() {
    write_setting(data / L"launcher.ini",
                  "disc=" + utf8(options.disc.wstring()) + "\nfullscreen=" + (options.fullscreen ? "1" : "0") +
                      "\nwidescreen=" + (options.widescreen ? "1" : "0") + "\nsmooth_motion=" + std::to_string(options.smooth) + "\n");
}
bool have_disc(const Options& o) {
    std::error_code ec;
    return !o.disc.empty() && fs::is_regular_file(o.disc, ec);
}

Tail read_tail() {
    Tail tail;
    std::ifstream stream(log_path, std::ios::binary | std::ios::ate);
    if (!stream || stream.tellg() <= 0) return tail;
    const auto size = static_cast<std::streamoff>(stream.tellg());
    stream.seekg(size > 8192 ? size - 8192 : 0);
    std::string line;
    if (size > 8192) std::getline(stream, line); // (the end of a line that began before)
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (line.rfind("progress ", 0) == 0) {
            char* end = nullptr;
            const double fraction = std::strtod(line.c_str() + 9, &end);
            if (end == line.c_str() + 9) continue;
            tail.fraction = std::clamp(fraction, 0.0, 1.0);
            tail.label = wide(*end == ' ' ? end + 1 : end);
        } else if (line.rfind("wrong-input game ", 0) == 0) {
            tail.wrong = wide(line.substr(17));
        } else {
            // (the setup's own failures say who is speaking, which the window does not need)
            tail.last = wide(line.substr(line.rfind("Setup: ", 0) == 0 ? 7 : 0, 240));
        }
    }
    return tail;
}

void open_text(HWND owner, const fs::path& path) {
    if (reinterpret_cast<INT_PTR>(ShellExecuteW(owner, L"open", path.c_str(), nullptr, nullptr, SW_SHOW)) > 32) return;
    wchar_t system[MAX_PATH];
    UINT length = GetSystemDirectoryW(system, MAX_PATH);
    if (length && length < MAX_PATH) {
        fs::path editor = fs::path(system) / L"notepad.exe";
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(owner, L"open", editor.c_str(), quote(path.wstring()).c_str(), nullptr,
                                                    SW_SHOW)) > 32)
            return;
    }
    throw std::runtime_error("Windows could not open the text file. Install Notepad or choose a default text editor.");
}

fs::path choose(HWND owner, const wchar_t* title, const wchar_t* filter) {
    wchar_t path[32768]{};
    OPENFILENAMEW dlg{sizeof(dlg)};
    dlg.hwndOwner = owner;
    dlg.lpstrTitle = title;
    dlg.lpstrFilter = filter;
    dlg.lpstrFile = path;
    dlg.nMaxFile = 32768;
    dlg.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    return GetOpenFileNameW(&dlg) ? fs::path(path) : fs::path{};
}

// The setup worker's command line: Windows PowerShell runs the script that finds the build tools and builds.
std::vector<std::wstring> setup(const fs::path& disc, bool again) {
    bundle::unpack_support(source);
    wchar_t system[MAX_PATH];
    UINT length = GetSystemDirectoryW(system, MAX_PATH);
    if (!length || length >= MAX_PATH) throw std::runtime_error("Cannot locate Windows PowerShell.");
    std::vector<std::wstring> command{(fs::path(system) / L"WindowsPowerShell/v1.0/powershell.exe").wstring(),
                                      L"-NoLogo", L"-NoProfile", L"-NonInteractive", L"-ExecutionPolicy", L"Bypass", L"-File",
                                      (source / L"scripts/prepare_windows.ps1").wstring(), L"--managed", L"--game",
                                      fs::absolute(disc).wstring(), L"--build-root", root.wstring()};
    if (again) command.push_back(L"--rebuild");
    return command;
}

// The game program is not a Unicode program: Windows hands it its arguments in this PC's code page for such
// programs, and a letter that code page lacks does not arrive. (An accented letter on a Western PC does; Japanese
// on one does not.) A path with such a letter is given by its short name, where the drive keeps short names.
bool reaches_game(const std::wstring& text) {
    if (GetACP() == CP_UTF8) return true;
    BOOL lost = FALSE;
    return WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, text.c_str(), -1, nullptr, 0, nullptr, &lost) > 0 && !lost;
}
std::wstring short_name(const std::wstring& path) {
    std::wstring brief(32768, L'\0');
    const DWORD length = GetShortPathNameW(path.c_str(), brief.data(), DWORD(brief.size()));
    brief.resize(length < brief.size() ? length : 0);
    return brief;
}
std::wstring for_game(const fs::path& file) {
    const fs::path whole = fs::absolute(file).make_preferred();
    if (reaches_game(whole.wstring())) return whole.wstring();
    // (the file keeps its own name if it can, for the ending the game knows it by)
    const std::wstring folder = short_name(whole.parent_path().wstring());
    if (!folder.empty() && reaches_game((fs::path(folder) / whole.filename()).wstring())) return (fs::path(folder) / whole.filename()).wstring();
    const std::wstring brief = short_name(whole.wstring());
    if (!brief.empty() && reaches_game(brief)) return brief;
    throw std::runtime_error("The game cannot open " + utf8(whole.filename().wstring()) +
                             ": its name or its folder's has letters that this PC's language setting for older "
                             "programs does not have. Move it to a folder with a plain name.");
}

std::vector<std::wstring> game(const Options& o) {
    if (!built(region)) throw std::runtime_error("Set the game up from your disc first.");
    if (!have_disc(o))
        throw std::runtime_error("Choose your Virtual On: Cyber Troopers (USA) Saturn disc image first: the game reads it while you play.");
    fs::create_directories(data / L"saves");
    // (its own files are named from the Data folder, which it is started in: the game reads part of the settings
    // path as UTF-8, and stops on a Data folder with an accented letter in its path if it is given the whole path)
    std::vector<std::wstring> args{game_program(region).wstring(), L"--disc", for_game(o.disc), L"--backup",
                                   L"saves\\backup.bin", L"--settings", L"settings.ini"};
    if (o.widescreen) args.emplace_back(L"--widescreen");
    if (o.fullscreen) args.emplace_back(L"--fullscreen");
    std::wstring features;
    if (o.vsync >= 0) features += L",display_vsync=" + std::to_wstring(o.vsync);
    if (o.scaling >= 0) features += L",display_scaling=" + std::to_wstring(o.scaling);
    if (o.smooth >= 0) features += L",smooth_motion=" + std::to_wstring(o.smooth);
    if (!features.empty()) args.insert(args.end(), {L"--features", features.substr(1)});
    return args;
}

void start(const std::vector<std::wstring>& args, bool install) {
    fs::create_directories(logs);
    log_path = logs / (install ? L"setup.log" : L"play.log");
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE log = CreateFileW(log_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot write the log in the Data folder.");
    HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = input;
    si.hStdOutput = si.hStdError = log;
    std::wstring line;
    for (const auto& arg : args) {
        if (!line.empty()) line += L' ';
        line += quote(arg);
    }
    PROCESS_INFORMATION pi{};
    const fs::path working = install ? source : data;
    BOOL ok = CreateProcessW(args[0].c_str(), line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr,
                             working.c_str(), &si, &pi);
    CloseHandle(log);
    if (input != INVALID_HANDLE_VALUE) CloseHandle(input);
    if (!ok) throw std::runtime_error(install ? "Windows could not start the setup." : "Windows could not start the game.");
    if (install) {
        // (the setup and everything it starts end with this launcher, or when it is cancelled)
        setup_job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!setup_job || !SetInformationJobObject(setup_job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)) ||
            !AssignProcessToJobObject(setup_job, pi.hProcess)) {
            TerminateProcess(pi.hProcess, 1);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            if (setup_job) CloseHandle(setup_job);
            setup_job = nullptr;
            throw std::runtime_error("Windows could not start a cancellable setup process.");
        }
    }
    child = pi.hProcess;
    preparing = install;
    cancelled = false;
    latest = {};
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
}

DWORD finish() {
    DWORD code = 1;
    GetExitCodeProcess(child, &code);
    CloseHandle(child);
    child = nullptr;
    if (setup_job) {
        CloseHandle(setup_job);
        setup_job = nullptr;
    }
    return code;
}

// For RecompLauncher's setup step, and for a script: the build, with its lines passed on as they come.
int prepare_content(const std::vector<std::wstring>& args) {
    fs::path image;
    bool again = false;
    for (size_t i = 1; i < args.size(); ++i) {
        if (args[i].starts_with(L"--game=")) image = args[i].substr(7);
        else if (args[i] == L"--rebuild") again = true;
        else throw std::runtime_error("Use --prepare-content --game=PATH.");
    }
    if (image.empty() && built(region) && !again) {
        std::puts("progress 1 Already built");
        return 0;
    }
    if (image.empty()) image = options.disc;
    if (image.empty()) throw std::runtime_error("Choose your Virtual On: Cyber Troopers (USA) Saturn disc image to build the game.");
    std::puts("progress 0.001 Unpacking the launcher's files");
    std::fflush(stdout);
    start(setup(image, again), true);
    std::ifstream log(log_path, std::ios::binary);
    if (!log) throw std::runtime_error("Could not read the setup log.");
    char buffer[8192];
    DWORD state;
    do {
        state = WaitForSingleObject(child, 200);
        log.clear();
        while (log.read(buffer, sizeof(buffer)) || log.gcount()) std::fwrite(buffer, 1, size_t(log.gcount()), stdout);
        std::fflush(stdout);
    } while (state == WAIT_TIMEOUT);
    if (state != WAIT_OBJECT_0) throw std::runtime_error("Could not wait for the setup.");
    const DWORD code = finish();
    if (!code) {
        other_builds(true);
        options.disc = fs::absolute(image).make_preferred();
        save_options();
    }
    return int(code);
}

int play(const std::vector<std::wstring>& args) {
    Options o = options;
    if (env(L"RECOMPLAUNCHER_MODE") == L"bigpicture") o.fullscreen = true;
    for (size_t i = 1; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (arg.starts_with(L"--game=")) o.disc = arg.substr(7);
        else if (arg == L"--fullscreen") o.fullscreen = true;
        else if (arg == L"--windowed") o.fullscreen = false;
        else if (arg == L"--aspect=16:9" || arg == L"--aspect=4:3") o.widescreen = arg == L"--aspect=16:9";
        else if (arg == L"--scaling=menu") o.scaling = -1;
        else if (arg == L"--scaling=sharp") o.scaling = 0;
        else if (arg == L"--scaling=whole") o.scaling = 1;
        else if (arg == L"--scaling=smooth") o.scaling = 2;
        else if (arg == L"--vsync=off") o.vsync = 0;
        else if (arg == L"--vsync=on") o.vsync = 1;
        else if (arg == L"--smooth-motion=menu") o.smooth = -1;
        else if (arg == L"--smooth-motion=off") o.smooth = 0;
        else if (arg == L"--smooth-motion=60") o.smooth = 1;
        else if (arg == L"--smooth-motion=120") o.smooth = 2;
        else throw std::runtime_error("Unsupported Play option. Review your launch options.");
    }
    start(game(o), false);
    WaitForSingleObject(child, INFINITE);
    return int(finish());
}

void item(HWND box, int value, const wchar_t* label) {
    LRESULT index = SendMessageW(box, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageW(box, CB_SETITEMDATA, index, value);
}
int index_of(HWND box, int value) {
    int count = static_cast<int>(SendMessageW(box, CB_GETCOUNT, 0, 0));
    for (int i = 0; i < count; ++i)
        if (static_cast<int>(SendMessageW(box, CB_GETITEMDATA, i, 0)) == value) return i;
    return -1;
}
int selected(HWND box) {
    return static_cast<int>(SendMessageW(box, CB_GETITEMDATA, SendMessageW(box, CB_GETCURSEL, 0, 0), 0));
}
void set_text(HWND control, const std::wstring& text) {
    std::wstring now(size_t(GetWindowTextLengthW(control)) + 1, L'\0');
    now.resize(size_t(GetWindowTextW(control, now.data(), int(now.size()))));
    if (now != text) SetWindowTextW(control, text.c_str());
}

void show_options() {
    SendMessageW(widescreen, BM_SETCHECK, options.widescreen ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(fullscreen, BM_SETCHECK, options.fullscreen ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(smooth, CB_SETCURSEL, index_of(smooth, options.smooth), 0);
}

void refresh(const wchar_t* message = nullptr) {
    const bool disc = have_disc(options), now = built(region), running = child != nullptr;
    const bool building = (running && preparing) || pretend_building;
    const bool idle = !running && !choosing; // (nothing is written before the launcher knows where it lives)
    view::State s;
    s.has_disc = disc;
    s.current = now;
    s.preparing = building;
    s.choosing = choosing;
    const std::wstring disc_text = options.disc.wstring();
    std::wstring line;
    if (choosing) {
        s.heading = L"Where should it live?";
        s.detail = L"Install for this Windows user, or keep everything in this folder";
        line = L"Install adds a Start menu shortcut and keeps the game and saves in your Windows profile. Keep it here puts "
               L"a Data folder beside this program, with the game and saves in it.";
    } else if (building) {
        s.progress = std::max(0.0, latest.fraction);
        s.heading = L"Building the game";
        s.detail = latest.label.empty() ? L"Starting" : latest.label;
        // (the step the setup is at, on every page: the timer brings a new one as the setup's log gets it)
        line = L"Building the game from your disc on this PC. It takes a few minutes.\r\n" +
               std::to_wstring(int(s.progress * 100 + 0.5)) + L"%   ·   " + s.detail;
    } else if (running) {
        s.heading = L"Playing";
        s.detail = disc_text;
        line = L"Playing. Close the game to return here.";
    } else if (now && disc) {
        s.heading = L"Ready to play";
        s.detail = disc_text;
        line = L"Ready. Click Play.";
    } else if (now) {
        s.heading = L"Choose your disc";
        s.detail = L"The game is built, and reads your disc while you play";
        line = L"The game is built. It reads your disc while you play: click Choose disc… and pick your disc image again.";
    } else if (disc) {
        s.heading = previous ? L"Game update" : L"Ready to build";
        s.detail = disc_text;
        line = previous ? L"This version of the launcher builds the game again from your disc: click Build game."
                        : L"Your disc is chosen. Click Build game to have the game built from it on this PC.";
    } else {
        s.heading = L"Disc setup";
        s.detail = L"A .cue file with its .bin files, or an .iso   ·   " VOCT_DISC_NAME_W;
        line = L"Click Choose disc… and pick the image of your own " VOCT_DISC_NAME_W L" Saturn disc: its .cue file, with its "
               L".bin files beside it, or an .iso.";
    }
    set_text(status, message ? message : line);
    EnableWindow(play_button, now && disc && idle);
    EnableWindow(choose_disc, idle);
    EnableWindow(build_button, disc && idle);
    EnableWindow(cancel_button, running && preparing);
    EnableWindow(widescreen, idle);
    EnableWindow(fullscreen, idle);
    EnableWindow(smooth, idle);
    EnableWindow(rebuild, idle && disc);
    EnableWindow(other_disc, idle);
    EnableWindow(folder_button, !choosing);
    EnableWindow(readme_button, !choosing);
    EnableWindow(log_button, !log_path.empty());
    set_text(disc_label, L"Disc:  " + (options.disc.empty() ? std::wstring(L"none chosen") : disc_text));
    set_text(data_label, L"Data:  " + data.wstring());
    EnableWindow(update_button, idle && updates::configured());
    EnableWindow(auto_update, !choosing && updates::configured());
    SendMessageW(auto_update, BM_SETCHECK, updates::automatic() ? BST_CHECKED : BST_UNCHECKED, 0);
    view::set_state(s);
}

void begin_setup(const fs::path& disc, bool again) {
    start(setup(disc, again), true);
    refresh();
    SetTimer(main_window, 1, 300, nullptr);
}

void click(int command, fs::path input = {}) {
    if (child) return;
    if (command == view::Play) {
        // (Enter in a list or a tick box arrives here too, whether or not there is a game to play)
        if (!built(region) || !have_disc(options)) return;
        start(game(options), false);
        refresh();
        ShowWindow(main_window, SW_MINIMIZE);
        SetTimer(main_window, 1, 300, nullptr);
    } else if (command == view::ChooseDisc || command == id_other_disc) {
        if (input.empty())
            input = choose(main_window, L"Choose your " VOCT_DISC_NAME_W L" Saturn disc image",
                           L"Saturn disc images (*.cue; *.iso)\0*.cue;*.iso\0All files\0*.*\0");
        if (input.empty()) return;
        options.disc = fs::absolute(input).make_preferred();
        save_options();
        begin_setup(options.disc, false);
    } else if ((command == view::BuildGame || command == id_rebuild) && have_disc(options)) {
        begin_setup(options.disc, command == id_rebuild);
    }
}

void setup_ended(DWORD code) {
    const Tail tail = read_tail();
    if (cancelled) {
        refresh(L"The setup was cancelled. Click Build game to start it again.");
    } else if (!code) {
        other_builds(true);
        previous = false;
        refresh(L"The game is built. Click Play.");
    } else if (code == 2 && !tail.wrong.empty()) {
        // (the worker looked at the disc and refused it: its reason is the last word)
        options.disc.clear();
        save_options();
        refresh((L"That disc image can't be used. " + tail.wrong).c_str());
    } else {
        refresh((L"The setup stopped. " + tail.last + L"\r\nOpen log on the Build page shows the rest.").c_str());
    }
}

void show_page(int command) {
    switch (command) {
    case view::Home:
        view::change_page(Page::Home);
        break;
    case view::Options:
        view::change_page(Page::Options);
        break;
    case view::Controls:
        view::change_page(Page::Controls);
        break;
    case view::Build:
        view::change_page(Page::Build);
        break;
    }
}

LRESULT CALLBACK window_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    try {
        switch (msg) {
        case WM_CREATE: {
            main_window = h;
            view::initialize(h);
            play_button = view::button(Page::All, L"Play", view::Play, 28, 204, 265, 49);
            choose_disc = view::button(Page::All, L"Choose disc…", view::ChooseDisc, 28, 204, 265, 49);
            build_button = view::button(Page::All, L"Build game", view::BuildGame, 28, 204, 265, 49);
            cancel_button = view::button(Page::All, L"Cancel setup", view::Cancel, 28, 261, 265, 29);
            view::button(Page::All, L"Install", view::InstallUser, 28, 204, 265, 49);
            view::button(Page::All, L"Keep it in this folder", view::InstallHere, 28, 261, 265, 29);
            view::button(Page::All, L"Home", view::Home, 28, 306, 265, 34);
            view::button(Page::All, L"Options", view::Options, 28, 343, 265, 34);
            view::button(Page::All, L"Controls", view::Controls, 28, 380, 265, 34);
            view::button(Page::All, L"Build", view::Build, 28, 417, 265, 34);
            status = view::label(Page::All, L"", 48, 522, 922, 43);
            SetWindowLongPtrW(status, GWLP_ID, view::Status);

            widescreen = view::checkbox(Page::Options, L"Widescreen (16:9, experimental)", id_widescreen, 376, 128, 245);
            fullscreen = view::checkbox(Page::Options, L"Start in full screen", id_fullscreen, 657, 128, 260);
            smooth = view::field(Page::Options, L"Smooth motion (experimental)", id_smooth, 176);
            item(smooth, -1, L"As set in the game's menu");
            item(smooth, 0, L"Off");
            item(smooth, 1, L"60 a second");
            item(smooth, 2, L"120 a second, for a 120 Hz screen");
            view::label(Page::Options,
                        L"These are used the next time the game starts. The rest of its options (the picture, the sound, "
                        L"run-ahead, the keys and gamepads) are in the port's own menu: press Esc while playing.",
                        376, 222, 560, 66);

            view::label(Page::Controls,
                        L"While playing: Esc opens the menu, F11 switches full screen, F12 saves a picture, F5 and F9 save "
                        L"and load a state, and P pauses.",
                        376, 344, 560, 44);

            rebuild = view::button(Page::Build, L"Build again", id_rebuild, 375, 128, 270, 38);
            other_disc = view::button(Page::Build, L"Choose another disc…", id_other_disc, 653, 128, 285, 38);
            log_button = view::button(Page::Build, L"Open log", id_log, 375, 178, 270, 38);
            folder_button = view::button(Page::Build, L"Open Data folder", id_folder, 653, 178, 285, 38);
            readme_button = view::button(Page::Build, L"Read me", id_readme, 375, 228, 270, 38);
            disc_label = view::label(Page::Build, L"", 376, 286, 560, 22, true);
            data_label = view::label(Page::Build, L"", 376, 310, 560, 22, true);
            view::label(Page::Build, L"Version " VOCT_VERSION_W L"   ·   build " VOCT_RUNTIME_ID_W, 376, 344, 560, 22);
            update_button = view::button(Page::Build, L"Check for updates", id_update, 653, 228, 285, 38);
            auto_update = view::checkbox(Page::Build, L"Check for updates once a day", id_auto_update, 376, 370, 270);
            update_note = view::label(Page::Build,
                                      managed ? L"RecompLauncher keeps this up to date."
                                      : updates::configured() ? L"" : L"This build does not update itself.",
                                      657, 373, 280, 22);
            view::label(Page::Build, VOCT_DISCLAIMER_W, 376, 410, 560, 66);
            show_options();
            view::layout();
            refresh();
            return 0;
        }
        case WM_SIZE:
            view::layout();
            return 0;
        case WM_PAINT:
            view::paint();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PRINTCLIENT:
            view::paint(reinterpret_cast<HDC>(wp));
            return 0;
        case WM_DRAWITEM:
            if (lp && view::draw_item(*reinterpret_cast<DRAWITEMSTRUCT*>(lp))) return TRUE;
            break;
        case WM_MEASUREITEM: {
            auto m = reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
            if (m && m->CtlType == ODT_COMBOBOX) {
                m->itemHeight = 25;
                return TRUE;
            }
            break;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLORLISTBOX:
            return view::colors(reinterpret_cast<HDC>(wp), reinterpret_cast<HWND>(lp));
        case WM_DPICHANGED: {
            if (quiet) return 0; // (a picture is the size that was asked for)
            const RECT& r = *reinterpret_cast<const RECT*>(lp);
            SetWindowPos(h, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto limits = reinterpret_cast<MINMAXINFO*>(lp);
            MONITORINFO m{sizeof(m)};
            GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m);
            const int dpi = view::window_dpi(h);
            limits->ptMinTrackSize.x = std::min<LONG>(MulDiv(740, dpi, 96), m.rcWork.right - m.rcWork.left);
            limits->ptMinTrackSize.y = std::min<LONG>(MulDiv(455, dpi, 96), m.rcWork.bottom - m.rcWork.top);
            return 0;
        }
        case WM_SETTINGCHANGE:
            if (main_window) view::theme_changed();
            break;
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id >= view::Home && id <= view::Build) {
                show_page(id);
                return 0;
            }
            if (id == IDCANCEL && view::current_page() != Page::Home) {
                view::change_page(Page::Home);
                return 0;
            }
            if (id == view::Play || id == view::ChooseDisc || id == view::BuildGame || id == id_other_disc || id == id_rebuild)
                click(id);
            if (id == view::Cancel && child && preparing && setup_job) {
                cancelled = true;
                CloseHandle(setup_job); // (ends the setup and every tool it started)
                setup_job = nullptr;
            }
            if (choosing && (id == id_readme || id == id_folder)) return 0;
            if (id == id_readme) {
                bundle::unpack_support(source);
                open_text(h, source / L"README.md");
            }
            if (id == view::InstallUser && choosing) {
                const fs::path program = install::install_standard();
                install::open(program, pending_disc.wstring());
                DestroyWindow(h);
                return 0;
            }
            if (id == view::InstallHere && choosing) {
                fs::create_directories(data);
                choosing = false;
                refresh();
                PostMessageW(h, WM_APP + 1, 0, 0);
                return 0;
            }
            if (id == id_update && !child) updates::check(h, true);
            if (id == id_auto_update && HIWORD(wp) == BN_CLICKED) {
                updates::set_automatic(SendMessageW(auto_update, BM_GETCHECK, 0, 0) == BST_CHECKED);
                if (!updates::automatic()) updates::cancel();
            }
            if (id == id_log && !log_path.empty()) open_text(h, log_path);
            if (id == id_folder) {
                fs::create_directories(data);
                ShellExecuteW(h, L"open", data.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
            if (!child && ((HIWORD(wp) == BN_CLICKED && (id == id_widescreen || id == id_fullscreen)) ||
                           (HIWORD(wp) == CBN_SELCHANGE && id == id_smooth))) {
                options.widescreen = SendMessageW(widescreen, BM_GETCHECK, 0, 0) == BST_CHECKED;
                options.fullscreen = SendMessageW(fullscreen, BM_GETCHECK, 0, 0) == BST_CHECKED;
                options.smooth = selected(smooth);
                save_options();
            }
            return 0;
        }
        case WM_APP + 1:
            if (choosing) return 0; // (the disc waits for the answer)
            if (!pending_disc.empty()) click(view::ChooseDisc, pending_disc);
            pending_disc.clear();
            if (!quiet) updates::check(h, false); // (once a day at most, as the player has it)
            return 0;
        case updates::reserve_install:
            // (an update may close the launcher, but not while the game runs or is being built)
            if (child || !updates::owns_check(static_cast<DWORD>(wp))) return FALSE;
            reserved = true;
            return TRUE;
        case updates::installer_started:
            if (reserved && updates::owns_check(static_cast<DWORD>(wp))) DestroyWindow(h);
            return 0;
        case WM_COPYDATA: {
            // (a second launcher of this folder, started with a disc image, hands it to this one)
            auto packet = reinterpret_cast<const COPYDATASTRUCT*>(lp);
            if (packet->dwData != 1 || !packet->lpData || packet->cbData > 65536 || packet->cbData < sizeof(wchar_t) ||
                packet->cbData % sizeof(wchar_t) || child)
                return FALSE;
            auto str = static_cast<const wchar_t*>(packet->lpData);
            std::wstring path(str, packet->cbData / sizeof(wchar_t));
            if (path.back() != L'\0') return FALSE;
            path.pop_back();
            if (path.find(L'\0') != std::wstring::npos || !fs::path(path).is_absolute() || !fs::is_regular_file(path)) return FALSE;
            pending_disc = path;
            PostMessageW(h, WM_APP + 1, 0, 0);
            return TRUE;
        }
        case WM_TIMER:
            if (child && WaitForSingleObject(child, 0) == WAIT_OBJECT_0) {
                const bool was_setup = preparing;
                const DWORD code = finish();
                KillTimer(h, 1);
                if (!quiet) ShowWindow(h, SW_RESTORE);
                if (was_setup) setup_ended(code);
                else refresh(code ? L"The game stopped with an error. Open log on the Build page shows what it said." : nullptr);
            } else if (child && preparing) {
                latest = read_tail();
                refresh();
            }
            return 0;
        case WM_CLOSE:
            if (child && !preparing) {
                ShowWindow(h, SW_MINIMIZE);
                return 0;
            }
            if (child && MessageBoxW(h, L"The game is still being built. Stop the setup and close?", L"Virtual On Cyber Troopers Recomp",
                                     MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
                return 0;
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            updates::cancel();
            view::destroy();
            if (setup_job) {
                CloseHandle(setup_job);
                setup_job = nullptr;
            }
            PostQuitMessage(0);
            return 0;
        }
    } catch (const std::exception& e) {
        // (never out of here: Windows called this)
        if (quiet) {
            std::fprintf(stdout, "%s\n", e.what());
            std::fflush(stdout);
        } else
            MessageBoxA(h, e.what(), "Virtual On Cyber Troopers Recomp", MB_ICONERROR);
    }
    return DefWindowProcW(h, msg, wp, lp);
}

HWND create_window(HINSTANCE instance, const std::wstring& window_class, const RECT& r, DWORD style) {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = window_proc;
    wc.hInstance = instance;
    auto window_icon = [&](int width, int height) {
        return static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(width),
                                             GetSystemMetrics(height), LR_SHARED));
    };
    wc.hIcon = window_icon(SM_CXICON, SM_CYICON);
    wc.hIconSm = window_icon(SM_CXSMICON, SM_CYSMICON);
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = nullptr;
    wc.lpszClassName = window_class.c_str();
    if (!RegisterClassExW(&wc)) return nullptr;
    return CreateWindowW(wc.lpszClassName, L"Virtual On Cyber Troopers Recomp " VOCT_VERSION_W, style, r.left, r.top, r.right - r.left,
                         r.bottom - r.top, nullptr, nullptr, instance, nullptr);
}

// A window that is never shown, for pictures of it: with no frame, so that it is all canvas.
HWND picture_window(HINSTANCE instance, int percent) {
    quiet = true;
    return create_window(instance, L"VirtualOnRecompLauncher.Picture", {0, 0, 1000 * percent / 100, 570 * percent / 100},
                         WS_POPUP | WS_CLIPCHILDREN);
}

// Each page drawn into a picture file, for a test or for the documents. The window is made and never shown.
int screenshots(HINSTANCE instance, const std::vector<std::wstring>& args) {
    if (args.size() < 2 || args.size() > 4) throw std::runtime_error("Use --screenshot PREFIX [PERCENT] [building].");
    int percent = 100;
    for (size_t i = 2; i < args.size(); ++i) {
        if (args[i] == L"building") pretend_building = true;
        else percent = std::clamp(_wtoi(args[i].c_str()), 50, 400);
    }
    if (pretend_building) {
        latest = read_tail();
        if (latest.fraction < 0) latest = {0.42, L"Building the game (57 of 135)", {}, {}};
    }
    HWND h = picture_window(instance, percent);
    if (!h) return 1;
    const std::pair<Page, const wchar_t*> pages[] = {
        {Page::Home, L"home"}, {Page::Options, L"options"}, {Page::Controls, L"controls"}, {Page::Build, L"build"}};
    int result = 0;
    for (const auto& [page, name] : pages) {
        view::change_page(page);
        if (!view::save_picture(args[1] + L"-" + name + L".png")) result = 1;
    }
    DestroyWindow(h);
    return result;
}

// A setup run through the window's own code, as a click on Choose disc starts it, with no window shown: for a
// test. Says on standard output what the window's last line was.
int selftest(HINSTANCE instance, const std::vector<std::wstring>& args) {
    if (args.size() != 3) throw std::runtime_error("Use --selftest PREFIX DISC.");
    HWND h = picture_window(instance, 100);
    if (!h) return 1;
    click(view::ChooseDisc, fs::absolute(args[2]));
    bool pictured = false;
    MSG msg;
    while (child && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (!pictured && child && latest.fraction > 0.2) pictured = view::save_picture(args[1] + L"-building.png");
    }
    view::save_picture(args[1] + L"-done.png");
    std::wstring line(size_t(GetWindowTextLengthW(status)) + 1, L'\0');
    line.resize(size_t(GetWindowTextW(status, line.data(), int(line.size()))));
    std::printf("%s\n", utf8(line).c_str());
    std::fflush(stdout);
    const bool ok = built(region) && have_disc(options);
    DestroyWindow(h);
    return ok ? 0 : 1;
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    int n = 0;
    auto raw = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!raw) return 1;
    std::vector<std::wstring> args(raw + 1, raw + n);
    LocalFree(raw);
    const bool command = !args.empty() && args[0].starts_with(L"--");
    try {
        paths();
        options = read_options();
        previous = !built(region) && other_builds(false);
        if (command) {
            if (managed && (args[0] == L"--apply-update" || args[0] == L"--check-release" || args[0] == L"--install")) {
                std::fprintf(stdout, "RecompLauncher installs and updates this game.\n");
                return 2;
            }
            if (args.size() == 4 && args[0] == L"--apply-update" && fs::path(args[1]).is_absolute()) {
                install::replace(args[1], std::stoul(args[2]), std::stoul(args[3]));
                install::open(args[1]);
                return 0;
            }
            if (args.size() == 1 && args[0] == L"--install") {
                std::printf("%s\n", utf8(install::install_standard().wstring()).c_str());
                return 0;
            }
            if (args.size() == 4 && args[0] == L"--check-release")
                return updates::worker(reinterpret_cast<HWND>(std::stoull(args[1])), args[2] == L"manual", std::stoul(args[3]));
            if (args[0] == L"--prepare-content") return prepare_content(args);
            if (args[0] == L"--play") return play(args);
            if (args[0] == L"--screenshot") return screenshots(instance, args);
            if (args[0] == L"--selftest") return selftest(instance, args);
            throw std::runtime_error("Use --prepare-content --game=PATH, --play, or the path of a disc image.");
        }
        if (args.size() == 1 && fs::is_regular_file(args[0])) pending_disc = fs::absolute(args[0]);
        else if (!args.empty()) throw std::runtime_error("Give the path of one disc image, or nothing.");

        // One window for each Data folder.
        std::wstring folder = data.wstring();
        CharLowerBuffW(folder.data(), static_cast<DWORD>(folder.size()));
        const std::wstring window_class = L"VirtualOnRecompLauncher." + std::to_wstring(std::hash<std::wstring>{}(folder));
        HANDLE single = CreateMutexW(nullptr, FALSE, (L"Local\\" + window_class).c_str());
        if (!single || GetLastError() == ERROR_ALREADY_EXISTS) {
            if (auto other = FindWindowW(window_class.c_str(), nullptr)) {
                ShowWindow(other, SW_RESTORE);
                SetForegroundWindow(other);
                if (!pending_disc.empty()) {
                    auto path = pending_disc.wstring();
                    COPYDATASTRUCT packet{1, static_cast<DWORD>((path.size() + 1) * sizeof(wchar_t)), path.data()};
                    SendMessageTimeoutW(other, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&packet), SMTO_ABORTIFHUNG, 2000, nullptr);
                }
            }
            return 0;
        }
        view::enable_dpi();
        const DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
        HWND h = create_window(instance, window_class, view::initial_bounds(style), style);
        if (!h) return 1;
        ShowWindow(h, show);
        PostMessageW(h, WM_APP + 1, 0, 0);
        SetFocus(IsWindowEnabled(play_button) && IsWindowVisible(play_button) ? play_button
                 : IsWindowVisible(build_button) ? build_button : choose_disc);
        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN && msg.hwnd) {
                wchar_t cls[16]{};
                GetClassNameW(msg.hwnd, cls, 16);
                if (_wcsicmp(cls, L"BUTTON") == 0) {
                    SendMessageW(msg.hwnd, BM_CLICK, 0, 0);
                    continue;
                }
            }
            if (!IsDialogMessageW(h, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        return 0;
    } catch (const std::exception& e) {
        // (a command's caller reads what went wrong; a player sees it, an update's install included)
        if (command && args[0] != L"--apply-update") {
            std::fprintf(stdout, "%s\n", e.what());
            std::fflush(stdout);
        } else
            MessageBoxA(nullptr, e.what(), "Virtual On Cyber Troopers Recomp", MB_ICONERROR);
        return 1;
    }
}
