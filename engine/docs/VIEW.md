# The HD-2D view

The rooms as raised models under a tilted camera, lit by their own lamps. Players see the game like this unless they choose the flat picture in the options (`global.NovaHDView`). The code is `view/`, a library of its own. It reads the world, draws with `Graphics` and never changes the game: the same buttons give the same log with and without it.

Rules for everything that is changed here:

- The game's drawings come first. If an effect and a clear sight of Link, an enemy, a shot or an item are at odds, the figure wins.
- What can be seen in the flat picture can be seen here, at least as well. Dark rooms show as far as the game says.
- New structure is light, not new drawing, and no finer than the pixels of the game.
- Nothing jumps. What enters or leaves the picture, a lamp or the mood of a room, fades. Only where the game's camera jumps itself, everything starts anew.
- The flat picture stays as it was, and with the option off all of this costs one comparison for a layer.

## How a picture is made

The game draws as always, with all of its scripts, as often and in the same order as without the view. `Picture::other` (`world/picture.h`) tells `HdView` before and after every layer and before every single thing on it. So the view gets everything twice sorted: by floor and by thing.

1. **Before the first layer** (`begin_view`) it finds the rooms that the picture needs and builds their models if something is new (`rooms`), and aims the camera.
2. **While the game draws its layers** the target is one canvas with the *flat pictures* (`atlas`), one for each floor: lower floor, upper floor, what is over the player, the ceiling. The game's tile layers go there as they are. The tiles of scenery (houses, trees, furniture) are left out of them and go to two pictures of their own, and the frames over doors go to the picture of the wall, too, so that nothing shines through at their edges. What an instance draws is not drawn but recorded (`Graphics::begin_recording`), together with the place where it stands (`things`). Everything above the ceiling is recorded, too.
3. **After the last layer** (`end`) it sorts what stands from the back to the front, chooses the lamps, mixes the moods, and then draws the picture:

| | Target | What | Code |
| --- | --- | --- | --- |
| a | flat pictures | wall lights, switches and other things that are part of a floor | `scene` |
| b | shadows | all shadows on both floors, seen from straight above | `shadows` |
| c | light | for every pixel of the flat pictures how much light falls on it | `light_map` |
| d | mirror | what stands, upside down, for water and polished stone | `mirror` |
| e | scene | the glow behind the room, then floor by floor the relief with its flat picture times its light, scenery and things on it from the back to the front, at last sparks and dust | `scene` |
| f | four small canvases | the scene blurred, and from that the glow, halos, beams and mist | `lens` |
| g | `application_surface` | all of it through a lens: sharp in the middle, soft at both ends, haze, dark corners, colours. Then what was recorded above the ceiling | `lens` |

**Why in this order.** Handhelds draw in small tiles. Each change of the target makes them write all of it to memory and read it back when it is entered again. So every target is entered once in a picture, cleared, filled and left. The game's own order would ask for a change at each of its four floors. That is why the flat pictures share one canvas, and why things are recorded: they can only be drawn when the floor under them is in the scene and all lamps are known.

**One pass.** The light is worked out for the pixels of the flat pictures and not for those of the scene, which has up to sixteen times as many. The scene then only multiplies two textures. A figure gets one light for all of it, as a value for its shader. So nothing is drawn twice except shadows and mirrored pictures.

**Canvases.** The scene has 2 to 4 pixels for one of the game, whatever just fills the window (`fitting_scale`). `application_surface` and the game's own `NovaFrame` keep their logical sizes and get only as many real pixels (`Graphics::set_detail`).

| Canvas | Pixels |
| --- | --- |
| flat pictures | six of 336 x 304, one pixel for each of the game |
| shadows | two of 336 x 304 |
| light | full: floors 1 : 1, scenery 2 : 1. Light: one for 2 x 2 |
| mirror (full) | two of 256 x 224, times (scale + 1) / 2 in both directions |
| scene | 256 x 224, times the scale |
| lens | two of 256 x 224, two of 128 x 112, on every screen, so that the blur looks the same everywhere |

