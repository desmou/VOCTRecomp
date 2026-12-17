// SPDX-License-Identifier: GPL-3.0-only
// Rumble: in a fight, a player's gamepad shakes when their robot is hit, hard when it is destroyed, long when they
// destroy the other robot, and taps when one of their own shots hits.
//
//   The other robot destroyed (the round won)   strong, 1.2 s      Your robot destroyed   strong, 0.6 s
//   Your robot hit                               medium, 0.15-0.25 s, more for a hit that took more of its armour
//   Your shot hits                               a tap of the small motor, at most one every kTapFrames
//
// (The same lengths as Mega Man 8 Recomp's: a boss beaten, a life lost, Mega Man hurt, an enemy destroyed.)
//
// The Saturn's pad had no motor, so the game never asks for this. All of it is read from the game's memory once a
// frame: the armour of the two robots (kRobots), and only what goes down counts, so a round being set up shakes
// nothing; after a robot is destroyed, nothing more until both are whole again (the next round), so the replay
// shakes nothing either. Watched only while a round is being fought: while the round's clock (kRoundClock) runs or,
// in the arcade mode, its timer (kArcadeTimer), which is the one that runs in the last boss's fight. So the
// screens between rounds, the menus and the attract's demo fight (where neither runs) shake nothing; and watching
// starts again whenever a save state is loaded, so that loading one is not taken for a hit. In the arcade mode
// the second robot is the computer's, so only player 1's gamepad shakes; in versus each player's does for their
// own robot.
//
// VOCT_RUMBLE_LOG=1 prints each moment as it comes, with the frame and whose (also with Rumble off: what would
// have shaken); SATRECOMP_RUMBLE_LOG=1 prints what is asked of the gamepad.
#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "game.h"
#include "lift.h"
#include "parts.h"
#include "virtualon.h"

namespace virtualon {

namespace {
    constexpr uint64_t kTapFrames = 6; // (100 ms: a burst of shots that all hit taps a few times, not once a frame)
    constexpr uint64_t kClockStill = 8;  // (frames: the clock counts at 30 a second, and a little slower when the game
                                         // is slow; still for longer than this, the round is not being fought)
    constexpr uint64_t kTimerStill = 75; // (the timer counts seconds)

    const bool g_log = std::getenv("VOCT_RUMBLE_LOG") != nullptr;

    enum class Program { Other, Arcade, Versus };

    Program Running() {
        const uint8_t *code = satrecomp::Ram(kProgramProbe);
        if (!code) {
            return Program::Other;
        }
        const uint64_t hash = satrecomp::LiftHash(code, kProgramProbeSize);
        if (hash == kProgramArcade) {
            return Program::Arcade;
        }
        return hash == kProgramVersus || hash == kProgramVersusQ ? Program::Versus : Program::Other;
    }

    struct Seen {
        bool fighting = false; // (the frame before was in a round being fought: what follows is that frame's)
        int16_t life[2] = {}, full[2] = {};
    };
    Seen g_seen;
    uint16_t g_clock = 0, g_timer = 0;
    uint64_t g_clockMoved = 0, g_timerMoved = 0; // (the frames the round's clock and the timer last changed)
    bool g_over = false; // a robot was destroyed: nothing more until both are whole again
    uint64_t g_loads = 0;
    uint64_t g_frames = 0, g_lastTap[2] = {}; // (frames run, not counting those run ahead; each player's last tap)
    void (*g_frameBefore)() = nullptr;

    void Log(const char *what, int player, int robot, int was, int now) {
        if (g_log) {
            std::fprintf(stderr, "rumble: frame %llu, player %d: %s (robot %d, armour %d to %d)\n",
                         static_cast<unsigned long long>(g_frames), player + 1, what, robot, was, now);
        }
    }

