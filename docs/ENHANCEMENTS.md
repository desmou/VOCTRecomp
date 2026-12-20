# Enhancements: what the port adds, and what it might

Part of [Virtual On: Cyber Troopers Recomp](../README.md). The things the port adds of its own, as
[Shining the Holy Ark Recomp](https://github.com/desmou/STHARecomp) and
[Mega Man 8 Recomp](https://github.com/desmou/MM8Recomp) added theirs, taken one at a time. Each step
says what was there to build on, what was found out about the game, what was made and what was
checked. The table says where each step is. A step that needs the maintainer's choice is Stopped,
with the question and a recommendation.

| Step | What | State |
| --- | --- | --- |
| 0 | The input recordings: the setup's, and a second through to the ending | Done |
| 1 | Rumble | Done |
| 2 | Widescreen (experimental) | Done ([WIDESCREEN.md](WIDESCREEN.md)) |
| 3 | Smooth motion | Done in 0.1.1, marked experimental ([SMOOTH_MOTION.md](SMOOTH_MOTION.md)): 60 or 120 a second, the floor included, on the launcher's Display page too; the 2D marks and split-screen versus stay at 30 |
| 4 | FPS counter | Done: it reads right; its panel covers the round's timer |
| 5 | Custom soundtrack | Done ([SOUNDTRACK.md](SOUNDTRACK.md)) |
| 6 | The Twin Stick | Done: the game asks for it; a gamepad and the keyboard play as one |
| 7 | Mesh as transparency | Done, in the toolkit for every game (off by default) |
| 8 | Online versus | Written up only (below) |
| 9 | Training aids | Written up only (below) |
| 10 | Slowdowns and bugs of the Saturn version | Written up only: none found to fix |

States: Not started, Under way, Done, Stopped (with the reason, and the question for the maintainer).

## For every step

- **Off is the Saturn.** Each feature is optional. With it off the game runs exactly as it did, and
  `python tools/dev.py check 21400 games/virtualon/movies/attract_arcade_versus.txt` (and the same for
  `arcade_to_the_ending.txt`, 59000 frames) still passes: translated code and interpreter alike, two
  runs alike.
- **What is found out about the game** (the addresses of its routines and of what it keeps in memory)
  goes in `games/virtualon/src/virtualon.h`. The code goes in `games/virtualon/src/`, one file per
  feature, registered from `game.cpp`. A routine of the game is replaced by a lift (`lift.h`) keyed by
  its address, its size and a hash of its code, so a disc that differs there runs its own code.
- **The toolkit** is changed only in its own clone (beside this repository, branch `voct`), committed
  there, and copied in with `satrecomp/tools/sync-toolkit.sh`. Before a change to shared code is kept,
  Mega Man 8 Recomp and Shining the Holy Ark Recomp are built against it and their checks run on their
  recordings, with the per-frame hashes compared to their own builds'. Each change is listed in
  `THIRD_PARTY_NOTICES.md`.
- **Tests** run with no window and no sound, from the recordings or from save states made with them,
  and are judged by what they print and by pictures.
- **Nothing from the game** is committed: no pictures, sound, save states or block lists
  (`tools/audit.sh`).

## Where this port differs from Shining the Holy Ark Recomp

It follows STHARecomp, except where the plan said to take Mega Man 8 Recomp's way:

- **The launcher updates itself** as Mega Man 8 Recomp's does: since 0.1.2 the shared launcher's
  `release/update_tools.py sign` makes a signed feed, checked against `release/update-public-key.txt`, a key
  of this port's own.
- **The README** is written in Mega Man 8 Recomp's voice and order, and so is the CHANGELOG.
- **Rumble** uses Mega Man 8 Recomp's lengths, and **widescreen** puts the gauges at the screen's
  edges, as Mega Man 8 Recomp's does.
- **`tools/devsaves.py`** is Mega Man 8 Recomp's tool, made for this game. Mega Man 8's sets bytes of
  the game's memory to load any stage. Here the recordings already reach every arcade stage and replay
  the same every time, so the saves are taken from them at known frames, with nothing set by hand.

## Step 0: the input recordings

There to build on: a recording is button presses only, from power on. The setup plays one to find the
code to translate. The checks play every recording.

### Made

- `games/virtualon/movies/attract_arcade_versus.txt`, the setup's recording, 21,400 frames (about six
  minutes of the game, played faster by the setup). It goes from power on, with no save and nothing in
  port 2, through the controller question, the attract (the opening movie, the how-to-play demo, the
  best pilots, a demo fight) and the options (the key configuration, the sound test). Then an arcade
  fight won and the next one lost, a continue, a soft reset, and with a pad put into port 2, a versus
  fight in split screen.
- `games/virtualon/movies/arcade_to_the_ending.txt`, played by the checks alone, 59,000 frames. It is
  the arcade mode at time limit 60 from power on: all ten fights, VR.JAGUARANDI included (who comes
  only when the first five stages took more than 35 seconds on average), VR.Z-GRADT destroyed, the
  ending, the name entry and the attract after a game. Its fights' inputs were found by a search that
  kept the inputs doing the most damage for the least taken.
- The second recording found a fault: after a game over or the ending the attract stayed black. An
  interrupt raised before the game's clock change came again and again. The toolkit's native BIOS
  now drops it at the clock change (satrecomp `2d82b1d`).

### Checked

- `check` passes for both recordings: the translated code and the interpreter give the same state, and
  two runs are alike.
- Over the setup's recording, nothing is interpreted.

## Step 1: rumble

There to build on: the toolkit offers the feature when the game's sources set `Game::rumble` and ask for
it with `satrecomp::Rumble`. It does nothing in frames run ahead, and `StateLoads()` says when a state
was loaded.

The Saturn's pad had no motor, so this is new. The lengths are Mega Man 8 Recomp's:

| What happens | Rumble |
| --- | --- |
| The other robot destroyed (the round won) | Strong, 1.2 s |
| Your robot destroyed | Strong, 0.6 s |
| Your robot hit | Medium, 0.15 to 0.25 s: more for a hit that took more of its armour |
| Your shot hits | A tap of the small motor, 0.06 s, at most one every 6 frames (0.1 s) |

### Found

- **The robots' armour.** Every fighting program keeps pointers to the two robots' records at
  `0x0603A130`. Only armour going down counts, so a round being set up shakes nothing.
- **When a round is fought.** The round's clock runs only while a round is fought: not in the replay
  after a knock-out, between rounds or in the attract's demo fight. In the last boss's fight that clock
  stays at 900 and the arcade mode's timer runs instead, so a round is watched while either runs.
- **Which program is in**, the arcade mode's or versus, is told by a hash of its code. In the arcade
  mode only player 1's gamepad shakes. In versus each player's shakes for their own robot.

### Made

- `games/virtualon/src/rumble.cpp`. On by default; Rumble on the menu's Controls page turns it off.
- `VOCT_RUMBLE_LOG=1` prints each moment with its frame and whose it is (with Rumble off too).
- [RUMBLE.md](RUMBLE.md).

### Checked

With the log: over the setup's recording, the hits both ways in the two arcade fights, the win at the
knock-out and nothing in its replay, the hits in versus on both pads, and nothing anywhere else. Over
the second recording, 159 moments, every one while a stage's music played, with nine wins (VR.BELGDOR's
fight was won on time), the last in the last boss's fight. In a versus fight of our own, player 1's
robot destroyed shook player 1's pad and the win player 2's, in the same frame. Not checked: how it
feels on a real gamepad.

