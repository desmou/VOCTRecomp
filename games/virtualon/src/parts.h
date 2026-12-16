// SPDX-License-Identifier: GPL-3.0-only
// The parts of the game's own sources: each registers the routines it replaces and what else it has.
#pragma once

namespace virtualon {

void RegisterControls(); // controls.cpp
void RegisterRumble();   // rumble.cpp

} // namespace virtualon
