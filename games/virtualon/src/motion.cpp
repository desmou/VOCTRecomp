// SPDX-License-Identifier: GPL-3.0-only
// Smooth motion: the game draws pictures in between its own, with every thing it draws part of the way.
//
// The game makes 30 pictures a second, and moves the robots and their shots once a picture, as it moves the
// camera. So a picture in between can't be the game's own of a later moment, nor (as Shining the Holy Ark
// Recomp's are) its own with only the camera part of the way: the robot the camera follows would then shake. It
// is drawn with everything part of the way. Every thing the second CPU draws comes with its matrix, the camera's
// already in it (virtualon.h, kLoadMatrix): the port runs the frames that made the newest picture again (an
// in-between run, runtime/game.h Game::betweenRuns), and each matrix the second CPU loads for that picture is put
// part of the way from its partner's in the picture before (LoadMatrix). The second CPU begins a picture in the
// frame the VDP1 draws the one before, loads its things in the next and the VDP1 draws it in the one after: the
// runs start at the frame the things are loaded in (Game::betweenRunsLater), which saves a frame's work in each.
//
// Which thing is whose partner is worked out from the pictures as they were drawn in the frames that count (not
// those run again, nor run ahead): the things of a model in one picture are paired with those of the same model
// in the picture before, nearest first (Pair). The floor, the VDP2's rotation screen, changes with the swap that
// shows the picture, and the toolkit puts it part of the way itself (Game::betweenFloor).
//
// VOCT_MOTION_TEST=t (a fraction): every picture drawn with each thing t of the way from its partner in the
// picture before (0: as the picture before was seen, as far as the pairing goes; 1: as the game has it), for
// checking the pairing alone. VOCT_MOTION_LOG=path: a line for each picture drawn in the frames that count (its
// frame, things, partners, how far they moved), and with the feature on whether each gets pictures in between.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <vector>

#include "game.h"
#include "lift.h"
#include "parts.h"
#include "virtualon.h"

namespace virtualon {

using satrecomp::Guest;

namespace {
    // A matrix as the game keeps it: three rows of three turns and a place (16.16)
    using Matrix = std::array<int32_t, 12>;

    struct Thing {
        uint32_t model;
        Matrix matrix;
    };
    struct Picture {
        uint64_t frame = 0; // (the frame its drawing started in)
        std::vector<Thing> things;
        std::vector<int> partner; // (for each thing, its partner's index in the picture before, or -1: Pair)
        bool paired = false;
    };

    // The last few pictures drawn in the frames that count
    constexpr size_t kKept = 4;
    Picture g_kept[kKept];
    uint64_t g_count = 0; // (how many there have been)
    uint64_t g_loads = 0;
    uint32_t g_model = 0;

    // The picture the in-between runs are for (BetweenWanted: or none) and the one before it; in a run (each has its
    // own fraction: RunBegins), how many of its things have been drawn so far, and whether another picture has begun
    const Picture *g_redrawn = nullptr, *g_redrawnBefore = nullptr;
    size_t g_redrawnCount = 0;
    double g_runFraction = -1;
    bool g_otherBegun = false;

    void RunBegins(double t) {
        if (t != g_runFraction) {
            g_runFraction = t;
            g_redrawnCount = 0;
            g_otherBegun = false;
        }
    }

    double g_test = -1;    // (VOCT_MOTION_TEST)
    FILE *g_log = nullptr; // (VOCT_MOTION_LOG)

    Picture &Kept(uint64_t n) {
        return g_kept[n % kKept];
    }

    double Place(const Matrix &m, int i) {
        return static_cast<double>(m[4 * i + 3]);
    }
    double Distance(const Matrix &a, const Matrix &b) {
        double sum = 0;
        for (int i = 0; i < 3; i++) {
            const double d = Place(a, i) - Place(b, i);
            sum += d * d;
        }
        return std::sqrt(sum);
    }
    double Length(const Matrix &m) {
        return std::sqrt(Place(m, 0) * Place(m, 0) + Place(m, 1) * Place(m, 1) + Place(m, 2) * Place(m, 2));
    }

