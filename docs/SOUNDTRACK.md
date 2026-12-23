# Custom soundtrack

Part of [Virtual On: Cyber Troopers Recomp](../README.md). Your own music files can play in place of
the game's music. The game's music is CD audio, one disc track a song, so a file named after a song
replaces that track wherever the game plays it. The game's own volume and fades still apply.

The switch is Custom soundtrack, on the Audio tab of the launcher, of the menu that Esc opens
or of RecompLauncher. It is on in the Enhanced preset, but without files nothing changes.

## Where the files go

Put them in a folder named `soundtrack` beside `settings.ini`:

| Launcher | Folder |
| --- | --- |
| Installed, on Windows | `%LOCALAPPDATA%\Virtual On Cyber Troopers Recomp\soundtrack` |
| Portable, on Windows | `Data\soundtrack`, beside the program |
| On Linux | `~/.local/share/Virtual On Cyber Troopers Recomp/soundtrack` |

A game started by hand can name another folder with `--soundtrack DIR`. The launcher has no option for
this: the folder is enough.

Name each file after its song in the first column below, or after its track's number (`title.flac`,
`26.flac` or `track26.flac`). Ogg Vorbis, FLAC, MP3 and WAV all work. Each time the game starts, it
writes `songs.txt` into the folder. That file lists the songs and says what plays for each.
`soundtrack.ini` in the same folder can give a song a file of another name, a loop, a volume, or a
track of another disc image you have. `satrecomp/port/soundtrack.h` describes how.

A song repeats when the game repeats its track, as a stage's music does. A song plays once when the
game plays its track once, as a fanfare does. A file repeats whole unless `soundtrack.ini` or its own
loop tags (`LOOPSTART`, with `LOOPEND` or `LOOPLENGTH`) say otherwise.

## The songs

The disc's tracks 2 to 27 are its music. To find where each plays, the playing track was logged over
both input recordings. Every track was also played from the game's sound test (Options, Sound), which
files them in directories and names them. Those names are in brackets. Six tracks were heard only in
the sound test: nothing in the two recordings plays them.

| Song | Track | Where it plays |
| --- | ---: | --- |
| `temjin` | 2 | VR.TEMJIN's stage (bgm 08) |
| `viper2` | 3 | VR.VIPER II's stage (bgm 10) |
| `dorkas` | 4 | VR.DORKAS's stage (bgm 09) |
| `belgdor` | 5 | VR.BELGDOR's stage (bgm 01) |
| `bal_bas_bow` | 6 | VR.BAL-BAS-BOW's stage (bgm 11) |
| `apharmd` | 7 | VR.APHARMD's stage (bgm 12) |
| `fei_yen` | 8 | VR.FEI-YEN's stage (bgm 14) |
| `raiden` | 9 | VR.RAIDEN's stage, in space (bgm 06) |
| `z_gradt` | 10 | VR.Z-GRADT's stage, the last (bgm 13) |
| `jaguarandi` | 11 | VR.JAGUARANDI's stage (bgm 04) |
| `win` | 12 | A round won: YOU WIN (kachi1) |
| `win_perfect` | 13 | A round won PERFECT (kachi2) |
| `lose` | 14 | A round lost (make3) |
| `demo` | 15 | The attract's demo (demo) |
| `ending` | 16 | The ending and the staff credits (end01) |
| `ending2` | 17 | Only in the sound test (end02) |
| `ending3` | 18 | Only in the sound test (end03) |
| `complete` | 19 | Only in the sound test (comp02) |
| `name_entry` | 20 | The name entry after the credits (select3) |
| `continue` | 21 | The continue screen (conti) |
| `continue2` | 22 | Only in the sound test (conti 2) |
| `game_over` | 23 | GAME OVER. The sound test does not have it |
| `eyecatch` | 24 | Only in the sound test (select1) |
| `to_the_moon` | 25 | After the fifth stage: the M.S.B. SYSTEM notice, then LUNAR ORBITAL STATION (demo01) |
| `title` | 26 | The title (title) |
| `lose2` | 27 | Only in the sound test (make2) |

The stages are each robot's arena. The sound test files their music under the robots' names.

The robot select's music is not on the list. It is not CD audio: the sound chip plays it from the
game's data, so no file can replace it. The same goes for the SELECT directory in the sound test, which
plays no disc track.

## Checked

- `--list-songs` prints the list above.
- A test tone named `title.wav`, in a folder given with `--soundtrack`, played over the title in place of
  track 26. `songs.txt` named the file for `title` and "the game's own" for every other song.
- The game plays the same with music files as without. The toolkit gives a file's samples to the sound
  chip in place of the disc's, and the game keeps seeing its own track play. After 4,600 frames of the
  setup's recording, with the test tone and without it, work RAM and the sound chip's memory were the
  same byte for byte.

Not checked: listening to a whole soundtrack by ear, with its loops, over a long session. Those
checks are for a player to make.
