# This game: numbers, tools, limits

Everything here belongs to *Dungeons of Infinity and Beyond*. The other pages hold for any game.

## What the player sees

| | |
| --- | --- |
| Unit | 1 = one pixel of the original game. x to the figure's left, it looks to -y, z up |
| The game's camera | 56 degrees down, rows stretched by 1.206 |
| True size | 5 pixels for a unit in a picture of 1280x960: a figure of 22 units is about 100 pixels high. Show it three times as large beside it (15) |
| Other cameras | near front 24 pixels for a unit, behind 10 |
| Floors | grey stone, brown boards, grass, dark rooms with a lamp, beside lava |
| Light | the engine's own, in steps; no part of a figure throws a shadow on another part |
| Look | near-black outline (.34 units, .18 inside, thinner near), two or three tones, two quiet colours and one loud one |

## What a hero does here

Read from the game's own scripts (`game/scripts/__Link.gml`, `__LinkSprites.gml`, `__Items.gml`, `__Sword.gml`, `__Shield.gml`, `game/objects/oSword/Step_2.gml`). Numbers only; nothing is traced.

- **Left-handed.** Sword in the left hand, shield on the right arm. The rules count on it: while the sword is held out, the shield covers the right side only. An own hero is left-handed, too.
- **A blow goes from right to left** in front of the body (facing right it is mirrored). It begins where the right hip is, so that is where a blade hangs that is put away.
- Reach in front, from the middle of the hero to the tip: about 25 pixels with the first three swords, 28 with the last three (the tip runs on a circle of 17 around a point 8 before the hero). What one sees has to reach as far.
- Hands are empty most of the time. A sword is seen only in a blow, a poke, a spin, and while the button is held after a blow; then the hero walks with it held out.
- The shield is always on the arm once there is one, except while something is carried or held up, and in a shock.

| Action | Pictures, each second | What the hands do |
| --- | --- | --- |
| Stand, walk | 1; 8 at 25 | empty, shield on the arm |
| Blow | 14 at 60: less than a quarter of a second | blade from right to left |
| Held out: stand, walk | 1; 6 at 12 | blade forward on the left |
| Poke, spin | 3 at 16; 13 at 32 | blade forward; once around |
| Push | 3 to 6 at 8 | both flat in front |
| Pick up, carry, throw | 3 at 16; 6 at 12; 3 at 12 | thing over the head, on the hat |
| Bow, boomerang, rod, powder, hookshot | 4 at 32; 3 at 8; 4 at 16; 5 at 12; 1 | one thing each |
| Hold up a find | 1, with one hand or with two | over the head |
| Hit, shock, fall, die | 1; 4 at 12; 6 at 6; 3 at 12 | |
| Star, stairs | 8 at 32; 11 to 22 at 12 | |

| Gear | At the start | Levels |
| --- | --- | --- |
| Sword | Basic (or none, by choice) | Basic, Steel (breaks pots), Long (spin), Dragon (against shocks), Blood (more kinds of enemies), Master (beam) |
| Light of its blow | pale yellow | pale yellow, pale blue, blue, green, orange, gold |
| Shield | **none** | Wooden, one with a crest, Mirror, Golden; it can be lost again |
| Tunic | level 1 | four, by colour only |
| Gloves | none | Leather, Power, Super-Duper |
| Lamp | Candle | Candle, Oil Lamp |

## Proportions that were agreed

- About three heads high, the head seven to seven and a half units. Grown up, nobody under twenty. "Not big": more chibi, but badass women and cool men.
- Women: soft masses, sharp lines, slim neck, shoulders as wide as the head, waist, strong thighs, long legs for their size.
- Lower legs, boots, forearms and hands heavier than life. Weapon not longer than its bearer is high.
- `HERS` and `HIS` in `body.py`, faces in `faces.py`. A figure changes them with its own `BUILD`; nobody uses them as they are.

## Tools (in `engine/tools/models/hero`, Python of `.build/python-tools`)

