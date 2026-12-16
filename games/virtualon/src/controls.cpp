// SPDX-License-Identifier: GPL-3.0-only
// The controllers: port 2 is empty while nobody plays player 2, and a player who chose the Twin Stick on the
// game's first screen has their gamepad read as one.
//
// Port 2. A Saturn with one pad has nothing in port 2, and the game's first screen (CONTROL DEVICE SELECT, when
// there is no save yet) then asks player 1 alone; with a pad in each port it asks both players and waits for
// both. The toolkit's machine has a pad in each port unless the game says otherwise (Game::secondPortEmpty):
// port 2 is then empty until a gamepad plays player 2 (or keys are chosen for them).
//
// The Twin Stick. Sega made two joysticks for this game, each with a trigger and a button, that the Saturn sees
// as a pad (the left lever is the d-pad; the right lever is Y, B, X and Z; the triggers L and A, the buttons R and
// C). The game asks which each player has, and goes by the answer: with the Twin Stick, the levers move the
// robot as in the arcade (both forward to walk, one forward and one back to turn) and the triggers fire. A
// gamepad has two sticks too: for a player who chose the Twin Stick, its left stick is the left lever and its
// right stick the right lever, the triggers the levers' triggers and the shoulder buttons their buttons
// (Game::twinStick). Nothing to set: the game's own question is the switch.
#include <atomic>

#include "game.h"
#include "parts.h"
#include "virtualon.h"

namespace virtualon {

namespace {
    // What each player chose, as the last frame left it (read on the host's side as the controllers are read,
    // so kept here rather than read from the game's memory then)
    std::atomic<bool> g_twinStick[2] = {false, false};
    void (*g_frameBefore)() = nullptr;

    void Frame() {
        if (g_frameBefore) {
            g_frameBefore();
        }
        for (int player = 0; player < 2; player++) {
            const uint8_t *choice = satrecomp::Ram(kControllerChoice + player);
            g_twinStick[player] = choice && *choice == kChoiceTwinStick;
        }
    }

    bool TwinStick(int player) {
        return g_twinStick[player & 1];
    }
} // namespace

void RegisterControls() {
    satrecomp::Game &game = satrecomp::TheGame();
    if (game.frame == Frame) {
        return; // (RegisterGame can be called twice: the toolkit calls it again for a game that lifts no routines)
    }
    game.secondPortEmpty = true;
    game.twinStick = TwinStick;
    g_frameBefore = game.frame;
    game.frame = Frame;
}

} // namespace virtualon
