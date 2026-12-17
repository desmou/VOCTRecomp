// SPDX-License-Identifier: GPL-3.0-only
// Widescreen (experimental). The fights are 3D that the VDP1 draws over the whole picture, and the toolkit draws
// it as wide as the picture is, the floor and the sky with it. The game's 3D leaves out every polygon with no
// corner inside the 4:3 picture (virtualon.h, kPolygonShown): with a wide picture, PolygonShownWide asks the same
// of the wide picture instead, so the walls and buildings at the sides are drawn whole, not only those that also
// reach into the 4:3 picture's place. In versus, a view for each player side by side, the same is done for each
// player's half, which the wide picture widens at its outer side (the line between the two still clips each
// player's polygons to their own half). The gauges are two scroll screens over that: NBG0
// has the writing and the armour bars, NBG3 the boxes and lines under them (the timer's dark box, the weapons'
// bars, the line under TOTAL). Laid out for 4:3, they are moved here to the wide picture's edges, as far from them
// as they were from the 4:3 picture's (Game::wideSplits):
//
//   rows 0-31     the timer (its box is dots 8-87 across), to the left edge; PLAYER and ENEMY with their armour
//                 bars (96-303), to the right. (The timer is the left end of the strip of gauges, in the corner.)
//   rows 130-167  the weapons, in three slots: the left weapon's (32-118) to the left edge, the right weapon's
//                 (240-319) to the right; the centre weapon's (136-215) stays with the robot. A slot's name, bar,
//                 CHARGING and its red cross are all on the two screens, and go together.
//   rows 200-223  TOTAL and its line (232-335), to the right edge
//
// What stays in the middle: the distance to the other robot (a VDP1 line joins it to that robot), the cross at the
// centre, and what the game writes over the fight (READY, HIT!!, REPLAY, YOU WIN). The arrow towards an opponent
// off the picture is the VDP1's and stays at the 4:3 picture's side, so it can point at a robot the wide picture
// shows.
//
// Only in the arcade mode's fights: while its program is in, RBG0 is on and NBG3 is not scrolled (virtualon.h, the
// VDP2's registers as the game keeps them). The static before each stage is NBG3 scrolled about at random, and
// split it would show the gaps. Versus, whose gauges are each player's, in their own half, and the attract's demo
// fight, which has none, keep them where they are. Screens without the 3D floor (the title, the menus, the movies,
// NEXT ENEMY) are shown in 4:3 with black at the sides.
//
// With a 4:3 picture nothing here does anything: the game runs as it is.
#include <cmath>
#include <cstdint>
#include <iterator>

#include "game.h"
#include "lift.h"
#include "parts.h"
#include "virtualon.h"

namespace virtualon {

namespace {
    constexpr uint32_t kNbg0 = 0, kNbg3 = 3;
    constexpr uint16_t kBgonRbg0 = 0x10;

    // The dots a side that a wide picture shows beyond the game's 352 (0: the picture is 4:3), as the toolkit
    // counts them
    int WideDots() {
        const float wider = satrecomp::PictureAspect() / (4.0f / 3.0f) - 1.0f;
        return wider > 0.01f ? static_cast<int>(std::lround(352.0f * wider / 2.0f)) : 0;
    }

    // The lower half of a word, sign-extended (exts.w); a signed comparison (cmp/gt)
    uint32_t Low(uint32_t word) {
        return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(word)));
    }
    bool Greater(uint32_t a, uint32_t b) {
        return static_cast<int32_t>(a) > static_cast<int32_t>(b);
    }

    // kPolygonShown, when the picture is wide: the same tests, with the view as much wider at each side as the
    // picture is. Every register is left as the game's code leaves it (one of its two callers could not be
    // followed far enough to tell which it reads), but for the view's half width, wider.
    bool PolygonShownWide(satrecomp::Guest &guest) {
        const int dots = WideDots();
        if (dots == 0) {
            return false;
        }
        const uint32_t far = guest.Read32(guest.PC() + kPolygonShownFar);
        const uint32_t view = guest.Read32(guest.PC() + kPolygonShownView);
        uint32_t r0 = 0, r1 = 0, r2 = far >> 16, r3 = Low(far);
        uint32_t r4 = guest.R(4), r5 = guest.R(5), r6 = r4, r7 = r5;
        uint64_t cycles = 8;
        const auto corner = [&](uint32_t &at) {
            const uint32_t word = guest.Read32(at);
            at += 4;
            r1 = Low(word);
            r0 = word >> 16;
        };
        bool beyond = false;
        do {
            corner(r4);
            cycles += 9;
            beyond = Greater(r0, r2) || Greater(r1, r3);
        } while (!beyond && --r5 != 0);
        uint32_t shown = 0;
        if (!beyond) {
            r2 = (view >> 16) + dots;
            r3 = Low(view);
            for (;;) {
                corner(r6);
                cycles += 8;
                if (Greater(r2, r0) && Greater(r3, r1)) {
                    shown = 1;
                    break;
                }
                if (--r7 == 0) {
                    break;
                }
            }
        }
        guest.R(0) = shown;
        guest.R(1) = r1;
        guest.R(2) = r2;
        guest.R(3) = r3;
        guest.R(4) = r4;
        guest.R(5) = r5;
        guest.R(6) = r6;
        guest.R(7) = r7;
        guest.Return(cycles);
        return true;
    }

    bool SplitsOn() {
        return Running() == Program::Arcade && (satrecomp::Ram16(kVdp2Bgon) & kBgonRbg0) != 0 &&
               satrecomp::Ram16(kVdp2ScrollN3) == 0 && satrecomp::Ram16(kVdp2ScrollN3 + 2) == 0;
    }
} // namespace

void RegisterWidescreen() {
    static const satrecomp::Lift lifts[] = {
        {"PolygonShown", kPolygonShown, kPolygonShownSize, kPolygonShownHash, PolygonShownWide},
        {"PolygonShownVersus", kPolygonShownVersus, kPolygonShownSize, kPolygonShownVersusHash, PolygonShownWide},
    };
    satrecomp::RegisterLifts(lifts, std::size(lifts));
    satrecomp::Game &game = satrecomp::TheGame();
    game.wideExperimental = true;
    for (const uint32_t layer : {kNbg0, kNbg3}) {
        game.wideSplits.push_back({layer, 0, 32, 92, 92});
        game.wideSplits.push_back({layer, 130, 168, 126, 228});
        game.wideSplits.push_back({layer, 200, 224, 0, 224});
    }
    game.wideSplitsOn = SplitsOn;
}

} // namespace virtualon
