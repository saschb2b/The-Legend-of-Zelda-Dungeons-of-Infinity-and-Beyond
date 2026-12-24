# The HD-2D view

The rooms as models under a tilted camera, lit by their own lamps. Players see the game like this unless they choose the flat picture in the options (`global.NovaHDView`). The code is `view/`, a library of its own. It reads the world, draws with `Graphics` and never changes the game: the same buttons give the same log with and without it.

Rules for everything that is changed here:

- The game's drawings come first. If an effect and a clear sight of Link, an enemy, a shot or an item are at odds, the figure wins.
- What can be seen in the flat picture can be seen here, at least as well. Dark rooms show as far as the game says.
- Whoever moves by himself, and what is small and picked up, stays a drawing in pixels. Light on it is no finer than those. All the rest is world: as fine as the leaves, blades and puddles before the castle, on every floor and in every quality ([DIRECTION.md](../../docs/DIRECTION.md), *Picture*).
- Nothing jumps. What enters or leaves the picture, a lamp or the mood of a room, fades. Only where the game's camera jumps itself, everything starts anew.
- The flat picture stays as it was, and with the option off all of this costs one comparison for a layer.

## How a picture is made

The game draws as always, with all of its scripts, as often and in the same order as without the view. `Picture::other` (`world/picture.h`) tells `HdView` before and after every layer and before every single thing on it. So the view gets everything sorted twice: by floor and by thing.

1. **Before the first layer** (`begin_view`) it finds the rooms that the picture needs and goes on building their models (`rooms`), and aims the camera.
2. **While the game draws its layers** the target is one canvas with the *flat pictures* (`atlas`), one for each floor: lower floor, upper floor, what is over the player, the ceiling. The game's tile layers go there as they are. The tiles of scenery are left out of them and go to two pictures of their own (`TileChoice` in `draw/tiles.h`). Of water and lava only the shape is kept. What an instance draws is not drawn but recorded (`Graphics::begin_recording`), together with the place where it stands (`things`). While it draws, `Drawing::filter` asks about every sprite: the game's own round shadows are left out, and somebody else in its picture becomes a thing of its own. Everything above the ceiling is recorded, too.
3. **After the last layer** (`end`) it sorts what stands from the back to the front, chooses the lamps, mixes the moods, and then draws the picture:

| | Target | What | In quality | Code |
| --- | --- | --- | --- | --- |
| a | flat pictures | wall lights, switches, marks and other things that are part of a floor. Below the floors the tiles of the ceilings, and a cell for each solid thing | all | `scene`, `roofs`, `solid_things` |
| b | page of figures | everybody who stands like a card, in a cell of its own. From that how round the parts of a body are | all | `figure_page` |
|  | page of plants | a picture of every kind of tree, bush, tuft and flower. Only once, and again when it begins to rain or stops | smallest, light | `plant_page` |
| c | structure | the skins of all surfaces: from where the drawing is read, how high it is there and how bright. Only when the camera has gone some way or something has changed. Solid things have a canvas of their own | all | `structure`, `skins`, `thing_skins` |
| d | water | how far every place in it is from the shore. Only when the camera has gone some way | all | `water` |
| e | shadows | where something touches the floor, shadows of lamps and of the main light, seen from straight above | all | `shadows` |
| f | light | how much light falls on the level floors | smallest, light | `light_map` |
| g | mirror | what stands, upside down, if there is anything that mirrors. In the lighter qualities only the castle behind the forest | all | `mirror` |
| h | scene | everything, see below | all | `scene` |
| i | small canvases | the scene blurred, and from that glow, halos, beams and mist | all | `lens` |
| j | `application_surface` | all of it through a lens: sharp in the middle, soft at both ends, haze, dark corners, colours. Then what was recorded above the ceiling | all | `lens` |

**Why in this order.** Handhelds draw in small tiles. Each change of the target makes them write all of it to memory and read it back when it is entered again. So every target is entered once in a picture, cleared, filled and left. The game's own order would ask for a change at each of its four floors. That is why the flat pictures share one canvas, and why things are recorded: they can only be drawn when the floor under them is in the scene and all lamps are known.

**From the back to the front.** There is no depth buffer, handhelds would have to pay for it and half transparent edges would need the order anyway. `Scene::draw_floors` draws this, always for all rooms that are seen:

1. The glow behind the rooms or the night sky, and lava.
2. The lower floor with its walls, what hangs on them, water that falls there, then what stands there.
3. The upper floor with its walls, in the same way, and mist over wet ground.
4. In rooms whose walls rise from the lower floor in one piece: what stands on the lower floor, and only now the walls between both.
5. What stands on the upper floor, in the night of the forest with sheets of fog and the castle's torches in between, each in its row. Then once more, faintly, who is hidden by it (`Standing::draw_hidden`).
6. What is over the player, like the frames of doors, and who stands on that.
7. The tops of the walls, water that falls over an edge, signs on roofs, light in the air, and what flies above everything.
8. Rain and sparks.

What stands is sorted by the row of the floor that it touches. Scenery comes in rows of tiles, things between them (`each_from_the_back`). Whatever makes a new kind of thing has to find its place in this list, and never needs a second pass.

**Canvases**

| Canvas | Pixels |
| --- | --- |
| flat pictures | six of 352 x 304, one pixel for each of the game: what the game's camera shows, 48 more on both sides and 56 above. Below them 120 rows for solid things |
| shadows | two of 352 x 304, the lower floor on the left and the upper one on the right |
| light | the same in the light quality, a quarter of that in both directions in the smallest |
| structure | laid out like the flat pictures, 3 texels for each of their pixels in both directions, 33 MB. In the lighter qualities 2 with two bytes each, 7 MB |
| water | three of 352 x 304, the shapes a quarter and half as fine in between |
| mirror | two of 256 x 224, times 1 or 2 in both directions. In the lighter qualities one |
| lens | two of 256 x 224, two of 128 x 112, on every screen, so that the blur looks the same everywhere |

The game says how large it shows the room (`NovaShownWidth`, `NovaShownHeight` of `oRender`). The finished picture has exactly these pixels, so nobody stretches it: `application_surface` and the game's own `NovaFrame` keep their logical sizes and get as many real pixels as it takes, not the same number across and down (`Graphics::set_detail`). How large the scene is before the lens depends on the quality (`fitting`):

| Quality | Scene |
| --- | --- |
| smallest, light | whole steps, 2 to 4 pixels for one of the game. The smallest gets fewer than the screen could show where there is no time for them |
| full | the pixels of the screen. On one with fewer than 448 rows twice as many. On a large one it begins with 4 for one of the game, and gets finer in steps as far as there is time (`quality_choice`) |
| best | the same, and one and a half times that in both directions as long as this is not more than 2160 rows. The lens takes the mean, which makes edges smooth |

So a pixel of the game is not a whole number of pixels wide. `sharp` in `shaders.h` gives it an edge as soft as one pixel of the target, in the full qualities measured with derivatives at every place.

The scene is kept at four fifths of its brightness (`shown`), so that what shines can be brighter than white and the glow finds it. Its alpha is not needed for blending. It says the lens in which row of the picture something stands (0 far away, 1 close by). So a figure is as sharp as the floor at its feet, and a high wall as sharp as its foot.

## Places and heights

All coordinates are those of the game's room, in its pixels. z is the height over the upper floor. The lower floor lies at -22, walls rise to 34.

**The camera** (`camera`) looks from the south, 34 degrees off the vertical, from 460 pixels away. A little above the middle its picture is as wide as the flat one. What stands is drawn upright with the shape that it has in the flat picture. In a room it stands still. Until December 2026 the eye moved a little against Link's place, to show depth. The floor stayed and everything high leaned to and fro with every step, and the owner asked why the walls sway like trees in the wind. *Whoever wants to know where the picture shows a point asks `TiltedCamera::project`*, also the game: the scripts `NovaHD_Point`, `_Follow`, `_Shift`, `_Beside`, `_Cover`, `_Uncover` are functions of `library/view.cpp` here and help it to put what lies over the picture (a message's arrow, the circle that closes around Link) at the right place.

*From one room to the next* the game pushes its camera on by the same number of pixels in every step, and stops it at once. This one takes the same time and has the same beginning and the same end (`HdView::ahead`, `TiltedCamera::passage`), but sets off at half that speed, so that the hero stays in the picture, and arrives softly. The two are never further apart than an eighth of the way. All places that are told to the game are those of this camera.

**What a tile of a room is** (`room_cells`) comes from the game's tile maps, some bits for each:

| Bit | Comes from |
| --- | --- |
| `kCellWall` | a tile on `TMID_Walls_Upper` that is a wall in the sheet (`Sheet::is_wall`), any on `TMID_Tiles_Ceiling`, a waterfall |
| `kCellUnder` | the same for the walls of the lower floor, and a doorway that is open there |
| `kCellRoof` | a tile on `TMID_Tiles_Ceiling` |
| `kCellAbove`, `kCellHigher` | one on `TMID_Tiles_Highest`, on `TMID_Tiles_Higher` |
| `kCellCover` | the upper floor or anything on it. Without it the lower floor is seen |
| `kCellBed` | there is something on the lower floor |
| `kCellWay` | the opening of a door that has been found |
| `kCellInner` | inside of the room. Five more tiles around it, the rim, repeat its edge |

The same step finds the scenery, what hangs on the walls, the liquids of both floors, and for every tile what it is made of.

**A room with a ceiling has steep walls** (`walls`). The game draws a wall three tiles deep. Here it stands on the tile beside the floor: its face shows the drawing, and on it lies a level top with the tile of the ceiling. The camera looks over a wall south of a floor from behind, so that one is only 10 pixels high. One at the side leans back by 12 pixels, so that its drawing is seen. A room that has only the lower floor is `tall`: its walls are drawn six tiles deep and stand there as one. Around a lower floor under an upper one the walls end level with that one, in a ledge. Doorways are openings in the face. `wall_faces` and `wall_tops` make the quads. Whoever wants to know how high something is asks `Relief::height_at`.

