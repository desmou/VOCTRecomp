// SPDX-License-Identifier: GPL-3.0-only
// Smooth motion: a first try, for a test only (docs/ENHANCEMENTS.md, smooth motion). Nothing here is registered
// unless VOCT_MOTION_TEST is set, so the game is not changed by it.
//
// The game makes 30 pictures a second, and moves the robots and their shots once a picture, as it moves the
// camera. So a picture in between can't be the game's own of a later moment, nor (as Shining the Holy Ark
// Recomp's are) its own with only the camera part of the way: the robot the camera follows would then shake. It
// would have to be drawn with everything part of the way. Every thing the second CPU draws comes with its matrix,
// the camera's already in it (virtualon.h, kLoadMatrix), so this tries that: each matrix it loads is matched with
// the matrix of the same model in the picture before (the first use of a model with the first, and so on) and
// put part of the way from that one.
//
// VOCT_MOTION_TEST=t (a fraction): every picture drawn so, t of the way from the picture before's (0: as the
// picture before was seen, as far as the matching goes; 1: as the game has it). VOCT_MOTION_LOG=1: per picture,
// how many things were drawn and how many of them had a match.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <vector>

#include "game.h"
#include "lift.h"
#include "parts.h"
#include "virtualon.h"

namespace virtualon {

using satrecomp::Guest;

namespace {
    struct Drawn {
        uint32_t model;
        uint32_t occurrence; // (the how-manyth use of the model in its picture)
        int32_t matrix[12];
    };
    std::vector<Drawn> g_before, g_now;
    std::map<uint32_t, uint32_t> g_uses; // (this picture's uses of each model so far)
    uint32_t g_model = 0;
    double g_test = 1;
    bool g_log = false;
    uint64_t g_matched = 0;

    bool PictureStart(Guest &) {
        if (g_log && !g_now.empty()) {
            fprintf(stderr, "motion %llu: %zu drawn, %llu matched\n", static_cast<unsigned long long>(satrecomp::FrameNumber()),
                    g_now.size(), static_cast<unsigned long long>(g_matched));
        }
        g_before.swap(g_now);
        g_now.clear();
        g_uses.clear();
        g_matched = 0;
        g_model = 0; // (the matrix this routine loads, before any thing: as it is)
        return false; // (the game's own code runs)
    }

    bool DrawObject(Guest &guest) {
        g_model = guest.Read32(guest.R(4) + 4);
        return false;
    }

    // kLoadMatrix, done here: with the matrix part of the way from the picture before's of the same thing
    bool LoadMatrix(Guest &guest) {
        const uint32_t from = guest.R(4);
        Drawn now{g_model, g_uses[g_model]++, {}};
        for (int i = 0; i < 12; i++) {
            now.matrix[i] = static_cast<int32_t>(guest.Read32(from + 4 * i));
        }
        int32_t m[12];
        std::copy(std::begin(now.matrix), std::end(now.matrix), m);
        for (const Drawn &before : g_before) {
            if (before.model == now.model && before.occurrence == now.occurrence) {
                for (int i = 0; i < 12; i++) {
                    m[i] = static_cast<int32_t>(before.matrix[i] + (static_cast<double>(now.matrix[i]) - before.matrix[i]) * g_test);
                }
                g_matched++;
                break;
            }
        }
        g_now.push_back(now);
        // (as the game's code stores them: the rows backwards, the turns as words of the long shifted down 8)
        for (int row = 0; row < 3; row++) {
            const int32_t *r = m + 4 * (2 - row);
            for (int col = 0; col < 3; col++) {
                guest.Write16(kMatrixNow + 6 * row + 2 * col, static_cast<uint16_t>(static_cast<uint32_t>(r[col]) >> 8));
            }
            guest.Write32(kMatrixNow + 28 - 4 * row, static_cast<uint32_t>(r[3]));
        }
        guest.R(0) = static_cast<uint32_t>(m[3]);
        guest.R(1) = kMatrixNow;
        guest.Return(40);
        return true;
    }
} // namespace

void RegisterMotion() {
    const char *test = getenv("VOCT_MOTION_TEST");
    if (!test) {
        return;
    }
    g_test = atof(test);
    g_log = getenv("VOCT_MOTION_LOG") != nullptr;
    static const satrecomp::Lift lifts[] = {
        {"PictureStart", kPictureStart, kPictureStartSize, kPictureStartHash, PictureStart},
        {"DrawObject", kDrawObject, kDrawObjectSize, kDrawObjectHash, DrawObject},
        {"LoadMatrix", kLoadMatrix, kLoadMatrixSize, kLoadMatrixHash, LoadMatrix},
    };
    satrecomp::RegisterLifts(lifts, std::size(lifts));
}

} // namespace virtualon