## Step 2: widescreen (experimental)

All of it is in [WIDESCREEN.md](WIDESCREEN.md): the arena at the sides (the game's polygon test asked
of the wide picture, in arcade and in versus), the gauges at the edges in the arcade mode's fights, and
the screens without the 3D floor kept at 4:3. With a 4:3 picture every frame's state over both
recordings is the same as without these sources. The known issues are listed there.

## Step 3: smooth motion

There to build on: the toolkit's in-between runs (`Game::betweenRuns`), made for Shining the Holy Ark
Recomp. After a frame with a new picture, the port runs the frames that made it again from a copy of
the machine, with the game's sources setting the camera part of the way, and shows what the VDP1 draws.

The plan was to measure first, try once in one stage, and then stop for the maintainer's decision.
The maintainer chose to go on after 0.1.0: what was made and checked is at the end of this step. The
first try's `VOCT_MOTION_TEST` is still there; `VOCT_MOTION_LOG` now takes a file's path.

### Measured

In runs with no window, from the recordings and save states made with them:

- **30 pictures a second in a fight.** The VDP1 drew 180 times in 360 frames, and the FPS counter's NEW
  reads 29.9. The robots' records change only every other frame: the game's logic ticks once a picture,
  and nothing is scaled by the time that passed.
- **No slowdown.** The second CPU's picture start was logged over both recordings: in every arcade
  stage it comes every other frame. Between 0.1% and 3.3% of a stage's pictures start a frame late and
  the next a frame early, so the rate stays 30 (step 10).