**Everywhere else the ground slopes** (`slopes`): under the open sky and in caves. The distance to the nearest open floor becomes height.

The lower floor rises to the upper one below every edge, so no gap opens. Stairs are bodies with steps (`stairs`).

Level floors are quads as long as a row of tiles of the same matter. *Light at their corners says nothing about the middle.* Everything that is worked out at corners has to be for faces that stand, and floors get theirs for each pixel or from a canvas.

**Rooms** (`rooms`, `room_builder`): every room that touches the picture has a model. One that comes near is built ahead, a part of the work in every picture. A model is built anew if its tiles have changed, for example when a bomb opens a wall. The game writes tiles all the time, mostly the same ones again, so each model remembers a mark, one number made of all its tiles (`mark_of`), and only a room with another one is read again. A room that is entered or left fades (`RoomModel::present`).

## What a tile of the sheet means

`sheet` says what the view knows of the game's tile sheet, which is 156 tiles wide and 100 high. The table `kBlocks` has rectangles of it, in tiles, each with a shape:

| Shape | What the view does with it | Rows |
| --- | --- | --- |
| `kFlat` | nothing, it stays painted on the floor. Everything that is not in the table | |
| `kStand` | puts it upright on its lower edge, facing the camera, like a sprite | empty pixels between the picture and that edge |
| `kBars` | the same, but only 0.83 times as high. So the bars of a prison cover as much of the floor behind them as in the flat picture, and the prisoner is seen over them | the same |
| `kFront` | the wall of a house or the front of a counter: upright, 1.65 times as high as its picture, because the drawing shows it from above | tiles down to its foot, 0 if the tiles below say it |
| `kTop` | the level top above such a front, with sides | the height of its front in tiles |
| `kRoof` | a top that slopes up from its edges | the same |
| `kLow` | a rail or the border of a platform | |
| `kSlope` | the side of the castle's outer wall, which leans outwards | the height of that wall |
| `kLog` | one log of a bridge | 2 if it lies across the way |
| `kBuilt` | a part of a bridge or a bank of the village, which are found and built as a whole | |
| `kStairs`, `kSmall` | stairs, crystals and mushrooms. They have tables of their own | |

The last number says on which layers this counts: the same tile can be a roof over the player and a wall below.

**Whole pieces.** A table that is cut out along its drawing looks like a card. So `kPieceTable` (`pieces.cpp`) knows most of the furniture as a whole, with the parts it is made of (`solids.h`): boxes, round pots, balls, bars that lie, cards. Each part says which columns and rows of the picture are its top and which are its front. What is drawn becomes the top and the front, and the sides show the pixels at its edge, but not where the same piece stands beside it. `forms.cpp` does the same for things of the game that are as solid. `kUponTable` has what stands on furniture.

**Turned and forged.** Pots, blocks, torches, carts, machines and the like have a shape of their own (`thing_shapes.cpp`, and `built_shapes.cpp` for the larger ones). `ShapeMaker` puts them together: `turn` lays rings around an upright axis, as a potter does, `draw_out` draws a line out from the left to the right side, as for a lid and its bands, `spread` is cloth, `add_wheel` a wheel, `add_spike` a spike. `lay_down` tips over what stands: so a roller is made, and it turns as far as it rolls. An edge is soft, sharp or a little round. The game's picture lies on the body so that from the camera it looks as drawn, without its black outline: a ring says which part it shows, or `fit` lays the picture over all of them. What is drawn only one pixel wide, like the rim of a pot, takes one colour, since a ring of pixels would not go around it. The camera, a mirror below and the light each see other sides, so a body has three lists of faces. `tests/view_shapes.cpp` tries every shape: no holes, nothing beside its picture, back to front. A piece of the room can have such a body, too: a block that can be pushed stands among others that are only tiles, and nobody shall see which one it is. The plate below a pot is so low (`kLies`) that the shadows on its floor fall on it. A higher body would only find its own there.

**Chests** (`chest`) are built of boards, bands, rivets and a lock, in the colours of their pictures, and have an inside. The lid turns around its hinges when the game changes the picture, for as long as he looks into it. Six kinds: the wooden one, the large one, three presents and the box of a key. The game's darkness is not in their paint, so `shown_at` says how much of one is seen in a dark room.

**Modelled.** Furniture and hangings with a form of their own can have a model in `models_….cpp`, so far the banners and crests of the castle do. It is one function for each drawing, which puts it together with a `Modeller`: blocks with round edges, turned and tapered shapes, balls, rods, cords, plates with any outline and bent surfaces. Each part takes its colour from one pixel of the game's drawing, so the same model serves for every floor that has this drawing in other colours. The space it stands in says where it is: `space_on_floor`, or `space_on_wall` for all four walls. In the lighter qualities the same parts have fewer corners. To add one, write the function, enter it in the `FloorModels` of its floor and give the piece in `kPieceTable` the height of its top, since things that stand on it find their place through that.

**Painted by the view.** What has a colour of the view, and not one from the game's pictures, says so in its corners (`Props::kOnCanvas`, which `painted()` adds). The game's darkness is not in that colour. So the shaders of bodies and of their mirrored pictures get to know the round lights that the game draws in its dark rooms (`Lighting::patches`), and make it as dark as the picture of the floor beside it, for every pixel, in the lighter qualities for every corner. Such a body has no drawn shades either, so what looks towards these lamps gets more of their light than a floor, and what turns away less. Nothing is to be done for that when a new body is built.

**The village is built, not drawn.** Of a house the tiles only say where it stands, how large its roof is, what covers it, and where its front has a door and windows (`find_houses`). The rest is put together with a `Modeller`:

| What | Where | How |
| --- | --- | --- |
| Fronts | `house_fronts` | timber and plaster on field stones, rubble, cut blocks or reed. Small panes that glow, shutters in the colour of the roof, flowers before some windows, a lantern beside the door |
| Roofs | `house_roofs` | four slopes or a gable, caps on every ridge, rafters below the eaves, a chimney. Old ridges hang through a little. A deep house has two roofs, one behind the other, with windows in the front one |
| Signs of shops, doors | `village_signs` | things of the game with a body (`forms.cpp`). A sign finds its height through `Props::roofs` |
| Statues, graves, the gate, the weathercock | `village_stone` | pieces of `kPieceTable` that `find_village_body` knows. Only three quarters of their tiles have to be there, because the level has a wrong one here and there |
| Troughs, benches, fences | `village_wood` | the same |
| Palisades, bridges, the stakes along the river | `palisades`, `bridges` | found by their tiles and built as a whole |

Single tiles of a roof are no geometry. `lay_tiles` in `body_shaders.h` finds the row, the tile, its shade and the moss on it from the place on the slope, so they are as fine as everything else in every window. Moss and lichen on old stone (`kMossy`) come from there as well. Their colours are those of the game's tiles, from a paint box on the canvas with the flat pictures (`paint_box`): a house reaches far beyond the part of the room that is in the picture, and beyond it there would be no tile to take a colour from. The front of a house is drawn before whoever stands in its doorway, and its roof after him (`Props::Wall`).

**What it is made of** (`matter.h`): stone, wood, iron and so on, 27 kinds. Each has how much it shines and how sharply, how high its drawing stands out, and which of the four fine structures it shows. `kPatches` gives the tiles of the sheet their matter, `kMadeOf` in `thing_types.cpp` the things.

**Adding a piece of scenery**

1. Find its tiles: `python3 engine/tools/sheet.py GAME OUT.png 0 76 50 94` shows a part of the sheet with the numbers of its columns and rows.
2. Add a line to `kBlocks`, `{left, top, width, height, shape, rows, where}`. Where two lines overlap the later one counts. If it is made of a front and a top, both need a line.
3. If it is a body, add it to `kPieceTable` with its parts. A block of `kStand` has to be there for its tiles.
4. Give it its matter in `kPatches` if it is not what the tiles around it are.
5. Look at it in the game from all sides: Link in front of it, behind it and beside it, and something lying on it. What the game puts there (`kPlaced` in `thing_types.cpp`) finds its place through `Props::find_spot`. If Link can climb it, say so with `step`.
6. `tests/view_props.cpp` tries every piece of the table. Add to it if yours is a new kind of thing.

Floors, walls and doors of a new set of tiles are found by `is_wall` and `is_doorway`, which only look at where a tile is on the sheet.

**What grows** is made of single leaves and blades (`plants`, `growth`), as quads that the wind moves at their corners. The game's tiles only say where a tree stands and how large it is. A forest has tens of thousands of leaves, more than a handheld can draw in every picture. So in the two lighter qualities `plant_page` draws each kind of tree and bush once, with all of its leaves, and the scene shows these pictures on nets of a few quads (`grow_net`), whose corners move like the boughs. The models of rooms differ in that, so they are built anew when the quality changes (`RoomModels::use_leaves`).

**The meadow** (`meadow`, `planter`) is made of cards: a tuft, a flower, a fern. `meadow_builder` says where something grows. In the better qualities the pixels of a card find its blades by themselves, which takes some 300 operations for each. The lighter ones show a picture of the card instead (`meadow_pictures`), beside those of the trees on the page of plants. There the cards also lie in the same mesh as the trees, in rows of two pixels (`PropBuilder::finish`), so a forest with its grass takes one call as long as nothing else stands in it. A new kind of card needs a picture there: `MeadowPictures::find` says which one, and `card` what is drawn on it.

*Little is enough.* Grass is thick only under trees, along walls and at the rims of paths. The open field is short turf with a tuft or some clover here and there, so that one sees who stands in it. Where Link has walked it lies (`trail`) and gets up within a few seconds.

**No two kinds of plants look alike.** A garden in which all leaves have one shape and one green is a green blob, so every kind has its own leaf (`LeafForm`), its own green (`PlantColours`) and its own way of growing:

