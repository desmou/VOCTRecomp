// SPDX-License-Identifier: GPL-3.0-only
// Virtual On Cyber Troopers Recomp's Linux launcher: one program that carries the port's sources, has the game built from
// the player's own disc on their PC (scripts/prepare_linux.sh), and starts it. Nothing of the game is in it. It does
// what the Windows launcher (LauncherWin.cpp) does, in the same window, and keeps the same files:
//
// Everything it writes is in one folder: Data beside the program (Portable), ~/.local/share/Virtual On Cyber Troopers
// Recomp for the program installed for this user (~/.local/bin/virtual-on-cyber-troopers-recomp: LinuxBundle.h), or the
// folder RecompLauncher names. A new launcher with no Data beside it asks which on its Home page.
//
//   Data/Source/<16 digits>/         the sources, unpacked (the digits: of the archive this program carries)
//   Data/Tools/                      the build tools, if this PC had none to share
//   Data/Installations/<16 digits>/  what is built from the disc (the digits: of what a build is made from),
//                                    with MK-81042/native/virtualon and MK-81042/ready in it
//   Data/launcher.ini                the disc chosen and the options of the Options page
//   Data/settings.ini, Data/saves/   the game's own settings and its saves
//   Data/logs/                       setup.log and play.log
//
// With no arguments it opens its window. For RecompLauncher and for scripts, as the Windows launcher:
//
//   --prepare-content [--game=DISC] [--rebuild]   build; `progress <0..1> <text>` lines on standard output
//   --play [--game=DISC] [...]                    start the game and wait for it (the options: LauncherWin.cpp's)
//   --screenshot PREFIX [PERCENT] [building]      draw each page into PREFIX-<page>.png; no window is shown
//   --selftest PREFIX DISC                        set the game up from DISC as a click on Choose disc does, with
//                                                 no window shown, and draw PREFIX-building.png and PREFIX-done.png
//   DISC                                          open the window and set the game up from this disc image
//   --install                                     install for this user, with no window
//
// It has no updater of its own: RecompLauncher keeps it up to date, and otherwise the Build page leads to the
// releases. Adapted from the Linux launcher of Mega Man 8 Recomp (github.com/desmou/MM8Recomp, GPL-3.0-only), by the
// same maintainer.
#include "LinuxBundle.h"
#include "LinuxView.h"
#include "channel.h"
#include "linux_assets.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <sys/file.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include "imgui.h"
#include "imgui_impl_sdl3.h"

namespace fs = std::filesystem;
namespace view = linux_view;
using view::Look;
using view::Page;

namespace {
const char* const releases = "https://github.com/desmou/VOCTRecomp/releases/latest";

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
    std::string label, last, wrong;
};

fs::path data, source, installations, root, region, logs, log_path, pending_disc;
bool managed, previous, pretend_building, cancelled, quiet, standard_mode, choosing;
Options options;
Tail latest;
pid_t child = 0;
int child_code = -1; // (its exit code once it has ended; -1 while it runs)
bool preparing = false;
Uint64 cancel_time = 0;
Page page = Page::Home;
std::string message; // (in the footer in place of what the state says, until the player does something)
bool closing = false, quit = false;

std::string env(const char* key) {
    const char* value = std::getenv(key);
    return value ? value : "";
}
bool sixteen_digits(const std::string& name) {
    return name.size() == 16 && name.find_first_not_of("0123456789abcdef") == std::string::npos;
}

