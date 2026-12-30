# What is still simpler than in the original (2026-12-30, playtest 14)
Every line of playtest 13's list (kept: `build/p14/objects-todo-pt13.md`) was worked through against the decomp. What is named there and not here is in the game now.
What is left are limits of size and speed as far as is known; the last round (30 December) still found things nobody had listed (shadows, fire bars, foam, the castle's gate), so there may be more. Everything the original's level lists place is there, but for the 17 kinds that only name
places where Mario arrives (`~/sm64sa1/objs/omitted.txt`; the places are used), and BetaFishSplashSpawner and InvisibleObjectsUnderBridge, which show nothing in the original either.

## How things look
- Creatures, people, trees and small things are pictures, made from the original's models: from up to 8 sides (9 for Mario's head), with one to a few poses each, where the original has models that move all the time.
  Models are: Mario, platforms, doors, boxes in the way, Whomps, Dorrie, cannons, the clock's works, the ships, the pieces of the title.
- A creature begins within 2500 units of Mario (the original: mostly 4000), 6 of them at once, 6 platforms or doors, 10 loose things, 12 things drawn. The farthest gives way to a nearer one.
- What is half seen through (boos, clouds, smoke, the vanish cap, bubbles) is drawn on every other or every fourth line, not mixed. Clouds have 7 or 8 puffs where the original has 20.
- Water is seen through as every other point, only while Mario swims (always with DETAIL on FANCY), else opaque; from below it is opaque. Its bottom has no textures and ends at 1200 units, but on FANCY.
- Shadows: Mario, and creatures and people that walk or are near their ground (Goomba, Bob-omb, King Bob-omb, Koopa, Boo, Bully, Chuckya, Heave-Ho, penguins, Bowser and others) within 1500 units, a dark disc. Not: trees, coins, stars, boxes, signs, things that fly high; in the original they are half seen through and follow the ground's slope.
- Fewer particles at once than in the original: 24 in all (12 of them for what Mario does himself). Of 40 bubbles 8, of a lava shell's 2 flames a step 1, of 5 to 18 droplets 2 or 3. Mr. I's marble is grey: the palette has no purple for it.
- With DETAIL on NORMAL or FAR about half as many particles, fish and bubbles again (the user asked for it, for speed); FANCY has them all.
- Small triangles far away (from 1500 to 2500 units on, by level) are left out of the lists for speed, so distant buildings can have gaps through which the sky is seen. Not so in both castle films and for the castle's gate. In all levels there is no room for the lists (about 20 KB free where megabytes are needed), and the castle grounds alone went from 24.0 to 21.4 pictures a second with it.
- Poison gas is mist without textures of its own. Fog of distance is not drawn.
- Textures end by distance (walls 2000, ground 4000 units at most; README, "Speed"); FANCY has them everywhere.

## How things behave
- What a creature does by the distance to its home or to Mario is counted in whole units, and beyond 4000 as 4000.
- Creatures that are farther away than 2500 units stand still in time, but for those that travel (the ray, Dorrie, the racers, Klepto).
- When Mario goes through a door the camera comes to 225 units behind him, the original's to 150: nearer than 200 he cannot be drawn.
- A pad is all or nothing: aiming a cannon starts slowly and gets faster instead.
- Where a wall is between Mario and the camera, the camera may stay behind it and he is hidden (as since playtest 9; the cure takes 13 areas over the speed limit).
- Two things that cross are painted one before the other, not cut where they meet: there is no depth for each point.

## Sound
- 8 voices for the music, the original has 16 and more; effects take three of them while they sound. Notes above that are left out (most: Big Boo's Haunt, the slide, the Bowser courses).
- Samples are packed and brought to lower rates; the hum of a star near by and two instruments are duller for room.
- The switches' ticking is one tick, repeated at the original's two speeds.

## Title and films
- Mario's head has 699 triangles (the original: 1213) and moves in 8 added patterns; pulling his face works with the hand and the pad.
- Peach in the letter, the opening and the ending, and Mario in the mirror are pictures from their models, not the models.

Never tried on a real console or flash cartridge, only in the Mesen-based emulator.

## Found by the user, 2026-12-30 (chain chomp's hill), fixed
- Every picture whose lowest point is not at the thing's place (`low` in tools/cutouts.py: chain chomp, stars, boos, amps, bullets, sharks, eels, 1-ups, moles, pokeys, snowballs ...) was drawn too high or too low by that much: only its place in the drawing order had been corrected. The chomp hung 288 units in the air.
- The chain chomp's post was hidden by the ground after two pounds, and Mario with it when he was behind it. What is in the ground is now left out and the rest drawn after the ground. It goes down in two steps, 45 and 20, 190 at most, as in the original. test/obj/post.keys
- The same could happen to the logs and sinking platforms in the lava, floating planks and sliding snow, while more than half of them was below the ground.
- The chomp's chain: four links that fall, are dragged and stretched, as in the original; it was three balls on a straight line.
- Lakitu's cloud was half as large as in the original.
