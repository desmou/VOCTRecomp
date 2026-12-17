// SPDX-License-Identifier: GPL-3.0-only
// The launcher's window: its layout, its drawing and its controls. Nothing here knows about discs or builds.
#pragma once
#include <string>
#include <windows.h>

namespace launcher_view {
enum class Page { Home, Options, Controls, Build, All };
// Control numbers the view knows: the pages' buttons, and the ones it shows, hides or draws in a way of their own.
enum Command { Play = 1, Cancel = 103, ChooseDisc = 106, BuildGame = 109, InstallUser = 116, InstallHere = 117, Status = 150,
               Home = 210, Options, Controls, Build };

struct State {
    bool has_disc = false;  // a disc image is chosen and its file is there
    bool current = false;   // the game is built from this launcher's sources
    bool preparing = false; // a setup is running
    bool choosing = false;  // a new launcher, asking where it is to live (Install, or this folder)
    double progress = -1;   // of the setup, 0 to 1; negative: none to show
    std::wstring heading, detail; // the two lines on the Home page
};

RECT initial_bounds(DWORD style);
void enable_dpi();
int window_dpi(HWND window);
void initialize(HWND window);
void destroy();
void layout();
void change_page(Page page);
Page current_page();
void set_state(const State& state);
void theme_changed();

HWND button(Page page, const wchar_t* title, int id, int x, int y, int w, int h);
// (path: one line that names a file or folder, shortened in its middle if it is too long)
HWND label(Page page, const wchar_t* title, int x, int y, int w, int h, bool path = false);
HWND field(Page page, const wchar_t* title, int id, int y);
HWND checkbox(Page page, const wchar_t* title, int id, int x, int y, int w);
void paint(HDC supplied = nullptr);
bool draw_item(const DRAWITEMSTRUCT& item);
LRESULT colors(HDC dc, HWND control);
// The window as it is now, controls and all, as a PNG file: needs no screen and shows nothing.
bool save_picture(const std::wstring& file);
} // namespace launcher_view