- **Everything moves.** In a fight both robots, their shots and the camera that follows them move every
  picture. STHARecomp's in-between pictures move only the camera; here that would make the robot the
  camera follows shake.
- **How a picture is drawn.** The second CPU draws what the main CPU asks of it (`virtualon.h`, the
  Drawing section). The main CPU signals it through an input capture of its timer, and the second CPU
  calls the routine named at `0x060D3200`. In a fight only three run: the picture's start (`0x060D6278`,
  which clears the depth table), one request for each thing drawn (`0x060D64E8`, about 45 to 53 a
  picture), and the end. Each thing comes with its model and its matrix, which is the view of that
  thing with the camera's already in it. `0x060D622C` loads that matrix.
- **Names.** Matching each thing to the picture before's by its model, and by how many times that model
  has been drawn so far in the picture, finds a partner for about 90 to 95 of every 100.
- **The floor** is the VDP2's rotating screen. It changes on frames of its own, not with the pictures:
  on 50 of 114 frames with no new picture.

### First try: one fight

`games/virtualon/src/motion.cpp`, a test that registers nothing unless `VOCT_MOTION_TEST` is set. With
`VOCT_MOTION_TEST=t`, every picture is drawn with each thing's matrix `t` of the way from its partner's
in the picture before. `VOCT_MOTION_LOG=1` prints how many things were drawn and matched. In the fight
with VR.VIPER II (the second recording's second fight), shot every frame with the VDP2's layers hidden:

- At 0, the robots and the blocks came out exactly as in the picture before. Part of the ground did
  not: scattered pixels, 19,000 to 58,000 of them against 94,000 to 132,000 for a real change of
  picture. It is probably a model the main CPU rewrites around the camera.
- At 0.5, the limbs, the sword and the blocks came out between the two pictures.
- A new effect (a hit's flash) has no partner and appeared whole.
- What the main CPU draws itself stayed where the newer picture has it: the lock-on circle and cross,
  the distance line, the red arrow, the gauges.
- The game plays the same with the test on. After the fight, low work RAM is the same; high work RAM
  differs only in the drawing buffers, the second CPU's stack and the word at `0x060D5A4A`.

### Stopped for 0.1.0: what was left, and the choice

What it would take, in order:

1. **In-between runs** with every matched matrix set part of the way, as the try does, using the
   toolkit's `Game::betweenRuns`. Nothing in between at a cut or on screens without a fight.
2. **The floor.** In an in-between picture it would be where that frame has it, stepping against the
   robots standing on it. The game's rotation settings would have to be set part of the way too, in the
   game's sources or as new work in the toolkit.
3. **The 2D.** The lock-on marks and the distance line would lead the robot they point at, unless the
   routine that places them is given a matched position too.
4. **The checks**, as Shining the Holy Ark Recomp's: every picture in between the same as the test's at
   the same fraction, and none where nothing moved or the view cut.

The cost is close to Shining the Holy Ark Recomp's step 3: several sessions, the floor being new
toolkit work. And there is a price in play. Pictures in between show the newest picture a frame
(1/60 s) later, and in a fast versus game that is felt more than in a dungeon walk.

**Question for the maintainer:** go on with smooth motion (the plan above), or keep the game at its 30
pictures a second, as on the Saturn? **Recommendation:** leave it out for 0.1.0. The game plays as it
was made at 30, the extra frame of delay works against a versus game, and new effects and the 2D would
still step. If it goes on, start with the floor in the toolkit, since without it the rest would look
wrong.

### The choice, and what was made

The question was put to the maintainer with the recommendation to leave it out for 0.1.0, and the
answer for the next version was to go on, starting with the floor in the toolkit. It is made:
Off, 60 or 120 a second on the Display page and the launcher's Options page, off by default
([SMOOTH_MOTION.md](SMOOTH_MOTION.md)).

- **The floor**, in the toolkit (`Game::betweenFloor`). Measured again with a probe in the renderer
  (taken out again), the floor's lines change with the VDP1's swap that shows a picture: 921 of 922
  changes came in a frame with a swap. Those are the frames with no new drawing, the 50 of 114 counted
  above. So
  the floor that goes with each picture is known, and in a picture in between the GPU draws each line
  of the floor that far from where it was in the picture before. A line that only one of the two
  pictures draws, or that is drawn in the layer's own image, is the frame's own.
- **The things** (`games/virtualon/src/motion.cpp`). Lifts on the picture's start, the request for each
  thing and the routine that loads its matrix record each picture's things in the frames that count. A
  thing is paired with the nearest of the same model in the picture before, within half its distance
  from the camera; the nearest pairs are taken first. That replaced the try's pairing by how many times
  a model had been drawn so far, which goes wrong once one copy of a model leaves the view: each later
  copy is then paired with the copy before it. In a run
  again, each paired thing's matrix is written part of the way before the game loads it: its place
  along a straight line, its turn along the shortest arc (its three axes' lengths blended), and
  element by element where a matrix is not a turn.
- **When.** A picture gets pictures in between when at least half its things are paired, something
  moved, and the middle of the paired things moved less than 45% of its distance from the camera. That
  bar is set from both recordings: in fights the middle moves less than 5%, and the title's logo and
  a dash reach 24% to 40% while moving on steadily; at a cut most things find no partner.
- **The runs start a frame later** (`Game::betweenRunsLater`, in the toolkit). The second CPU begins a
  picture in the frame the picture before is drawn, and loads its things in the next. So the runs
  start at that next frame, which saves a frame's work in each: 700 frames of the first fight at 120
  took 8.2 s instead of 9.8 s, with every picture the same (600 of 600 over 300 frames).
- **In time with a 120 Hz screen** the runs for a picture are made after the frame's first picture
  has gone up (`Port::BetweenRunsNow`, in the toolkit), so that their work and the frame's own fall in
  different refreshes. Each picture is the same either way: the machine is put back after the runs.
- **What the main CPU draws in 2D** (the lock-on marks, the distance line, the gauges) is left at 30.

### Checked

- **Off is the Saturn:** 804 pictures (every 200 frames, both recordings, both renderers) are byte for
  byte what 0.1.0 draws, and the checks pass for both recordings: translated code and interpreter
  alike, two runs alike. `--stats` over the setup's recording counts 0 blocks interpreted with it off,
  and one block run (at 060222F6) at 120. Over the ending's recording, 0.80% of block runs are
  interpreted with it off, the same count as 0.1.0's (most at 060C0F68, 06061250 and 060C4A3C to
  060C4A74, which the block database has no translated code for), and 0.88% at 120.
- **The game runs as before with it on:** at 120, the machine (without the picture shown) is the same
  as with it off in every frame of both recordings, 21,400 and 59,000 frames.
- **Decisions** over both recordings at 120 (`VOCT_MOTION_LOG`): of 33,420 pictures, 23,742 got
  pictures in between ("moved"). None for 6,962 drawn with no new picture of the fights' 3D begun:
  the start-up, the opening movie, the title and split-screen versus ("no 3D" before the first fight's
  pictures, "not new" after them); 1,650 that began with nothing drawn in them ("nothing"); 865
  where nothing moved ("still"), 164 where fewer than half the things had a partner ("unpaired": the
  attract's scenes, a dash's flare), 36 whose picture before was more than 4 frames back (a stage's
  start) and one where the middle thing moved too far ("cut").
- **Pictures**, written every frame at 120 from save states: the first fight (every picture shown
  moves on: the robots, the blocks and the floor), the fight with VR.Z-GRADT, the attract's demo fight
  across its cut, the how-to-play demo, the ending and its credits, the name entry, and the first fight
  in widescreen. At a cut the new scene is shown whole. The name entry gets none (its robot stands
  still). The dash's flare, which the game draws in every other picture, still flickers as on the
  Saturn. The ending's tunnel and the planet behind the credits are the VDP2's pictures, at the game's
  rate; the 3D in front of them moves smoothly.
- **Versus** in split screen: no picture in between (its drawing routines are another copy, which the
  lifts are not on), and nothing else changes.
- **Time** (an i9-12900K, with another session's programs running, which made every time here slower
  than this morning's): with no window, 700 frames of the first fight took 3.3 s off and 8.2 s at 120
  (9.8 s with the runs starting at the frame before). A picture's runs: about 12.7 ms at 120 for three,
  about 5 ms at 60 for one; of a run, the frame run again is about 2.8 ms and up to the drawing 0.6.
  The picture's last thing is loaded about 3.0 ms into a 3.45 ms run, so a run cannot stop sooner. In
  a hidden window on a 120 Hz screen: at 60 the game keeps its full speed (FPS, GAME and NEW 59.8); at
  120 every picture that goes up is new, but the game runs at 77% to 81% of its speed while the fight
  moves (GAME 46 to 48; it was 60% to 66% before the runs were moved and started later). At high
  priority on the performance cores alone it was the same.
- **The other ports:** Mega Man 8 Recomp and Shining the Holy Ark Recomp, built against the toolkit
  with these changes: their checks pass (39,300 frames, and 9,000 for each of Mega Man 8's two
  recordings), and the per-frame hashes are their own builds', with smooth motion off and at 120. Shining
  the Holy Ark's in-between pictures at 120 are byte for byte its own build's: 1,440 pictures over
  three stretches of its recording where its camera moves (a walk at frame 5300, 33257 and 24130).

### The maintainer's try, and the launchers

The maintainer tried it at 120 on a 120 Hz screen, as it is (each picture waiting for its own
refresh), and it seemed okay. Their answer to the question of 120's speed (below): offer both 60 and
120, in the launcher too, and make it clear that smooth motion is experimental. So:

- Both launchers' Options pages have **Smooth motion (experimental)**: As set in the game's menu, Off,
  60 a second, and 120 a second, for a 120 Hz screen, as Mega Man 8 Recomp's launcher has its own. The
  choice is kept in `launcher.ini` as `smooth_motion` and given to the game at each start; the first,
  the one a launcher starts with, gives nothing, so the game's menu decides. RecompLauncher's
  `--smooth-motion` takes its place for that start.
- RecompLauncher's option is named Smooth motion (experimental), and its help and the in-game menu's
  description begin by saying that it is experimental, and say that at 120 a slower computer may slow
  the game while things move. The menu's description is shorter than before: the first one ran past
  the bottom of the menu's side panel, hiding the end of it and the choices (seen in a picture of the
  menu); now the text and its three choices fit.
- Letting a picture wait in the GPU's queue (`SATRECOMP_NO_REFRESH_WAIT=1`) stays a switch for tests.

Checked: the Windows launcher, with a test Data folder (`VOCT_DATA`) holding a stand-in game that
prints how it was started: `--play` gives the game nothing with no choice kept, and
`--features smooth_motion=0`, `1` or `2` with each kept; `--smooth-motion=menu` gives nothing whatever
is kept, `--smooth-motion=120` gives `2`, and a kept value past the end is taken as 120. The Linux
launcher, under WSL with a shell script for the game, gave the same. Each drew its Options page with the
choice that was kept (`--screenshot`; on Windows at 100% and 150%). Neither drop-down has been used by
hand.

### Left open

- **The 2D marks at 30.** The lock-on marks and the distance line lead the robot they point at by part
  of a picture. Moving them too would mean finding the main CPU's routine that places them and giving
  it a place part of the way. Recommendation: leave them; they are thin marks that keep up with the
  robot at every picture.
- **Split-screen versus at 30.** Lifts on versus's copy of the drawing routines, and the toolkit's floor
  for two sets of rotation parameters (one each half). Recommendation: only if players ask for it.
- **The frame of delay**, which every port's smooth motion has. Recommendation: say so, as the docs
  do, and leave it off by default.
- **120 on a slower computer.** In a hidden window on a 120 Hz screen, with other programs running,
  120 ran at about four fifths of the game's speed while things moved. In time with the screen each
  picture waits for a refresh of its own (8.3 ms), and a picture's three runs (12.7 ms here) do not fit
  in one; the work for two frames (about 22 ms) would fit in their four refreshes (33 ms). Shining the
  Holy Ark Recomp has the same. On the maintainer's screen it seemed okay, and they chose to offer 60
  and 120 as they are (above). If players find the game slowing at 120, the ways on: (b) let a picture
  wait in the GPU's queue, a refresh's delay more, so that a long frame borrows from a short one
  (`SATRECOMP_NO_REFRESH_WAIT=1` does this on Windows, for tests; it can be tried only in a window that
  is seen, as a hidden window does not wait); (c) make the third run of a picture a frame later, when
  its picture is shown, which needs the GPU to take a drawing late; its longest refresh would still
  hold two runs, about 9 ms here.
- **By eye:** a short try at 120 on a 120 Hz screen, which seemed okay; not yet played at length.

## Step 4: an FPS counter

There to build on: the toolkit's FPS counter on the Display page. FPS counts the pictures sent to the
screen, GAME the Saturn's frames, and NEW (GPU renderer only) the new pictures of the VDP1.

### Checked

In a hidden window, in a fight, at frame 300 from a save state: with the GPU renderer FPS 59.8, GAME
59.8 and NEW 29.9; with the software renderer FPS 59.8 and GAME 59.8 (NEW is the GPU renderer's
alone). All three read right for a game that runs at 60 frames and draws 30 pictures a second.

**Known issue:** the counter's panel, in the picture's top left corner, covers the round's timer.

## Step 5: custom soundtrack

All the game's music is CD audio, tracks 2 to 27, except the robot select's, which the sound chip plays
from data. `games/virtualon/src/soundtrack.cpp` names every track (`Game::songs`), so a player's file
named after a song plays in place of its track. Where each plays was found by logging the playing
track over both recordings. Every track was also played from the sound test, whose names are kept.
Six tracks are heard only in the sound test. There is no launcher option, as planned: the `soundtrack`
folder beside `settings.ini` is enough. [SOUNDTRACK.md](SOUNDTRACK.md) has the list and the checks.

## Step 6: the Twin Stick

Sega made the Twin Stick for this game: two levers, each with a trigger and a button. The question was
how the game supports it.

### Found

- **The game asks.** Its first screen, CONTROL DEVICE SELECT (shown when there is no save), asks each
  connected player for CONTROL PAD or TWIN STICK. The answer is kept at `0x0603A283` (a byte a player:
  0 for the pad, 5 for the Twin Stick) and in the save. The game can't tell the two apart otherwise: the
  Twin Stick reports itself as a pad (STN-50). The left lever is the d-pad, the right lever Y, B, X and
  Z, the triggers L and A, and the buttons R and C.
- **The game goes by the answer.** From a run of the setup's recording with TWIN STICK chosen, the
  same buttons in the first fight did different things. With the pad, Up and Y walked the robot
  forward while Y fired. With the Twin Stick, Up and Y (both levers forward) walked it at the enemy
  without firing, and Up alone (the left lever forward) turned it.
- **Port 2.** With a pad in each port, the first screen asks both players and waits for both. A Saturn
  with one pad asks player 1 alone. The game offers versus only with something in port 2.

### Made

- `games/virtualon/src/controls.cpp`. Port 2 is empty while nobody plays player 2
  (`Game::secondPortEmpty`). For a player whose answer was TWIN STICK, their gamepad is read as the
  Twin Stick (`Game::twinStick`): the left stick (or the d-pad) is the left lever, the right stick the
  right lever, the triggers the levers' triggers and the shoulder buttons their buttons. Nothing to
  set: the game's own question is the switch, and the pad's layout stays the default.
- In the toolkit, player 1's keyboard matches: the left lever on W, A, S, D with its trigger E and
  button Q, the right lever on I, J, K, L with its trigger U and button O, Return Start. Meanwhile
  player 1's own keys are not looked at, and those keys belong to the game (O and P are not the frame
  step and the pause then). Player 2's keys stay as chosen.
- `game.cfg`'s `combos = lr Guard`: the pad layout guards with L and R together (both triggers on a
  gamepad), and Guard puts that on one button, for a player who gives it one.

