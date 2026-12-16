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
- for this game: the backup library's directory call on a device that is not there; the CD drive's buffer
  partitions, the selector's filters and sectors put into the buffer by the host; CD music from a play of
  audio tracks, and the sector lengths for getting and putting sectors; port 2 empty while nobody plays
  player 2, and a gamepad read as the Twin Stick for a game that asks for one; and, in translated code, a
  yield asked for in a branch's delay slot kept pending, as in the interpreter.

Everything the toolkit itself includes or downloads when building (SDL 3, Dear ImGui, libchdr, the
Inter font and others) is listed, with its license, in
[satrecomp/THIRD_PARTY_NOTICES.md](satrecomp/THIRD_PARTY_NOTICES.md) and
[satrecomp/recomp-common/THIRD_PARTY_NOTICES.md](satrecomp/recomp-common/THIRD_PARTY_NOTICES.md).
A program given out as a binary must carry those licenses.

The launchers in `launcher/`, and the setup in `scripts/` (`build_game.py`, `prepare_windows.ps1` and
`prepare_linux.sh`), are adapted from Shining the Holy Ark Recomp's, which were adapted from Mega Man 8
Recomp's (both GPL-3.0-only, by this project's maintainer), whose Windows launcher and setup scripts were
in turn adapted from those of
[Command Mission Recomp](https://github.com/desmou/MMXCMRecomp) (GPL-3.0-only, the same maintainer).
The Windows launcher has zlib linked into it (the zlib license). It also carries the updater,
[WinSparkle](https://github.com/vslavik/winsparkle) 0.9.4's `WinSparkle.dll` (MIT license, with expat, MIT
license), which `launcher/package.py` downloads pinned by its SHA-256; once updates are turned on, the
launcher writes it, with both licenses, into `Data/Updater/`. The build tools a player's setup downloads
are the `cmake-clang-v1` pack of
[retcomm-toolchains](https://github.com/TechnicallyComputers/retcomm-toolchains): LLVM, CMake, Ninja,
Python, SDL 3 and zlib, each under its own license (on Linux, with a system root of Ubuntu 22.04's C and
C++ libraries). None of them is in this repository.

The Linux launcher (`launcher/LauncherLinux.cpp` and its `Linux*` files) draws the Windows launcher's
window with [Dear ImGui](https://github.com/ocornut/imgui) 1.92.9b (MIT license) and the
[Inter](https://github.com/rsms/inter) typeface 4.1 (SIL Open Font License 1.1), which
`launcher/package.py` downloads pinned by their SHA-256 as the toolkit's launcher pins them, and has SDL 3
(zlib license), zlib and GCC's libstdc++ (GPL with the GCC Runtime Library Exception) linked into it, from
the Linux build-tool pack. Their licenses go beside it in the release's tarball, as
`THIRD-PARTY-LICENSES.txt`.

No game data, disc image, BIOS or generated translated code is part of this repository, and no picture
or sound recorded from the game. The files in `games/virtualon/movies/` are lists of button presses.
*Virtual On: Cyber Troopers* and *Sega Saturn* are trademarks of Sega.
