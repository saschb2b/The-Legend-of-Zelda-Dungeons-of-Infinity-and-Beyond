# From the finished figure into the game

For whoever has a figure that people like and now wants it to be played. Each step has one command, one picture that proves it, and what went wrong at that step the first time. Numbers and names of this game: [this-game.md](this-game.md).

**The rule above the others: one thin line first.** Take *one* standing, *one* walking and *one* striking through all the steps into the running game before anybody makes the fourth movement. Every step has a surprise, and a surprise with three movements costs an hour, with thirty a week.

## The steps

| Step | What comes out | The picture that proves it |
| --- | --- | --- |
| 1 Freeze the master | neutral pose, everything a part of its own with a name, weapon in its sheath | sheet or `views.py`; whoever will play it has said yes |
| 2 Groups | a list: which parts become one closed skin, which stay plain, how many triangles each gets | none, but every part of the master is in exactly one group |
| 3 Light model | few triangles in one closed skin for each group, unwrapped | light model and master side by side, true size and three times as large |
| 4 Its picture | colour, shade of its own forms, direction of the surface, metal, baked from the master | the same pair again; it must be hard to say which is which |
| 4b Small skin | the light model once more with a quarter of its triangles, on the same pictures, for small screens | both side by side in the size of the small screen, and large: what breaks first there? |
| 5 Bones | joints at the places where the master bends; at rest no bone is turned | the light model bent into the master's poses, beside the master |
| 6 Weights | at most three bones for a corner | the deepest bend: knee, elbow, raised arm, the strike |
| 7 Movements | poses at moments, everything between them worked out | rows of pictures, from the game's camera, towards and away |
| 8 One file | body, bones, movements, pictures | opened in Blender, and read by the game without a complaint |
| 9 In the game | the game's own state chooses the movement | the real room, real buttons, all four directions |
| 10 All states, all gear | the list from [game-states](game-states.md), each with a movement | a table with a picture for each line; none falls back to standing |
| 11 Proof | rules unchanged, cost measured, who does not choose it pays nothing | the numbers, before and after |

## What caught us, and the rule that came out of it

