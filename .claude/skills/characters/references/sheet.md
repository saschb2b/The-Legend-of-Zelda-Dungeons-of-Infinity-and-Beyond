# Character sheet and master

Two things that belong together: **one picture** from which everybody works, and **one file** from which everything is made. The sheet is rendered from the master by a script, so it never gets old.

## The neutral pose

- **A-pose:** arms 40 to 45 degrees below level, palms to the thighs, fingers apart, elbows and knees a little bent, legs a little apart, feet forward, head straight, mouth closed, eyes open. No temper, no weight on one leg.
- Why not a T: arms at rest hang down, and from an A they have half the way to go, so shoulder and armpit stay round. With the same weights Reallusion shows fuller shoulders from an A ([manual](https://manual.reallusion.com/Character-Creator-4/Content/ENU/4.0/05_Character/Skin-Rigging-Improvements.htm)). Straps and shoulders can only be judged with the arms down; a Japanese studio draws one view that way and checks the bare body in both ([CGWORLD, MUGENUP](https://cgworld.jp/article/202302-hs-mugenup.html)).
- A T only where recorded movement or a shared skeleton asks for it.
- A pose with character is **not** the neutral one. It stands beside it.

## What is on the sheet

| Row | Content |
| --- | --- |
| 1 Turnaround | Neutral pose, no perspective, one scale, one floor line: front, three quarters, side, back. Both sides if they differ. Fine lines run through all of them: crown, eyes, chin, shoulders, hips, knees |
| 2 The game's camera | Eight directions at true size, two of them three times as large |
| 3 Below the clothes | The bare body as clay, the head without hat and hair, a hand, a boot. Clothes are layers on it |
| 4 Gear | Each level of each thing by itself, then in its three states: in the hand, put away, not there |
| 5 Faces | Every feeling that the game shows ([list](face-life.md)), from the front and from the game's camera. What is felt on purpose is not the same on both sides |
| 6 Poses | At least four or five: rest, walk, start, hit and end of a blow, lifting, holding something up |
| Margin | Colours as chips with names, the same in grey, black shape, height beside somebody who is already in the game |

Front, back, profile and three quarters are the least, front and profile first, and lines across them so that the others match; the body first, then "dress the mannequin"; colours on a sheet of their own ([Robledo](https://www.clipstudio.net/how-to-draw/archives/164740)). Near views of things, expressions and colour variants belong to it ([Creative Bloq](https://www.creativebloq.com/how-to/character-sheets-15-top-tips-for-3d-modelling)). The sheet is what modeller, checker and client all measure against (MUGENUP, above).

## The master

1. **One source in the neutral pose.** Nothing is modelled into a pose: poses are numbers (angles for each joint), kept beside it.
2. **Separate, named parts:** body, face, hair, hat, each garment, each piece of gear, each level. What can be taken off is a part of its own, and the body goes on below it.
3. **Named places** instead of guesses: hand that strikes, other hand, forearm (shield), holder (weapon put away), head (light), above the head (what is carried). Each hangs on a bone and has a direction. A thing has its origin where it touches that place: a weapon in the middle of its grip.
4. **Colours are a table with names.** A dye or a level swaps rows of the table or whole parts, never the body.
5. **Does it fit a human skeleton?** Check that before the drawing is finished ([Sakura Rabbit for Unity](https://unity.com/blog/games/advanced-tips-for-character-art-production-in-unity)).
6. Keep every approved state. Names say who, what, which level: `taper_blade_3`.
7. Beside it one page of numbers: height, heads, triangles near and far, bones, matters, how far a blow reaches.

Valve gives artists for each hero of Dota 2 the same package: models of the bare hero, of each item and of what appears with a spell, textures, budgets, and the bones to which a weapon is bound ([requirements](https://www.dota2.com/workshop/requirements/Kunkka)).

## Checks

| Test | Question |
| --- | --- |
| Lines across row 1 | Does every view have the same heights? |
| Take each part off | Is there a body below, no hole? |
| Put each weapon in the hand by its place alone | Does it sit without being moved by hand? |
| Give the sheet to somebody else | Can they build or animate the figure without asking? |
