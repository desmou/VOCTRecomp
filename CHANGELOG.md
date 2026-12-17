# Changelog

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