| Plant | Leaves | Green | Grows |
|---|---|---|---|
| Tree of the forest | large and pointed | blue green | loose boughs that hang (`crowns`) |
| Bush that Link lifts | pointed, glossy | middle green, light tips | a loose head on the ground |
| Hedge | small round ones in pairs on a twig | fresh and light | cut flat, with a light edge (`hedges`) |
| Roof of leaves | three points, like ivy | olive | large leaves that lie over each other the way that water runs, shoots over the edge (`hedges`) |
| Round tree in a tub | needles | dark and cool | a clipped ball with a groove around its top (`clipped`) |
| Pink tree in a tub | pointed, bronze | none, it is all blossoms | loose boughs |
| Red bush, yellow bush | dark ones, olive ones | seen between the blossoms | a low cloud |
| Violet flowers | narrow and silvery | silver green | single heads on stalks (`garden`) |
| Cactus | ribs with spines | dark | one body with a large blossom |

*Whoever adds a plant gives it a leaf and a green that nothing beside it has.* On floors 6 and 10 there is no wind (`mood`), so all of them stand still there. Mushrooms belong to the meadow. Those of the mines shine a little by themselves.

**Every area has plants of its own** (`flora`). The game draws one bush and one kind of flowers for all floors. Here the bush that Link cuts and carries is round and clipped in the castle, a cushion of moss in the basement and the prison, dead in the catacombs, reeds in the sewers, lush in the village, a rosette of thick leaves in the desert, torn and half yellow in the ruins, broad and blue green in the water temple, pale in the mines, thorny in the cold and violet in the fortress, and the flowers have a colour of their own everywhere. `kFloras` says for each floor which kind it is, its colours, and what grows by the wayside. The colours are given to the shaders with the floor (`Look::put_plants`), so a plant costs the same on all of them, and the page of plants is drawn again on another floor. All colours outside the forest are a little closer together (`Flora::calm`).

**By the wayside** (`wayside`), on ground without a lawn, there is dry grass, moss and a few stones: at the edge of a path, at the foot of walls and fences, between cobbles. Some places have much of it, long stretches have nothing, and nothing is higher than a knee. In dungeons only moss grows, in the colour of the area, in the ruins and the sewers also grass between the slabs. `growth` knows the edges of the paths. Houses have none of it. In a dark room it gets only the light of lamps (`Strength.z`), as everything else there.

**A crown** (`crowns`) is not one ball: some boughs bulge and leave dark gaps between them, each has a time of its own in the wind, and its leaves have three sizes. There are `kTreeVariants` of every tree, and a place in the room chooses one. A gust pushes the crown away, it stays there and swings back. The foot of a trunk never moves.

**The castle's outer wall** (`rampart`) is not raised tile by tile. Its cells only say where it runs. Along that line `Rampart` builds a plinth, a front with buttresses, a coping, a way with battlements and a round tower at the corner. Its stones are painted at the start in the colours of the game's wall (`rampart_stones`), courses, moss, slits and cracks around the place that a bomb opens. What the game puts on the wall or draws over it finds its place as before. In the rain water runs down between the stones. `threads` says where, for the paint and for the water.

**What hangs on walls**, shields and banners and pipes, comes forward from them (`carvings`, `hangings`). The lights and the curtains of roots, which change while one looks, have models of their own (`wall_pictures`, `wall_roots`, `wall_things`). All of them stand on a `WallFrame`: a drawing on one of the four walls as its own small room. It also knows where its wall ends. In the flat picture two walls meet in a corner at 45 degrees and what hangs there is cut in half. In the room they lean back, so it is cut where the other wall stands before it.

## Skins

The game's drawings have 16 x 16 pixels, and what the view builds itself is as fine as the screen. So that both look as if they were made by the same hand, every surface of a room has a **skin**: round and clean outlines, shades that run into each other, stones that stand out from their joints, are cut by hand and worn at their edges. Nobody draws it. It is made from the drawing.

**A skin is a map and no picture.** It is three times as fine as the game's pixels, in the lighter qualities twice, and says for each of its texels from where the flat picture is read, how high the surface is there, and how much brighter it is than the drawing. So the picture stays the canvas that the game draws, with its darkness, its palettes and everything that happens there.

`Skins` makes it room by room, in small steps before every picture: first for the rooms that one sees, then for those that come near. How long a step takes is counted and not measured, 3 ms at most while a room is seen without its skin, so that a scene looks the same whenever it is played. Until the skin is there the room stays as it is drawn. It comes when every drawing in the room is painted **once**, a quarter of a second after one has come in, and a better one when each is painted for every place of the pattern. In a large room, like those of the village, what one sees comes first. `SkinStore` keeps what is painted, so a room that one comes back to has its skin at once, and `SkinPages` brings it to the graphics processor. What moves has no skin, and nothing of the stones below shows through it: tiles with several pictures, and the moving floors, which the game draws over the floor of the room (`leave`). For each of the flat pictures

1. `RoomPicture` lays the tiles over each other on the processor, the way the game does.
2. `Outlines` takes the **black lines** away. A line is what is dark and so thin that it is gone if everything dark is taken off that has no room for 3 x 3 pixels. Every pixel of one gets the colour of what it belongs to, and the skin has a groove there in a darker tone of that. A line stands for shade, and this world has its own.
3. `OwnTones` finds the stones, boards and roof tiles of the drawing by the seams between them. Each gets a **tone of its own** and leans a little to some side, and where a surface is larger the years have left soft stains. Without that a wall looks printed, because it is the same tile again and again. **Equal things look equal**: on what stands on a floor (`ThingTiles`) the tones begin at the first tile of the thing, they are half as strong, and there are no stains.
4. Then it is cut into cells as large as a tile. A cell with the four pixels around it is a *patch*. The same patch at the same place of a pattern of 4 x 4 tiles is painted once and kept, so a room needs a few hundred. In walls of stone runs a crack here and there.
5. `SkinPainter` paints a cell. At each texel the pixels nearby vote for their colour, those along the drawing more than those across. The winner says where the outline runs, and the picture is read from the middle of those that resemble it, so nothing of the neighbour comes in. Bright stands out, dark lies deep. `FineStructures` add what is finer than any drawing: cuts of the chisel, the fibres of wood, the marks of a hammer. It is form and hardly colour, and never a noise.

What the second and the third step change has to be in the flat pictures themselves. `Skins::draw_over` lays it over each of the game's maps when that has just been drawn, with the game's own shader, so it gets dark with the room.

`Structure` lays the skins of all rooms in the picture onto a canvas like that of the flat pictures. `read_skin` in `skin_shaders.h` is all that a shader needs: it gives the place where to read the picture, and `slope_there` and `depth_there()` for the light. The lighter qualities get two bytes for a texel and don't ask how high it is. For them the light on that, from the top left, is in its brightness already.

**Things** that belong to the world, pots, blocks, bushes that are cut to a ball, have pictures of their own in the game, and nobody knows these before one is seen. `ThingSkins` reads one back when the next picture begins, makes its skin, and all that look the same share it.

**What you can do with it**

- *Choose the hand for a tile.* It is treated like what it is made of (`kPatches` in `sheet.cpp`, `matter.h`). For letters, signs and small dots that tell the player something there is `Hand::kClear` in the table of `skin_hands.cpp`, which leaves their lines and has no structure.
- *Leave something out.* `Hand::kSquares` in the same table keeps every pixel of a tile as it is. For what the game draws onto a floor or a wall in this picture there is `Structure::leave(place, part of the room)`. Tiles that move, what grows and water never had a skin.
- *Give a matter another structure.* `FineStructures::of` says which one it has, and a new one is a function of a place that gives a height and a tone. How much the tones of its parts differ is in `much_of` in `own_tones.cpp`. Both change how light a thing is, but never its hue: that belongs to the light of the area.
- *Paint finer than the game's pixels.* Whoever paints pictures for a room himself (`RoomModel::stone_picture`) can give the skin with it: `RoomModel::stone_skin`, `SkinPainter::kBestFine` texels for a pixel in both directions, with the channels of `SkinPainter::kLevel`. Then nothing is made up for it.
- *Look at it.* A pattern belongs to its place in the room and never to time or the camera, or it swims.

## Things

`thing_types.cpp` has lists of the game's objects by name. Whatever is not in one of them simply stands on its floor, throws no shadow and is lit like everything else. An object belongs to a list together with its descendants, except for the lists that say how it is drawn.

| List | What it means |
| --- | --- |
| `kBodies` | throws shadows |
| `kKinds` | part of the floor or wall (switches, wall lights), spread over the floor, far below everything, a waterfall, covers the whole picture |
| `kMadeOf` | what it is made of. What is `kFire` shines by itself: no light and no shade on it, and it glows |
| `kPlaced` | may lie on a table, hang on a house or sit on a stool |
| `kLifted` | Link can carry it, and then it stands where he does |
| `kHeld` | his sword and his hookshot, which always stand where he does |
| `kFlying` | shots, and the sparks where they hit: a wall does not lift them |
| `kInFlight` | those of them that lie in the air like an arrow, and how high |
| `kSorted` | the game itself draws these by their position and not by their layer |
| `kFalling` | rain and leaves, which no lamp lights |
| `kHosts` | its picture may show somebody else beside it: who plays at an arcade machine or pushes a cart. That one stands by himself here |

Where something stands comes from its layer, its height from the relief there. Shadows and mirrored pictures begin at the lowest pixel of its drawing. What flies over both floors glides from one height to the other, and what flies over furniture is in front of it. A shot hits a wall as high as it flew. Who walks through a door is seen as deep as the opening goes, and then no more (`Stand::inside`). Whoever crosses a bridge of logs walks on the logs.

### Figures

Everybody who moves is a card with the game's own drawing, always turned to the eye. The light sees a small body. Every pixel stays a square, only the light on it is as fine as the screen.

