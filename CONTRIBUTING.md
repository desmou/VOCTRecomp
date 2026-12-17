# Contributing

Bug reports and pull requests are welcome. The port is early: the README's Status says what is
known to be wrong and what nobody has looked at yet.

## The hard rules

- **Nothing from the game.** No disc image and no file from a disc, no picture, sound or text taken
  out of the game, no memory dump, no block list and no translated code. `work/` and `build/` are
  made from your disc on your computer and git ignores them. The input recordings in
  `games/virtualon/movies/` are lists of button presses and are fine.
- **No BIOS image**, nothing from Sega's development kits, nothing from leaked material.
- **No code from an emulator**, and none from another project unless its license allows it and
  `THIRD_PARTY_NOTICES.md` says where it came from. What is here about the game's routines and the
  disc's formats was found out from the running game and from public descriptions; say in a pull
  request where yours comes from.
- **No personal paths, names or addresses** in the files.
- **`satrecomp/` is not changed here.** It is a copy of the toolkit. A change to the toolkit goes
  to a clone of [satrecomp](https://github.com/tmcleroy/satrecomp), by its own CONTRIBUTING.md, and
  is copied in with `sh satrecomp/tools/sync-toolkit.sh`.

`sh tools/audit.sh` looks for the first and fourth of these and for a changed toolkit copy.

## Reporting a problem

Say which system you are on, what you did and what you saw. A picture of what is wrong helps, and
so does an input recording that leads to it (`--record FILE` when the game is started by hand;
`--movie FILE` plays it back). Please attach nothing else from the game.

## Checking a change

The game cannot run in CI, which has no disc. On your own computer, with your disc:

```sh
python tools/dev.py check 21400 games/virtualon/movies/attract_arcade_versus.txt
python tools/dev.py check 59000 games/virtualon/movies/arcade_to_the_ending.txt
# or: make check FRAMES=21400 MOVIE=games/virtualon/movies/attract_arcade_versus.txt
```

Each must say OK twice: the interpreter and the translated code give the same state for every frame,
and two runs are alike. The first recording is the one the player's setup plays, 21,400 frames (power
on, the attract, the options, two arcade fights, a continue and a versus fight). The second, 59,000
frames, is played by the checks alone: the arcade mode at time limit 60, all ten fights (VR.JAGUARANDI's
among them, VR.Z-GRADT's last), the ending, the name entry and the attract after a game. A change to what
happens past the title is checked with all of both.

## License

What you contribute is given under GPL-3.0-only, as the rest is.