void paths() {
    const fs::path app = bundle::executable().parent_path();
    const std::string digits = std::string(VOCT_SUPPORT_SHA).substr(0, 16);
    const fs::path library = env("RECOMPLAUNCHER_DATA");
    managed = env("RECOMPLAUNCHER") == "1" || !library.empty();
    fs::path tools;
    if (managed) {
        if (!library.empty() && !library.is_absolute()) throw std::runtime_error("RecompLauncher must supply an absolute data folder.");
        data = library.empty() ? app / "recompdata" : library;
        // (what RecompLauncher may clear away is kept under cache)
        source = data / "cache/support" / digits;
        tools = data / "cache/tools";
    } else {
        const fs::path chosen = env("VOCT_DATA"); // (a test's own folder)
        standard_mode = chosen.empty() && install::is_standard(bundle::executable());
        data = !chosen.empty() ? fs::absolute(chosen) : standard_mode ? install::standard_data() : app / "Data";
        choosing = chosen.empty() && !standard_mode && !fs::exists(data);
        source = data / "Source" / digits;
        tools = data / "Tools";
    }
    installations = data / "Installations";
    root = installations / VOCT_RUNTIME_ID;
    region = root / VOCT_DISC_PRODUCT;
    logs = data / "logs";
    if (env("VOCT_TOOL_CACHE").empty()) setenv("VOCT_TOOL_CACHE", tools.c_str(), 1);
    if (fs::is_regular_file(logs / "setup.log")) log_path = logs / "setup.log";
}

fs::path game_program(const fs::path& where) { return where / "native" / VOCT_GAME_EXE; }

bool built(const fs::path& where) {
    std::string marker;
    std::ifstream file(where / "ready");
    std::getline(file, marker);
    return marker.rfind(VOCT_DISC_PRODUCT, 0) == 0 && fs::is_regular_file(game_program(where));
}

// Builds made by other versions of this launcher: found, to say the game needs building again, and cleared
// away once this version's is made.
bool other_builds(bool remove) {
    std::error_code ec;
    std::vector<fs::path> found;
    for (const auto& entry : fs::directory_iterator(installations, fs::directory_options::skip_permission_denied, ec))
        if (entry.is_directory(ec) && sixteen_digits(entry.path().filename().string()) && entry.path() != root &&
            (remove || built(entry.path() / VOCT_DISC_PRODUCT)))
            found.push_back(entry.path());
    if (remove)
        for (const auto& path : found) fs::remove_all(path, ec);
    return !found.empty();
}

void write_setting(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    auto temp = path;
    temp += "." + std::to_string(getpid()) + ".tmp";
    std::ofstream stream(temp, std::ios::binary | std::ios::trunc);
    stream << text;
    stream.close();
    std::error_code ec;
    if (stream) fs::rename(temp, path, ec);
    if (!stream || ec) {
        fs::remove(temp, ec);
        throw std::runtime_error("Could not save the setting to the Data folder.");
    }
}

Options read_options() {
    Options o;
    std::ifstream file(data / "launcher.ini", std::ios::binary);
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t equals = line.find('=');
        if (equals == std::string::npos) continue;
        const std::string key = line.substr(0, equals), value = line.substr(equals + 1);
        if (key == "disc") o.disc = value;
        else if (key == "fullscreen") o.fullscreen = value == "1";
        else if (key == "widescreen") o.widescreen = value == "1";
        else if (key == "smooth_motion") o.smooth = std::clamp(std::atoi(value.c_str()), -1, 2);
    }
    return o;
}
void save_options() {
    write_setting(data / "launcher.ini", "disc=" + options.disc.string() + "\nfullscreen=" + (options.fullscreen ? "1" : "0") +
                                              "\nwidescreen=" + (options.widescreen ? "1" : "0") +
                                              "\nsmooth_motion=" + std::to_string(options.smooth) + "\n");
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
            tail.label = *end == ' ' ? end + 1 : end;
        } else if (line.rfind("wrong-input game ", 0) == 0) {
            tail.wrong = line.substr(17);
        } else {
            // (the setup's own failures say who is speaking, which the window does not need)
            tail.last = line.substr(line.rfind("Setup: ", 0) == 0 ? 7 : 0, 240);
        }
    }
    return tail;
}

// A program found on PATH, as a shell would find it
fs::path on_path(const std::string& name) {
    std::string list = env("PATH");
    size_t start = 0;
    while (start <= list.size()) {
        size_t end = list.find(':', start);
        if (end == std::string::npos) end = list.size();
        const fs::path candidate = fs::path(list.substr(start, end - start)) / name;
        if (end > start && access(candidate.c_str(), X_OK) == 0) return candidate;
        start = end + 1;
    }
    return {};
}