The alpha of the scene is not needed for blending. It says the lens in which row of the picture something stands (0 far away, 1 close by). So a figure is as sharp as the floor at its feet, and a high wall as sharp as its foot. The scene is kept at four fifths of its brightness, so that what shines can be brighter than white and the glow finds it.

## Places and heights

All coordinates are those of the game's room, in its pixels. z is the height over the upper floor. The lower floor lies at -22, walls rise to 34.

**The camera** (`camera`) looks from the south, 34 degrees off the vertical, from 460 pixels away. A little above the middle its picture is as wide as the flat one. What stands is drawn upright with the shape that it has in the flat picture. The eye moves a little against Link's place in the picture, so walking shows the depth of a room, but the upper floor stays where it is and aiming stays the same. *Whoever wants to know where the picture shows a point asks `TiltedCamera::project`*, also the game: the scripts `NovaHD_Point`, `_Follow`, `_Shift`, `_Beside`, `_Cover`, `_Uncover` are functions of `library/view.cpp` here and help it to put what lies over the picture (a message's arrow, the circle that closes around Link) at the right place.

**The relief** (`relief`) is made from what kind of tile lies where, a byte for each (`kCell…`). `RoomModels::read_cells` finds that out from the game's tile maps:

| Bit | Comes from |
| --- | --- |
| `kCellWall` | a tile on `TMID_Walls_Upper` that is a wall in the sheet (`Sheet::is_wall`), any on `TMID_Tiles_Ceiling`, a waterfall |
| `kCellUnder` | the same for the walls of the lower floor, and a doorway that is open there |
| `kCellRoof` | a tile on `TMID_Tiles_Ceiling` |
| `kCellAbove`, `kCellHigher` | one on `TMID_Tiles_Highest`, on `TMID_Tiles_Higher` |
| `kCellCover` | the upper floor or anything on it. Without it the lower floor is seen |
| `kCellInner` | inside of the room. Five more tiles around it, the rim, repeat its edge |

Walls lean out from the floor over three tiles. South of a floor they stay low, because the camera looks over them from behind and their doors must be visible. Doorways rise with the wall that they are painted on. The lower floor rises to the upper one below every edge and along stairs, so no gap opens. The rails beside a stair end on the layers of the upper floor, and these two tiles go down with it. For each corner the relief also knows its normal and how much of the sky it sees, which makes corners dark.

Behind its walls the ceiling of a room fades away after one tile, as if the room were cut open. Where it does, the pass `kBeyond` first covers all that lies below, so that nothing is seen through it but the glow: not the lower floor, which goes on under the walls, and not the rims of other rooms.

**Rooms** (`rooms`): every room that touches the picture has a model, and one that comes near gets its own before it can be seen, one in a picture. A model is built anew if the shape of its tiles has changed, for example when a bomb opens a wall. In eight recorded walks it never took longer than 2.6 ms, on a PC that was busy with other work.

## What a tile of the sheet means

`sheet.h` and `sheet.cpp` say what the view knows of the game's tile sheet, which is 156 tiles wide and 100 high. The table `kBlocks` has rectangles of it, in tiles, each with a shape:

| Shape | What the view does with it | Rows |
| --- | --- | --- |
| `kFlat` | nothing, it stays painted on the floor. Everything that is not in the table | |
| `kStand` | puts it upright on its lower edge, facing the camera, like a sprite | empty pixels between the picture and that edge |
| `kBars` | the same, but only 0.83 times as high. So the bars of a prison cover as much of the floor behind them as in the flat picture, and the prisoner is seen over them | the same |
| `kFront` | the wall of a house or the front of a counter: upright, 1.65 times as high as its picture, because the drawing shows it from above | tiles down to its foot, 0 if the tiles below say it |
| `kTop` | the level top above such a front. It gets sides that go down around both corners | the height of its front in tiles |
| `kStep` | a top that Link climbs, the pedestal of a Kinstone. Whatever is at that place stands on it | the same |
| `kRoof` | a top that slopes up from its edges | the same |

