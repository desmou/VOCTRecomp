# Smooth motion: not in this version

Part of [Virtual On: Cyber Troopers Recomp](../README.md).

The game draws its fights at 30 pictures a second, as it did on the Saturn, and this version keeps
it there. Smooth motion (pictures in between the game's own, for 60 or 120 a second) was measured and
tried once. Whether to go on is the maintainer's choice, and for now the recommendation is no. The
full account is in [ENHANCEMENTS.md](ENHANCEMENTS.md), step 3. This page is the short version.

## What was found

- **30 a second, everything included.** In a fight the VDP1 draws a new picture every other frame
  (180 in 360 frames). The FPS counter's NEW reads 29.9. The game's logic ticks once a picture: the
  robots' records change only every other frame, and nothing is scaled by the time that passed.
  Drawing every frame would make the game run at twice its speed.
- **Everything moves between two pictures.** Shining the Holy Ark Recomp's smooth motion moves only
  the camera in its in-between pictures, because the dungeons stand still. In a fight here, both
  robots, their shots and the camera that follows them all move every picture. An in-between picture
  that moved only the camera would make the robot the camera follows shake.
- **The game's 3D can give names.** The second CPU draws what the main CPU asks of it: a picture's
  start, then one request for each thing, with the thing's model and its matrix (the view of that
  thing, camera included). About 45 to 53 things are drawn a picture. Matching each to the picture
  before's by its model and how many times that model has been drawn so far finds a partner for about
  90 to 95 of every 100.

## The try

`games/virtualon/src/motion.cpp` is a test that does nothing unless `VOCT_MOTION_TEST` is set. It
draws every picture with each thing's matrix part of the way from its partner's in the picture
before. In the fight with VR.VIPER II, with the VDP2's layers hidden so the 3D could be compared on
its own:

- At 0 (each thing as the picture before had it), the robots and the blocks came out exactly as in the
  picture before. Part of the ground did not: a few scattered pixels, about a fifth to a half of what
  a real change of picture alters.
- At one half, the limbs, the sword and the blocks came out between the two pictures, as wanted.
- Something new in a picture, such as a hit's flash, has no partner, so it appeared whole.
- What the main CPU draws itself stayed where the newer picture has it: the lock-on circle and cross,
  the distance line, the red arrow and the gauges.
- With the test on, the game plays the same: work RAM after the fight differs only in what is drawn,
  the second CPU's stack and one word next to the matrix.

## What is left, if it goes on

1. **In-between runs.** The toolkit already makes these for Shining the Holy Ark (`Game::betweenRuns`):
   it runs the frames that made a picture again, with the game's sources setting things part of the
   way. Here every matched matrix would be set part of the way, as in the try. Cuts and screens
   without a fight would get none.
2. **The floor.** The floor is the VDP2's rotating screen, and the game changes it on frames of its
   own: on 50 of 114 frames with no new picture. In an in-between picture it would be where that
   frame has it, so it would step against the robots standing on it. The game's floor settings would
   have to be put part of the way too, in the game's sources or the toolkit.
3. **The 2D.** The lock-on marks and the distance line would lead the robot they point at by part of a
   picture, unless the game's routine that places them is also given a matched position.
4. **The checks.** As Shining the Holy Ark's: every picture in between compared with the test's at the
   same fraction, and none where nothing moved or the view cut.

## Why the recommendation is no, for now

- **A frame later.** Pictures in between show the newest picture a frame (1/60 s) later than without
  them. In a fast versus game, that delay is felt more than in a dungeon walk.
- **What still steps.** New shots and effects appear whole, and the 2D marks run ahead, until parts 2
  and 3 are done.
- **The cost.** It is close to Shining the Holy Ark's step 3: several sessions of work, of which the
  floor is new work in the toolkit.

The game plays as it was made at 30. If the maintainer wants it, the plan above is the way on.
