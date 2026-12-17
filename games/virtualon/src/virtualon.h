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

// --- The program -----------------------------------------------------------------------------------------
//
// Each part of the game is a program of its own, loaded at 0x0600D800 over the one before: VO.BIN for the arcade
// mode, VOVSQ.BIN for versus split one above the other (VERSUS VERTICAL, the usual) and VOVS.BIN side by side,
// DEMOPLAY.BIN for the attract's demo fight, VORNK.BIN for the rankings. Which one is in is told by the code at
// kProgramProbe (FNV-1a 64 of its kProgramProbeSize bytes, as lifts are keyed: they all differ there).
constexpr uint32_t kProgramProbe = 0x0600D880;
constexpr uint32_t kProgramProbeSize = 0x80;
constexpr uint64_t kProgramArcade = 0x856F692E923797D5ull;   // VO.BIN
constexpr uint64_t kProgramVersus = 0x2132D6BCB526A74Eull;   // VOVS.BIN
constexpr uint64_t kProgramVersusQ = 0x9B5D684F2289CD68ull;  // VOVSQ.BIN
constexpr uint64_t kProgramDemo = 0x09AF16904F704225ull;     // DEMOPLAY.BIN

// --- The fight ----------------------------------------------------------------------------------------------
//
// Two pointers, to the records of the two robots in a fight (the same place in every program that has one): the
// player's first, then the other (the computer's in the arcade mode, player 2's in versus). A robot's armour, a
// signed word, is at kRobotLife in its record and its full armour at kRobotFullLife; robots differ in how much
// they have (VR.TEMJIN 1000 in the arcade mode, less in versus).
constexpr uint32_t kRobots = 0x0603A130;
constexpr uint32_t kRobotLife = 0x1D8;
constexpr uint32_t kRobotFullLife = 0x1E0;
// The round's clock: a word that counts the round's time at 30 a second while it is being fought, and stops when
// it is over (a robot destroyed, or the time up), through the replay, the result and the screens between. It
// never runs in the attract's demo fight, nor in the fight with the last boss (it stays at 900 there).
constexpr uint32_t kRoundClock = 0x0603A1AA;
// The arcade mode's timer, as shown at the top left: the seconds left (0 until the round starts, and when the time
// is up). It runs in every arcade round, the last boss's (90 seconds) too. Not this in the versus programs.
constexpr uint32_t kArcadeTimer = 0x0604DC22;

} // namespace virtualon