The last number says on which layers this counts: the same tile can be a roof over the player and a wall below. Crowns, bushes and hedges also name a `Ball`: its radius, how soft it is in the wind and how large its leaves are. The light then sees a ball where the drawing is flat.

**Adding a piece of scenery**

1. Find its tiles: `python3 engine/tools/sheet.py GAME OUT.png 0 76 50 94` shows a part of the sheet with the numbers of its columns and rows.
2. Add a line to `kBlocks`, `{left, top, width, height, shape, rows, where}`. Where two lines overlap the later one counts. If it is made of a front and a top, both need a line.
3. If it is round and green, give it a kind of ball, or add one to `kBalls`.
4. Look at it in the game from all sides: Link in front of it, behind it and beside it, and something lying on it. What the game puts there (`kPlaced` in `things.cpp`) finds its place through `Props::find_spot`. If Link can walk into it, it must not hide him: make it a `kStep`.
5. Add it to `tests/view_props.cpp` if it is a new kind of thing and not only another table.

Floors, walls and doors of a new set of tiles are found by `is_wall` and `is_doorway`, which only look at where a tile is on the sheet.

## Things

`things.cpp` has lists of the game's objects by name. Whatever is not in one of them simply stands on its floor, throws no shadow and is lit like everything else. An object belongs to a list together with its descendants, except for the lists that say how it is drawn.

| List | What it means |
| --- | --- |
| `kBodies` | throws shadows |
| `kShining` | shines by itself: no light and no shade on it, and it glows. Of a wall light only the flames |
| `kPainted` | part of the floor or wall: switches, wall lights, blocks that can be pushed |
| `kFloor`, `kSkies`, `kFalls`, `kCovers` | spread over the floor, far below everything, a waterfall, covers the whole picture |
| `kPlaced` | may lie on a table, hang on a house or sit on a stool |
| `kLifted` | Link can carry it, and then it stands where he does |
| `kHeld` | his sword and his hookshot, which always stand where he does |
| `kFlying` | shots, and the sparks where they hit: a wall does not lift them |
| `kSorted` | the game itself draws these by their position and not by their layer |
| `kFalling` | rain and leaves, which no lamp lights |

**What a pixel is made of.** The flat pictures say in their alpha what lies on top (`Scene::mark`): 1 the floor, 0.98 a pool of `Tiles_Water_*`, 0.94 a wall or a thing, 0.90 a wall light. So the shaders know that a pool is water, on every floor, and that a blue wall is not. In the Water Temple (`Mood::water`) the floor itself is water where it is blue enough, but it shows more of its drawing than a pool. The flames of a wall light are its yellow and white pixels.

Where something stands comes from its layer, its height from the relief there. Shadows and mirrored pictures begin at the lowest pixel of its drawing. What flies over both floors glides from one height to the other, and what flies over furniture is in front of it. A shot hits a wall as high as it flew, and only over the walls south of a floor, behind which nobody could see it, it rises with them. What walks through a door is under a wall in the flat picture, but walls end in this view: it is cut off where the wall begins (`find_open`), and in a doorway, which is as high as its wall, where the ceiling does (`find_ceiling`).

## Light

`lighting` collects what lights a picture, `mood` has the numbers for every floor.

**Lamps.** The game keeps up to 48 lights for each room and one for Link in the dark. Torches are white there and become warm here. A lit room also gets some light in its middle, a house daylight at its door, and Link a small lamp in the rain, which the flat picture does not have. The eight strongest near the picture count (`lamps`). One that comes or goes fades, and three of them throw shadows. The light comes from a place a little above the flame, so that it reaches the wall behind it, but its halo is around the flame. One that stands on scenery itself throws only the shadows of figures.

**Dark rooms** (`Rooms[i].Lighting`) already have the game's own light in their flat pictures, exactly as far as it reaches. There the view adds nothing: its main light, haze, glow and the look of water fade out, only shadows and warmth of the lamps stay.

