// SPDX-License-Identifier: GPL-3.0-only
// The Linux launcher's window: its look, drawn with Dear ImGui on a 1000 by 570 canvas scaled to the window, and its
// controls. Nothing here knows about discs or builds. The same look as the Windows launcher's (LauncherView.cpp).
#pragma once
#include <string>

struct SDL_Renderer;
struct SDL_Window;

namespace linux_view {
enum class Page { Home, Options, Controls, Build };

struct State {
    bool has_disc = false;  // a disc image is chosen and its file is there
    bool current = false;   // the game is built from this launcher's sources
    bool preparing = false; // a setup is running
    bool choosing = false;  // a new launcher, asking where it is to live (Install, or this folder)
    double progress = -1;   // of the setup, 0 to 1; negative: none to show
    std::string heading, detail; // the two lines on the Home page
};

enum class Look { Primary, Plain, Nav };

// Dear ImGui, its fonts and its look, for a window (window: null for pictures drawn with no window)
void initialize(SDL_Window* window, SDL_Renderer* renderer);
void destroy();
// One frame: begin, the page's controls, end. size: the drawing's size in pixels (a window's or a picture's).
void begin(float width, float height, Page page, const State& state);
void end(SDL_Renderer* renderer);

// Controls, placed on the canvas. Each returns true when it is used.
bool button(const char* label, int x, int y, int w, int h, Look look, bool enabled = true, bool current = false);
bool checkbox(const char* label, bool* value, int x, int y, int w, bool enabled = true);
// (items: the choices' names; index: the one chosen)
bool combo(const char* id, int* index, const char* const* items, int count, int x, int y, int w, int h, bool enabled = true);
// Text in a box. path: one line that names a file or folder, shortened in its middle if it is too long. wrap: as many
// lines as it takes, from the top of the box.
void label(const std::string& text, int x, int y, int w, int h, bool path = false, bool wrap = true, bool dim = false);

// A question over the window, with two answers: returns 1 for yes, 0 for no, -1 while it waits.
int question(const char* text, const char* yes, const char* no);

// Whether a picture drawn with no window is the size asked: the canvas at percent of its size
int picture_width(int percent);
int picture_height(int percent);
} // namespace linux_view
