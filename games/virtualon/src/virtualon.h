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
// mode, VOVSQ.BIN for versus as the setup's recording plays it (the players side by side, the picture split by an
// upright line), VOVS.BIN another versus (not seen running), DEMOPLAY.BIN for the attract's demo fight, VORNK.BIN
// for the rankings. Which one is in is told by the code at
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
// The arcade mode's timer, as shown at the top left: the seconds left. It stops where it is when the round is over
// (at 1 when the time runs out: it never reads 0 then), and is 0 from when the next stage is set up until its round
// starts. It runs in every arcade round, the last boss's (90 seconds) too. Not this in the versus programs.
constexpr uint32_t kArcadeTimer = 0x0604DC22;

// --- Drawing ------------------------------------------------------------------------------------------------
//
// The 3D code works out each polygon's corners on the screen, the centre of the view at 0,0, and leaves out one it
// need not draw: kPolygonShown, with r4 pointing at the corners as words of how far each is from the centre
// (across, then up or down: |x| << 16 | |y|) and r5 their number, gives r0 = 0 when any corner is farther than
// the first word of its literals (kPolygonShownFar: across << 16 | down) and otherwise 1 only when a corner is
// inside the view, nearer than the second (kPolygonShownView). In the arcade mode (the demo fight and the screens
// between have the same code) the view is the picture, 176 by 112 from its centre, and the far bounds 368 by 288:
// nothing wholly beyond the 4:3 picture's sides is drawn (in 51 drawings taken through a fight, of 20,194
// polygons none was). VOVSQ.BIN's copy, elsewhere, has each player's half of the picture: 88 by 112, and 240 by
// 288. Each is keyed by its own hash (the literals are in it).
constexpr uint32_t kPolygonShown = 0x060D66C4;
constexpr uint32_t kPolygonShownVersus = 0x060D6EA8;
constexpr uint32_t kPolygonShownSize = 0x48;
constexpr uint64_t kPolygonShownHash = 0xDCA44B0CB988E0E2ull;
constexpr uint64_t kPolygonShownVersusHash = 0x8648B46BD73DC99Bull;
constexpr uint32_t kPolygonShownFar = 0x40, kPolygonShownView = 0x44; // (from the routine's start)

// The second CPU draws what the main CPU asks of it, one thing at a time: it waits for the main CPU's signal (an
// input capture of its timer) and calls the routine whose address is at kSlaveRequest, with r4 the long after it.
// A picture starts with kPictureStart (the depth table cleared), then kDrawObject for each thing, r4 = the
// request's own data (the thing's matrix, +0, a pointer to the matrix copied in after it; its model, +4).
// kLoadMatrix (r4: the matrix, 12 longs: three rows of three turns and a place, 16.16) makes it the one the
// corners are turned and moved by (kMatrixNow, in the order the second CPU uses: the rows backwards, turns as
// words of the long shifted down 8, places as longs). The matrices are the view of each thing with the camera's
// already in it. The game runs at 30 a second, every robot and shot moving once a picture (the robots' records
// change every other frame), and draws one picture each time. The second CPU starts a picture (kPictureStart) in
// the frame the VDP1 starts drawing the one before, and draws its things in the frame after; the VDP1 draws it
// the frame after that (motion.cpp, smooth motion).
constexpr uint32_t kSlaveRequest = 0x060D3200;
constexpr uint32_t kPictureStart = 0x060D6278;
constexpr uint32_t kPictureStartSize = 0x20;
constexpr uint64_t kPictureStartHash = 0x62C2EF34C94EDD89ull;
constexpr uint32_t kDrawObject = 0x060D64E8;
constexpr uint32_t kDrawObjectSize = 0x14;
constexpr uint64_t kDrawObjectHash = 0x2C890EFB64276AB1ull;
constexpr uint32_t kLoadMatrix = 0x060D622C;
constexpr uint32_t kLoadMatrixSize = 0x4C;
constexpr uint64_t kLoadMatrixHash = 0x195BD32570EC9A79ull;
constexpr uint32_t kMatrixNow = 0x060D5AD8;

// --- The screen ----------------------------------------------------------------------------------------------
//
// The arcade program keeps the VDP2's registers in work RAM and copies them to the VDP2 by DMA in each vertical
// blank, a block at a time: kVdp2Regs0C has registers 0x0C to 0x27, kVdp2Regs70 0x70 to 0xAF (the copy of
// register R at block + R - the block's first). The fights show RBG0 (the floor's rotation screen: BGON's bit 4),
// with NBG0 and NBG3, the gauges, unscrolled; the static before a stage is NBG3 scrolled about at random.
constexpr uint32_t kVdp2Regs0C = 0x060374E4;
constexpr uint32_t kVdp2Regs70 = 0x06037548;
constexpr uint32_t kVdp2Bgon = kVdp2Regs0C + 0x20 - 0x0C;
constexpr uint32_t kVdp2ScrollN3 = kVdp2Regs70 + 0x94 - 0x70; // SCXN3, then SCYN3

} // namespace virtualon