**Moods** (`kMoods`): light from everywhere and from one side, the glow behind the room, haze, beams, colours of the finished picture, and how much there is of puddles, polish, leaves, clouds, mist and so on. There is one for each floor 0 to 13, the night in the rain and houses. Boss rooms make that of their floor harder and redder, the rooms in which the game saves warmer and calmer. All of a mood are numbers of the same kind, so two can be mixed: while the camera moves from one room to the next, the air has a part of both, as much as is seen of each.

**Limits.** Too much light at one place would turn everything white, so the sum is limited softly (`limit`, `softened`). A figure gets at least 0.88 of its light in every colour, so that a red lamp does not hide a green tunic, a little light of its own, and more of it at the far end of the picture, where the haze is. The edge towards the strongest lamp is brighter. So enemies stand out from the floor as well as in the flat picture: in 31 moments of floors 1 to 12 the difference between them and the floor, in grey, is 1.10 times that of the flat picture in the full quality and 1.07 times in the light one, never less than 0.84.

**Lightning** is a strong main light for as long as the flash of the flat picture lasts, with hard shadows. Its brightest picture is darker than that flash.

**The shaders** are texts in `shaders.h` (scene), `light_shaders.h` (light, shadows, water) and `lens_shaders.h`. `shader_set.cpp` puts them together for each quality. Things that the game draws with its own shader `shd_PixelRender` get a second version of that, with our light behind it.

## Quality

| | Smallest | Light | Full |
| --- | --- | --- | --- |
| Tilt, relief, scenery, blur, warm houses, sharp rows | yes, on black | yes, in a soft glow | the same |
| Light | shade on slopes | lamps and main light, one value for 2 x 2 pixels | for every pixel, with the relief of the drawn stones |
| Shadows | main light | main light, in the dark one lamp | main light and three lamps |
| Halos, beams, panes of light, embers, light on what is found | | yes | yes |
| Colour of water, light on the crowns of trees | | yes | yes |
| Leaves, tiles on roofs, highlights, round figures, grass in the wind, glitter on water | | | yes |
| Reflections, puddles, rings of rain, mist | | | yes |
| The eye follows Link | | yes | yes |

The player can choose (`global.NovaHDQuality`: 1 smallest, 2 light, 3 full). 0 leaves it to the program (`quality_choice`):

- The first picture of the game is black. On an unknown computer it is drawn a few times, for at most 0.3 seconds, in the light quality. That gives a first guess, rather too low than too high.
- Then every 15th picture is timed until there are three verdicts, each from nine pictures. A picture may take 10 ms, the rest of a sixtieth belongs to the game. A quality with which the pictures still come in time is kept.
- Later it only looks again if a fifth of the pictures in ten seconds come too late.
- It changes only on the way into another room, and only when the shaders for it are translated, one every fourth picture.
- The result is kept in `options.ini`, `[Display] HD2DMeasured="QUALITY SCALE"`. With another size of the window it is measured anew.
- Tests (`--steps`) never measure and always draw everything. `--time` says at the end what was chosen.

## What it costs

Averages of 400 steps through ten rooms of the castle (`test_view_frame`). *Before* is the old view, which drew between the game's layers. Reads count every branch of a shader, so they are the most that can happen.

| 640 x 480 | Calls | Targets | entered again | Draws | Screens filled | Reads for a pixel |
| --- | --- | --- | --- | --- | --- | --- |
| flat picture | 166 | 4.0 | 0 | 32 | 12.4 | 12.4 |
| before | 389 | 18.3 | 4.2 | 53 | 27.9 | |
| smallest | 367 | 11.1 | 0 | 51 | 5.1 | 9.1 |
| light | 441 | 12.1 | 0 | 53 | 5.9 | 11.4 |
| full | 525 | 13.1 | 0 | 65 | 6.1 | 23.2 |

| 1280 x 960 | Calls | Targets | entered again | Draws | Screens filled | Reads for a pixel |
| --- | --- | --- | --- | --- | --- | --- |
| flat picture | 160 | 4.0 | 0 | 30 | 4.0 | 4.0 |
| before | 399 | 18.4 | 4.2 | 55 | 7.9 | |
| smallest | 353 | 11.1 | 0 | 47 | 4.0 | 6.7 |
| light | 434 | 12.1 | 0 | 51 | 4.7 | 8.2 |
| full | 521 | 13.1 | 0 | 62 | 4.9 | 18.4 |

