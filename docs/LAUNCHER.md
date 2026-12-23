# The launchers, for Windows and Linux

Part of [Virtual On: Cyber Troopers Recomp](../README.md).

One program, `Virtual-On-Cyber-Troopers-Recomp-Windows-x64.exe` on Windows and `virtual-on-cyber-troopers-recomp` on Linux,
that carries this repository's sources, has the game built from your own disc on your PC, and starts it. Nothing of the game
is in it. Since v0.1.2 it is the launcher the maintainer's recomps share, desmou/recomp-launcher (version 2,
GPL-3.0-only; [`src/recomp-launcher.txt`](../src/recomp-launcher.txt) records the commit), taken whole into
`src/recomp-launcher` by `scripts/update_launcher.py` and never edited here. What is this port's is
[`release/game.json`](../release/game.json): its names, colours, the title VIRTUAL ON over CYBER TROOPERS, the
sidebar's corner and stripes, the lock-on reticle over the night grid on the Home page, the icon, the Saturn's buttons
on Controls and the game's settings. The Saturn's part (how a Saturn game is built, started and set) is the shared launcher's
`consoles/saturn.json`.

## Building it

```sh
python release/package.py --fetch-windows-tools
```

builds from the committed files (it stops while a tracked file has changes) and writes
`dist/<version>-<sixteen digits>/`: `Virtual-On-Cyber-Troopers-Recomp-Windows-x64.exe`,
`Virtual-On-Cyber-Troopers-Recomp-v<version>-Windows-x64.zip` (the same program with `recomplauncher.json`, for
RecompLauncher), `Virtual-On-Cyber-Troopers-Recomp-v<version>-Linux-x64.tar.gz` (the folder
`Virtual-On-Cyber-Troopers-Recomp/` with the Linux program, `recomplauncher.json`, the Read me, the notes and the notices) and `SHA256SUMS`.
`--fetch-windows-tools` downloads the pinned LLVM-MinGW and WinSparkle the first time; the Linux program is
cross-compiled with the same clang against the Linux build-tool pack. `python release/package.py --help` lists the
rest. What each program carries is the files the profile names (`carried`: `scripts/`, `games/`, `satrecomp/` but its
Android part, `docs/`, `tools/dev.py`, `VERSION` and the documents), as Git keeps them; never a disc image, a save, an
archive or a program, nor a file over 2 MiB. `python release/package.py --check` checks without building, and
`python release/check_release.py dist/<folder>` checks a release folder as RecompLauncher would pick from it.

Then `python release/update_tools.py sign dist/<folder>` signs the update feed, with the private half of this
project's key (kept outside the repository: `VOCT_UPDATE_KEY` names it, or
`%USERPROFILE%\.config\virtual-on-cyber-troopers-recomp\update-signing.key`).

## What a player does

1. Starts the program, and chooses **Choose disc…**: the image of their Virtual On: Cyber Troopers (USA) Saturn disc, its
   `.cue` file with the `.bin` files beside it, or an `.iso`.
2. A downloaded launcher asks where it is to live: installed for this Windows user (with a Start menu shortcut), or
   portable (everything in a `Data` folder beside it).
3. Waits while the game is built: about five minutes on a fast PC once the build tools are there, most of it the game
   playing its input recording to find its code (`scripts/build_game.py`).
4. Clicks **Play**.

The first build needs the internet: for the build tools (one pinned pack, about 200 MB, checked against its SHA-256;
a copy of the same version another recomp project put on the PC is used instead), and for the sources of two small
libraries the toolkit's build fetches. About 1 GB of disk is used, most of it the tools. The disc image is only ever
read, and is needed every time the game is played.

## Where things are kept

| | Installed (Windows) | Portable | Linux, installed |
| --- | --- | --- | --- |
| The launcher | `%LOCALAPPDATA%\Programs\Virtual On Cyber Troopers Recomp\<build>\Virtual On Cyber Troopers Recomp.exe` | the program's folder | `~/.local/bin/virtual-on-cyber-troopers-recomp` |
| Your files: `launcher.ini` (the disc, the window), `settings.ini` (the game's settings), `saves/` | `%APPDATA%\Virtual On Cyber Troopers Recomp` | `Data` beside the program | `~/.local/share/virtual-on-cyber-troopers-recomp` |
| What can be made again: `Installations/<16 digits>/MK-81042/` (the build), `Tools/`, `Source/`, `logs/` | `%LOCALAPPDATA%\Virtual On Cyber Troopers Recomp` | `Data` | the same as your files |

An installed launcher records its folder and version under `HKCU\Software\Virtual On Cyber Troopers Recomp`; it has no entry
in Windows' list of installed apps, and is removed by deleting its three folders and the Start menu shortcut (back up
`saves` first). The digits under `Installations` name what a build is made from (the setup scripts, the game's
sources, the toolkit, the recording, `VERSION`): a launcher made from other sources builds the game again, keeps the
previous build, and removes older ones.

A launcher before v0.1.2 kept everything in `%LOCALAPPDATA%\Virtual On Cyber Troopers Recomp` (Linux:
`~/.local/share/Virtual On Cyber Troopers Recomp`), with the installed launcher alone in
`%LOCALAPPDATA%\Programs\Virtual On Cyber Troopers Recomp`. The first start of v0.1.2 moves your files to their new place, leaves a link where the `saves` folder was, writes every
step to `logs\moved.log`, and says once where they went. Its Options page's widescreen and smooth motion move
into the game's `settings.ini`, and its full screen choice becomes Window mode.

## The pages

