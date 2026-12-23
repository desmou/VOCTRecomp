# Virtual On: Cyber Troopers Recomp

[![GitHub stars](https://img.shields.io/github/stars/desmou/VOCTRecomp?style=flat)](https://github.com/desmou/VOCTRecomp)
[![Windows and Linux preview](https://img.shields.io/github/v/release/desmou/VOCTRecomp?label=Windows%20%26%20Linux%20preview&color=blue)](https://github.com/desmou/VOCTRecomp/releases/latest)
[![GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue)](LICENSE)
[![CI](https://github.com/desmou/VOCTRecomp/actions/workflows/ci.yml/badge.svg)](https://github.com/desmou/VOCTRecomp/actions/workflows/ci.yml)

An unofficial native PC port, in progress, of the Sega Saturn game *Virtual On: Cyber Troopers* (USA,
1996), made by static recompilation on [satrecomp](https://github.com/tmcleroy/satrecomp). The game's
SH-2 code is translated to C++ ahead of time and runs on satrecomp's own machine: no emulator and no
BIOS image is part of the port.

> **An early preview, built on your own computer.** The attract, the options, the arcade mode's ten
> fights through to the ending, and versus in split screen run on translated code, checked in runs
> with no window. Nobody has played it by hand yet. Widescreen is experimental. No game is
> downloaded: on Windows and Linux, [the launcher](https://github.com/desmou/VOCTRecomp/releases/latest)
> builds the port on your own computer from this source and your own disc; elsewhere you build it
> yourself ([Playing](#playing)). See [Status](#status) for what is wrong and what has not been looked
> at.

**No game files are included.** You need a disc image you made from your own *Virtual On: Cyber
Troopers* (USA) Saturn disc. This project cannot help you find game files.

## What the port adds

Each can be turned off. With everything off the game runs as it did on the Saturn.

- **Rumble.** The Saturn's pad had no motor, so this is new: in a fight, a gamepad that can rumble shakes
  when your robot is hit, harder when it is destroyed, long when you destroy the other, with a tap when
  your shot hits. In versus each player's gamepad shakes for their own robot. High by default; Rumble on
  the Controls tab makes it Medium, Low or Off ([docs/RUMBLE.md](docs/RUMBLE.md)).
- **Widescreen (experimental).** The fights fill a 16:9 picture, with more of the arena at both sides,
  and in the arcade mode the gauges move to the screen's edges. The menus and the movie stay 4:3. Off by
  default: Aspect ratio on the Display tab, or `--widescreen`. The known issues are in
  [docs/WIDESCREEN.md](docs/WIDESCREEN.md).
- **The Twin Stick on a gamepad.** Sega made a pair of joysticks for this game. Answer TWIN STICK to the
  game's first question, and a gamepad's two sticks are the two levers, its triggers and shoulder
  buttons the levers' triggers and buttons. Player 1's keyboard matches: W A S D and I J K L.
- **A custom soundtrack.** Music files named after the game's songs, in a `soundtrack` folder beside
  `settings.ini`, play in place of the disc's ([docs/SOUNDTRACK.md](docs/SOUNDTRACK.md)).
- **Mesh as transparency.** The Saturn draws the blast domes and the robots' effects as a checkerboard
  that a television of its time blurred into see-through. On, they are drawn see-through. Off by default:
  Mesh as transparency on the Graphics tab (graphics card renderer only).
- **Smooth motion (experimental).** The fights at 60 pictures a second, or 120 for a screen of 120 Hz or
  more, from the game's 30: the game itself draws the pictures in between, with the robots, their shots,
  the camera and the floor part of the way. Original by default: Frame rate on the Display tab. The
  newest picture is seen a frame later, the lock-on marks and gauges stay at 30, and split-screen versus
  keeps its 30. At 120 fps a slower computer may slow the game while things move; 60 fps keeps its speed:
  [docs/SMOOTH_MOTION.md](docs/SMOOTH_MOTION.md).
- **FPS counter.** Three rates in the picture's top left corner: the pictures sent to the screen, the
  Saturn's frames (60 at full speed) and the new pictures (30 in a fight, 60 or 120 with smooth
  motion). Off by default: FPS counter on the Interface tab.
- **What satrecomp gives every port:** a launcher, a menu in the game (Esc), keys and gamepads set up
  to your liking, run-ahead against input lag, save states, pause and speed
  ([satrecomp/docs/FEATURES.md](satrecomp/docs/FEATURES.md)).

## Settings

Every setting is in three places, under the same name, with the same choices and default: the launcher's
tabs, the game's menu (Esc while playing) and RecompLauncher's settings. A change takes effect at once,
but Window size, CRT output and CRT screen take effect when the game next starts.

| Tab | Settings |
| --- | --- |
| Controls | Rumble (Off, Low, Medium, High), Run-ahead, Touch controls |
| Display | Window mode (Windowed, Fullscreen, Borderless), Window size (2x to 6x), Scaling mode (Fit, Whole pixels, Stretch), Frame rate (Original, 60 or 120 fps), Aspect ratio (Original (4:3), Widescreen (16:9, experimental), Square pixels), VSync, CRT output, CRT screen |
| Graphics | Scaling filter (Sharp, Smooth, CRT and scanline shaders, xBRZ, ScaleFX, your own), Mesh as transparency |
| Audio | Custom soundtrack |
| Interface | FPS counter |

Window size counts times the Saturn's 240 lines, written 2x to 6x: the menu's letters have no ×,
and the standard writes x then.

## The disc

| Header field | Value |
| --- | --- |
| Product number | `MK-81042` |
| Version | `V1.000` |
| Release date | `19961018` |
| Area | `UTJ` |
| Tracks | track 1 data (MODE1/2352), tracks 2 to 27 audio |

Other releases (Japan's *Cyber Troopers Virtual-On*, Europe's) are not what this is made from and have
not been tried.

## Playing

On Windows and Linux, the launcher does it all. From the
[latest release](https://github.com/desmou/VOCTRecomp/releases/latest), download
**Virtual-On-Cyber-Troopers-Recomp-Windows-x64.exe** on Windows, or on Linux
**Virtual-On-Cyber-Troopers-Recomp-v&lt;version&gt;-Linux-x64.tar.gz** and unpack it (any distribution with
glibc 2.35 or newer, SteamOS included). Open it, click **Choose disc…** and pick your disc image: a
`.cue` with its `.bin` files, or an `.iso`. It downloads its build tools once, builds the game from
your disc, and then **Play** starts it. [docs/LAUNCHER.md](docs/LAUNCHER.md) says what it does and how
it is built. The disc image is only ever read, and is needed every time you play.

To build it yourself, you need:

- Your disc as an image file: a `.cue` with its `.bin` files, a `.chd` or an `.iso`.
- The tools to build with: Git, CMake, Ninja, Python 3, a GCC or clang C++20 compiler (MinGW-w64 on
  Windows; not MSVC), SDL 3 and zlib.
  - Windows: [MSYS2](https://www.msys2.org/) has all of it. In its MINGW64 shell:
    `pacman -S --needed make git mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-python mingw-w64-x86_64-sdl3 mingw-w64-x86_64-zlib`
  - macOS: `brew install cmake ninja sdl3`
  - Linux: your distribution's packages; SDL 3 built from its source where there is no package.

Then, on Windows:

```sh
git clone https://github.com/desmou/VOCTRecomp
cd VOCTRecomp
python tools/dev.py --disc "C:/path/to/Virtual On - Cyber Troopers (USA).cue" prepare
python tools/dev.py launcher
```

On Linux and macOS, with make (which MSYS2 has too). `local.mk` says where your disc image is; git
ignores it:

```sh
git clone https://github.com/desmou/VOCTRecomp
cd VOCTRecomp
echo 'DISC = /path/to/Virtual On - Cyber Troopers (USA).cue' > local.mk
make
make record ARGS="--headless --frames 21400 --movie games/virtualon/movies/attract_arcade_versus.txt"
make
make launcher
build/virtualon/virtualon-launcher
```

What these do: a fresh tree has no translated code, because that is made from your disc. The first
build runs all of the game's code in an interpreter. The input recording in
`games/virtualon/movies/attract_arcade_versus.txt` (button presses, nothing of the game's) is then
played with no window, and the code it reaches is recorded; the next build has that code translated.
`prepare` does all of it and builds the launcher. Code that no recording reached still runs, in the
interpreter.

In the toolkit's launcher, choose your disc image (it is checked against the disc this port is made
from, and only ever read), switch on what you like, and press Play.

### Controls

| | Keyboard | Gamepad |
| --- | --- | --- |
| Directions | Arrow keys | D-pad, left stick |
| Start | Enter | Start |
| A, B, C | Z, X, C | West, south and east buttons |
| X, Y, Z | A, S, D | Left shoulder, north button, right shoulder |
| L, R | Q, E | Triggers |

That is the control pad. The game's own Options (KEY CONFIG) say what each Saturn button does, and
Guard, an action on the launcher's Controllers page, puts L and R together on one button. With TWIN
STICK chosen on the game's first screen:

| | Keyboard | Gamepad |
| --- | --- | --- |
| Left lever | W, A, S, D | Left stick, d-pad |
| Left trigger, left button | E, Q | Left trigger, left shoulder |
| Right lever | I, J, K, L | Right stick |
| Right trigger, right button | U, O | Right trigger, right shoulder |
| Start | Enter | Start |

Keys and buttons are changed on the launcher's Controllers page (the Twin Stick's layout is fixed).
While playing: Esc opens the menu, F11 switches full screen, F12 saves a picture; F5 and F9 save and
load a state, and P pauses.

### Starting the game by hand

```sh
python tools/dev.py run -- --widescreen    # or: make run ARGS="..."
```

This way saves go to `work/virtualon/backup.bin` and what you choose in the menu is not kept.
`build/virtualon/virtualon --help` lists every option.

## Status

Everything here is from runs with no window, driven by the input recordings in
`games/virtualon/movies/`, and from save states made with them. Nobody has played it in a window or
listened to it yet.

| | |
| --- | --- |
| Start-up | Starts with no BIOS image; reads the disc's files and loads each of the game's programs (the arcade mode's, versus, the movie player). |
| Controllers | The first screen asks player 1 alone when port 2 is empty, both players once a second pad is in. The Twin Stick answer changes how the game reads the buttons, as it should (seen in a recording). |
| Attract | The opening movie, the how-to-play demo, the best pilots, the SEGA logo and a demo fight. After a game over or the ending, the attract runs again. |
| Options | The options, the key configuration and the sound test, with every song in it played. |
| Arcade mode | All ten fights, with VR.JAGUARANDI's stage (which needs time limit 60 or 90) and VR.Z-GRADT destroyed; the replays, a continue, the notice before the moon, the ending with the staff credits, the name entry and GAME OVER. |
| Versus | A fight in split screen with a pad in each port, both players moving and firing. |
| Translation | Every block the setup's recording reaches is translated; the toolkit's check finds the translated code and the interpreter the same for all 21,400 frames of it and all 59,000 of the second recording, and two runs alike. |
| Speed | 30 new pictures a second in every arcade fight, as on the Saturn, with no slowdown seen. |
| Sound | Music (CD audio) and sound effects come out. Not listened to. |
| Saves | The game's own save is read back by a new run (a TWIN STICK answer, kept, skips the first screen). Save states: F5 and F9 in a hidden window, at the title and in a fight, bring back the same picture. |
| Widescreen | **Experimental**, off by default. The fights fill a 16:9 picture, in arcade and in versus, seen over both recordings. Not played by hand: [docs/WIDESCREEN.md](docs/WIDESCREEN.md#known-issues). |
| Rumble | On by default, and can be turned off. Each moment read from the robots' armour once a frame, and checked over both recordings and a versus fight of our own: hits both ways, your robot destroyed, the win, versus on both pads, and nothing in replays or menus. Not yet felt on a real gamepad. |
| Twin Stick | The game's answer is followed: a gamepad's sticks and player 1's keyboard become the levers. Neither layout has been tried by hand, nor a real Twin Stick. |
| Custom soundtrack | A test tone named after the title's song played in its place, with the game's memory unchanged. |
| Mesh as transparency | Off by default. Seen on the blast domes, the robots' effects and the see-through building in versus. With it off, the pictures are byte for byte as before. Its shaders are not tried on a Mac. |
| Smooth motion | Experimental, off by default; 60 or 120 a second. Measured in pictures written to files: in the fights, the demos and the ending, the pictures in between are the game's own drawing with everything part of the way, and there are none at cuts or where nothing moved. With it on, the game runs exactly as with it off over both recordings. In a hidden window on a 120 Hz screen, with other programs running, 60 kept the game's full speed and 120 slowed it to about four fifths while things moved. The maintainer has tried it at 120 on a 120 Hz screen, and it seemed okay; not yet played at length: [docs/SMOOTH_MOTION.md](docs/SMOOTH_MOTION.md). |
| FPS counter | Off by default. Reads 60 frames and 30 new pictures in a fight. Its panel covers the round's timer. |

[docs/ENHANCEMENTS.md](docs/ENHANCEMENTS.md) says how each of these was made and checked, and what is
left open: what smooth motion leaves at 30, and written-up ideas for online versus, training aids and
the Saturn version's slowdowns (none found).

Some checks only a person can make, and none of them has been made but one: the sound by ear, rumble
on a real gamepad, a long play session, two people on two pads, the Twin Stick layouts by hand, and the
Linux launcher on a Linux desktop (it was run under WSL). On a 120 Hz screen, smooth motion at 120 has
had a short try, and it seemed okay.

## Working on the port

The steps of [Playing](#playing) one by one, and the checks:

```sh
make                                          # build/virtualon/virtualon (interpreter only at first)
make record ARGS="--headless --frames 21400 --movie games/virtualon/movies/attract_arcade_versus.txt"
make                                          # translate what was recorded, and rebuild
make check FRAMES=21400 MOVIE=games/virtualon/movies/attract_arcade_versus.txt
make check FRAMES=59000 MOVIE=games/virtualon/movies/arcade_to_the_ending.txt
make run                                      # play, in a window
```

Without make (plain Windows), `tools/dev.py` does the same steps:

```sh
python tools/dev.py build
python tools/dev.py record -- --headless --frames 21400 --movie games/virtualon/movies/attract_arcade_versus.txt
python tools/dev.py build
python tools/dev.py check 21400 games/virtualon/movies/attract_arcade_versus.txt
python tools/dev.py check 59000 games/virtualon/movies/arcade_to_the_ending.txt
python tools/dev.py run
```

`record` without `--headless` records while you play, so that more of the game is translated by the
next build. `check` runs the recording in the interpreter and on the translated code and wants the
same state after every frame, and two runs alike. The second recording is for the checks only: the
player's setup plays the first, which takes a few minutes. Generated files go to `work/virtualon/`
(the block database, the translated C++, saves) and builds to `build/virtualon/`. Both are made from
the game and are never committed. [CONTRIBUTING.md](CONTRIBUTING.md) has the rules for changes, and
`tools/audit.sh` checks the files for what must not be in them.

`tools/devsaves.py` makes save states at the title, the sound test, versus, the start of each arcade
stage, the ending and the name entry, by playing the recordings to them, and starts the game from one
(`python tools/devsaves.py play raiden`) or puts them in the save state slots. It also makes the game's
own save file with the first question answered (`saves`, or `saves --twin` for the Twin Stick).

### The toolkit

`satrecomp/` is a copy of the toolkit, made by its `tools/sync-toolkit.sh` and never changed here. It
is Shining the Holy Ark Recomp's toolkit with these added for this game, not in satrecomp's own
repository yet:

- The backup library with no cartridge, the CD drive's buffer partitions and filters, CD music from a
  play of audio tracks, and a native BIOS fix for the attract after a game.
- In translated code, a yield asked for in a delay slot kept pending, as the interpreter does.
- Port 2 empty while nobody plays player 2, and a gamepad and the keyboard read as the Twin Stick.
- Mesh as transparency, for every game. Two of the toolkit's shaders changed for it; their compiled
  forms were made with Ubuntu's glslang and SPIRV-Cross.

[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists each change by its commit. None of them has
been offered to satrecomp.

## Layout

| Path | What |
| --- | --- |
| `games/virtualon/` | `game.cfg` (the disc this is made from), `movies/` (input recordings for the setup and the checks) and `src/` (what has been found out about the game's code: the controllers, rumble, widescreen, the songs, and smooth motion) |
| `satrecomp/` | A copy of the toolkit, made by its `tools/sync-toolkit.sh`. Never changed here: changes go to a clone of the toolkit's repository and are copied in. `satrecomp/COMMIT` says which commit it is. |
| `docs/` | Rumble, widescreen, smooth motion and the soundtrack: how each works and what has been seen; the launchers; and ENHANCEMENTS.md, how each was made and what is left |
| `tools/dev.py` | The build steps for a system without make, `prepare` for a fresh tree, and `launcher` |
| `tools/devsaves.py` | Save states at each arcade stage and the other places the recordings reach, and the game's own save file |
| `scripts/` | A player's setup, with no window and no questions: `prepare_windows.cmd` (Windows) and `prepare_linux.sh` (Linux) find or fetch the build tools, and `build_game.py` builds the game from a disc image |
| `release/` | This game's part of the launchers (`game.json`: its names, colours, pictures and settings), `package.py`, which builds them, `update_tools.py`, which signs the update feed, the release checks, the notes and the update key's public half ([docs/LAUNCHER.md](docs/LAUNCHER.md)) |
| `src/recomp-launcher/` | The shared launcher, which carries the sources and runs that setup, taken whole by `scripts/update_launcher.py` (`src/recomp-launcher.txt` records the commit). Never changed here. |
| `tests/` | The shared launcher's checks of this game |
| `recomplauncher.json` | What [RecompLauncher](https://recomplauncher.com) needs to know to set the game up and start it |
| `tools/audit.sh` | Checks that nothing from the game, and no personal path, is among the tracked files; CI runs it |

## License

GPL-3.0-only (see [LICENSE](LICENSE)); third-party code is listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

This project is not affiliated with, endorsed by or sponsored by Sega. *Virtual On*, *Cyber Troopers
Virtual-On* and *Sega Saturn* are trademarks of Sega. Developed with AI assistance (Claude).