A Mali-G31 at 480 MHz reads about 52 texture samples for each pixel of 640 x 480 in a sixtieth of a second. The light quality takes 22 % of that in the castle and 26 % in the village, which is the most expensive place. In numbers that a pixel needs it takes about 250 instructions in the castle and at most 530 in the village, the smallest one 165 to 245, the flat picture 285. That is why leaves, tiles and highlights are only in the full quality. On an Intel Arc B390 a picture takes 0.3 to 0.7 ms in full quality. *Not measured:* a real Mali-G31.

## Tests

- `test_view_relief`, `test_view_props`, `test_view_light`, `test_view_quality`: heights, scenery, lamps, moods and the choice of quality, without a window and without the game.
- `test_draw_recordings`: what the view needs of `Graphics`, also without the game.
- `test_view_frame REFERENCE FOLDER [FLOOR] [WIDTH HEIGHT] [shaders | hardware]` runs the game through ten rooms and counts what the view asks of OpenGL. It fails if a target is entered twice, if a picture takes more than it should, or if something is left behind when the view is switched off. `shaders` shows every target and shader, `hardware` measures this computer's graphics processor.
- That the view never changes the game: run a recorded tour with `HD2D="1"` and `"0"` in `options.ini` and compare what the game writes. All 43 recorded tours, traces and walks are equal in all three qualities.
- The option can be switched in any step. It was switched every 7 steps through these 43 runs, every 11 through the 21 cases of `hd2d/cases` (all floors, death, curse, messages), and every 13 with each arcade machine open and from the save tent over the title back into the game. The log and the script errors stay those of the flat picture, and nothing of the view is left behind while it is off.
- That nothing is hidden: a special build painted every figure in a colour of its own and counted its pixels, flat and in the view, in all rooms of the floors 1 to 13, in the 43 recorded runs and in 39 random games. Of about 200000 figures, the only ones that scenery hides more than in the flat picture stood right behind tall furniture, or in it where the test had put them.
- For crashes: `tools/random_play.py --view` with a program that has the sanitizers.

With the light of another graphics processor single pixels differ, so pictures of the view are for looking at, not for comparing them exactly.

## What was looked at

At 1280 x 960 in full quality, beside the flat picture of the same moment:

- **Rooms:** every room of the floors 1 to 13 (random seed 1) and all twelve save rooms. The field before the castle in the rain, with lightning. The village with its houses, shops, pub, caves and both arcades, the town of the dwarves.
- **Ways:** doors in all four directions, stairs inside of rooms, stairs and holes to other floors, the warp of the desert, the flight over a floor, dark rooms beside lit ones. Eight recorded walks were measured picture by picture: nothing jumps that does not in the flat picture.
- **Bosses:** Armos, Lanmola, Moldorm and Aghanim from their arrival to their death, with what they leave behind, and the end.
- **Link:** sword, hits, falling, death and Game Over, chests and everything he holds up, all things to use (bow, boomerang, hookshot, rods, medallions, canes, cape, mirror and so on), pots lifted, carried, thrown and broken.
- **Things:** 193 kinds of objects where the game places them (random seeds 1 to 8), the others put into a room one by one. Bombs and opened walls, blocks to push, switches, spikes, rollers, moving floors, mine carts, crystals, pedestals and rod chargers with Link in them, books, skulls, tombs, prisoners, shopkeepers.
- **Over the picture:** messages, signs, the map, menus, a round at each of the arcade machines, whose pictures are exactly those of the flat view, the save tent (used, saved, quit, continued).
- **In the smallest and the light quality:** the 21 cases of `hd2d/cases`, bosses, chests, pub, arcade, doors.
- **In grey:** three moments of every floor.

## Known and left

- Thin blue lines beside the green floors of the Water Temple count as water, a little.
