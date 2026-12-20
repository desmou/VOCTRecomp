# Third-party notices

This project is built on [satrecomp](https://github.com/tmcleroy/satrecomp) by Tommy McLeroy
(GPL-3.0-only). A copy of the toolkit is in `satrecomp/`, made by its `tools/sync-toolkit.sh`;
`satrecomp/COMMIT` records the commit it came from.

The copy is not satrecomp as published: it is satrecomp at commit `0a17107` with changes made for
[Mega Man 8 Recomp](https://github.com/desmou/MM8Recomp) (GPL-3.0-only, by this project's maintainer)
from 2026-12-10, for [Shining the Holy Ark Recomp](https://github.com/desmou/STHARecomp) (GPL-3.0-only,
the same maintainer) from 2026-12-14, and for this project from 2026-12-16, all under the same license:

- vertical cell scroll for the VDP2's NBG0 and NBG1;
- widescreen for a game without a 3D floor, which a game's sources can mark experimental;
- pictures in between the game's frames, for smooth motion on a 120 Hz screen (two commits, and a fix for
  building with GCC);
- colour calculation between the VDP2's layers;
- a VSync setting on the launcher;
- a filter on the data sectors the CD drive reads;
- rumble that a game's sources ask for, passed to the gamepad;
- for Shining the Holy Ark Recomp: the CD drive's "set filter range" command, and mosaic of 1 by 1 dots
  not counted as left undone; widescreen for a 3D view drawn inside a user clipping rectangle; smooth
  motion drawn by the game itself (the frames that made a picture run again from a copy of the machine,
  with the game's camera part of the way); and an FPS counter on the Display page;
- for this game, on the toolkit's branch `voct`:
  - `faea54b`: the backup library's directory call finds no files on a device that is not there;
  - `3149727`: the CD drive's buffer partitions, the selector's filters, and sectors put into the buffer
    by the host;
  - `b4af508`: port 2 empty while nobody plays player 2, and a gamepad read as the Twin Stick for a game
    that asks for one;
  - `84549b8`: CD music from a play of audio tracks, and the sector lengths for getting and putting
    sectors;
  - `7733b2e`: in translated code, a yield asked for in a branch's delay slot kept pending, as in the
    interpreter;
  - `2d82b1d`: the native BIOS's clock change drops an input capture left from before it;
  - `cc802b6`: mesh as transparency, on the Display page, for every game (the GPU renderer's VDP1
    framebuffers gain a second channel; two shaders changed, their SPIR-V made with glslang 15.1.0 and
    their Metal text with SPIRV-Cross 2021.01, both from Ubuntu 24.04's packages);
  - `4276edb`: player 1's keyboard as the Twin Stick too.
  - `d9ec633`: in smooth motion, for a game that asks for them, the floor (the rotation screen) part of
    the way between two pictures, and in-between runs that start a frame later; and, in time with the
    screen, the runs made after a frame's first picture has gone up.

Everything the toolkit itself includes or downloads when building (SDL 3, Dear ImGui, libchdr, the
Inter font and others) is listed, with its license, in the toolkit's own `THIRD_PARTY_NOTICES.md`,
which its copy in `satrecomp/` leaves out: [satrecomp's](https://github.com/tmcleroy/satrecomp/blob/main/THIRD_PARTY_NOTICES.md),
and the one in [recomp-common](https://github.com/tmcleroy/recomp-common)'s repository that it points
to. A program given out as a binary must carry those licenses.

The launchers are the shared launcher of this project's maintainer, desmou/recomp-launcher (GPL-3.0-only), taken
whole into `src/recomp-launcher` (`src/recomp-launcher.txt` records the commit); `release/game.json` is this game's
part. Its first parts came from the launchers of this port, Shining the Holy Ark Recomp, Mega
Man 8 Recomp and [Command Mission Recomp](https://github.com/desmou/MMXCMRecomp) (all GPL-3.0-only, the same
maintainer). The setup in `scripts/` (`build_game.py`, `prepare_windows.ps1` and `prepare_linux.sh`) is adapted from
Shining the Holy Ark Recomp's, which was adapted from Mega Man 8 Recomp's, whose setup scripts were in turn adapted
from those of Command Mission Recomp.

The Windows launcher is built with [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw) and has its runtime libraries
linked in; it carries the updater, [WinSparkle](https://github.com/vslavik/winsparkle) 0.9.4's `WinSparkle.dll`,
which the packager downloads pinned by its SHA-256 and the launcher unpacks beside its other files. Their licenses are
in `release/notices/`, and each launcher carries them (in its `Notices` folder once unpacked). The build tools a
player's setup downloads are the `cmake-clang-v1` pack of
[retcomm-toolchains](https://github.com/TechnicallyComputers/retcomm-toolchains): LLVM, CMake, Ninja, Python, SDL 3
and zlib, each under its own license (on Linux, with a system root of Ubuntu 22.04's C and C++ libraries). None of
them is in this repository.

The Linux launcher draws the same window with [Dear ImGui](https://github.com/ocornut/imgui) (MIT license) and the
[Inter](https://github.com/rsms/inter) typeface (SIL Open Font License 1.1), which the packager downloads pinned by
their SHA-256, and has SDL 3 (zlib license) and GCC's libstdc++ (GPL with the GCC Runtime Library Exception) linked
into it, from the Linux build-tool pack. Their licenses go beside it in the release's tarball, as
`Notices/linux-launcher.txt`.

What was learned from others' writing, and then checked in the game itself: the condition for
VR.JAGUARANDI's stage (the [Virtual-On wiki](https://virtual-on.fandom.com/wiki/Jaguarandi); the game
compares the stages' average time at `0x06019AA6`), and how the Twin Stick reports itself (Sega's STN-50
document, as [infochunk.com](https://www.infochunk.com/saturn/segahtml_en/info/hon/stn50.htm) keeps it, and
[Sega Retro](https://segaretro.org/HSS-0151)).

No game data, disc image, BIOS or generated translated code is part of this repository, and no picture
or sound recorded from the game. The files in `games/virtualon/movies/` are lists of button presses.
*Virtual On: Cyber Troopers* and *Sega Saturn* are trademarks of Sega.