### Checked

The game's side, as above, by input recordings. Not checked: the gamepad and the keyboard layouts by
hand (no window takes real input in the tests), or a real Twin Stick.

## Step 7: mesh as transparency

The VDP1 can draw a polygon or sprite as mesh, on every other pixel: a checkerboard that a television
of the time blurred into transparency. This game uses it where it shows: the blast domes, the robots'
effects, and a see-through building in versus. So, as the plan said, it went into the toolkit for every
game, off by default, on the Display page (satrecomp `cc802b6`).

### Made

With Mesh as transparency on, and the GPU renderer, each mesh polygon or sprite is drawn whole at half
strength over what is behind it. The GPU's VDP1 framebuffers gain a second channel for the mesh. The
picture is put together once with each channel and the two are mixed half and half where the second is
set. The software renderer, and the framebuffer as the game reads it, are not touched.

### Checked

- On: the cyan blast dome, the robots' effects and the versus building are drawn half transparent.
- Off: pictures at seven points of the recordings, from the GPU renderer, are byte for byte the
  build's before the change. Mega Man 8 Recomp and Shining the Holy Ark Recomp give the same per-frame
  hashes as their own builds.
- Not checked: the Metal version of the two changed shaders. Their Metal text was made with an older
  SPIRV-Cross (2021.01) than the rest and has not been run on a Mac.