**Taking a picture apart.** What a Draw event draws is one figure, however many sprites or scripts it takes, also if another object runs it. `HdView::leave_out` hears of every sprite in it. It leaves out the game's round shadows and the rings around who stands in water, for which the view has something better, and cuts the rest into pieces where one drawing shows things that stand in different places: a guest at an arcade, the player's shield and bow (`kGear`), every link of a chain (`kLink`).

**The page** (`figure_page`). Each figure gets a cell of its own, in which one pixel is one of the game, and four if it is turned or stretched. Everything after that needs one quad for a figure, in the scene, in every shadow and in mirrors. From the drawing the page works out

- its colours, without the black of the lines around it: they become a dark tone of what lies beside them, so they take part in the light
- how high every pixel lies, from the way to the nearest line, and out of that a slope. So each part of a body is round in itself, a face, an arm, a hat
- where metal is, for those in `kArmed`: what is grey or golden

**The card** (`Figures::draw_card`, `kCardFull`) has a front and, a little behind it, a dark side of one to two pixels. Its light is that of everything else: the main light, the nearest lamps, the sky above and the floor below. `FigureMatter` says what somebody is like: gloss, metal, fine structure, how far light goes through, light of his own. It comes from `kMadeOf` and `kClear` and from what happens to him (`Stand::Condition`): frozen in a block of ice, burning, shocked, turned to stone. `kStatues` are grey stone as long as they sleep, and take on their colours when they wake up.

**On the ground.** A figure has three shadows: a dark place where it touches the floor, its own shape away from the main light, and that away from every near lamp. Shapes get softer and lighter with their height, and climb the walls and steps behind (`climbing` in the shader of the relief: a place on a wall looks up the point of the floor to which its light would go on). What flies throws its shadow where it would come down, so one sees how high it is. What wades is cut at the surface (`Stand::Wading`): its legs are seen through the water, a wet line runs along it, and a ring around it. On its way through a wall it is seen through the opening only.

**The two lighter qualities** have the same shapes: the light one a main light and the strongest lamp from their sides, the smallest one light for the whole figure, brighter towards the top. `light_on` works it out for each figure.

**A new creature** needs nothing at all to stand, to be round and to throw a shadow if it descends from `oEnemy` or `oNPC`. Then

1. give it its matter in `kMadeOf`. Armour whose skin should stay skin goes to `kArmed` instead, with `kArmour`
2. add it to `kClear` if it is jelly or a ghost, to `kStatues` if it sleeps as one
3. if it hides, see that it draws nothing then, or draws with the shader's `Alpha`. Both take its shadow away as well
4. what it shoots belongs to `kFlying`, and to `kInFlight` if the game has no shadow for it. A chain goes to `kChains`
5. look at it in a dark room, beside a torch, in water, on the lower floor and on the way through a door, and in grey beside the flat picture: it must stand out from the floor as well as there

**Nobody gets lost.** Link, and who stands close behind an edge of the floor above, are drawn again at six tenths after everything that may hide them, unless the flat picture hides them, too (`RoomModels::is_covered`).

## Water and lava

`water` takes the shape of the game's own tiles and finds the way to the shore, for both floors side by side. The shader of the relief paints the surface with it (`water_shaders.h`): the bed that is seen through it, a bank in the north, foam at the shore, a web of light on the bed, rings. Lava is drawn before the lower floor and shines through where that is open.

**Every water is one of its own** (`look_of`): its colours, how clear it is, how fast it runs, how rough it is, and how soon one loses sight of its bed. It is clear only close to the shore. *What shines on it is a light that it mirrors*, and small waves break that into short strokes that lie one below the other (`kStrokes`), in the colour of the light that falls there. White comes only from water that is torn.

**Falls** (`falls`) are streams that run over an edge and down the wall: a brook with a bank, strands that are glass at the edge and turn white on their way, foam, and mist in which their foot is lost. All patterns are wider than a fall, or they would show a seam.

The canvases are drawn again only when the camera has gone 16 pixels or a room has changed, and only in the parts where a liquid can be near.

All qualities pour the same water. The smallest has the colour of the stones on its bed instead of the stones, and one line of foam instead of two. That takes two reads of the noise for a pixel of water, and none where it is dry.

## Light

`lighting` collects what lights a picture, `mood` has the numbers for every floor.

**Lamps.** The game keeps up to 48 lights for each room and one for Link in the dark. Torches are white there and become warm here. A lit room also gets some light in its middle, a house daylight at its door, and Link a small lamp in the rain, which the flat picture does not have. The eight strongest near the picture count (`lamps`). One that comes or goes fades, and four of them throw shadows. The light comes from a place a little above the flame, so that it reaches the wall behind it, but its halo is around the flame. One that stands on scenery itself throws only the shadows of figures.

**Dark rooms** (`Rooms[i].Lighting`) already have the game's own light in their flat pictures, exactly as far as it reaches. There the view adds nothing: its main light, haze, glow and the look of water fade out, only shadows and warmth of the lamps stay.

**Moods** (`kMoods`): light from everywhere and from one side, the glow behind the room, haze, beams, colours of the finished picture, and how much there is of polish, leaves, clouds, mist and so on. There is one for each floor 0 to 13, the night in the rain and houses. Boss rooms make that of their floor harder and redder, the rooms in which the game saves warmer and calmer. All of a mood are numbers of the same kind, so two can be mixed: while the camera moves from one room to the next, the air has a part of both, as much as is seen of each.

**What a surface does with it** (`kLight`, `kDull`, `kShine` in `shaders.h`): what is dull, what shines, and the surroundings that are seen in what is polished. All shaders ask the same functions, so a pot on a floor looks as if it stood there.

**Limits.** Too much light at one place would turn everything white, so the sum is limited softly (`limited`, `shoulder`). A figure gets at least 0.88 of its light in every colour, so that a red lamp does not hide a green tunic, and the edge towards the strongest lamp is brighter.

**The shaders** are texts in the headers `*_shaders.h`. `shader_set.cpp` puts them together from their pieces for each quality: `FULL` is defined in the two upper ones, `BEST` in the uppermost, `SMALL` in the smallest. Things that the game draws with its own shader `shd_PixelRender` get a second version of that, with our light behind it. Rules: GLSL ES 1.00, at most eight textures and eight varyings, only ASCII, `smoothstep` from the lower to the higher edge, repeated textures with powers of two.

### The tone of an area

Every area is one world because everything in it passes through its tone before light falls on it: floors, walls, furniture, cloth, plants. So a barrel, a hedge or a carpet that is made tomorrow fits as soon as it stands there. **Paint down, light up**: the tone makes the paint quiet, and light, shade and air (`mood`) bring the colour.

A `Tone` (`tones.h`) says what becomes of white and of the six full colours. Every other colour lies between white and two of them and goes to the place between what these have become. What is darker stays as much darker, so drawings keep their lines. What is nearly white gets up to a third darker, because only what shines may be that light. This is arithmetic for each pixel and reads no texture.

**Where it is set.** `kTones` in `tones.cpp` has one line for each floor 0 to 13, `kHouse` the one for houses and shops. `Lighting::update_room` puts it into the room, `Look::put_room` hands it to the shaders. The colours that an area shall have in the end stand in the table of the areas ([DIRECTION.md](../../docs/DIRECTION.md)), and the lines of `kTones` are worked out from them. The forest and its night have `plain_tone()`, which changes nothing.

**A new shader** needs three things: `kFamily` in the shader of corners, where `find_family(number of the matter)` takes along how this matter behaves, `kToned` in that of pixels, and there `colour = toned(colour, family)` once, on the bare colour, before any light. Before drawing, `Look::put_matter` and `Look::put_room` set the numbers. What is worked out on the processor asks `toned(room.tone, colour, matter)`.

**A new matter** gets a line in `kFamilies`: `much`, how much of the tone it takes on, `full`, how full of colour, and `light`, how light it is after that, on every floor in the same way. Is something too loud or too light everywhere, that line is the place, not the drawing.

**What keeps its own colours**: matters whose `much` is 0 (figures, armour, flames, glass, crystal, slime), and kinds of things that have to be told apart by their colour, by a line in `kKeeping` (`thing_types.cpp`): items, bombs, the blocks of the switches. 1 keeps all, 0.5 half.

**How one compares.** `../bin/gallery` takes a picture of every room, `../bin/world` lays one room of each area on a sheet, with the colours of all its rooms and a few numbers: `quiet` (the middle fullness of colours, below 20, over sand and fire up to 35), `one` (how much all lean to one hue, 0.7 and more), `full` (the fullest twentieth, 30 to 55). `--against` lays an older gallery above. `tools/kinds.py` says which kind of thing sticks out. The question to the sheet: could each picture be from the same film as the first one, and is every area known with its name covered?

### The night before the castle

As long as there is an `oIntro` and one is outside, the forest has a night of its own: a small warm lamp in a large cold world. All of it hangs on the uniform `Night` (`night_shaders.h`), which is 0 elsewhere.

**The moon** (`night`) stands low behind the trees, so the shadows fall towards the eye. `Night::moon` says how much of it comes through at a place: three waves of clouds that travel with the wind, and `Night::sky`, how far they are open, which changes within half a minute. The shaders work out the same (`moonlight`). *Whoever changes one changes the other.*

**Lightning.** The game counts down to its next stroke, so the view knows when it comes. It flickers behind the clouds, then the stroke is the main light for exactly the steps in which the flat picture has its flash: hard, white, with sharp shadows and drops that stand still. Its light fades for a third of a second and flares up once more, weakly. The clouds and what is far away keep it longest. After that the eye is blinded for a moment, and the moon comes back only then, so nobody sees the shadows turn. The view has as many flashes as the flat picture and none is brighter: the mean of its brightest picture is 107 of 255, that of the flat one 128.