    // Each thing of `now` paired with one of the same model in `before`: the nearest pairs first, each thing in
    // at most one pair. A pair further apart than a thing moves (kFarthest, as a part of how far it is from the
    // camera) is no pair: a thing put somewhere else, or another one.
    constexpr double kFarthest = 0.5;
    void Pair(Picture &now, const Picture &before) {
        now.partner.assign(now.things.size(), -1);
        now.paired = true;
        struct Candidate {
            double distance;
            int a, b;
        };
        std::vector<Candidate> candidates;
        for (size_t a = 0; a < now.things.size(); a++) {
            for (size_t b = 0; b < before.things.size(); b++) {
                if (now.things[a].model != before.things[b].model) {
                    continue;
                }
                const double d = Distance(now.things[a].matrix, before.things[b].matrix);
                const double near = std::max({Length(now.things[a].matrix), Length(before.things[b].matrix), 65536.0 * 64});
                if (d <= kFarthest * near) {
                    candidates.push_back({d, static_cast<int>(a), static_cast<int>(b)});
                }
            }
        }
        // (by distance, then by order: the same thing drawn twice at one place stays in order)
        std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate &x, const Candidate &y) {
            return x.distance < y.distance;
        });
        std::vector<bool> taken(before.things.size(), false);
        for (const Candidate &c : candidates) {
            if (now.partner[c.a] < 0 && !taken[c.b]) {
                now.partner[c.a] = c.b;
                taken[c.b] = true;
            }
        }
    }

    // --- part of the way ---

    struct Quaternion {
        double w, x, y, z;
    };

    // (a rotation's quaternion from its rows, each of length 1; false if they are not a rotation's)
    bool ToQuaternion(const double r[3][3], Quaternion &q) {
        const double det = r[0][0] * (r[1][1] * r[2][2] - r[1][2] * r[2][1]) - r[0][1] * (r[1][0] * r[2][2] - r[1][2] * r[2][0]) +
                           r[0][2] * (r[1][0] * r[2][1] - r[1][1] * r[2][0]);
        if (det < 0.5) {
            return false; // (mirrored, flattened or not turns at all)
        }
        const double trace = r[0][0] + r[1][1] + r[2][2];
        if (trace > 0) {
            const double s = std::sqrt(trace + 1.0) * 2;
            q = {0.25 * s, (r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s};
        } else if (r[0][0] > r[1][1] && r[0][0] > r[2][2]) {
            const double s = std::sqrt(1.0 + r[0][0] - r[1][1] - r[2][2]) * 2;
            q = {(r[2][1] - r[1][2]) / s, 0.25 * s, (r[0][1] + r[1][0]) / s, (r[0][2] + r[2][0]) / s};
        } else if (r[1][1] > r[2][2]) {
            const double s = std::sqrt(1.0 + r[1][1] - r[0][0] - r[2][2]) * 2;
            q = {(r[0][2] - r[2][0]) / s, (r[0][1] + r[1][0]) / s, 0.25 * s, (r[1][2] + r[2][1]) / s};
        } else {
            const double s = std::sqrt(1.0 + r[2][2] - r[0][0] - r[1][1]) * 2;
            q = {(r[1][0] - r[0][1]) / s, (r[0][2] + r[2][0]) / s, (r[1][2] + r[2][1]) / s, 0.25 * s};
        }
        const double n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
        q = {q.w / n, q.x / n, q.y / n, q.z / n};
        return true;
    }

    void FromQuaternion(const Quaternion &q, double r[3][3]) {
        const double w = q.w, x = q.x, y = q.y, z = q.z;
        r[0][0] = 1 - 2 * (y * y + z * z);
        r[0][1] = 2 * (x * y - z * w);
        r[0][2] = 2 * (x * z + y * w);
        r[1][0] = 2 * (x * y + z * w);
        r[1][1] = 1 - 2 * (x * x + z * z);
        r[1][2] = 2 * (y * z - x * w);
        r[2][0] = 2 * (x * z - y * w);
        r[2][1] = 2 * (y * z + x * w);
        r[2][2] = 1 - 2 * (x * x + y * y);
    }

    Quaternion Slerp(Quaternion a, const Quaternion &b, double t) {
        double dot = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
        if (dot < 0) { // (the short way round)
            a = {-a.w, -a.x, -a.y, -a.z};
            dot = -dot;
        }
        double ka = 1 - t, kb = t;
        if (dot < 0.9995) {
            const double angle = std::acos(std::min(dot, 1.0));
            ka = std::sin((1 - t) * angle) / std::sin(angle);
            kb = std::sin(t * angle) / std::sin(angle);
        }
        const Quaternion q{ka * a.w + kb * b.w, ka * a.x + kb * b.x, ka * a.y + kb * b.y, ka * a.z + kb * b.z};
        const double n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
        return {q.w / n, q.x / n, q.y / n, q.z / n};
    }

    // The matrix t of the way from `from` to `to`: the place along a straight line, the turn along the shortest
    // arc (each row's length, a scale, in between too). Where either is not a rotation, each number in between.
    Matrix Between(const Matrix &from, const Matrix &to, double t) {
        Matrix out;
        double ra[3][3], rb[3][3], la[3], lb[3];
        for (int i = 0; i < 3; i++) {
            la[i] = lb[i] = 0;
            for (int j = 0; j < 3; j++) {
                ra[i][j] = from[4 * i + j] / 65536.0;
                rb[i][j] = to[4 * i + j] / 65536.0;
                la[i] += ra[i][j] * ra[i][j];
                lb[i] += rb[i][j] * rb[i][j];
            }
            la[i] = std::sqrt(la[i]);
            lb[i] = std::sqrt(lb[i]);
        }
        bool turns = true;
        for (int i = 0; i < 3 && turns; i++) {
            turns = la[i] > 1e-6 && lb[i] > 1e-6;
            for (int j = 0; j < 3 && turns; j++) {
                ra[i][j] /= la[i];
                rb[i][j] /= lb[i];
            }
        }
        Quaternion qa, qb;
        if (turns && ToQuaternion(ra, qa) && ToQuaternion(rb, qb)) {
            double r[3][3];
            FromQuaternion(Slerp(qa, qb, t), r);
            for (int i = 0; i < 3; i++) {
                const double length = la[i] + (lb[i] - la[i]) * t;
                for (int j = 0; j < 3; j++) {
                    out[4 * i + j] = static_cast<int32_t>(std::llround(r[i][j] * length * 65536.0));
                }
            }
        } else {
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 3; j++) {
                    out[4 * i + j] =
                        static_cast<int32_t>(from[4 * i + j] + std::llround((static_cast<double>(to[4 * i + j]) - from[4 * i + j]) * t));
                }
            }
        }
        for (int i = 0; i < 3; i++) {
            out[4 * i + 3] = static_cast<int32_t>(from[4 * i + 3] + std::llround((static_cast<double>(to[4 * i + 3]) - from[4 * i + 3]) * t));
        }
        return out;
    }

    // --- how far a picture's things moved from the picture before ---

    struct Moved {
        size_t things = 0, paired = 0;
        double median = 0; // (the median of how far each pair moved, as a part of how far it is from the camera)
        bool any = false;  // (whether any pair moved or turned at all)
    };

    Moved HowFar(const Picture &now, const Picture &before) {
        Moved moved;
        moved.things = now.things.size();
        if (now.partner.size() != now.things.size()) {
            return moved; // (not paired)
        }
        std::vector<double> parts;
        for (size_t i = 0; i < now.things.size(); i++) {
            if (now.partner[i] >= 0) {
                const Matrix &a = now.things[i].matrix, &b = before.things[now.partner[i]].matrix;
                parts.push_back(Distance(a, b) / std::max({Length(a), Length(b), 65536.0}));
                moved.any = moved.any || a != b;
            }
        }
        moved.paired = parts.size();
        if (!parts.empty()) {
            std::nth_element(parts.begin(), parts.begin() + parts.size() / 2, parts.end());
            moved.median = parts[parts.size() / 2];
        }
        return moved;
    }

    // --- the second CPU's drawing ---

    bool Counting() {
        return satrecomp::BetweenFraction() < 0 && !satrecomp::RunningAhead();
    }

    bool PictureStart(Guest &) {
        g_model = 0;
        if (satrecomp::BetweenFraction() >= 0) {
            // An in-between run: the runs start after the picture they are for began (Game::betweenRunsLater), so
            // a picture begun in one is another, drawn as the game has it
            RunBegins(satrecomp::BetweenFraction());
            g_otherBegun = true;
            return false;
        }
        if (!Counting()) {
            return false;
        }
        if (satrecomp::StateLoads() != g_loads) {
            g_loads = satrecomp::StateLoads();
            g_count = 0;
        }
        // (the picture before is complete now)
        if (g_count > 1 && g_log) {
            Picture &last = Kept(g_count - 1);
            if (!last.paired || last.partner.size() != last.things.size()) {
                Pair(last, Kept(g_count - 2));
            }
            const Moved moved = HowFar(last, Kept(g_count - 2));
            std::fprintf(g_log, "%llu %zu %zu %.4f\n", static_cast<unsigned long long>(last.frame), moved.things, moved.paired,
                         moved.median);
            std::fflush(g_log);
        }
        Picture &picture = Kept(g_count);
        picture.frame = satrecomp::FrameNumber();
        picture.things.clear();
        picture.partner.clear();
        picture.paired = false;
        g_count++;
        return false; // (the game's own code runs)
    }

    bool DrawObject(Guest &guest) {
        g_model = guest.Read32(guest.R(4) + 4);
        return false;
    }

    Matrix ReadMatrix(Guest &guest, uint32_t at) {
        Matrix m;
        for (int i = 0; i < 12; i++) {
            m[i] = static_cast<int32_t>(guest.Read32(at + 4 * i));
        }
        return m;
    }
    void WriteMatrix(Guest &guest, uint32_t at, const Matrix &m) {
        for (int i = 0; i < 12; i++) {
            guest.Write32(at + 4 * i, static_cast<uint32_t>(m[i]));
        }
    }

    // A thing's matrix is about to be loaded (r4: the matrix)
    bool LoadMatrix(Guest &guest) {
        const uint32_t at = guest.R(4);
        const double t = satrecomp::BetweenFraction();
        if (t >= 0) {
            RunBegins(t);
            if (g_redrawn && !g_otherBegun) {
                const size_t i = g_redrawnCount++;
                const Matrix now = ReadMatrix(guest, at);
                // (the same thing as when it counted, or the frames run again went another way: as it is)
                if (i < g_redrawn->things.size() && g_redrawn->things[i].matrix == now && g_redrawn->things[i].model == g_model &&
                    g_redrawn->partner[i] >= 0) {
                    WriteMatrix(guest, at, Between(g_redrawnBefore->things[g_redrawn->partner[i]].matrix, now, t));
                }
            }
            return false;
        }
        if (!Counting() || g_count == 0) {
            return false;
        }
        Picture &picture = Kept(g_count - 1);
        const Matrix now = ReadMatrix(guest, at);
        picture.things.push_back({g_model, now});
        if (g_test >= 0 && g_count > 1) {
            // (the test: each thing part of the way from its partner as it comes, the nearest of its model not yet
            // taken)
            const Picture &before = Kept(g_count - 2);
            Picture partial = picture;
            Pair(partial, before);
            const int p = partial.partner.back();
            if (p >= 0) {
                WriteMatrix(guest, at, Between(before.things[p].matrix, now, g_test));
            }
        }
        return false;
    }

    // --- in-between pictures ---

    // From one picture to the next, a move that a picture in between can show part of the way: most things
    // paired, and moved by little. A cut (the camera put elsewhere: a stage's start, the replay, the result)
    // moves nearly all of them far.
    constexpr double kMostPaired = 0.5; // (at least this part of the things paired)
    constexpr double kMostMoved = 0.45; // (the median pair moved at most this part of its distance)
    constexpr uint64_t kMostFramesBetween = 4;

    // The VDP1 has drawn a new picture in this frame: pictures in between it and the one before if most of its
    // things move on from the one before's, and nothing cut. The picture it drew is the last the second CPU
    // started before this frame (it starts the next one as the VDP1 starts drawing, and loads its things in the
    // frame after), and started since the VDP1 last drew (else it is the same one again).
    uint64_t g_lastDrawn = 0;
    bool BetweenWanted() {
        const uint64_t drawnIn = satrecomp::FrameNumber(), lastDrawn = g_lastDrawn;
        g_lastDrawn = drawnIn;
        g_redrawn = g_redrawnBefore = nullptr;
        g_runFraction = -1;
        const char *why = "no 3D";
        bool wanted = false;
        for (uint64_t n = g_count; n > 1 && n + kKept > g_count + 1 && satrecomp::StateLoads() == g_loads; n--) {
            Picture &now = Kept(n - 1);
            const Picture &before = Kept(n - 2);
            if (now.frame >= drawnIn) {
                continue; // (the next picture's)
            }
            if (now.frame < lastDrawn) {
                why = "not new";
            } else if (now.frame - before.frame > kMostFramesBetween) {
                why = "none just before";
            } else {
                if (!now.paired || now.partner.size() != now.things.size()) {
                    Pair(now, before);
                }
                const Moved moved = HowFar(now, before);
                if (moved.things == 0) {
                    why = "nothing";
                } else if (moved.paired < kMostPaired * moved.things) {
                    why = "unpaired";
                } else if (!moved.any) {
                    why = "still";
                } else if (moved.median > kMostMoved) {
                    why = "cut";
                } else {
                    wanted = true;
                    why = "moved";
                    g_redrawn = &now;
                    g_redrawnBefore = &before;
                }
            }
            break;
        }
        if (g_log) {
            std::fprintf(g_log, "picture %llu %s\n", static_cast<unsigned long long>(drawnIn), why);
            std::fflush(g_log);
        }
        return wanted;
    }
} // namespace

