# Rumble

Part of [Virtual On: Cyber Troopers Recomp](../README.md).

The Saturn's pad had no motor, so the game never asks for this: it is added. High by default, for a
gamepad that can rumble; Rumble on the Controls tab of the launcher, of the menu that Esc opens (or
Start and Back together on a gamepad) or of RecompLauncher makes it Medium, Low or Off, and
`--features rumble=1` turns it off for one run.

It shakes only while a round is being fought:

| What happens | Rumble |
| --- | --- |
| The other robot destroyed (the round won) | Strong, 1.2 s |
| Your robot destroyed | Strong, 0.6 s |
| Your robot hit | Medium, 0.15 to 0.25 s: longer and stronger the more of its armour the hit took |
| Your shot hits | A tap of the small motor, 0.06 s, at most one every 0.1 s |

These are the lengths Mega Man 8 Recomp uses for a boss beaten, a life lost, Mega Man hurt and an
enemy destroyed. In the arcade mode only player 1's gamepad shakes. In versus each player's shakes for
their own robot.

## How it knows

Everything is read from the game's memory once a frame (`games/virtualon/src/rumble.cpp`; the
addresses are in `games/virtualon/src/virtualon.h`):

- **The robots' armour.** Every fighting program keeps pointers to the two robots' records at
  `0x0603A130`. A record holds its robot's armour and full armour. Only armour going down counts, so a
  round being set up shakes nothing.
- **A round is being fought** while the round's clock (`0x0603A1AA`) runs. In the last boss's fight
  that clock stands still, so the arcade mode's timer (`0x0604DC22`) counts too. Neither runs in the
  replay after a knock-out, between rounds, in the menus or in the attract's demo fight, so those
  shake nothing.
- **After a robot is destroyed** nothing more shakes until both robots are whole again, at the next
  round. A draw, both destroyed at once, shakes nothing.
- **Which program is in**, the arcade mode's or versus, is told by a hash of its code.
- **A saved state loaded** starts the watching again, so the armour it brings back is not taken for a
  hit. Frames run ahead (Run-ahead in the menu) are not watched.

## Checking it

`VOCT_RUMBLE_LOG=1` prints each moment as it comes, with the frame, the player and the robot's armour.
With Rumble off, it prints what would have shaken. `SATRECOMP_RUMBLE_LOG=1` prints what is asked of the
gamepad.

- Over the setup's recording (`games/virtualon/movies/attract_arcade_versus.txt`): the hits both ways
  in the two arcade fights, the win at the knock-out and nothing in its replay, the hits in versus on
  both pads, and nothing anywhere else.
- Over the second recording (`arcade_to_the_ending.txt`, all ten fights): 159 moments, every one
  while a stage's music played. Nine wins, one for each fight but VR.BELGDOR's (won on time, with
  nothing destroyed), the last at VR.Z-GRADT's end in the last boss's fight; 13 hits taken and 137
  taps for shots that hit.
- A versus fight of our own, from a save state, with player 2 firing at a player 1 who stands still:
  12 hits on player 1's pad and 12 taps on player 2's, then in the same frame player 1's robot
  destroyed (0.6 s on their pad) and the win (1.2 s on player 2's), and nothing after.

It has not yet been felt on a real gamepad.
