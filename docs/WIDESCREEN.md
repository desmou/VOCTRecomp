# Widescreen

> **Experimental.** Widescreen is not finished. The game was made for a 4:3 picture, and a few things
> in a wide one are not where they would be if it had been made for one: see
> [Known issues](#known-issues). The launcher and the game's menu mark the option "experimental".
> With it off the game is drawn as on the Saturn.

Part of [Virtual On: Cyber Troopers Recomp](../README.md). Off unless asked for: Widescreen on the
launcher's Options page, Aspect ratio in RecompLauncher's settings, Widescreen on the Display page of
the menu that Esc opens, or `--widescreen` when the game is started by hand. It needs the graphics
card's renderer (the default). The fights then fill a 16:9 picture, with more of the arena at both
sides and the gauges at the edges of the screen.

## How

A fight is 3D that the game's second CPU builds as the VDP1's polygons over the whole picture, with
the floor (the VDP2's rotating screen) and the sky (two scroll screens) behind it. The toolkit draws
all of these as wide as the picture is. `games/virtualon/src/widescreen.cpp` adds the rest:

- **The arena at the sides.** The game's 3D leaves out every polygon with no corner inside the 4:3
  picture: in 51 drawings taken through a fight, of 20,194 polygons, none was wholly beyond the
  picture's sides. With a wide picture, the routine that decides it (`virtualon.h`, Drawing) is
  replaced by one that asks the same of the wide picture, so the buildings and walls at the sides
  are drawn, not only those that also reach into the middle. It is keyed by its address, its size and
  a hash of its code, so a disc that differs there runs its own code.
- **Versus.** The versus program has its own copy of that routine, for each player's half of the
  picture, and it is widened the same way: each player's view runs on at its outer side, with what
  is there drawn. The line between the two halves still keeps each player's polygons in their own
  half.
- **The gauges at the edges.** The gauges are two of the VDP2's scroll screens over the fight: one
  has the writing and the armour bars, the other the boxes and lines under them. Three bands of their
  rows are moved to the wide picture's edges, as far from them as they were from the 4:3 picture's:
  - at the top, the timer to the left edge, and PLAYER and ENEMY with their armour bars to the
    right;
  - the weapons: the left weapon's name and bar (with CHARGING and its red cross) to the left edge,
    the right weapon's to the right; the centre weapon's stays under the robot;
  - at the bottom, TOTAL to the right edge.

  What stays in the middle: the distance to the other robot (a line joins it to that robot), the
  cross at the centre, and what the game writes over the fight (READY, HIT!!, REPLAY, PERFECT,
  YOU WIN). The gauges move only in the arcade mode's fights, while the floor is shown and the
  gauges' second screen is not scrolled: the static before each stage is that screen scrolled about
  at random, and split it would show gaps.
- **Screens without the 3D floor are shown in 4:3**, with black at the sides: the title, the menus,
  the options, the opening movie, NEXT ENEMY, BEST PILOTS, NOW LOADING, the versus machine select,
  the credits, the name entry and GAME OVER.

The fights go as they do at 4:3. What the game works out is the same; only what is drawn differs.
After a fight drawn wide and the same fight drawn at 4:3, work RAM differs only in the lists of what
to draw. The busiest drawing seen, in the fight with Z-GRADT, has 630 polygons and lines against 611
at 4:3; the game's list has room for 1,532.

With a 4:3 picture none of this does anything: over both recordings, every frame is the same as
without these sources.

## Seen so far

In runs with no window, at 16:9 (796 by 448), with a picture every 200, 300 or 600 frames, and every
frame over the static before a stage:

- The arcade fights in the setup's recording, and fights from the second recording, among them the
  space stages and the last fight, with Z-GRADT. The arena fills the picture. Buildings at the sides
  that the 4:3 test left out are drawn whole, and the timers read the same as at 4:3 in every picture
  compared.
- The gauges: the timer at the left edge, PLAYER and ENEMY at the right, the left and right weapons at
  the edges, TOTAL at the bottom right. READY, HIT!!, REPLAY, PERFECT and YOU WIN are whole, in the
  middle.
- The arcade machine select, the robots' entrances, the how-to demo and the attract's demo fight fill
  the picture.
- Versus (the setup's recording, two players side by side): each player's view runs on at its outer
  side, with the scenery there drawn, and nothing crosses the line between them.
- The ending: the last fight is wide; the credits, the name entry, GAME OVER and the SEGA logo keep to
  4:3.
- The title, the menus, the options, the sound test, NEXT ENEMY, BEST PILOTS, the versus machine
  select, NOW LOADING and the opening movie keep to 4:3.

## Known issues

- **The arrow towards an opponent off the picture** (red, drawn with the 3D) stays at the 4:3
  picture's sides, inside the wide picture, and can point at an opponent the wide picture already
  shows.
- **The timer goes to the left edge** with the strip of gauges it starts, rather than staying in the
  middle: on the Saturn it is in the top left corner, the first of the strip.
- **Versus keeps its gauges** in each player's half, where the game puts them.
- **The other versus program** on the disc, VOVS.BIN, has not been seen running: the culling is
  widened only in the one that was, VOVSQ.BIN.
- Not seen: every arena with every robot, a long session, and the game played by hand.