| Step | What happened | The view that showed it | Rule |
| --- | --- | --- | --- |
| 1 | The pose that everybody liked was the one with the weapon in the hand. The game hardly ever shows that | the list of states | Finish the figure in its most frequent state |
| 1 | In the strike the hat hid one eye, and the sheath stood behind the head like a horn | strike, from the camera | Count free eyes with rays from the camera for every key pose, do not guess. Things worn may move in a pose |
| 1 | The back of the blade came first | strike, frame by frame | Draw the direction of the blow on the picture and look which edge lies on it |
| 2 | A plait was cut from the hair at a height so that it could have bones. No closed skin can be made of an open piece: it vanished | light model, back | Never cut a part. One skin, and the weights say where it bends |
| 2 | Two shields came out as an empty ring: their faces are surfaces that the master makes last, and nobody had asked for them | the count of triangles, then the strip | Finish the master before anything is taken from it, also when only one thing of it is built |
| 3 | A brown sheath came out nearly black: its faces looked inwards | light model beside the master | Turn all faces outwards before anything is baked, and turn baked directions to the side of the light model |
| 3 | Hair over the temple and a white lock were gone, specks on her cheek | light model beside the master, close | The hat had cut the hair open, and a skin around something open is none. Close such holes first, and list the parts of the master that no group has |
| 4 | Scruffy marks at the throat, as if she were unwashed | three times as large, then the picture alone | Between chin and breast it is just as open to the sky as where one tone changes into the next, so every small error became a mark. Give such places one clean shade by hand: the chin's on the neck, the hat's on the brow. It also parts the face from the body |
| 4 | Drawn collarbones became scratches there | three times as large | No drawn line narrower than two pixels of the picture that it is baked into (here .12 of a pixel of the game). They were taken out: a calm place is worth more |
| 4 | A flat mark (a flame on a badge) was missing | three times as large | Flat things may look either way. Marks belong into the picture, not into the form |
| 4 | Shade was worked out again for each part, minutes instead of seconds | the clock | Work it out once for the whole and keep it |
| 4 | Dark patches on bare skin: in the neutral pose that place lies in shade, in the movement it does not | the arm in the strike | Bake only the shade that stays in every pose (folds, under the hat, between fingers), and never the darkest step on skin |
| 5 | The hand of a bent arm hung on the hips | light model, rest pose | Distances to bones are measured to the bent limb, not to the straight line between its ends |
| 5 | 33 bones, and the engine has room for 32 | counting before building | A thing that always goes with a hand needs no bone of its own. Keep bones for what is aimed, pulled or blown by the wind |
| 5 | "Her shoulder and arm joints seem stiff": the arms hung on the ribs, elbows locked, upper arms were wrung by up to half a turn even while she stood | her upper body alone and large, before and now side by side; the numbers of `joints.py` | Collarbone and cap from the start, the elbow's axis from the arm itself ([skeleton](skeleton.md)). Cheaper now than after fifty movements |
| 7 | Her hand was at her chest one picture after it had been over her head | `joints.py`: 6 pixels in a step | A word ("on the chest", "on the grip") and a number cannot be blended. Work out both in every picture |
| 9 | Each change between movements had a jolt, though the poses fitted | a run that ends, picture by picture: how much faster or slower the elbow gets | The difference needs the speed of before, too |
| 5 | Fists in all 51 movements | all movements in one sheet | Hands are built open and relaxed ([arms and hands](arms-hands.md)) |
| 7 | Plait, boots, sheath or knees went into the floor in 46 of 51 movements, and nobody had seen it in fifty films | `audit.py` walks through every step and names it | What hangs lies down where it meets the floor, a boot is lifted so that toe and heel stay on it, a knee turns up. Once for all movements, not in each pose |
| 7 | The knee snapped once in every step of the run | `audit.py`: a joint that moves 2.9 pixels in a step | The foot had passed too near the hip. No less than 45 degrees in the knee |
| 7 | From kneeling to sitting the thighs turned inside out | the steps between, from the side | Feet do not pass below the hips. She tips, and they come out at her sides: a pose between two poses |
| 6 | A long thin triangle across the back: three corners of the plait's end hung on the head | walking, away | Look for the longest edge after bending; more than twice as long as at rest is a fault |
| 7 | A blade built where it is held did not fit its sheath | light model, rest pose | Things that change their place are built where they are at rest, then the bones carry them |
| 7 | In one direction the game shows its hero mirrored, so its blow goes the other way round | the game's own drawings, all four directions | Look at each direction by itself. A mirrored picture needs a movement of its own, or a left-handed figure changes hands |
| 8 | Her movements took two megabytes | the size of the file | A slow movement needs few moments. Leave out as many as keep every joint within a twentieth of a pixel: 2,123 became 1,444 |
| 8 | A loop of ten seconds with one quick step in it kept all of its 577 moments, because they had to be evenly apart | the size of the file | Moments at any distance: add one where the straight line is furthest off, until nothing is off any more. 577 became 81 |
| 11 | Each new habit would have needed new lines in the engine | counting what a habit touches | The engine takes every movement whose name begins with `habit_`, and the face for it stands in the file beside it (`faces`: from which moment on, right eye, left eye, mouth). A new one is a function and a line in the list of movements |
| 11 | A simpler shader was planned to make her cheaper. Her pixels cost next to nothing, her corners nearly everything | the measure, once with fewer corners and once with fewer pixels | Ask the measure what costs before you make anything simpler |
| 11 | A check compared her standing with her standing 200 steps later and failed when the loop got longer | the checks | Compare two figures at the same moment of the loop, one that did it and one that did not |
| 8 | The build stopped: files of the game have to be on its list of additions | the build | Note where the project lists its files before the first export |
| 9 | "Facing right" and "turned to the right" had different signs | first picture in the game | Test with one picture for each direction before anything else |
| 9 | Page, cells and shaders had fixed sizes in eight files | compiler | Look first who reads the picture of a figure, then change the size in one place |
| 7 | A turning blow went round the wrong way | a strip with the direction of the game's blade written beside each picture | Every movement that turns is checked against the game's own directions, in degrees, before it is polished |
| 7 | Short arms do not reach over a wide hat, so nothing can be carried there with straight arms | lift and carry, from the game's camera | Know the reach before the poses. Loads rest on the crown with a hand at each side of the brim, finds are held up in front of her with the head tipped back |
| 7 | Hurt, shocked or glad, the hat hid the face | those three, from the game's camera | Whenever a feeling is shown the face is free: tip the head back |
| 7 | A shield held upright is a thin line from the game's camera | guard, from above, all four directions | What is to be seen from above leans back halfway to the camera |
| 7 | Her fist came through the leaning shield | the same, close up | Lean the forearm, not the shield on it: the back of the hand looks where the shield looks |
| 8 | A thing made of open parts (hoops, boards) came out with no triangles at all | the count for each group | Closed parts can stay as they are, open ones get a skin around them. Read the counts before looking at pictures |
| 9 | From the side the hat hid the whole face, in every step of the walk | the real run, all four directions in one sheet | Seen from above, the head turns a part of the way to who plays and the brim lifts 18° there. Each movement says how much of that it allows (none in a spin, a fall or death). It was half the way, and she ran to the right with her eyes on the player. Now a hero's file says it for each side: about 20° in a run, 30° when she stands, a little more where brim and hair hang lower (`SHARES`). First mend the hat, then see how little is left to do |
| 9 | Thin black lines stood beside her while she struck | the real blow, picture by picture | What is drawn in a part of a surface is cleared as a whole first: lines are found by looking at the neighbours, and old depths lay there |
| 9 | The picture showed the old hero, because the choice was not handed on to the program | the first look at each scene | Make sure who is on the picture before judging it |
| 10 | Lists with one entry for each hero would have ended the game with a new one | reading, before the first start | Look for every list by hero first: names, pictures, menus, title, saves, drinks |
| 9 | The view tips her head so that the player sees her face. Her hands held the hat, stayed where the movement had them, and hung two pixels below it | carrying, walking to the side, the game's camera | What holds a part that the view moves goes with it. The movement says `holds`, and both arms turn around their shoulders as far as the hands have to go (`HeroFigure::holding`) |
| 10 | A shield was planned as a part of each movement: twice as many movements | the list of gear | What is worn is a layer: movements are made without it, and only the arm that carries it is taken from a second pose |
| 10 | Six blades: six forms, or one? | the reach that the game counts | One form with six pictures. If one has to reach further, its bone grows while it is in the hand, and it still fits its sheath |
| 10 | Today's bow, lamp and flame are drawings that belong to the old hero's hands | a list of all that he holds | Each has its place on her: the bow in the bare hand, the flame at the end of the hat's wick. The game says when |
| 10 | With two players both would have become her | reading how a party is drawn | Ask who is who for each player, not once for the picture |
| 9 | From behind, close up, her fine lines had steps | the same drawings with the eye behind her, enlarged | Work out how many samples she needs from her size in the picture, not from the size of the picture. Change it in a few large steps, or surfaces are made anew with every step of the eye |
| 9 | Dotted black remains beside her at one edge | an enlarged picture, right after she had become narrower | On a shared page the old picture stays where the new one does not reach: paint a little more than the cell |
| 7 | Dead, she lay with the hat towards us, so nobody saw who had fallen | dead, from above | She falls across the picture, her face to the viewer |
| 9 | The blade was gone from her hand in the step in which the blow ended, and everything she did looked cut off | the blow at true speed, then a strip from the button to standing still | The game's movements end where its rules end. A hero gets movements of its own for before and after (`NAME_first`, `NAME_after`), played by the clock while the game only stands, and dropped as soon as it does anything else ([motion](motion.md), "An action has phases") |
| 10 | She died with a smile | the whole death from the last blow on, not only its own drawings | Some states borrow the drawings of others. Watch each one from its first to its last step in the game, and write down which drawings it uses |
| 7 | A pose mixed out of two could not be drawn: one said "the hand is on the sheath" in a word, the other one in numbers | the first strip | Turn words into numbers before two poses are mixed |
| 10 | The old hero flashes as a skeleton in a shock, she only shook | all drawings beside each other | Go through what a state does with *colour*, too: flashing, blinking, dimming, gold, curses |
| 10 | Her pictures for the menus cost everybody 8 MB, and the sheet was 5,200 pixels wide, more than weak chips take | reading how the game keeps its pictures, just before she went in | What only some players see is read when it is first looked at. No side over 4,096. Weigh a new figure for somebody who does *not* choose it |
| 13 | She was to go in "switched off", but the menu counted ten heroes and showed her as the tenth | every place that counts the heroes | One switch, and it is whether her files are there. Until she is whole only the copy for tests has them ([this-game](this-game.md)) |
| 10 | In the flat view, and on devices that only have that, the old hero came back | the list of views | The model draws her there as well: a few samples for each large pixel, the colour that most of them have, a line of one pixel around. No sheet of pictures, and all she wears is right at once |
| 8 | Held up, the find floated before the hat and the hand was at the belt: the hand was high, but far before her, and from above that is low in the picture | holding up, from the game's camera | Reckon where a hand is *seen* (height times .67, minus how far before her), then place it under the thing |
| 10 | A new function of the engine was never asked | the first picture of the flat view | Everything that scripts call is on the compiler's list, too |
| 8 | Places for a test were given in the whole floor, and the command took them in the room: she stood in a wall and nothing happened | the whole picture, not the cut-out | Let the tool look for a place that fits (`edge`), and look at the whole picture once before cutting her out |
| 10 | When she died she was gone: another object draws the hero then | a death in the real game | Ask who else draws the hero: death, a stair between floors, a shop, the title, the end. Each of them has to find the new one |
| 10 | Rod, hookshot and boomerang hung beside her hand. The game draws them where *its* hero has his, and that is elsewhere for each way | every item, four directions, with a ruler on the picture | Read the game's grips off with the ruler, give each direction its own hand (`grips.py` says how far it is off), and let the thing follow the fist for what is left |
| 7 | Her arm had already thrown while the boomerang still hung behind her | the throw, picture by picture | Look up in which picture a thing leaves the hand. Until then she winds up |
| 10 | The shield on her forearm covered the bow | the bow, from the side | Whoever needs both hands puts the shield away |
| 10 | In the doorway of a stair she walked on the spot in front of it | the stair, from above | What hides the old hero is a part of his drawings. Take his way and the edge that cuts him from there, as numbers |
| 10 | Between two floors she walked sideways to the stair | the spiral stair, both ways | A scene with a camera of its own needs its own line in the list of states |
| 10 | In the flat view the face was a brown spot: a large pixel takes the colour that most of it has, and an eye is never most of it | the flat view, enlarged | Eyes are marked, not found: the file says where they are, and each gets two dark pixels and two light ones (`flat.py` tries it without the game) |
| 10 | She had been chosen, and on the title's road the old hero still walked into the forest | the whole way from the menu into the first room, as a player goes it | The title draws the hero with a view of its own. Begin the last check in the menu, never in a room |
| 10 | Four coats and three gloves would have been twelve skins | the list of gear | Mark in the picture which cloth a dot belongs to (two bits are enough) and let the program dye it. Folds and shade stay the same |
| 10 | A find stayed beside her fist when the eye went around her | holding up, seen from the south | What is laid on a hand is laid along the eye's way, not along the picture's |
| 9 | In the game her blade came out below its sheath, in our own pictures it fitted | the first picture from the game after the change | The shader had room for the size of one bone, and the flickering flame always took it. So her blade had never grown in a blow either. What the tools draw is no proof of what the engine does: a check of the engine for each thing it is told |
| 10 | "It seems she's floating a little bit": a drawn hero stands on the lowest row of his picture, a body on the middle between its feet, two rows further up. From above these rows are floor, for an eye behind her they became height | a polished floor, from the near camera, beside the old hero: **the reflection begins at the soles** | Take that distance back as the eye gets lower. At the lowest eye the middle between the feet is the line on which the picture stands |

