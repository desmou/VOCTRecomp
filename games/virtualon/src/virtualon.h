// SPDX-License-Identifier: GPL-3.0-only
// Virtual On: Cyber Troopers (Saturn, USA, MK-81042 V1.000): what its code and memory have been found to be, by
// reading the program as it runs (0.BIN at 0x06004000, then VO.BIN and the others it loads). Addresses are the
// Saturn's.
#pragma once

#include <cstdint>

namespace virtualon {

// --- Controllers ------------------------------------------------------------------------------------------
//
// What each player chose on the first screen (CONTROL DEVICE SELECT, shown when there is no save; kept in the
// save after): a byte each, player 1's then player 2's, 0 for the control pad and 5 for the Twin Stick. The game
// cannot tell the two apart (the Twin Stick reports itself as a pad, Sega's STN-50), so it goes by this.
constexpr uint32_t kControllerChoice = 0x0603A283;
constexpr uint8_t kChoicePad = 0;
constexpr uint8_t kChoiceTwinStick = 5;

} // namespace virtualon
