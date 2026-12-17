// SPDX-License-Identifier: GPL-3.0-only
// The parts of the game's own sources: each registers the routines it replaces and what else it has.
#pragma once

namespace virtualon {

void RegisterControls();   // controls.cpp
void RegisterRumble();     // rumble.cpp
void RegisterWidescreen(); // widescreen.cpp
void RegisterMotion();     // motion.cpp (a test only)
void RegisterSongs();      // soundtrack.cpp

// Which of the game's programs is loaded (virtualon.h, kProgramProbe); game.cpp
enum class Program { Other, Arcade, Versus };
Program Running();

} // namespace virtualon