## How a movement is chosen

The game keeps its rules, and the figure only shows them. So the figure asks the old drawing: *what, which way, which picture of it*.

- **By picture** for everything that hits, lifts or throws: the moment of the movement is the game's own picture number. The blade is where the game's blade is, in every step.
- **By way** for walking and running: the feet go round with the distance, not with a clock, or they slide. Against a wall the least speed counts.
- **By time** for standing, breathing, holding something up.
- Between two movements the *difference* fades, not the picture: the new movement runs from its first moment, and what the old pose was apart from it goes to zero in 2 to 9 steps. A blow gets 2, standing 9. The difference keeps the speed that it had, and arms, plait and coat take longer than the trunk ([skeleton](skeleton.md), "From one movement to the next").
- Who starts to run starts in the step that is nearest to where the feet are.
- Turning: soft while walking, at once in a blow.

## Checks

- [ ] Every line of the list of states has a movement; a log line names each one that is missing
- [ ] Feet: ground speed and foot speed agree in every kind of walking (slow with a load, fast, on stairs)
- [ ] Blow: blade at the game's angle at the first, the middle and the last picture that hits, in all four directions
- [ ] Longest edge after bending is less than twice as long as at rest, in every moment of every movement
- [ ] Nothing of the clothes goes through the legs in the widest step
- [ ] Changed from any movement into any other one there is no jump, and an arm that swings goes on for a moment
- [ ] `joints.py` names no arm, or you can say why that one may
- [ ] The figure of before is untouched: the same pictures bit by bit when it is chosen
- [ ] Cost on the weakest device, memory, and the time until it can be seen