**What is wet** (`soak`, `light_lines`) is darker and shines more, upper sides first, under crowns less. Every lamp draws a long soft line towards the eye on wet ground, puddles show the clouds, leaves have a second, small and hard light, and figures a thin rim of the sky.

**The mud** (`mud_shaders.h`) lies in soft lumps, which break the light of a lamp into many glints, and is smooth and dark around puddles. `puddle_at` in the shader and `Rings::water_at` say how much water has collected at a place. From 0.575 on that is a puddle. Threads of water run from one puddle to the next (`rills`): when a room is first seen, the lowest way over bare ground is looked for between them, and each puddle is connected only once. Link's feet leave prints (`prints`). They are pressed into the canvas of the slopes, where alpha says how wet a place is. So a print is a dent first, then a puddle like any other, and after some ten seconds the mud has closed over it.

**Fog** (`fog`) lies in slanted sheets behind each other, one every 32 rows, drawn in order with what stands there. So trees sink into it one row after the other, and the wood goes on where one sees nothing any more. It keeps away from the player, from other figures and from fire.

**Two torches** (`torches`) hang beside the gate of the castle. The game does not have them, so they are found by the gate and its wall, and they are only light: nobody can light or take them.

*Readable first:* paths, trunks, edges and everybody who stands there can still be told apart when the pictures at 640 x 480 are looked at with 60 % of their brightness. What is darker than 24 of 255 is black on a small screen in a bright room. At night that is about a tenth of the picture in the mean and at most a fifth, also when a cloud lies before the moon. `graded` (`lens_shaders.h`) sees to it, with `Mood::night`: only what is darkest gets lighter, so the moon's path and the lantern keep their strength, and what is dark turns blue except the green of the meadow. Lamps at night are light with a colour, but never hide that of who holds them.

Another place gets such a night with `Lighting::set`, like the title: how wet it is, and a few clouds that pass.

**Turning points** of the game have a stage with light of their own, see below.

## Effects

What happens for a moment and is not a drawing of the game: sparks, fire, dust, splinters, trails, and the weather.

`effects` looks at the instances that the view gets anyway (`see`). A table names the objects for which it has something, each with a function of its own (`effects_sword.cpp`, `effects_breaking.cpp`). That function sees the object in every picture, with the steps since it was seen first, and adds particles, lamps or bands of light. It also says whether the game's own picture of it is still shown. The effects never write to an instance, and their random numbers are their own.

`particles` moves small things: weight, drag, wind, bouncing on what the relief has at their place. `particle_drawing` sorts them between what stands in a room. All that is more than a square is drawn by one shader. The quality says how many there may be, not what they look like.

**One wind** (`wind.h`, for shaders `gust` in `shaders.h`) blows through rooms with `Mood::wind`. Everything asks for it at its own place, so a gust is seen coming, passing and going: in the crowns, the grass, the rain, in leaves and smoke. `downpour` says how hard it rains at a place: with the gusts, and in curtains.

**Rain** (`rain`, `storm`, `rain_drawing`). *Nothing splashes without a drop.* Each drop first gets the place where it will land. A place of the flat picture that is chosen by chance is seen in this one, too, so all of them can be drawn over everything, with one call. `cover_at` says what is there and how high: earth, stone, wood, grass, a crown, water, a figure. Then the drop falls for as long as its height needs, with the wind of the place and the moment in which it lands. A stroke is as long as the drop falls in two steps. Fine drops begin close to the ground, large ones high above it, and those that pass close to the eye are not sharp. The light on it is that of the room and of the lamps (`light_at`), so rain glows in Link's lamp. In front of somebody it is fainter. In lightning the drops stand still and white.

| It lands on | What one sees |
| --- | --- |
| earth, stone, wood | a tick of light, of large drops a small ring and water that jumps up, brown on earth |
| puddles and other water | a small quick wave, strongest where the sky is seen in it. Large drops: a wide ring with a column in its middle |
| grass | hardly anything |
| a crown | a tick, some spray. When a gust has passed the crown shakes off heavy drops at its lower rim |
| somebody | spray on their head and shoulders (`Storm::find_bodies`). Water drips from Link's hat |

The wide rings on water are drawn by the shader of the relief, out of the place and the time alone (`kRings`). `rings` works out the same some steps before, and `Storm::send_to_rings` sends a drop there. *Whoever changes one changes the other.* The small waves belong to the rain (`Trace::kWave`), in the smallest quality all of them do. The game's own drops, rings and leaves (`oRainDrop`, `oRainSplash`, `oLeaf_Outside`) are not shown. When it rains is decided by the game alone: as long as there is an `oIntro`, outside of houses.

Whoever wants rain at another place takes a `Rain` and gives it a `Rain::Sky`: the part of the floor on which it falls, the wind, the time and what lies where.

## Moments

The turning points of the game are staged: its beginning, who dies, the ways between two floors, treasure, bosses. `Staging` (`staging`) looks before every picture at what the game does anyway and fills in a `Stage` (`stage.h`). The light, the camera, the lens and `Glows` read that and do not know which moment it is:

| Of the stage | What it does |
| --- | --- |
| `lights` | lamps that only this moment has. Each has a name, so it keeps its place among all the others and fades |
| `glows` | light that is only added (`glows`): a pool, a ring, a carpet that falls out of an opening onto the floor, to any side, with the shadow of whoever stands in it, a hole in the vault and the shaft below it, light that rises, rays, sparks, the floor behind a hole in a wall |
| `sparks` | what flies in this moment alone: dust, crumbs, sparks (`Particle`) |
| `ways` | light that comes through a door from the next room: the way behind it glows |
| `found` | what is held up. It keeps its own colours, whatever the room does |
| `back`, `light`, `lamps` | how far the room steps back into the dark, and what its own light is multiplied with |
| `spot` | a place that stays as it is, while everything around it gets darker, blurred, grey, or warm |
| `tint`, `saturation`, `corners`, `veil`, `turn` | the finished picture as a whole |
| `edges` | its edges dissolve in mist of the colours of this area, and what is in the air there drifts past: leaves, petals, drops, motes, embers (`fringe`). Only for what is special. The mist can lie in another light than by day (`light`), close over everything (`closes`) and turn around the place of the spotlight (`whirls`) |
| `fires` | how far from the place of the spotlight torches burn. Those beyond it are out, with their flames, their light and what glows in their bowls |
| `stair` | the hero on the stair between two floors is seen instead of the rooms (`stairwell`) |
| `near` | the camera comes near to that place. It always comes back exactly, and never goes further away |
| `castle` | how large the castle behind the forest is, which puddles show (`far_castle`) |

Rules for whoever stages something:

- *The light is that of the area*, stronger or weaker, colder or warmer: one main light and at most one other, and what matters is the only thing in its own colour.
- *Light has an origin that one sees*: a door, a fire, water, the thing itself. It falls from above only where the patch on the floor shows the hole through which it comes (`Glow::kHole`), straight down. Everywhere else it goes up from what shines (`kRise`).
- *Nothing takes time of its own.* What is seen follows a number of the game: the picture of an animation, the radius of a circle, how long somebody has been in a state. If that is too short for something, it is left out.
- What the game does not count itself goes softly to and fro (`Ease`), in pictures and not in steps, because it goes on while the game waits. It has to look right as well if it is interrupted in any picture. After a jump of the camera nothing goes on that belongs to the place before.
- Of several spotlights the one that takes more light away counts, so nobody has to know of the others.
- Where a moment ends in the dark (`is_black`), the rooms are not drawn at all, only what the interface has over them.
- No flash and no shaking that the flat picture does not have.