void RegisterMotion() {
    static bool registered = false;
    if (registered) {
        return;
    }
    registered = true;
    if (const char *test = std::getenv("VOCT_MOTION_TEST")) {
        g_test = std::atof(test);
    }
    if (const char *log = std::getenv("VOCT_MOTION_LOG")) {
        g_log = std::fopen(log, "w");
    }
    static const satrecomp::Lift lifts[] = {
        {"PictureStart", kPictureStart, kPictureStartSize, kPictureStartHash, PictureStart},
        {"DrawObject", kDrawObject, kDrawObjectSize, kDrawObjectHash, DrawObject},
        {"LoadMatrix", kLoadMatrix, kLoadMatrixSize, kLoadMatrixHash, LoadMatrix},
    };
    satrecomp::RegisterLifts(lifts, std::size(lifts));
    auto &game = satrecomp::TheGame();
    game.betweenRuns = BetweenWanted;
    game.betweenRunsLater = 1; // (the second CPU begins a picture in the frame the one before is drawn, and draws its
                               // things in the next: the runs start there)
    game.betweenFloor = true;
    game.betweenRunsAbout =
        "Pictures in between the game's own 30 a second in its 3D, drawn by the game itself with the robots, their "
        "shots, the camera and the floor part of the way: 60 a second, or 120 for a screen of 120 Hz or more. The game "
        "itself runs as ever. The newest picture is shown a frame (1/60 s) later, which a fast player may feel. The "
        "lock-on marks and the gauges stay at 30, and split-screen versus keeps its 30. Each picture in between is the "
        "game's frames run again, which takes the computer time: 120 needs a fast one. Where the screen's rate is that "
        "many, the pictures keep time with the screen. Needs high resolution; not with run-ahead; the menu on the "
        "picture stops it while it shows.";
}

} // namespace virtualon