    void Watch() {
        if (satrecomp::RunningAhead()) {
            return; // (frames that will be taken back: the next real frame is compared with the last real one)
        }
        g_frames++;
        const Program program = Running();
        Seen now;
        const uint16_t clock = satrecomp::Ram16(kRoundClock), timer = satrecomp::Ram16(kArcadeTimer);
        if (clock != g_clock) {
            g_clock = clock;
            g_clockMoved = g_frames;
        }
        if (timer != g_timer) {
            g_timer = timer;
            g_timerMoved = g_frames;
        }
        const bool clockRuns = clock != 0 && g_frames - g_clockMoved <= kClockStill;
        const bool timerRuns = program == Program::Arcade && timer != 0 && g_frames - g_timerMoved <= kTimerStill;
        if (program != Program::Other && (clockRuns || timerRuns)) {
            now.fighting = true;
            for (int robot = 0; robot < 2; robot++) {
                const uint32_t record = satrecomp::Ram32(kRobots + 4 * robot);
                now.life[robot] = static_cast<int16_t>(satrecomp::Ram16(record + kRobotLife));
                now.full[robot] = static_cast<int16_t>(satrecomp::Ram16(record + kRobotFullLife));
                now.fighting = now.fighting && satrecomp::Ram(record) && now.full[robot] > 0 && now.life[robot] <= now.full[robot];
            }
        }
        const uint64_t loads = satrecomp::StateLoads();
        const Seen was = g_seen;
        g_seen = now;
        if (loads != g_loads) {
            g_loads = loads;
            return;
        }
        if (g_over && now.fighting && now.life[0] == now.full[0] && now.life[1] == now.full[1]) {
            g_over = false; // (both whole: the next round)
        }
        if (!now.fighting || !was.fighting || g_over) {
            return;
        }
        // Whose gamepad each robot is: player 1's the first; the second player 2's in versus, nobody's in the arcade
        const int owner[2] = {0, program == Program::Versus ? 1 : -1};
        bool hurt[2] = {false, false};
        // Destroyed: one robot's armour gone while the other's is not (both at once is a draw: nothing)
        for (int robot = 0; robot < 2; robot++) {
            const int other = 1 - robot;
            if (now.life[robot] <= 0 && was.life[robot] > 0 && now.life[other] > 0) {
                if (owner[robot] >= 0) {
                    Log("destroyed", owner[robot], robot, was.life[robot], now.life[robot]);
                    satrecomp::Rumble(owner[robot], 1.0f, 0.7f, 600);
                }
                if (owner[other] >= 0) {
                    Log("won", owner[other], robot, was.life[robot], now.life[robot]);
                    satrecomp::Rumble(owner[other], 1.0f, 0.8f, 1200);
                }
                g_over = true;
                return;
            }
        }
        // Hit: more for a hit that took more of the robot's armour (5% or less the least, 30% or more the most)
        for (int robot = 0; robot < 2; robot++) {
            if (now.life[robot] < was.life[robot] && owner[robot] >= 0) {
                const float part = std::clamp((static_cast<float>(was.life[robot] - now.life[robot]) / now.full[robot] - 0.05f) / 0.25f, 0.0f, 1.0f);
                Log("hit", owner[robot], robot, was.life[robot], now.life[robot]);
                satrecomp::Rumble(owner[robot], 0.5f + 0.3f * part, 0.35f, 150 + static_cast<int>(100.0f * part));
                hurt[owner[robot]] = true;
            }
        }
        // A shot that hits: a tap for whoever fired it (not on top of being hit in the same frame)
        for (int robot = 0; robot < 2; robot++) {
            const int shooter = owner[1 - robot];
            if (now.life[robot] < was.life[robot] && shooter >= 0 && !hurt[shooter]) {
                if (g_frames - g_lastTap[shooter] >= kTapFrames) {
                    g_lastTap[shooter] = g_frames;
                    Log("hits", shooter, robot, was.life[robot], now.life[robot]);
                    satrecomp::Rumble(shooter, 0.0f, 0.25f, 60);
                }
            }
        }
    }

    void AfterFrame() {
        if (g_frameBefore) {
            g_frameBefore();
        }
        Watch();
    }
} // namespace

void RegisterRumble() {
    satrecomp::Game &game = satrecomp::TheGame();
    if (game.frame == AfterFrame) {
        return; // (RegisterGame can be called twice: the toolkit calls it again for a game that lifts no routines)
    }
    game.rumble = "In a fight the gamepad shakes when your robot is hit, hard when it is destroyed and long when you "
                  "destroy the other, with a tap when one of your shots hits; in versus, each player's. The Saturn's pad "
                  "had no motor: this is added. For a gamepad that can rumble; on until turned off here.";
    g_frameBefore = game.frame;
    game.frame = AfterFrame;
}

} // namespace virtualon
