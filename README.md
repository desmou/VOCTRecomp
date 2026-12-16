# Virtual On: Cyber Troopers Recomp

An unofficial native PC port, in progress, of the Sega Saturn game *Virtual On: Cyber Troopers* (USA, 1996),
made by static recompilation on [satrecomp](https://github.com/tmcleroy/satrecomp). The game's SH-2
code is translated to C++ ahead of time and runs on satrecomp's own machine: no emulator and no BIOS
image is part of the port.

**No game files are included.** You need a disc image you made from your own *Virtual On: Cyber Troopers*
(USA) Saturn disc. This project cannot help you find game files.

## The disc

| Header field | Value |
| --- | --- |
| Product number | `MK-81042` |
| Version | `V1.000` |
| Release date | `19961018` |
| Area | `UTJ` |
| Tracks | track 1 data (MODE1/2352), tracks 2 to 27 audio |

## Status

Seen in runs with no window, driven by the input recording in `games/virtualon/movies/`: power on with
no save, the controller question, the title and the attract (the opening movie, the how-to-play demo,
the best pilots, a demo fight), the options with the key configuration and the sound test, an arcade
fight won and the next one lost, a continue, and a versus fight in split screen with a pad in each
port. Every block of code the recording reaches is translated, and the toolkit's check finds the
translated code and the interpreter the same for all 21,400 frames of it, and two runs alike.

## Building

```sh
python tools/dev.py prepare     # build, record the code the input recording reaches, build again
python tools/dev.py run         # play
python tools/dev.py check 21400 games/virtualon/movies/attract_arcade_versus.txt
```

Needs cmake, ninja, a GCC or clang C++20 compiler, SDL 3 and zlib. Put the path of your disc image
(.cue, .chd or .iso) in `local.mk` as `DISC = ...`, or pass `--disc`.

## License

GPL-3.0-only, as satrecomp is ([LICENSE](LICENSE)); [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
lists the work of others that the port uses.

This project is not affiliated with, endorsed by or sponsored by Sega. *Virtual On* and *Cyber Troopers
Virtual-On* are trademarks of Sega. No part of the game is included.