- **Home**: Choose disc…, Build game or Play, whichever is next, and how far a build is.
- **Display**: Window mode, Aspect ratio (Original (4:3), or Widescreen (16:9, experimental):
  [WIDESCREEN.md](WIDESCREEN.md)), Smooth motion (experimental): Off, 60 a second, 120 a second, for a 120 Hz screen ([SMOOTH_MOTION.md](SMOOTH_MOTION.md)),
  VSync and Scaling (Sharp, Whole pixels, Smooth).
- **Controls**: what each Saturn button is on a keyboard and on a gamepad.
- **Build & updates**: Build again, Set up from disc…, Choose installation folder…, the log, the Read me, the version,
  and on Windows Check for Updates… and Check for launcher updates automatically.

Aspect ratio, Smooth motion, VSync and Scaling are kept in the game's own `settings.ini`, so the launcher, the game's
menu (Esc while playing) and RecompLauncher show and change the same choice. Window mode is the launcher's
(`launcher.ini`); F11 and Alt+Enter switch it while playing. The rest of the game's options (the picture, the sound,
run-ahead, rumble, mesh as transparency, the FPS counter, the soundtrack, the keys and gamepads) are in its own menu.
The game's menu names smooth motion's 120 "120 a second", and the setting itself "Smooth motion".

## Settings not yet in all three places

Every setting a player can change belongs in three places, under the same name, choices and default: the game's menu,
this launcher and RecompLauncher (the shared launcher's `docs/RULES.md` and `docs/SETTINGS.md`). This version is not
there yet. The owner chose on 2026-12-23 to release the move to the shared launcher first, since it changes nothing
here: the earlier launcher offered the same settings as this one. A round for all five Saturn recomps brings them to
the standard next, chiefly in the Saturn runtime's menu, which they share.

| Setting (the menu's name) | The game's menu | Launcher | RecompLauncher |
| --- | --- | --- | --- |
| Run-ahead, Shader, Picture shape, FPS counter, Rumble, Touch controls, Custom soundtrack, Mesh as transparency | yes | no | no |
| VSync | no | yes | yes |
| Window size, Full screen as, CRT output, CRT screen | no | no | no: only in `settings.ini` |

Names: the menu's "Widescreen (experimental)" is Aspect ratio on the launcher and in RecompLauncher; the menu's pages
are Game, Display, Sound and Controls, not the standard's tabs; Scaling, Shader and Picture shape are not yet the
standard's Scaling mode, Scaling filter and Aspect ratio, and Smooth motion's rates (60, 120 a second) are its Frame
rate. Smooth motion is "Smooth motion (experimental)" on the launcher and in RecompLauncher, "Smooth motion" in the
menu.

## Updates

The Windows launcher updates itself through [WinSparkle](https://github.com/vslavik/winsparkle) 0.9.4. Each release
carries an update feed, `appcast.xml`, signed with this project's own Ed25519 key; the launcher checks the feed and the
program it names with the public half, [`release/update-public-key.txt`](../release/update-public-key.txt), built into
it. The launchers from v0.1.0 on take an update the same way (the new program is started with `--apply-update` and
takes the old one's place). A launcher RecompLauncher manages leaves its updates to RecompLauncher. On Linux,
download the new tarball and start the program in it: it offers to update the installed one.

## For RecompLauncher, and for scripts

```text
--prepare-content --game=DISC
--play [--game=DISC] [--fullscreen|--windowed] [--aspect=16:9|4:3] [--vsync=off|on] [--scaling=sharp|whole|smooth]
       [--smooth-motion=off|60|120]
--verify
```

`--prepare-content` builds with no window and prints `progress <0..1> <text>` lines. `--play` starts the game and
waits for it; a disc given is for that start alone. A setting given to `--play` is written to the game's
`settings.ini` (the word `menu` RecompLauncher's earlier profile passed leaves it as it is). `--verify` runs the
built game's first 600 frames with no window. With `RECOMPLAUNCHER=1` or `RECOMPLAUNCHER_DATA` set, the folder
RecompLauncher names takes the place of both of yours.

[`recomplauncher.json`](../recomplauncher.json) tells [RecompLauncher](https://recomplauncher.com) all of this: what
to ask the player for (the Saturn disc), the setup step, how to start the game, where saves, settings and logs are,
and its settings (window, aspect ratio, smooth motion (experimental), scaling, VSync), each of the game's with In-game setting first.
It has no `dumps` entry (the disc's record for RecompLauncher's verified badge) yet: that is to be Redump's record of
the data track, checked against Redump itself. Its `prepare.done` names the folder a build is made in:
`python release/package.py --write-manifest` rewrites it when what a build is made from changes, and the packager
refuses to package while it is behind. The game is not in RecompLauncher's catalog yet;
[`release/launcher-catalogs.json`](../release/launcher-catalogs.json) records the patterns to ask for.

## Checks

`python -B -m unittest discover -s tests -p "test_*.py"` runs the shared launcher's checks of this game
(`tests/test_shared_launcher.py`): the copy of the launcher, the profile, `recomplauncher.json`, what the packages
carry, the release check and the update feed. The shared launcher's own tests (in its repository) build both
launchers for a made-up Saturn game and draw their pages.

## Not there yet

- The Windows program is not signed (Windows SmartScreen may warn about it).
- A `.chd` image is refused by the setup's disc check, though the game itself reads one.
- The game program is not a Unicode program, so Windows gives it its paths in the PC's code page for such programs.
  Accented letters in a folder's name are fine on a Western PC. With letters that code page lacks, the disc image is
  given to the game by its folder's short name, where the drive keeps short names, and refused with a message where
  it does not.
- No entry in Windows' list of installed apps: an installed launcher is removed by hand (above).