## Step 8: online versus (written up only)

The question: rollback netplay on the toolkit's machine, which runs the same for the same input, with
its save states and run-ahead. Is it feasible, and what would it take?

### What is there

- **The same input gives the same game.** Every check runs each recording twice and compares the state
  every frame. Run-ahead and in-between runs already save a state, run frames and load the state again,
  every frame, without the game noticing.
- **The cost of a frame run again.** In a fight from a save state, on this computer (an i9-12900K, no
  window, other builds running at the time): 1,200 frames took 6.2 to 6.7 s plainly and 20.8 to 21.2 s
  with two frames of run-ahead. So a frame takes about 5.5 ms, and each frame run again, with its save
  and load, about 6 ms. A state is 4.7 MB.
- **Versus is one Saturn's split screen.** Both players see the whole picture, each playing their half.
  Online, both would see the same, which needs no change to the game.
- **The game moves once a picture,** every other frame. A misguessed input may cost a frame run again,
  not a visible correction, more often than in a game that moves every frame.

### What it would take

1. **A network layer in the toolkit**: the two machines exchange each frame's input, and on a late or
   wrong guess, load the state of the last frame both agree on and run forward with the right input.
   GGPO (MIT licence) does exactly this and could be adapted.
2. **A frame budget.** At about 6 ms a frame run again, a frame of 16.7 ms has room for about two frames
   of rollback on a fast computer. Real rollback wants up to seven. So it would need input delay too
   (two or three frames), and a lighter run again: no pictures drawn for the frames run again, only
   the last.