// A file or folder opened in what this desktop opens it with
void open_outside(const fs::path& path) {
    const fs::path opener = on_path("xdg-open");
    if (opener.empty()) throw std::runtime_error("Nothing here opens files for the launcher (xdg-open). The file is " + path.string());
    const pid_t first = fork();
    if (first == 0) {
        setsid();
        if (fork() != 0) _exit(0);
        const int null = open("/dev/null", O_RDWR);
        if (null >= 0) {
            dup2(null, 0);
            dup2(null, 1);
            dup2(null, 2);
        }
        execl(opener.c_str(), opener.c_str(), path.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }
    int status = 0;
    if (first > 0)
        while (waitpid(first, &status, 0) < 0 && errno == EINTR) {}
}

// The setup worker's command line: bash runs the script that finds the build tools and builds.
std::vector<std::string> setup(const fs::path& disc, bool again) {
    bundle::unpack_support(source);
    fs::path shell = on_path("bash");
    if (shell.empty()) shell = "/bin/bash";
    std::vector<std::string> command{shell.string(), (source / "scripts/prepare_linux.sh").string(), "--managed", "--game",
                                     fs::absolute(disc).string(), "--build-root", root.string()};
    if (again) command.push_back("--rebuild");
    return command;
}

void start(const std::vector<std::string>& args, bool install) {
    fs::create_directories(logs);
    log_path = logs / (install ? "setup.log" : "play.log");
    const int log = open(log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (log < 0) throw std::runtime_error("Cannot write the log in the Data folder.");
    const fs::path working = install ? source : data;
    std::vector<char*> argv;
    for (const auto& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
    argv.push_back(nullptr);
    const pid_t pid = fork();
    if (pid < 0) {
        close(log);
        throw std::runtime_error(install ? "Linux could not start the setup." : "Linux could not start the game.");
    }
    if (pid == 0) {
        // (in a process group of its own, which a cancel ends whole; a setup ends with this launcher)
        setpgid(0, 0);
        if (install) prctl(PR_SET_PDEATHSIG, SIGTERM);
        const int null = open("/dev/null", O_RDONLY);
        if (null >= 0) dup2(null, 0);
        dup2(log, 1);
        dup2(log, 2);
        if (chdir(working.c_str()) != 0) _exit(126);
        execv(argv[0], argv.data());
        _exit(127);
    }
    close(log);
    setpgid(pid, pid);
    child = pid;
    child_code = -1;
    preparing = install;
    cancelled = false;
    cancel_time = 0;
    latest = {};
}

// Whether the program started last is still running (once it has ended, child_code says how)
bool running() {
    if (!child || child_code >= 0) return false;
    int status = 0;
    const pid_t done = waitpid(child, &status, WNOHANG);
    if (done == 0) return true;
    child_code = done < 0 ? 1 : WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    return false;
}
int finish() {
    while (running()) SDL_Delay(50);
    const int code = child_code;
    child = 0;
    child_code = -1;
    return code;
}
void stop_setup(bool now) {
    if (child && preparing && child_code < 0) kill(-child, now ? SIGKILL : SIGTERM);
}

// For RecompLauncher's setup step, and for a script: the build, with its lines passed on as they come.
int prepare_content(const std::vector<std::string>& args) {
    fs::path image;
    bool again = false;
    for (size_t i = 1; i < args.size(); ++i) {
        if (args[i].rfind("--game=", 0) == 0) image = args[i].substr(7);
        else if (args[i] == "--rebuild") again = true;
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
    bool more = true;
    while (more) {
        more = running();
        if (more) SDL_Delay(200);
        log.clear();
        while (log.read(buffer, sizeof(buffer)) || log.gcount()) std::fwrite(buffer, 1, size_t(log.gcount()), stdout);
        std::fflush(stdout);
    }
    const int code = finish();
    if (!code) {
        other_builds(true);
        options.disc = fs::absolute(image);
        save_options();
    }
    return code;
}

std::vector<std::string> game(const Options& o) {
    if (!built(region)) throw std::runtime_error("Set the game up from your disc first.");
    if (!have_disc(o))
        throw std::runtime_error("Choose your Virtual On: Cyber Troopers (USA) Saturn disc image first: the game reads it while you play.");
    fs::create_directories(data / "saves");
    // (its own files are named from the Data folder, which it is started in)
    std::vector<std::string> args{game_program(region).string(), "--disc", fs::absolute(o.disc).string(), "--backup",
                                  "saves/backup.bin", "--settings", "settings.ini"};
    if (o.widescreen) args.emplace_back("--widescreen");
    if (o.fullscreen) args.emplace_back("--fullscreen");
    std::string features;
    if (o.vsync >= 0) features += ",display_vsync=" + std::to_string(o.vsync);
    if (o.scaling >= 0) features += ",display_scaling=" + std::to_string(o.scaling);
    if (o.smooth >= 0) features += ",smooth_motion=" + std::to_string(o.smooth);
    if (!features.empty()) args.insert(args.end(), {"--features", features.substr(1)});
    return args;
}

int play(const std::vector<std::string>& args) {
    Options o = options;
    if (env("RECOMPLAUNCHER_MODE") == "bigpicture") o.fullscreen = true;
    for (size_t i = 1; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (arg.rfind("--game=", 0) == 0) o.disc = arg.substr(7);
        else if (arg == "--fullscreen") o.fullscreen = true;
        else if (arg == "--windowed") o.fullscreen = false;
        else if (arg == "--aspect=16:9" || arg == "--aspect=4:3") o.widescreen = arg == "--aspect=16:9";
        else if (arg == "--scaling=menu") o.scaling = -1;
        else if (arg == "--scaling=sharp") o.scaling = 0;
        else if (arg == "--scaling=whole") o.scaling = 1;
        else if (arg == "--scaling=smooth") o.scaling = 2;
        else if (arg == "--vsync=off") o.vsync = 0;
        else if (arg == "--vsync=on") o.vsync = 1;
        else if (arg == "--smooth-motion=menu") o.smooth = -1;
        else if (arg == "--smooth-motion=off") o.smooth = 0;
        else if (arg == "--smooth-motion=60") o.smooth = 1;
        else if (arg == "--smooth-motion=120") o.smooth = 2;
        else throw std::runtime_error("Unsupported Play option. Review your launch options.");
    }
    start(game(o), false);
    return finish();
}

// ---- The window ----

SDL_Window* window;
std::mutex chosen_lock;
struct Chosen {
    int purpose = 0; // (0: none; 1: the Saturn disc)
    std::string path, error;
};
Chosen chosen;
constexpr int choose_saturn = 1;

void SDLCALL file_chosen(void* purpose, const char* const* files, int) {
    std::lock_guard<std::mutex> hold(chosen_lock);
    chosen = {};
    chosen.purpose = int(reinterpret_cast<intptr_t>(purpose));
    if (!files)
        chosen.error = SDL_GetError();
    else if (files[0])
        chosen.path = files[0];
    else
        chosen.purpose = 0; // (closed with nothing chosen)
}

void choose(int purpose) {
    static const SDL_DialogFileFilter saturn[] = {{"Saturn disc images", "cue;iso"}, {"All files", "*"}};
    const fs::path start = options.disc.empty() ? fs::path(env("HOME")) : options.disc.parent_path();
    SDL_ShowOpenFileDialog(file_chosen, reinterpret_cast<void*>(intptr_t(purpose)), window, saturn, 2, start.c_str(), false);
}

void begin_setup(const fs::path& disc, bool again) {
    message.clear();
    start(setup(disc, again), true);
}

void choose_disc(const fs::path& input) {
    if (child || input.empty()) return;
    options.disc = fs::absolute(input);
    save_options();
    begin_setup(options.disc, false);
}

// A file dropped on the window: the disc is chosen (the setup says if it is not the game's)
void dropped(const fs::path& file) {
    if (child || choosing) return;
    choose_disc(file);
}

void setup_ended(int code) {
    const Tail tail = read_tail();
    if (cancelled) {
        message = "The setup was cancelled. Click Build game to start it again.";
    } else if (!code) {
        other_builds(true);
        previous = false;
        message = "The game is built. Click Play.";
    } else if (code == 2 && !tail.wrong.empty()) {
        // (the worker looked at the disc and refused it: its reason is the last word)
        options.disc.clear();
        save_options();
        message = "That disc image can't be used. " + tail.wrong;
    } else {
        message = "The setup stopped. " + tail.last + "\nOpen log on the Build page shows the rest.";
    }
}

// What the window shows for the state things are in, and the footer's line for it (LauncherWin.cpp's refresh)
view::State state_now(std::string& line) {
    const bool disc = have_disc(options), now = built(region), busy = child != 0;
    const bool building = (busy && preparing) || pretend_building;
    view::State s;
    s.has_disc = disc;
    s.current = now;
    s.preparing = building;
    s.choosing = choosing;
    const std::string disc_text = options.disc.string();
    if (choosing) {
        s.heading = "Where should it live?";
        s.detail = "Install for this user, or keep everything in this folder";
        line = "Install puts it in your applications menu and keeps the game and saves in your home folder. Keep it here puts "
               "a Data folder beside this program, with the game and saves in it.";
    } else if (building) {
        s.progress = std::max(0.0, latest.fraction);
        s.heading = "Building the game";
        s.detail = latest.label.empty() ? "Starting" : latest.label;
        line = "Building the game from your disc on this PC. It takes a few minutes.\n" + std::to_string(int(s.progress * 100 + 0.5)) +
               "%   ·   " + s.detail;
    } else if (busy) {
        s.heading = "Playing";
        s.detail = disc_text;
        line = "Playing. Close the game to return here.";
    } else if (now && disc) {
        s.heading = "Ready to play";
        s.detail = disc_text;
        line = "Ready. Click Play.";
    } else if (now) {
        s.heading = "Choose your disc";
        s.detail = "The game is built, and reads your disc while you play";
        line = "The game is built. It reads your disc while you play: click Choose disc… and pick your disc image again.";
    } else if (disc) {
        s.heading = previous ? "Game update" : "Ready to build";
        s.detail = disc_text;
        line = previous ? "This version of the launcher builds the game again from your disc: click Build game."
                        : "Your disc is chosen. Click Build game to have the game built from it on this PC.";
    } else {
        s.heading = "Disc setup";
        s.detail = "A .cue file with its .bin files, or an .iso   ·   " VOCT_DISC_NAME;
        line = "Click Choose disc… (or drop it on this window) and pick the image of your own " VOCT_DISC_NAME
               " Saturn disc: its .cue file, with its .bin files beside it, or an .iso.";
    }
    if (!message.empty()) line = message;
    return s;
}

void clicked(const std::function<void()>& action) {
    try {
        message.clear();
        action();
    } catch (const std::exception& e) {
        message = e.what();
    }
}

// One frame of the window: what the state is, the page's controls, and what is done with them
void frame(SDL_Renderer* renderer, float width, float height) {
    std::string line;
    const view::State s = state_now(line);
    const bool idle = !child && !choosing; // (nothing is written before the launcher knows where it lives)
    view::begin(width, height, page, s);

    if (choosing) {
        if (view::button("Install", 28, 204, 265, 49, Look::Primary))
            clicked([] {
                const fs::path program = install::install_standard();
                install::open(program, pending_disc);
                quit = true;
            });
        if (view::button("Keep it in this folder", 28, 261, 265, 29, Look::Plain))
            clicked([] {
                fs::create_directories(data);
                choosing = false;
                if (!pending_disc.empty()) choose_disc(pending_disc);
                pending_disc.clear();
            });
    } else if (s.has_disc && s.current) {
        if (view::button("Play", 28, 204, 265, 49, Look::Primary, idle))
            clicked([] {
                start(game(options), false);
                SDL_MinimizeWindow(window);
            });
    } else if (s.has_disc) {
        if (view::button("Build game", 28, 204, 265, 49, Look::Primary, idle)) clicked([] { begin_setup(options.disc, false); });
    } else if (view::button("Choose disc…", 28, 204, 265, 49, Look::Primary, idle))
        clicked([] { choose(choose_saturn); });
    if (s.preparing && view::button("Cancel setup", 28, 261, 265, 29, Look::Plain, child && preparing))
        clicked([] {
            cancelled = true;
            cancel_time = SDL_GetTicks();
            stop_setup(false); // (the setup and every tool it started)
        });
    const std::pair<Page, const char*> pages[] = {{Page::Home, "Home"}, {Page::Options, "Options"}, {Page::Controls, "Controls"},
                                                  {Page::Build, "Build"}};
    for (int i = 0; i < 4; ++i)
        if (view::button(pages[i].second, 28, 306 + 37 * i, 265, 34, Look::Nav, true, page == pages[i].first)) page = pages[i].first;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) && page != Page::Home && !closing) page = Page::Home;

    if (page == Page::Options) {
        bool changed = false;
        changed |= view::checkbox("Widescreen (16:9, experimental)", &options.widescreen, 376, 128, 245, idle);
        changed |= view::checkbox("Start in full screen", &options.fullscreen, 657, 128, 260, idle);
        view::label("Smooth motion (experimental)", 376, 176, 230, 32, false, false);
        static const char* const smooth_items[] = {"As set in the game's menu", "Off", "60 a second",
                                                   "120 a second, for a 120 Hz screen"};
        int smooth = options.smooth + 1;
        if (view::combo("##smooth", &smooth, smooth_items, 4, 615, 176, 323, 32, idle)) {
            options.smooth = smooth - 1;
            changed = true;
        }
        view::label("These are used the next time the game starts. The rest of its options (the picture, the sound, run-ahead, "
                    "the keys and gamepads) are in the port's own menu: press Esc while playing.",
                    376, 222, 560, 66);
        if (changed) clicked([] { save_options(); });
    } else if (page == Page::Controls) {
        view::label("While playing: Esc opens the menu, F11 switches full screen, F12 saves a picture, F5 and F9 save and load a "
                    "state, and P pauses.",
                    376, 344, 560, 44);
    } else if (page == Page::Build) {
        if (view::button("Build again", 375, 128, 270, 38, Look::Plain, idle && s.has_disc))
            clicked([] { begin_setup(options.disc, true); });
        if (view::button("Choose another disc…", 653, 128, 285, 38, Look::Plain, idle)) clicked([] { choose(choose_saturn); });
        if (view::button("Open log", 375, 178, 270, 38, Look::Plain, !log_path.empty())) clicked([] { open_outside(log_path); });
        if (view::button("Open Data folder", 653, 178, 285, 38, Look::Plain, !choosing))
            clicked([] {
                fs::create_directories(data);
                open_outside(data);
            });
        if (view::button("Read me", 375, 228, 270, 38, Look::Plain, !choosing))
            clicked([] {
                bundle::unpack_support(source);
                open_outside(source / "README.md");
            });
        if (view::button("Releases page", 653, 228, 285, 38, Look::Plain, !managed)) clicked([] { open_outside(releases); });
        view::label("Disc:  " + (options.disc.empty() ? std::string("none chosen") : options.disc.string()), 376, 286, 560, 22, true);
        view::label("Data:  " + data.string(), 376, 310, 560, 22, true);
        view::label("Version " VOCT_VERSION "   ·   build " VOCT_RUNTIME_ID, 376, 344, 560, 22, false, false);
        view::label(managed ? "RecompLauncher keeps this up to date."
                            : "This program does not update itself: new versions are on the releases page.",
                    376, 370, 560, 22, false, false, true);
        view::label(VOCT_DISCLAIMER, 376, 410, 560, 66, false, true, true);
    }
    view::label(line, 48, 522, 922, 43);

    if (closing) {
        const int answer = view::question("The game is still being built. Stop the setup and close?", "Stop and close", "Keep building");
        if (answer == 1) {
            stop_setup(true);
            quit = true;
        }
        if (answer >= 0) closing = false;
    }
    view::end(renderer);
}

// What has happened since the last frame: a file chosen, the setup's progress, a program ended
void tick() {
    Chosen got;
    {
        std::lock_guard<std::mutex> hold(chosen_lock);
        got = chosen;
        chosen = {};
    }
    if (got.purpose && !got.error.empty())
        message = "No file chooser could be opened (" + got.error +
                  "). Drop the disc image on this window instead, or start the launcher with its path.";
    else if (got.purpose == choose_saturn)
        clicked([&] { choose_disc(got.path); });

    if (!child) return;
    if (running()) {
        if (preparing) latest = read_tail();
        // (a cancelled setup that has not ended in three seconds is ended at once)
        if (cancelled && cancel_time && SDL_GetTicks() - cancel_time > 3000) stop_setup(true);
        return;
    }
    const bool was_setup = preparing;
    const int code = finish();
    if (!quiet && window) SDL_RestoreWindow(window);
    if (was_setup) setup_ended(code);
    else if (code) message = "The game stopped with an error. Open log on the Build page shows what it said.";
}

// A picture of the window as it is now, drawn with no window: for a test or for the documents
bool picture(SDL_Renderer* renderer, SDL_Surface* surface, const std::string& file) {
    // (Dear ImGui settles its layout and fonts over a frame or two)
    for (int i = 0; i < 3; ++i) frame(renderer, float(surface->w), float(surface->h));
    SDL_FlushRenderer(renderer);
    return SDL_SavePNG(surface, file.c_str());
}

struct Headless {
    SDL_Surface* surface = nullptr;
    SDL_Renderer* renderer = nullptr;
    explicit Headless(int percent) {
        quiet = true;
        surface = SDL_CreateSurface(view::picture_width(percent), view::picture_height(percent), SDL_PIXELFORMAT_RGBA32);
        renderer = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
        if (!renderer) throw std::runtime_error(std::string("Could not draw a picture: ") + SDL_GetError());
        view::initialize(nullptr, renderer);
    }
    ~Headless() {
        view::destroy();
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(surface);
    }
};

// Each page drawn into a picture file, for a test or for the documents. No window is made.
int screenshots(const std::vector<std::string>& args) {
    if (args.size() < 2 || args.size() > 4) throw std::runtime_error("Use --screenshot PREFIX [PERCENT] [building].");
    int percent = 100;
    for (size_t i = 2; i < args.size(); ++i) {
        if (args[i] == "building") pretend_building = true;
        else percent = std::clamp(std::atoi(args[i].c_str()), 50, 400);
    }
    if (pretend_building) {
        choosing = false; // (a setup runs only once the launcher knows where it lives)
        latest = read_tail();
        if (latest.fraction < 0) latest = {0.42, "Building the game (57 of 135)", {}, {}};
    }
    Headless h(percent);
    const std::pair<Page, const char*> pages[] = {{Page::Home, "home"}, {Page::Options, "options"}, {Page::Controls, "controls"},
                                                  {Page::Build, "build"}};
    int result = 0;
    for (const auto& [shown, name] : pages) {
        page = shown;
        if (!picture(h.renderer, h.surface, args[1] + "-" + name + ".png")) result = 1;
    }
    return result;
}

// A setup run through the window's own code, as a choice of disc starts it, with no window: for a test. Says on
// standard output what the window's last line was.
int selftest(const std::vector<std::string>& args) {
    if (args.size() != 3) throw std::runtime_error("Use --selftest PREFIX DISC.");
    Headless h(100);
    choose_disc(fs::absolute(args[2]));
    bool pictured = false;
    while (child) {
        SDL_Delay(300);
        tick();
        if (!pictured && child && latest.fraction > 0.2) pictured = picture(h.renderer, h.surface, args[1] + "-building.png");
    }
    picture(h.renderer, h.surface, args[1] + "-done.png");
    std::string line;
    state_now(line);
    std::printf("%s\n", line.c_str());
    std::fflush(stdout);
    return built(region) && have_disc(options) ? 0 : 1;
}

int window_main() {
    // (one window for each Data folder)
    const std::string runtime = env("XDG_RUNTIME_DIR").empty() ? "/tmp" : env("XDG_RUNTIME_DIR");
    const std::string lock_name = runtime + "/virtual-on-cyber-troopers-recomp-" +
                                  std::to_string(std::hash<std::string>{}(fs::absolute(data).lexically_normal().string())) + ".lock";
    const int single = open(lock_name.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (single >= 0 && flock(single, LOCK_EX | LOCK_NB) != 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Virtual On Cyber Troopers Recomp", "Virtual On Cyber Troopers Recomp is already open.", nullptr);
        return 0;
    }
    SDL_SetHint(SDL_HINT_APP_ID, "virtual-on-cyber-troopers-recomp");
    SDL_SetHint(SDL_HINT_APP_NAME, "Virtual On Cyber Troopers Recomp");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) throw std::runtime_error(std::string("No window could be opened: ") + SDL_GetError());
    // (the size of the canvas at the screen's own scale, as much of it as fits)
    float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (scale <= 0) scale = 1;
    SDL_Rect usable{0, 0, 1920, 1080};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable);
    scale = std::min({scale, (usable.w - 24.0f) / 1000, (usable.h - 72.0f) / 570});
    window = SDL_CreateWindow("Virtual On Cyber Troopers Recomp " VOCT_VERSION, int(1000 * scale), int(570 * scale),
                              SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    if (!window) throw std::runtime_error(std::string("No window could be opened: ") + SDL_GetError());
    SDL_SetWindowMinimumSize(window, std::min(740, usable.w), std::min(455, usable.h));
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) throw std::runtime_error(std::string("No window could be drawn: ") + SDL_GetError());
    SDL_SetRenderVSync(renderer, 1);
    if (SDL_Surface* icon = SDL_LoadPNG_IO(SDL_IOFromConstMem(launcher_icon_png, launcher_icon_png_size), true)) {
        SDL_SetWindowIcon(window, icon);
        SDL_DestroySurface(icon);
    }
    view::initialize(window, renderer);
    SDL_ShowWindow(window);
    if (!choosing && !pending_disc.empty()) {
        clicked([] { choose_disc(pending_disc); });
        pending_disc.clear();
    }
    int busy_frames = 2;
    while (!quit) {
        SDL_Event event;
        // (a few frames a second while nothing happens; every frame while something does)
        bool any = busy_frames > 0 ? SDL_PollEvent(&event) : SDL_WaitEventTimeout(&event, child ? 300 : 500);
        while (any) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT || (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == SDL_GetWindowID(window))) {
                if (child && !preparing) SDL_MinimizeWindow(window); // (the game is running: the launcher waits for it)
                else if (child) closing = true;
                else quit = true;
            } else if (event.type == SDL_EVENT_DROP_FILE && event.drop.data) {
                const fs::path file = event.drop.data;
                clicked([&] { dropped(file); });
            }
            busy_frames = 3;
            any = SDL_PollEvent(&event);
        }
        tick();
        int w = 0, h = 0;
        SDL_GetWindowSize(window, &w, &h);
        frame(renderer, float(w), float(h));
        SDL_RenderPresent(renderer);
        if (busy_frames > 0) --busy_frames;
    }
    stop_setup(true);
    view::destroy();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    const bool command = !args.empty() && args[0].rfind("--", 0) == 0;
    signal(SIGPIPE, SIG_IGN);
    try {
        paths();
        options = read_options();
        previous = !built(region) && other_builds(false);
        if (command) {
            if (args[0] == "--install") {
                if (managed) {
                    std::fprintf(stdout, "RecompLauncher installs and updates this game.\n");
                    return 2;
                }
                std::printf("%s\n", install::install_standard().c_str());
                return 0;
            }
            if (args[0] == "--prepare-content") return prepare_content(args);
            if (args[0] == "--play") return play(args);
            if (args[0] == "--screenshot") return screenshots(args);
            if (args[0] == "--selftest") return selftest(args);
            throw std::runtime_error("Use --prepare-content --game=PATH, --play, or the path of a disc image.");
        }
        if (args.size() == 1 && fs::is_regular_file(args[0])) pending_disc = fs::absolute(args[0]);
        else if (!args.empty()) throw std::runtime_error("Give the path of one disc image, or nothing.");
        return window_main();
    } catch (const std::exception& e) {
        // (a command's caller reads what went wrong; a player sees it)
        std::fprintf(stdout, "%s\n", e.what());
        std::fflush(stdout);
        if (!command) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Virtual On Cyber Troopers Recomp", e.what(), window);
        return 1;
    }
}