The first minutes (`staging_beginning.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| The picture opens | `oIntro.State` | first only the hero with his lamp, then the forest around him, while the camera goes back |
| The first lightning | `Night` | the castle stands in the puddles, black before the clouds, where they have the most room for it, and all wet earth shines. Nobody sees it before. Then it is there for whoever looks for it, a little larger with every stroke on the way north |
| The frog | how far away the hero is | a light of his own under his tree, and glimmers that show the way to him. He opens one eye and then the other, looks at the hero, moves his mouth, blinks, looks after him and falls asleep again (`NovaFrog.gml`) |
| He talks | `oDialogueBox.Script` | everything around the two steps back, and the camera comes near |
| The cracked wall | `oCastleWallDoor` | light behind the crack, and dust that trickles out of it. When it bursts, stones roll over the grass, and out of the dust comes the light from inside (`effects_walls`) |
| Into the castle | the radius of the game's circle | he goes in under the edge of the hole (`Figures::put_gate`). The last to be seen is the light in it |
| The first room | the change from the field to floor 1 | the night looks in behind him: cold light on the floor, his shadow in it, leaves and rain that came in with him. He drips for a while, and his boots leave wet prints that dry up (`Effects::dry`) |

For whoever changes how the first field begins:

- `begin_adventure` is the light that opens and the camera that goes back, 190 pictures long. It starts anew in every picture in which `oIntro.State` is 2, that is while the game itself comes out of the black, and is over at once if there is no `oIntro`. So a new adventure that is loaded into the field without a fade begins with a full picture. Whoever wants it to begin otherwise only has to leave this function out: nothing else waits for it.
- `opens_`, `strikes_` and all the rest are counted in pictures and only drawn. The game knows nothing of them. The hero can be moved when `oIntro` says so, not when the picture is open.
- During a lightning (`is_flash`) the light that opens lets everything be seen for 22 pictures. The first one is the game's, about 150 steps after the beginning, and it is the first to show the castle in the puddles: `Night` keeps it hidden until then.
- The castle in the puddles lies in the picture and not in the room, where most water shows it. `FarCastle` looks for such a place when nobody sees that: before the first stroke whenever it is dark, later in the moment of a stroke. While the camera travels it stays where it is, and the puddles pass over it. `Stage::castle` is its size, and 0 takes it away.
- The camera comes near with `Stage::near`, around the place of the spotlight. At 1 it is exactly the camera of the rooms, so a passage from another camera ends without a jump if it ends there.

The first floors (`staging_finds.cpp`, `staging_doors.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| A chest | `image_index` of `oItem_Treasure` or `oTreasureLarge` changes to 1 | the lid goes up, light comes out of it onto his face, the wall and the floor before it, and dust that has lain on it |
| Something is held up | an `oItem` that floats, or `oLink.ItemHolding` | the room steps back, a light of the thing's own colour over him, slow rays. How much of it depends on what it is worth: `kRanks` has every class. A heart beats, rupees only glint. When he takes it, its light goes into him |
| A door falls shut behind him | `oLink.GoingThruClosedDoorID`, `Door::status` | light of the last room falls in with him and is cut off by the door. Dust under it. The room gets colder as long as something in it keeps him there (`oEnemyTrap`) |
| It opens again | `Door::status` | light falls in through all of them, and the room breathes out |
| A locked door | `Door::status` | a glint and golden sparks at the lock |
| A secret is found | `Door::status` | light comes through the dust, onto the rubble, and stays a while |
| A switch shows something | `visible` of a chest, a crystal or a warp | light that goes up from it, a ring, and dust |
| A curse | `oCursed`, `global.Cursed` | the room turns violet, a light only on him and on who laughs at him. Smoke goes into him, and he is grey. When the curse ends, the smoke leaves him again |
| The stairs | `oLink.DescendingPhase`, `image_index`, and after the change of the floors that he walks by himself | the light of the next floor comes up to him while the room goes dark around the door. Then one sees him on a stair in a round well, with his own warm light: above him is that of the floor he has left, below him that of the next one. The room opens around the door through which he comes |

What goes wrong, and what helps (`staging_states.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| He dies | the numbers of `oLinkDeath` | the last light is on him. While he turns, the room is red and dim, and one fire after the other goes out, the furthest first, each with its smoke. When he lies there it is cold. What the player decides is written over this picture |
| A pendant brings him back | `PendantAni`, `FadeToWhite` | light comes out of him and spreads, the fires burn again as it reaches them, and behind it the room has its colours |
| A fairy over her water | `oFairy_Health.DB_Started`, `Add` | everything sinks into the light of the water, drops of light go up from it. Her light wanders over to him and warms him. In this view she fades when she goes, in the flat one she flickers |
| A star makes him invincible | `oLink.State`, `LampLightR` and the others | the light around him follows the colours that the game gives him, but slowly and always as strong, so nothing flickers. A little of it stays behind where he runs, and it gets weaker when the music does |
| He falls over an edge | `oLink.State` | the edge breaks away under his feet, and the pieces go down with him. Where he finds himself again, dust goes up |

Bosses (`staging_bosses.cpp`). `look_at_boss` says in which of these phases a fight is:

| Phase | What is seen |
| --- | --- |
| He waits | the room is dark and cold, and the only light falls on him, through holes in the vault. It stays there afterwards, weaker |
| He wakes | his eyes begin to glow, and dust comes down |
| The fight | the light of the room is back, a little less than elsewhere, and the eyes stay |
| He gets furious | everything has the colour of his eyes |
| He breaks | a short light and pieces of what he was made of, for every explosion of the game |
| It is over | it gets warm. What he has guarded shines, and the light through the vault shows where he was |

All of them have these phases, and each has the light of the floor on which he lives (`kTones`): cold light through a grate over each of the knights of stone, a late sun through the broken vault on the sand of the worms, steel grey around the large worm, violet around the wizard, and that is his own. One colour of light for the room, and the eyes are the only thing in another. What each does himself is in `staging_fights.cpp`, a function to look at him (`look_at_…`) and one for what is seen then (`face_…`):

| Boss | What is his own |
| --- | --- |
| The six knights of stone (`oBoss_Armos_C`) | their eyes begin to glow one after the other. When they jump, everything shakes loose above them. The last one is furious |
| The worms in the sand (`oBoss_Lanmola_C`) | first there is only sand, and some of it trickles from the edge of the hole in the vault. Where one comes up, the sand trembles before, and then it flies |
| The large worm (`oBoss_Moldorm`) | one sees nothing but its outline, until two eyes open. A little light stays on it, because it is as dark as its room |
| The wizard (`oBoss_Aghanim`) | light runs into his hands before every shot, and rings where he goes and comes. His ball of gravity draws all light into it |

Places (`staging_places.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| The tent | `oSaveTent.DB_Started`, `oSaveTentFire.FireLit` | evening comes while he is asked. When he lies in the tent it is night: the torches go out, a cold light falls in through the way on, and all that is warm is his fire and the tent. This is the picture that is kept with the saved game |
| The wishing stone | `oFairy_Queen` | the water shines like the stone, light goes up from it, and in it she appears. The two gifts shine like it |
| A warp | `global.Mosaic_SizeIndex`, `Mosaic_Type` 0 | mist of the area closes around him and turns, the picture twists, and where he comes out it opens again. The game's picture of large squares is not drawn here |
| He strikes somebody who is under current | the same with type 1 | everything goes dark and blue, and light runs over the picture from him |
| Out into the open, and back under a roof | `relief.meadow` of the room | the eyes need two seconds: outside it is too bright at first, inside too dark. Every door that leads out lets the day fall in (`leads_out`) |
| A machine with a game | `global.ArcadeVP_Show`, `oArcades.State` | its screen goes on like a tube, large over the room (`NovaArcade.gml`), and the room behind it goes soft and lies in the colours of that game |
| A new floor | after the stairs | its own mist and what is in its air at the edges, for five seconds |
| A gem in the pond | `oGem`, `oGemPondWater`, `oZora` | the water has the colour of the gem for a moment. After the second one it begins to shine from below, rings run over it, and Zora comes up in that light |

Those who talk to him (`staging_people.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| Somebody talks | `DB_Started` of whoever is near him while there is a message | the two stand in the light, everything around them steps back a little, and the camera comes near. How it looks around them depends on who it is (`kManners`) |
| The dead king | `oVillager_King.Alpha` | for as long as he is there it is night in the village, and all light comes from him |
| The old woman and the letter | `oNPC_OldLady.State`, `TurningGreyAlpha` | while he reads to her it is warm, and there are only the two of them. Then the light goes out of the room as the colour goes out of her, and one small light leaves her and rises. The room stays like that |

The end (`staging_ending.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| The last gate | `oCrystalEnd` | the hall goes dark, and the light of three crystals is in it. Each strikes the gate, and light comes out of the gate and swallows the picture, where the flat one turns white |
| The wizard is dead | `oAghanim_End` | for a moment nothing. Then morning comes: a warm light grows around the hero, and small lights rise from the floor. When the flat picture goes dark, the last of the light stays on him |
| The last picture | `oAghanim_End.EndGraphics` | he stands on a hill before the castle and holds up what all of it was for, while it gets day behind him (`NovaEnd.gml`, `shd_NovaDawn`). The words come one after the other and are there before the game lets anybody go on |

A door that opens, or a chest that appears, is known because the view remembers the picture before. After a jump of the camera everything counts as it is.

## The place of the title

`Vista` (`vista.h`) draws a place that is no room of the game: a clearing at night, an old road, a bridge and the gate of the castle in its moat. It is behind the title and, out of focus, behind the main menu, also for players of the flat picture. The scene, the light and the lens are those of the rooms. The game's scripts say in every step how it looks and draw the hero for it (`NovaVista.gml`), the program has functions with the same names (`library/vista.cpp`). What happens when is in `NovaTitle.gml`, because it follows the music, and how the camera moves on into the menu in `NovaMenuPlace.gml`.

| What | Code |
| --- | --- |
| Land, road, bridge, forest and meadow, built by hand as a `RoomModel`, and where rain can land in it | `clearing` |
| Walls, towers, roofs and the gate, of faces that each take a piece of a picture | `castle`, `masonry` |
| Night, stars, moon, clouds, mountains, woods, mist and strokes of lightning | `backdrop`, `sky_shaders.h` |
| Rain with its rings, drips, and leaves in the wind | `weather` |
| Its pictures: `sNovaPlace` for the ground and the stones, `sNovaPlace_Sky`, `sNovaLantern` in the hero's hand. `tools/place_pictures.py` paints them, with `place_castle.py`, `place_masonry.py`, `place_ground.py` and `place_sky.py`, and writes down what lies where | `place_parts.h` |

- **The camera** is much lower than the game's, 61 degrees off the vertical and 1000 pixels away (`TiltedCamera::take`), so there is a horizon. It shows 400 x 300 pixels of the game, on wider and on upright screens more. The land goes on from column -176 to 880, which is enough for 32:9.
- **The sky** consists of layers that each lie so and so far away. They are laid out for the camera's place at the end of the title, `Backdrop::find` says where they are for another one. So they move against each other when the camera sinks down to the clearing. When the storm ends, its clouds break up around the moon first.
- **Sharpness** is a row of the picture, as in the rooms. What lies on the ground has its own row, what stands that of its foot, and the layers of the sky one that is chosen by hand. The menu asks for more blur and for rows in which nothing is.
- **Its pictures are finer than the game's:** three pixels for one of the game (`kPlaceFine`), as fine as the leaves and blades. All places and sizes in the code stay in pixels of the game. `Scene::refine` gives the canvas of the flat pictures and that of their relief as many pixels as the window can show (`Atlas::fine`), and the shaders then read them as they are, without the edges of pixels (`Fine`). Small windows get the sky from a copy of half its size, or it would crawl. The hero and his lantern are figures and stay in pixels.
- **The flat pictures** do not change, so they are drawn once. Those of light and shadow show as much of the land as the camera sees, in steps of 16 pixels, so that nothing crawls while it moves.
- **Its canvas** has the pixels of the window, in the lighter qualities 2 to 4 for one of the game (`Vista::canvas_for`). Nobody sees the first pictures of the title, so an unknown computer is measured there, and a change of quality waits for such a moment.
- **Without a window:** `tools/title_pictures.py setup` takes the pictures for the page that is shown while the original is loading, `wide FOLDER` those for the home page. *After the place has changed they have to be taken again.* Any other view of it: `--do "690 page NovaStill_Place" --do "690 set global NovaStill.x 300"`, see `tools/stage/scripts/NovaStill.gml`.

## Quality

| | Smallest | Light | Full |
| --- | --- | --- | --- |
| Models, moods, lamps, halos, embers, lens, leaves and blades in the wind, rain, puddles | yes | yes | yes |
| Trees and bushes | pictures on nets that the wind bends | the same | every leaf by itself |
| The meadow | pictures on cards that the wind bends | the same, in the shadows of the floor | every blade by itself, wet ones shine. It lies where Link has walked |
| Light on what stands | at its corners | at its corners | for every pixel, with the relief of its drawing |
| Figures | one light for each, a dark side, legs in water | and round, lit from two sides | every lamp for every pixel, metal, ice, fine structure |
| Light on level floors | from a canvas with a point for 4 x 4 pixels | from one with a point for each, with the relief of the drawing | for every pixel of the screen |
| Shadows | where something touches the floor, and of leaves outside of the picture | and of the main light | and of four lamps |
| What walls keep of the light of lamps, what floors throw back, light that falls in through windows and gates | yes | yes | yes |
| Water, blood, lava | a web of light, glitter, foam and a bank | and stones and weeds on the bed | and waves that bend what lies below, bubbles in lava |
| Rings on puddles and water | drawn with the rain | by the shader | by the shader |
| The castle behind the forest in the puddles | yes | yes | yes |
| Skins of surfaces | two texels for a pixel of the game, lit from one side in their picture | the same | three, with heights that every lamp lights |
| Other things in water, puddles and polished floors, fine structures of matter | | | yes |
| Frozen figures | in a plain block | in a plain block | in one with edges and folds that they are seen through |
| Rain: drops at a time, in the mean and where it pours | 120, 250 | 210, 440 | 640, 1300 |
| Mist over the ground where it pours | | yes | yes |
| Moon, shadows of clouds, lightning, torches of the castle | yes | yes | yes |
| Fog between the trees | as more haze | where it is thick | yes |
| Wet ground | shines in the light of lamps | the same, with the relief of the drawing | and draws every lamp out into a long line |
| Wet leaves | show the sky and the moon in their pictures | the same | show them where they are now, and the lamps |
| Mud | flat, with threads of water | the same | lies in lumps that shine, and keeps the prints of feet |
| A rim around wet figures | | | yes |

The fourth quality, *best*, has everything of the full one and draws it finer, for computers with time to spare. In shaders `BEST` is defined for it beside `FULL`, and `is_full(quality)` is true for both.

**A new effect in the two lighter qualities** gets a simple version of the same shape, or it is left out. What can be worked out at a corner of a model or on a canvas of the flat pictures belongs there: these stay as small as they are when the screen gets larger. A level floor has the size of the picture, so every read in its shader counts for all pixels.

The player can choose (`global.NovaHDQuality`: 1 smallest, 2 light, 3 full, 4 best). 0 leaves it to the program (`quality_choice`):

- The first picture of the game is black. On an unknown computer it is drawn a few times, for at most 0.3 seconds, in the light quality. That gives a first guess, rather too low than too high.
- Then every 15th picture is timed until there are three verdicts, each from nine pictures. A picture may take 10 ms, the rest of a sixtieth belongs to the game. A quality with which the pictures still come in time is kept. The best one costs more than twice as much as the full one, so it is only taken where a picture in full quality needs less than 4 ms.
- Below the smallest quality there is nothing, so where that is too slow it gets fewer pixels, down to 2 in a row for one of the game. A screen with 720 rows asks for 3, which is more than twice as much work.
- Later it only looks again if a fifth of the pictures in ten seconds come too late.
- It changes only on the way into another room, and only when the shaders for it are translated, one every fourth picture.
- The result is kept in `options.ini`, `[Display] HD2DMeasured="QUALITY SCALE FINE"`: the quality, the size of the window for which it was found, and how many pixels of the scene there is time for. With another size of the window it is measured anew.
- Tests (`--steps`) never measure and always draw in full quality. `--time` says at the end what was chosen.

## Interface

What lies over the picture, messages, hearts, names of places, prices, prompts and "Game Over", is drawn by scripts of the game in pixels of the screen: [INTERFACE.md](INTERFACE.md).

## Where is what

Every header begins with what it is for, and `*_shaders.h` have the shaders of what they are named after.

| | |
| --- | --- |
| The picture as a whole | `hd_view`, which the program calls, `scene`, `standing`, `lens`, `camera`, `atlas`. `look` tells the shaders the light, `shader_set` puts them together, `shaders.h` has the pieces that they share |
| What the game says | `level` (rooms, doors, stairs), `things`, `thing_types`, `read`, `sheet`, `room_cells`, `cover` |
| Models of rooms | `rooms` and `room_builder`, one part of the work after the other. `relief`, `relief_builder`, `walls`, `wall_faces`, `wall_tops`, `roofs`, `slopes`, `stairs`, `wall_meshes` |
| Stones of dungeons | `paving`, `wear`, `wall_stones` |
| On their walls | `carvings`, `carving_faces`, `hangings`, `wall_frame`, `wall_pictures`, `wall_things` |
| Their doors | `door.h`, `doorways`, `door_carvings`, `door_drawing` |
| Scenery | `props`, `prop_builder`, `prop_shapes`, `pieces`, `solids`, `forms`, `solid_things`, `chest`, `modeller`, `models`. The outer wall of the castle: `rampart`, `rampart_stones` |
| What grows | `flora`, `plants`, `leaves`, `crowns`, `clipped`, `garden`, `hedges`, `wild`, `wayside`, `plant_page`, `growth`, `meadow`, `meadow_builder`, `meadow_pictures`, `planter`, `trail`, `wind` |
| Figures | `figures`, `figure_page`, `figure_light`, `figure_matter` |
| Light | `lighting`, `lamps`, `mood`, `tones`, `light_map`, `shadows`, `openings`, `boughs`, `sunbeams`, `thrown_light`, `mirror`, `matter`, `night`, `fog`, `torches` |
| Skins | `structure`, `skins`, `skin_store`, `skin_pages`, `thing_skins`, `room_picture`, `tile_pictures`, `thing_tiles`, `outlines`, `own_tones`, `skin_painter`, `fine_structures`, `skin_hands`, `skin_texture.h`, `skin_shaders.h` |
| Water and lava | `water`, `falls`, `rings` |
| Weather and effects | `storm`, `rain`, `rain_drawing`, `effects` and its parts, `particles`, `particle_drawing`, `bands`, `marks`, `sparks` |
| Moments | `staging` and its parts (`_beginning`, `_doors`, `_finds`, `_states`, `_bosses`, `_fights`, `_places`, `_village`, `_people`, `_ending`), `stage`, `glows`, `fringe`, `stairwell`, `far_castle` |
| The place of the title | `vista`, `clearing`, `castle`, `masonry`, `backdrop`, `weather`, `place_parts.h` |
| How well it is drawn | `quality.h`, `quality_choice`, `fitting` |
| Threads of water and prints of feet on wet ground | `rills`, `prints`, `mud_shaders.h` |
| Small helpers | `vector.h`, `chance.h`, `own_chance.h`, `soft_noise.h`, `paint.h`, `made_pictures`, `shader_tools.h` |

## What it costs

Averages of 400 steps through the rooms of a floor, or of the title while its storm ends, at 640 x 480 (`test_view_frame`). No target is entered twice, but for one that the game itself enters again on floors 10 and 13. Reads are those that the shaders really do, for each pixel of the screen, and the most in one picture.

| Floor | Quality | Calls | Targets | Draws | Corners | Screens filled | Reads | at most |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| the title, in every view | smallest | 399 | 11.0 | 43 | 39,034 | 7.6 | 11.1 | 12 |
|  | light | 583 | 13.0 | 60 | 88,589 | 9.0 | 19.6 | 21 |
|  | full | 922 | 15.0 | 109 | 643,138 | 11.7 | 28.9 | 30 |
|  | best | 916 | 15.0 | 108 | 643,216 | 18.8 | 42.8 | 46 |
| 0, the forest in the storm | flat picture | 118 | 4.0 | 22 | 20,065 | 20.7 | 21.1 | 21 |
|  | smallest | 504 | 15.0 | 61 | 47,924 | 8.9 | 14.4 | 15 |
|  | light | 882 | 17.0 | 97 | 69,932 | 12.3 | 20.7 | 21 |
|  | full | 1300 | 19.0 | 174 | 707,764 | 22.8 | 52.9 | 55 |
|  | best | 1306 | 20.0 | 175 | 707,886 | 38.9 | 76.5 | 80 |
| 6, the village | flat picture | 197 | 4.0 | 31 | 23,031 | 11.2 | 11.6 | 15 |
|  | smallest | 703 | 14.5 | 87 | 70,252 | 7.0 | 12.3 | 16 |
|  | light | 897 | 16.7 | 106 | 88,189 | 7.6 | 14.8 | 21 |
|  | full | 1059 | 19.4 | 132 | 88,072 | 11.1 | 43.7 | 50 |
|  | best | 1066 | 20.4 | 133 | 88,094 | 15.1 | 54.4 | 64 |
| 10, the mines | flat picture | 224 | 4.5 | 40 | 21,658 | 13.1 | 13.9 | 21 |
|  | smallest | 674 | 15.2 | 88 | 54,040 | 8.3 | 13.1 | 20 |
|  | light | 774 | 17.5 | 94 | 59,162 | 8.6 | 14.4 | 23 |
|  | full | 916 | 20.5 | 114 | 58,344 | 11.9 | 41.2 | 53 |
|  | best | 920 | 21.5 | 115 | 58,230 | 15.2 | 49.7 | 64 |

The other floors lie close together: 11 to 12 reads in the smallest quality, 12 to 13 in the light one, 40 to 43 in the full one, 48 to 52 in the best one, and 500 to 750 calls in the smallest one. In a room with much water it can be up to three reads more, seven in the best quality.

**The limits** are 17 reads in the smallest quality, 26 in the light one and 85 in the full one, in the mean of every floor. `test_view_frame` fails above them. The most expensive place is the forest in the storm.

**Weak chips.** A Mali-G31 at 480 MHz has time for about 52 reads and some 300 steps of arithmetic for each pixel of 640 x 480 in a sixtieth of a second. So reads are not what holds it up, arithmetic is. If no shader could leave anything out, floor 0 would ask for about 600 steps in the smallest quality and 1500 in the light one, counted in what Mesa makes of the shaders for an Intel chip, of which a third only moves numbers. Most pixels do leave out water and puddles. That makes the forest the place where the smallest quality is at its limit on such a chip. It draws fewer pixels there if it has to (see *Quality*), and the game keeps its pace even if a picture comes late. The light quality is for chips that are four times as fast, like a Mali-G52. *Not measured:* a real Mali.

**The processor** works 0.2 ms on a flat picture of floor 0, and 0.5, 0.7 and 0.8 ms in the smallest, light and full quality. That is on one core of a new laptop, which is ten to fifteen times as fast as a Cortex-A35.

What keeps it cheap:

- Nothing is drawn twice except shadows and mirrored pictures, and only where something can be seen of them.
- The small canvases of the flat pictures, of light, water and shadows have the same size on every screen.
- What needs many steps, like the wind, is worked out at corners. What needs reads is behind an `if` on what a place is: puddles only on bare ground in the rain, water only near a shore.
- What grows is a picture in the two lighter qualities. Every leaf by itself would be 700,000 corners in the forest instead of 48,000.
- Meshes of rooms and rain are sent once, and drawn with few calls. Plants and other scenery have a shader each and stand behind each other row by row. Every second row begins with the other kind, which halves the changes between the two.
- What lies past an edge of a view is not sent (`Graphics::is_beside`). The game draws all layers once more for the view that only has the panels beside the playfield, and in the village that was a third of all calls of the flat picture.
- Nothing is read back in the middle of a picture. `Graphics::read_sent` gives what the last picture has left on a canvas, before that is painted over.

On an Intel Arc B390 a picture takes 0.4 to 0.6 ms in the lighter qualities, 0.7 in the full one and 0.9 in the best one. In the forest, where every leaf is drawn by itself, those two take 1.5 and 1.9.

## Tests

- `test_view_cells`, `test_view_relief`, `test_view_props`, `test_view_plants`: what tiles mean, walls, scenery and what grows, without a window and without the game.
- `test_view_shapes`, `test_view_hangings`, `test_view_figures`: turned and forged bodies, what hangs on walls, light on a figure and its place on the page.
- `test_view_meadow`, `test_view_rampart`, `test_view_rills`, `test_view_prints`: where grass grows and lies, the castle's outer wall, threads of water and footprints.
- `test_view_hangings`, `test_view_rooms`: what hangs on walls, on every place of some small rooms and in rooms as the game lays them. The stage command `keep` writes the shape of the room that one is in, and with a folder of these in `KEPT` the second one goes through all of them.
- `test_view_skins`: lines go away and holes stay, every stone has its tone, structures go on past their edges, outlines are clean, and what must be read stays clear.
- `test_view_light`, `test_view_quality`: lamps, moods, the choice of quality, the size of the scene.
- `test_view_night`: clouds and lightning. No stroke more than the game has, none longer, and nothing that jumps.
- `test_view_place`: the title's place. Everything stands where it should, rain lands on it, the sky moves less than what is near.
- `test_view_wind`, `test_view_rain`: the gusts, and that every splash and every ring has its drop, at its place and in its step.
- `test_view_particles`: what flies through a room stays between its walls and comes to rest on the floor.
- `test_view_stage`: what a moment may ask of the picture, the camera that comes near, the way through a hole in a wall, the castle in the puddles.
- `test_draw_recordings`, `test_draw_tiles`: what the view needs of `draw/`. The second one compares pictures and needs the game.
- `test_view_shaders [REFERENCE]`: whether every shader works in every quality, also with the least that a graphics processor may offer, and also those that paint what everything is.
- `native_shaders.py`: every variable of a shader has a value where it is declared. One without a value is 0 on most chips and anything on others: black specks on some floors.
- `test_view_frame REFERENCE FOLDER [FLOOR] [WIDTH HEIGHT] [shaders | hardware]` runs the recorded game through ten rooms, or shows today's title if FLOOR is `title`, and counts what the view asks of OpenGL. It fails if a target is entered twice, if a picture takes more than it should, or if something is left behind when the view is switched off. `shaders` shows every target and shader, `hardware` measures this computer's graphics processor.
- That the view never changes the game: run a recorded tour with `HD2D="1"` and `"0"` in `options.ini` and compare what the game writes.
- For crashes: `tools/random_play.py --view` with a program that has the sanitizers.

With the light of another graphics processor single pixels differ, so pictures of the view are for looking at, not for comparing them exactly.

## What belongs together

Whether an area is one world is seen by looking at it. Which thing in 360 rooms is the one that does not belong is easier to measure. With the option `--kinds` the program draws the moment of a shot a second time, and then each kind of thing has one plain colour, without light, blur or fog: figure, enemy, item, shot, ground, wall, top of a wall, door, thing, plant, liquid, flame, and what is around the room. The table is in `kinds.h`. Every other colour belongs to what lies over the picture.

| | |
| --- | --- |
| One place | `scene.py NAME --at 6:1 --shots 260 --kinds` lays both pictures side by side, in every quality and in the flat view (`--quality 0`) |
| Every room | A gallery with `--kinds` has them in its folder `kinds` |
| What sticks out | `tools/kinds.py GALLERY [--flat GALLERY] [--against GALLERY]` |

`kinds.py` says for every area and kind how much of the picture it is, how light, how full of colour and how fine. What it is measured by holds for the whole world: nothing is lighter than everything together in its area, the middle one of the colours is quiet (up to 20, over sand and fire 35), the strongest twentieth of them lies between 30 and 55, and detail is as fine as in the entry scene. Then it lists, the worst first, what sticks out: areas, rooms that are also different from their own area, rooms with tops of walls that are lighter than floor and walls, and figures, enemies and items that stand out less from what is around them than in the flat view. The last lines are one number for how far each area is from where it belongs, and one for how far its rooms are from each other. With `--against` an older gallery stands beside them: after a change both should have become smaller.

How it works: the scene is drawn as always, and its shaders decide as always what is there and what is hidden. `Kinds` only puts others in their place that end in another way: they ask the shader whether something is there, and paint what it is. So a new effect needs nothing. A new *shader* of the scene gets a line in `kSceneShaders`, or it shows up in its own colours. A new *object* of the game counts as a thing until it has a line in `kObjects`. In the flat view (`flat_kinds`) every tile map and every thing is painted by itself. There only the layer of a tile is known, so paths count as liquid and furniture as walls, and the price of goods belongs to them. Nothing of this exists in a game that is played: without the option it costs a comparison for each thing that is drawn.

## What was looked at

When each part was made, at 1280 x 960 in full quality, beside the flat picture of the same moment:

- **Rooms:** every room of the floors 1 to 13 (random seed 1) and all twelve save rooms. The field before the castle in the rain, with lightning. The village with its houses, shops, pub, caves and both arcades, the town of the dwarves.
- **Ways:** doors in all four directions, stairs inside of rooms, stairs and holes to other floors, the warp of the desert, the flight over a floor, dark rooms beside lit ones. Eight recorded walks were measured picture by picture: nothing jumps that does not in the flat picture.
- **Bosses:** Armos, Lanmola, Moldorm and Aghanim from their arrival to their death, with what they leave behind, and the end.
- **Link:** sword, hits, falling, death and Game Over, chests and everything he holds up, all things to use (bow, boomerang, hookshot, rods, medallions, canes, cape, mirror and so on), pots lifted, carried, thrown and broken.
- **Things:** 193 kinds of objects where the game places them (random seeds 1 to 8), the others put into a room one by one. Bombs and opened walls, blocks to push, switches, spikes, rollers, moving floors, mine carts, crystals, pedestals and rod chargers with Link in them, books, skulls, tombs, prisoners, shopkeepers.
- **Over the picture:** messages, signs, the map, menus, a round at each of the arcade machines, whose pictures are exactly those of the flat view, the save tent (used, saved, quit, continued).
- **In the smallest and the light quality:** the 21 cases of `hd2d/cases`, bosses, chests, pub, arcade, doors.
- **In grey:** three moments of every floor.

Once more when the looks of all parts had come together, in the smallest, the light and the full quality:

- **The first minutes** in motion, from the black screen over the title and the forest in the storm to the hole in the castle's wall.
- **Every room** of the floors 1 to 13 (random seed 6) as a gallery, and every room with its kinds (see above).
- **99 moments** that others had staged for their parts: bosses, chests, shops, doors, stairs, weather, what Link uses and holds up.
- **Who is hidden:** a build that paints every figure in one colour counted in 335 rooms and in random games how much of each can be seen, in every quality beside the flat view. Nobody is hidden who should not be: what is seen less stands behind something, lies deep in a wall's mouth, or is a thing for sale whose price is now a tag of its own.
- **Dark rooms, prices, blocks, bridges, water** in every quality beside each other.

## Known and left

- Thin blue lines beside the green floors of the Water Temple count as water, a little.
- In the dark cave of the village the water beside the bridge has a lighter strip.
- What stands right behind tall furniture is partly hidden. The player shines through.
- A shot that is still deep in a wall's mouth is only seen when it comes out.
- The smallest and the light quality were never seen on a real Mali. What is said about it above is worked out.
