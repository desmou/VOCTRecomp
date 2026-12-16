// SPDX-License-Identifier: GPL-3.0-only
// What the port has of its own for Virtual On: Cyber Troopers: the toolkit calls RegisterGame before the machine
// starts.
#include "game.h"
#include "lift.h"
#include "parts.h"
#include <cstdio>
#include <cstdlib>

namespace satrecomp {
namespace {

// For the player's first setup (scripts/build_game.py): with VOCT_FRAME_PROGRESS set, a line `frame N` every
// that many frames, so that the setup can say how far the input recording has got. Nothing otherwise.
unsigned long long g_framesRun, g_every;

void CountFrame() {
    if (++g_framesRun % g_every == 0) {
        std::printf("frame %llu\n", g_framesRun);
        std::fflush(stdout);
    }
}

} // namespace

void RegisterGame() {
    // (The toolkit calls this again for a game that lifts no routines. The parts below chain their own Game::frame
    // after the one before: a second round would link them in a ring.)
    static bool registered = false;
    if (registered) {
        return;
    }
    registered = true;
    if (const char *every = std::getenv("VOCT_FRAME_PROGRESS")) {
        g_every = std::strtoull(every, nullptr, 10);
        if (g_every > 0) {
            TheGame().frame = CountFrame;
        }
    }
    virtualon::RegisterControls(); // (after the line above: it runs that Game::frame too)
    virtualon::RegisterRumble();   // (and this the two before it)
}

} // namespace satrecomp