| What for | Command |
| --- | --- |
| All sides on one sheet, with measures. **Before anybody sees a figure** | `python views.py OUT.png HERO stand` (and `swing`) |
| One view, large | `python show.py OUT.png HERO POSE above,front colour 30` |
| Some parts alone, quick | `python part_show.py OUT.png HERO POSE boot,sole,lace front,above 40` |
| **Feelings of a face side by side**; `was` is the one of the last commit, `light` shows the model that the game draws | `python face_show.py OUT.png HERO was,rest,glad front,game 40 [light]` |
| The head alone, with hat and hair or `bare` | `python head_show.py OUT.png HERO POSE above,front,profile 60` |
| **The face from all round, every 15 degrees**, above as it was made and below as the game draws it for each angle | `python around.py OUT.png HERO [EYES [MOUTH [DOWN [ANGLE…]]]]` |
| How a hat lies round the bald skull: height of its rim and room on each side | `python hat_fit.py HERO` |
| **Nose, lips, neck and sheath from the side, in numbers**: a peg, a mouth that is pushed in, a neck that leans back, air under a sheath | `python side_fit.py HERO [MOVE]` |
| Outline of a face by numbers, before building | `python outline.py OUT.png her` |
| Clay with real light, in Blender without a window | `statue.py`, then `clay.py` |
| Light model with its pictures (Blender, some minutes: in the line) | `python light.py HERO`; the groups are in `HERO_light.py` |
| Movements as strips, with the most stretched edge | `python strips.py OUT.png HERO walk,blow above`, `MOVE@aboveW` from another side; poses are in `HERO_moves.py` |
| The one file for the game, after every change of the two above | `python pack.py HERO`, writes `game/models/heroes/HERO.glb` and two pictures |
| Pictures for the menus, and the head on the map (16 x 16, set by hand) | `python menu.py HERO`, `python icon.py HERO` |
| **Who can choose the figure** | its files stand in `game/later.txt`: only the copy for tests has them, there with `--character 9`. In `game/additions.txt` they are for everybody |
| **What is wrong in any step of any movement**: something below the floor, both boots over it, a joint that jumps, a loop that does not come round | `python audit.py [MOVE…]`, a minute |
| **What shoulders, elbows and wrists do in every movement**, and which of it no arm does | `python joints.py [MOVE…]` ([skeleton](skeleton.md)) |
| How far a hand is from where the game draws a rod, a hookshot, a boomerang, a find | `python grips.py HERO`: under 4 pixels in each way, the thing follows the fist for the rest (`HeroFigure::off`) |
| The flat view without the game, with several ways to mark the eyes | `python flat.py OUT.png HERO stand+guard,walk 5 1` |
| **Every drawing that the game has of its hero, beside the new one** | `python acts.py play SCENE CHARACTER WAY [behind] [QUALITY]` for both, then `python acts.py sheet OUT.png HALF SCENE,SCENE` |
| Cut out of a scene of the real game | `python in_game.py OUT.png SCENE STEP,STEP HALF` |

How it is made: masses as distance functions that run into each other (`sculpt.py`), their surface as triangles with true normals; rings of faces around eyes and mouth; cloth as sheets (`cut.cloth`), hard things as lathes, tubes and slabs (`cut.py`); folds, seams and stitches laid onto the surface (`sewing.py`). Everything comes from scripts that anybody can run again. Nothing is generated or downloaded.

## Into this game

- Every new file of the game is listed in `game/additions.txt`, or the build stops.
- A tenth hero needs an entry in: `NovaCharacterNames`, the enum and `LinkCharacters` in `__LinkSprites.gml`, both lists in `NovaDraught.gml`, `NovaFigures.gml`, `NovaOwn.gml`, the menu's texts in every language. Its sheet stays that of the first hero for all that is counted.
- To see it: `BEYOND_HERO=NAME` in the same command as the scene, or `--character 9`.
- Commands of a scene that help (`--do "STEP COMMAND"`): `act Sword Left 5` holds one of the game's drawings still, `act` alone lets go. `edge holes 2` and `edge waters 2` put him before the third pit or water of his room and say which way to walk. `lift oItem_HeartPiece` lets him hold up a find, `spawn oPot 0 -18` with `face up` and the button A lifts a pot, `let oLink LinkHit 0 2 12 1` hits him. `trace` says in every step where the picture shows him, for cutting him out.
- The flat view (quality 0) draws the same body in the game's large pixels: `engine/view/flat_hero.cpp`, asked by `NovaOwn_DrawFlat`. His blade, shield and bow are in it, so the game leaves out its own (`NovaOwn_IsFlat`).
- A function of the engine that scripts call needs three places: the engine's table, a function of the same name in the scripts for the program without it, and the compiler's list `engine/compiler/library.txt`. Without the last one the scripts go on calling their own.
- How long each bone takes from one movement to the next stands in `kTrails`, what stays behind when he turns round in `kHangs` (`engine/view/hero_motion.cpp`), both by the bones' names: a new figure that uses the same names has it at once.
- The game's drawings say which moment it is (`engine/view/hero_motion.cpp`, `kPlans`): act, direction, picture. The movement's name stands beside it, also how a shield is held then and whether the blade is out.
- Blade by picture in a blow, in degrees from straight ahead to her right: 90, 67, 45, 22, 22, 0, 0, 0, 0, -22, -45, -67, -67, -67; mirrored to the right; it hits from the 3rd to the 10th. In a spin it starts left behind her and goes 45° clockwise with each picture. The check `view_hero` measures both, and the longest jump between two movements.
- Six blades and four shields are parts named `knife1` to `knife6`, `shield1` to `shield4` in the file; the game's own numbers choose. The last three blades reach three pixels further.

