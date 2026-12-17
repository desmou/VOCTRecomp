// SPDX-License-Identifier: GPL-3.0-only
// The game's music by name, for the toolkit's custom soundtrack (satrecomp/port/soundtrack.h): a player's own
// music file named after a song plays in place of the disc's audio track (docs/SOUNDTRACK.md).
//
// All the game's music is on the disc as CD audio, tracks 2 to 27, except the robot select's, which the sound chip
// plays from data (so no file replaces it). Where each plays was found by logging the playing track over both
// input recordings; the sound test (Options, Sound) files the tracks in directories and gives each a name, kept
// here in brackets. The six marked "not heard in play" are only in the sound test as far as was seen.
#include "game.h"
#include "parts.h"

namespace virtualon {

void RegisterSongs() {
    satrecomp::TheGame().songs = {
        {2, "temjin", "VR.TEMJIN's stage (bgm 08)"},
        {3, "viper2", "VR.VIPER II's stage (bgm 10)"},
        {4, "dorkas", "VR.DORKAS's stage (bgm 09)"},
        {5, "belgdor", "VR.BELGDOR's stage (bgm 01)"},
        {6, "bal_bas_bow", "VR.BAL-BAS-BOW's stage (bgm 11)"},
        {7, "apharmd", "VR.APHARMD's stage (bgm 12)"},
        {8, "fei_yen", "VR.FEI-YEN's stage (bgm 14)"},
        {9, "raiden", "VR.RAIDEN's stage (bgm 06)"},
        {10, "z_gradt", "VR.Z-GRADT's stage (bgm 13)"},
        {11, "jaguarandi", "VR.JAGUARANDI's stage (bgm 04)"},
        {12, "win", "A round won (kachi1)"},
        {13, "win_perfect", "A round won PERFECT (kachi2)"},
        {14, "lose", "A round lost (make3)"},
        {15, "demo", "The attract's demo (demo)"},
        {16, "ending", "The ending and credits (end01)"},
        {17, "ending2", "end02, not heard in play"},
        {18, "ending3", "end03, not heard in play"},
        {19, "complete", "comp02, not heard in play"},
        {20, "name_entry", "The name entry (select3)"},
        {21, "continue", "Continue? (conti)"},
        {22, "continue2", "conti 2, not heard in play"},
        {23, "game_over", "GAME OVER"},
        {24, "eyecatch", "select1, not heard in play"},
        {25, "to_the_moon", "The notice, then the moon (demo01)"},
        {26, "title", "The title (title)"},
        {27, "lose2", "make2, not heard in play"},
    };
}

} // namespace virtualon