3. **Sound** from the frames run again thrown away, as run-ahead does now.
4. **Connecting**: by address (both players open a port), or a relay. The launcher would need a page for
   it, and settings.ini a section.
5. **Checks no single person can make**: two computers, two people, real networks.

### Recommendation

Feasible, because the machine is deterministic and fast to save and load, but it is the largest of
the ideas here, most of it toolkit work that every port would share. Leave it out of 0.1.0. If wanted,
build it in the toolkit with GGPO's design (delay plus a short rollback), first between two windows on
one computer, then over a network.

## Step 9: training aids (written up only)

The game has no training mode. The toolkit has the parts for one (training aids that work only while a
session is on, the readout, cheats), and Fighting Vipers has them in upstream satrecomp. What would help
in this game:

- **Armour that doesn't run out**, for either robot, and **the timer stopped**: a few lines each where
  the game takes armour off and counts the time down. The robots' records are already known (step 1).
- **A dummy**: in versus, player 2's robot left still, or walking, dashing or jumping by a script, as
  Fighting Vipers' Dummy.
- **A damage readout**: what each hit took off, from the same armour that rumble reads.
- **The weapons' state**: when each is ready to fire again.

### Recommendation

Not for 0.1.0. The first two are cheats, cheap and safe (one session). The dummy and the readouts need
the game's input and weapon code read first, which has not been done. Do the cheats first if anything,
and only add a training mode if players ask for one.

