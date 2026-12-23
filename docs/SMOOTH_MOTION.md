# Smooth motion: 60 and 120 pictures a second

Part of [Virtual On: Cyber Troopers Recomp](../README.md).

Experimental, and off unless asked for. The game draws its fights at 30 pictures a second, as it did
on the Saturn. Choose Frame rate's 60 fps on the Display tab of the launcher, of the menu that Esc
opens or of RecompLauncher, or start the game with `--features smooth_motion=1`. The game then draws
a picture between each two of its own, so the robots, their shots, the camera and the floor move 60
times a second. `smooth_motion=2` (120 fps) draws three in between, for 120 a second on a screen of
120 Hz or more:

```sh
python tools/dev.py run -- --features smooth_motion=2
```

To see it working, turn on the FPS counter on the Interface tab (or add `fps_counter=1` to the
features). NEW, the third of its rates, counts the pictures that were new: 30 a second in a fight with
smooth motion off, 60 or 120 with it.

## How it works

Nothing is guessed from the pictures, as a television's motion smoothing does. The game draws the
pictures in between itself, and runs exactly as before.

- **Why the game makes 30.** The game moves the robots, their shots and the camera once a picture, and
  nothing is scaled by the time that passed. A picture every frame would make the fight go at twice its
  speed, so the extra pictures have to be made by the port.
- **Pictures in between, drawn by the game.** The second CPU draws what the main CPU asks of it: each
  thing in the picture (a part of a robot, a shot, a block of the arena) with its model and its
  matrix, which says where the thing is and how it is turned, as the camera sees it. After a frame in
  which the VDP1 drew a new picture, the port runs the frame that made it again, from a copy of the
  machine and with the same buttons. In that run, `games/virtualon/src/motion.cpp` puts each thing's
  matrix part of the way from the same thing's in the picture before: its place along a straight line,
  its turn along the shortest arc. The port keeps what the VDP1 then draws and puts the machine back.
  So the polygons, their order, the perspective and what comes into view are all the game's own.
- **Which thing is which.** The things the game drew are kept from one picture to the next. A thing in
  the new picture is paired with the nearest thing of the same model in the picture before, as long as
  it is no further from it than half its distance from the camera; the nearest pairs are taken first.
  Something new, such as a shot just fired, a hit's flash or the pieces of a robot destroyed, has no
  partner. It is drawn where the new picture has it, as on the Saturn.
- **The floor** is the VDP2's rotating screen. The game changes it with the swap that shows a new
  picture, so the floor that goes with each picture is known. In a picture in between, each line of
  the floor is drawn that much of the way from where it was in the picture before. This part is in the
  toolkit (`Game::betweenFloor`).
- **Only where things moved on.** A picture gets pictures in between when at least half its things
  have a partner in the picture before, something moved, and the middle one of them moved less than
  45% of its distance from the camera. At a cut, such as a stage's start, the attract's scenes or the
  camera put elsewhere, most things find no partner, and the game's own pictures are shown.
- **Showing them.** The newest picture is shown a frame (1/60 s) later than without it, as in Shining
  the Holy Ark Recomp's and Mega Man 8 Recomp's smooth motion. At 60, a picture's first frame shows the
  one half way and its second shows the picture. At 120 each frame shows two: a quarter and half way,
  then three quarters and the picture. On a screen of that rate the pictures keep time with the
  screen, and the runs for a picture are made after the frame's first picture has gone up, so that
  their work and the frame's own fall in different refreshes.

`VOCT_MOTION_LOG=file` writes, for each picture, how many things it had, how many were paired and how
far they moved, and with the feature on, what each picture got: "moved" (pictures in between), or why
not.

## What was measured

Pictures were written to files every frame, and the machine was compared frame by frame with the same
run without the feature. Except for the window's timing at the end, these were runs with no window.

- **The game runs as before.** Over both input recordings (21,400 and 59,000 frames) at 120, the
  machine is the same as without the feature in every frame. With it off, every picture is byte for
  byte what version 0.1.0 draws: 804 pictures, both recordings, both renderers.
- **Both recordings at 120.** Of the 33,420 pictures the game drew, 23,742 got pictures in between.
  The rest got none: 8,612 with no 3D of the fights' drawing to go by (the title, the movie, the menus
  and split-screen versus), 865 where nothing moved, such as the name entry, and 201 at the starts of
  scenes and stages, where most things had no partner or the picture before was from before the
  black.
- **A fight, frame by frame.** In the first fight (VR.TEMJIN) at 120, over 450 frames, 223 pictures got
  pictures in between. Every picture shown differs from the one before it: the robots, the blocks of
  the arena and the floor move on in each.
- **At a cut** the new scene is shown whole: in the attract's demo fight, the first picture after the
  black is the game's own, and pictures in between start with the next. At each stage's start the
  picture before is from before the black, more than 4 frames back, and the first picture gets none.
- **The cost**, with no window and other programs running (an i9-12900K): 700 frames of the first
  fight took 3.3 s with it off and 8.2 s at 120. A picture's three runs take about 12.7 ms, of which
  about 1 ms is keeping the machine and putting it back; at 60 its one run takes about 5 ms.
- **In a window** (hidden, on a 120 Hz screen): at 60 the game kept its full speed, with the FPS
  counter's FPS, GAME and NEW all at 59.8. At 120 every picture that went up was new (FPS and NEW
  about 96), but the game ran at 77% to 81% of its speed while the fight moved (GAME 46 to 48). See
  below.

## What it does not do, and what is not known

- **The lock-on marks, the distance line and the gauges move at 30.** The main CPU draws them in 2D at
  the new picture's places, so in a picture in between they are where the new picture has them, a
  little ahead of the robot they point at while it moves across the picture.
- **What the game shows every other picture still flickers**, as on the Saturn. A dash's flare is drawn
  in one picture and not the next, and while it lasts the game draws two pictures in two frames, then
  none for two. A picture with the flare has more things than its partners can account for, and is
  shown as the game drew it; one without gets a picture in between.
- **The ending's tunnel and the planet behind the credits change at the game's rate.** They are
  pictures on the VDP2's layers, not 3D. The few 3D pieces in front of them (a streak of light, the
  debris) move with smooth motion.
- **Split-screen versus keeps its 30.** Versus has its own copy of the drawing code, and each half of
  the picture has a floor of its own, which the toolkit does not yet put part of the way. So versus is
  drawn as on the Saturn, with smooth motion on or off.
- What is seen is a frame (1/60 s) later than without it. In a fast fight that may be felt.
- **At 120 a slower computer may slow the game** while things move. In time with the screen, each
  picture waits for a refresh of its own (8.3 ms), and a picture's three runs take longer than one
  refresh on the computer it was measured on, with other programs running: in a hidden window on a
  120 Hz screen the game ran at about four fifths of its speed while the fight moved. On the
  maintainer's 120 Hz screen it seemed okay. If the FPS counter's GAME reads well under 60 in a fight,
  60 keeps the game's full speed. Shining the Holy Ark Recomp has the same.
- Not with run-ahead, not while going a frame at a time or at another speed, and not while the menu
  is on the picture. It needs the graphics card's picture (`--video gpu`, the default in a window).
- **By eye:** the maintainer has tried it at 120 on a 120 Hz screen, and it seemed okay; it has not
  yet been played at length. Everything else above was measured in pictures written to files and in a
  hidden window.