## Limits

- A figure has two bodies in one file: the full one with about 15,000 triangles, and a small one with about 2,300 for pictures up to 540 rows. The hero of a room is some 30 pixels high there, and nobody can tell them apart. Bones: 44 at most, Taper uses all of them: two for each shoulder, three for each hand, five for the plait, four for the coat.
- On the weakest chip Taper may cost 4 million steps more than the hero of before. She costs 1 with her small body. With the full one it was 2 to 5, and nearly all of that for corners, not for pixels.
- Bones go to the shader as dual quaternions, eight numbers each, and the sizes of two of them beside that, for her blade and the flame on her wick (`hero_body.cpp`, `turns`; `hero_shaders.h`). A corner hangs on three at most.
- Own characters only: no figure, costume, weapon, sign or pose of another game, film or book, and not the hero of the old one.
- Ears are round: the hero of the old game has pointed ones. Taper shows one, her other one lies under her long hair and is left out (`ears.py`, `FACES['taper']['ears']`).
- A new figure enters the game only when it is agreed.

## Who has which place for their things

| Figure | Place |
| --- | --- |
| Taper, lamplighter who grinds her own blades | The hat: its band is her wick, behind it her tapers. Her long knife hangs in a wooden sheath at her right hip, where a blow begins |

## What went wrong here

| What | The view that shows it | Mended by |
| --- | --- | --- |
| Lower face a wedge, "like a triangle", though right from the front | game's camera | Slices of the lower face broader and further back (`round` in `head.py`), face tilted up |
| Chin too far out | profile | Lowest slices set back |
| "Very static and cold" | game's camera (`game` in `show.VIEWS`: 37 degrees above her face) | Eyes turned outwards by 8 instead of 16 degrees (`turn_out`), front of the face flatter (`front`), inner brows up, eyes a fifth larger, the hat's shade above the brows (`veil`), blood in the cheeks (`flush`), a smile. Thirteen eyes for each side and eleven mouths (`FEELINGS`, `EYES`, `MOUTHS` in `faces.py`), chosen in `engine/view/hero_face.cpp` |
| "The smile looks too curvy, stretched" | large, and at true size | One deep arc over .24 of the head's width. Now .19, flat in the middle (`bend=3.2`), corners up; the nose a little higher (`nose_high`), so that it does not cover the lips |
| She turned round with a smile while she was dying | the whole death, `LinkHit` with 400 | The game turns its standing pictures there. `HeroMoment::dies` says so, and she has `swoon` for it |
| No glint in her eyes, though the master has one | light model, near | The small discs were wound backwards; everything that is laid on looks outwards |
| Eyes, mouth, nose only drawn | three quarters | Balls behind lids, lips and nose as form |
| Neck a tube, no shoulders | clay, front and side | One function for the neck of head and body, sloping muscle, collarbones, caps of the shoulders |
| Neck of a giraffe | front, whole figure | Head set down by .7 units |
| Hat rests on the hair | side | Band at .70 of the head, skull cut away above it |
| Brim hides an eye | game's camera | Burnt opening made wider there |
| Crown like an egg, then like a pot | game's camera, from behind | A drum with a flat top and one pressed crease around it |
| Scissors on the brim: two loose rings | game's camera, from behind | Gone. One kind of thing on the hat |
| Lamp on a rod, dangling | any | Gone. The lamp sits in the shield |
| Things at the belt like everybody | black shape | One place for each character |
| Shield louder than its flame | true size, grey | Quiet plates, dark ring round the light |
| Glove a lump with a hole | near | Three fingers, thumb across, grip that fills it |
| Boots like cushions | side, near | Sole with heel, welt, flat cap, narrow ankle with folds |
| One foot half a unit over the floor | measured | Hips lower, stance narrower |
| Struck with the back of the blade | game's camera, swing | The blade turned over: a blow here goes from right to left |
| Hand through the shield in the swing | front, swing | The shield keeps its distance from hand and elbow |