## Step 10: slowdowns and bugs of the Saturn version (written up only)

### Found

- **No slowdown in the fights recorded.** Over all twelve arcade fights in the two recordings (every
  arcade stage), the second CPU starts a picture every other frame. Per stage, 0.1% to 3.3% of the
  pictures start a frame late, and the next starts a frame early: a small judder, but the rate stays
  30. The busiest drawing seen, in the fight with VR.Z-GRADT, has 630 polygons and lines, against
  room for 1,532 in the game's list. Versus runs other code and was not logged this way.
- **No bug of the game's own** was met over the two recordings. The black attract after a game
  (step 0) was the toolkit's, not the game's.

### Recommendation

Nothing to fix: there was no slowdown to remove and no bug met. A faster machine (the VDP1 or the second
CPU sped up) would only change the timing, and with it every recording, for no gain seen. If players
report slowdown in versus or a bug, look at it then.

## All of it, checked once more at the end

With every step in, on the toolkit's last commit for this game (`4276edb`):

- `python tools/dev.py check` passes for both recordings (21,400 and 59,000 frames), and `--stats` over
  the setup's recording counts 0 blocks interpreted.
- With every feature off, the pictures are byte for byte those of the build before any of them
  (`94c1f56`, toolkit `2d82b1d`): one every 200 frames over both recordings, from both renderers, 804
  pictures.
