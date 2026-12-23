# Changelog

## 0.1.2

- **The shared launcher.** The launcher is now the one the maintainer's recomps share (desmou/recomp-launcher,
  version 2, taken into `src/recomp-launcher`; `release/game.json` is this game's part: its colours, title,
  Home picture, icon and settings). Its settings are on the tabs every recomp has: Display (Window mode,
  Aspect ratio, Smooth motion (experimental), VSync, Scaling), Controls and Build & updates. Aspect ratio,
  Smooth motion, VSync and Scaling are kept in the game's own `settings.ini`, so the launcher, the game's
  menu and RecompLauncher show the same choice.
- A standard installation keeps the player's settings and saves in `%APPDATA%\Virtual On Cyber Troopers
  Recomp` and the build in `%LOCALAPPDATA%\Virtual On Cyber Troopers Recomp`; on Linux everything is in
  `~/.local/share/virtual-on-cyber-troopers-recomp`. The launcher moves an earlier version's files there
  itself, once, and writes what it moved to `logs/moved.log`. The earlier Options page's widescreen and
  smooth motion move into `settings.ini`.
- The Linux program is `virtual-on-cyber-troopers-recomp`, in the tarball's
  `Virtual-On-Cyber-Troopers-Recomp/` folder. The game is the same as in 0.1.1, built again.
- Checked from the real 0.1.1 release with this version's launcher, in test folders on Windows 11 and in WSL
  (Ubuntu 24.04): on Windows `dist/0.1.2-20dff4daf3b7d58a` (shared launcher 7511728), on Linux
  `dist/0.1.2-0c12e8ed837f735b` (5717763); the final package (6ee7c72) differs only in the list of discs of a
  game that has several. A standard installation that 0.1.1 had made and built, with a save, widescreen and
  smooth motion in `launcher.ini` and changed settings in the game's `settings.ini`; then 0.1.2 started as
  0.1.1's updater starts it: the files moved to `%APPDATA%` and `%LOCALAPPDATA%` with a link and
  `logs\moved.log`, the player told so; widescreen and smooth motion in `settings.ini` beside the game's own
  settings; the save byte for byte; built again (276 s) and `--verify` (the first 600 frames, every block run
  recompiled). The same from a Portable folder: its files left in place, built again (318 s), `--verify`. On Linux
  the files moved from `~/.local/share/Virtual On Cyber Troopers Recomp` to `virtual-on-cyber-troopers-recomp`
  with a link, the same checks, built again (284 s), `--verify`, the pages drawn. Not checked: a play past the
  first 600 frames with this launcher, with sound, or with a controller.
- **Every setting in three places** (the shared launcher's `docs/RULES.md`): the game's menu has the standard's
  tabs (Controls, Display, Graphics, Audio, Interface) and every setting under the standard's name, and so do the
  launcher and RecompLauncher: Window mode (Windowed, Fullscreen, Borderless), Window size, Scaling mode (Fit,
  Whole pixels, Stretch), Frame rate (smooth motion's rates), Aspect ratio (with Square pixels), VSync, CRT
  output and CRT screen; Scaling filter (Sharp, Smooth and the shaders); Rumble (Off, Low, Medium, High),
  Run-ahead and Touch controls; FPS counter. A `settings.ini` from before is read into the new keys once, by the
  launcher and by the game.
- Checked again with the final package (shared launcher cff15ae) on 2026-12-23, in test folders on Windows 11 and
  in WSL (Ubuntu 24.04). From the real 0.1.1, a standard installation and a Portable folder, each updated as
  0.1.1's updater starts this version, with full screen, widescreen, smooth motion at 60 and the earlier
  Scaling's smooth: the settings moved to the standard's names (Window mode Fullscreen, Aspect ratio, Frame rate,
  Scaling filter Smooth), the save byte for byte, built again (362 s and 547 s) and `--verify` (the first 600
  frames, every block run recompiled). On Linux the same from 0.1.1's own launcher, the files moved to
  `~/.local/share/virtual-on-cyber-troopers-recomp` with a link, built again (299 s), `--verify`, and the
  launcher's title drawn whole (it had been cut to "VIRTUAL ..." there). From empty folders: RecompLauncher's
  setup (7.3 min, with the build tools this PC keeps for every recomp) and a Portable setup with those hidden, so
  that it downloaded them from their publisher (4.7 min), each `--verify`. Not checked: a play past the first 600
  frames, sound, or a controller.

## 0.1.1

- **Smooth motion (experimental).** The fights at 60 pictures a second, or 120 for a screen of 120 Hz
  or more, from the game's 30. The game itself draws the pictures in between: the frame that made a
  picture is run again from a copy of the machine, with each thing it draws (the robots' parts, the
  shots, the arena's blocks) put part of the way from the same thing in the picture before, and the
  floor too. None at a cut or where nothing moved. The game runs exactly as without it. Off by default:
  Smooth motion on the launcher's Options page (as set in the game's menu, off, 60 or 120 a second) or
  the menu's Display page, or `--smooth-motion=60|120` for the launcher's `--play`. The newest picture
  is seen a frame later; the lock-on marks and gauges stay at 30, and split-screen versus keeps its 30.
  At 120 a slower computer may slow the game while things move
  ([docs/SMOOTH_MOTION.md](docs/SMOOTH_MOTION.md)).
- The toolkit copy has what it needs: the floor part of the way in pictures in between
  (`Game::betweenFloor`), in-between runs that start a frame later (`Game::betweenRunsLater`), a
  game's own description of its smooth motion, and, in time with a 120 Hz screen, the runs made after
  a frame's first picture has gone up.

## 0.1.0

The first preview. The game is built on your own computer from this source and your own disc; on
Windows and Linux the release's launcher does that for you (launcher/notes-0.1.0.md).

- The game starts with no BIOS image and runs on translated code: the controller question, the title
  and the attract, the options, the arcade mode's ten fights through to the ending, the name entry,
  and versus in split screen with a second pad. Two input recordings drive it in runs with no window,
  and the toolkit's check finds the translated code and the interpreter the same for all of their
  frames (21,400 and 59,000).
- Rumble: in a fight, a gamepad that can rumble shakes when your robot is hit, hard when it is
  destroyed, long when you destroy the other, with a tap when your shot hits. In versus each player's
  gamepad shakes for their own robot. On by default; Rumble on the Controls page of the menu turns it
  off (docs/RUMBLE.md).
- Widescreen, experimental: the fights fill a 16:9 picture, with more of the arena at the sides and the
  arcade mode's gauges at the screen's edges. The launcher and the game's menu mark it so, and
  docs/WIDESCREEN.md lists its known issues.
- The Twin Stick: a player who answers TWIN STICK to the game's first question plays with a gamepad's
  two sticks as its two levers, or player 1's keyboard (W A S D and I J K L). Port 2 is empty while
  nobody plays player 2, as on a Saturn with one pad.
- Guard on one button: an action on the launcher's Controllers page that presses L and R together.
- A custom soundtrack: the game's 26 songs are named, so music files named after them play in place of
  the disc's (docs/SOUNDTRACK.md).
- Mesh as transparency, on the menu's Display page: what the Saturn draws as a checkerboard (the blast
  domes, the robots' effects) is drawn see-through, as a television of the time blurred it. Off by
  default.
- Smooth motion was measured and tried, and is left out for now (docs/SMOOTH_MOTION.md).
- Launchers for Windows and Linux (docs/LAUNCHER.md): one program that carries the sources and builds
  the game from a player's disc. The Windows launcher updates itself from a signed feed.
  `recomplauncher.json` and the release zip are for RecompLauncher.
- In the toolkit copy, for this game and not in satrecomp's own repository: the backup library with no
  cartridge, the CD drive's buffer partitions and filters, CD music, a delay slot's yield, the clock
  change that drops an old input capture, port 2 empty and the Twin Stick, and mesh as transparency
  (THIRD_PARTY_NOTICES.md lists each).

Known: widescreen is experimental (docs/WIDESCREEN.md); the FPS counter's panel covers the round's
timer; nobody has played it by hand yet, nor felt the rumble on a real gamepad (README.md, Status).