- Contact sheets from both renderers show every scene: the attract, the options and sound test, the
  ten arcade fights, the ending and the name entry, and versus.
- The game's save is read back by a new run, and F5 and F9 work in a hidden window.
- Mega Man 8 Recomp and Shining the Holy Ark Recomp, built against that toolkit commit, pass their
  checks with the per-frame hashes of their own builds.
- The packaged launchers: on Windows, `--prepare-content` set the game up in an empty RecompLauncher
  data folder (319 s, with other runs going) and `--play` started it with no window and no sound; on
  Ubuntu 22.04 under WSL, the Linux launcher's `--selftest` downloaded its tools and set the game up
  (379 s), and the game it built ran. That test found the Linux launcher looking for its files by
  Shining the Holy Ark Recomp's mark, now fixed and checked by `package.py`.

## Checks only the maintainer can make

None of these could be made in the tests, and nothing here claims them:

- the sound by ear, and a custom soundtrack's loops by ear;
- rumble on a real gamepad;
- a 120 Hz screen for the FPS counter, and smooth motion played at length (it has had a short try at
  120 on a 120 Hz screen, which seemed okay);
- a long play session;
- two people on two pads, in versus, with gamepads and with the keyboard;
- the Twin Stick layouts by hand, and a real Twin Stick;
- a Linux desktop (the Linux build was run under WSL);
- mesh as transparency on a Mac.

## Open questions

- **Smooth motion's 2D marks and split-screen versus** (step 3): left at 30. Recommendation: leave them
  unless players ask.
- **Online versus** (step 8): build rollback in the toolkit later, or not at all? Recommendation: not
  for 0.1.0.
- **RecompLauncher's `dumps` entry**: `recomplauncher.json` has none yet, because it is to be Redump's
  record of the data track, checked against Redump itself. Recommendation: check it before the entry
  goes to RecompLauncher's catalog.
- **RecompLauncher's catalog**: the repository and the v0.1.0 and v0.1.1 releases (each with its four
  files and the signed `appcast.xml`) are on GitHub, and the toolkit's branch `voct` is on
  desmou/satrecomp. The catalog entry waits for the maintainer, after the `dumps` entry above.
