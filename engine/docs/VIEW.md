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
| c | structure | how the drawings go up and down: bright pixels stand out | full | `structure` |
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

**Rooms** (`rooms`, `room_builder`): every room that touches the picture has a model. One that comes near is built ahead, a part of the work in every picture, so none takes longer than 4 ms on a PC. A model is built anew if its tiles have changed, for example when a bomb opens a wall. A room that is entered or left fades (`RoomModel::present`).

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
| `kStairs`, `kSmall` | stairs, crystals and mushrooms. They have tables of their own | |

The last number says on which layers this counts: the same tile can be a roof over the player and a wall below.

**Whole pieces.** A table that is cut out along its drawing looks like a card. So `kPieceTable` (`pieces.cpp`) knows most of the furniture as a whole, with the parts it is made of (`solids.h`): boxes, round pots, balls, bars that lie, cards. Each part says which columns and rows of the picture are its top and which are its front. What is drawn becomes the top and the front, and the sides show the pixels at its edge. `forms.cpp` does the same for things of the game that are as solid: pots, chests, blocks, statues that move. `kUponTable` has what stands on furniture.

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

**A crown** (`crowns`) is not one ball: some boughs bulge and leave dark gaps between them, each has a time of its own in the wind, and its leaves have three sizes. There are `kTreeVariants` of every tree, and a place in the room chooses one. A gust pushes the crown away, it stays there and swings back. The foot of a trunk never moves.

**The castle's outer wall** (`rampart`) is not raised tile by tile. Its cells only say where it runs. Along that line `Rampart` builds a plinth, a front with buttresses, a coping, a way with battlements and a round tower at the corner. Its stones are painted at the start in the colours of the game's wall (`rampart_stones`), courses, moss, slits and cracks around the place that a bomb opens. What the game puts on the wall or draws over it finds its place as before. In the rain water runs down between the stones. `threads` says where, for the paint and for the water.

**What hangs on walls**, shields and banners and pipes, comes forward from them (`carvings`, `hangings`). The lights and the curtains of roots, which change while one looks, have models of their own (`wall_pictures`, `wall_roots`, `wall_things`). All of them stand on a `WallFrame`: a drawing on one of the four walls as its own small room. It also knows where its wall ends. In the flat picture two walls meet in a corner at 45 degrees and what hangs there is cut in half. In the room they lean back, so it is cut where the other wall stands before it.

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

`water` takes the shape of the game's own tiles and finds the way to the shore, for both floors side by side. The shader of the relief paints the surface with it (`water_shaders.h`): the bed that is seen through it, a bank in the north, foam at the shore, a web of light, rings. `look_of` has the colours of each liquid. Lava is drawn before the lower floor and shines through where that is open. `falls` are streams that run over an edge and down the wall.

The canvases are drawn again only when the camera has gone 16 pixels or a room has changed, and only in the parts where a liquid can be near.

## Light

`lighting` collects what lights a picture, `mood` has the numbers for every floor.

**Lamps.** The game keeps up to 48 lights for each room and one for Link in the dark. Torches are white there and become warm here. A lit room also gets some light in its middle, a house daylight at its door, and Link a small lamp in the rain, which the flat picture does not have. The eight strongest near the picture count (`lamps`). One that comes or goes fades, and four of them throw shadows. The light comes from a place a little above the flame, so that it reaches the wall behind it, but its halo is around the flame. One that stands on scenery itself throws only the shadows of figures.

**Dark rooms** (`Rooms[i].Lighting`) already have the game's own light in their flat pictures, exactly as far as it reaches. There the view adds nothing: its main light, haze, glow and the look of water fade out, only shadows and warmth of the lamps stay.

**Moods** (`kMoods`): light from everywhere and from one side, the glow behind the room, haze, beams, colours of the finished picture, and how much there is of polish, leaves, clouds, mist and so on. There is one for each floor 0 to 13, the night in the rain and houses. Boss rooms make that of their floor harder and redder, the rooms in which the game saves warmer and calmer. All of a mood are numbers of the same kind, so two can be mixed: while the camera moves from one room to the next, the air has a part of both, as much as is seen of each.

**What a surface does with it** (`kLight`, `kDull`, `kShine` in `shaders.h`): what is dull, what shines, and the surroundings that are seen in what is polished. All shaders ask the same functions, so a pot on a floor looks as if it stood there.

**Limits.** Too much light at one place would turn everything white, so the sum is limited softly (`limited`, `shoulder`). A figure gets at least 0.88 of its light in every colour, so that a red lamp does not hide a green tunic, and the edge towards the strongest lamp is brighter.

**The shaders** are texts in the headers `*_shaders.h`. `shader_set.cpp` puts them together from their pieces for each quality: `FULL` is defined in the two upper ones, `BEST` in the uppermost, `SMALL` in the smallest. Things that the game draws with its own shader `shd_PixelRender` get a second version of that, with our light behind it. Rules: GLSL ES 1.00, at most eight textures and eight varyings, only ASCII, `smoothstep` from the lower to the higher edge, repeated textures with powers of two.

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
| `glows` | light that is only added (`glows`): a pool, a ring, a carpet that falls out of an opening onto the floor with the shadow of whoever stands in it, shafts, rays, sparks, the floor behind a hole in a wall |
| `back`, `light`, `lamps` | how far the room steps back into the dark, and what its own light is multiplied with |
| `spot` | a place that stays as it is, while everything around it gets darker, blurred, grey, or warm |
| `tint`, `saturation`, `corners`, `veil`, `turn` | the finished picture as a whole |
| `near` | the camera comes near to that place. It always comes back exactly, and never goes further away |
| `castle` | how large the castle behind the forest is, which puddles show (`far_castle`) |

Rules for whoever stages something:

- *Nothing takes time of its own.* What is seen follows a number of the game: the picture of an animation, the radius of a circle, how long somebody has been in a state. If that is too short for something, it is left out.
- What the game does not count itself goes softly to and fro (`Ease`), in pictures and not in steps, because it goes on while the game waits. It has to look right as well if it is interrupted in any picture. After a jump of the camera nothing goes on that belongs to the place before.
- Of several spotlights the one that takes more light away counts, so nobody has to know of the others.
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

## The place of the title

`Vista` (`vista.h`) draws a place that is no room of the game: a clearing at night, an old road, a bridge and the gate of the castle in its moat. It is behind the title and, out of focus, behind the main menu, also for players of the flat picture. The scene, the light and the lens are those of the rooms. The game's scripts say in every step how it looks and draw the hero for it (`NovaVista.gml`), the program has functions with the same names (`library/vista.cpp`). What happens when is in `NovaTitle.gml`, because it follows the music, and how the camera moves on into the menu in `NovaMenuPlace.gml`.

| What | Code |
| --- | --- |
| Land, road, bridge, forest and meadow, built by hand as a `RoomModel`, and where rain can land in it | `clearing` |
| Walls, towers, roofs and the gate, of faces that each take a piece of a picture | `castle`, `masonry` |
| Night, stars, moon, clouds, mountains, woods, mist and strokes of lightning | `backdrop`, `sky_shaders.h` |
| Rain with its rings, drips, and leaves in the wind | `weather` |
| Its pictures: `sNovaPlace` for the ground and the stones, `sNovaPlace_Sky`. `tools/place_pictures.py` paints them and writes down what lies where | `place_parts.h` |

- **The camera** is much lower than the game's, 61 degrees off the vertical and 1000 pixels away (`TiltedCamera::take`), so there is a horizon. It shows 400 x 300 pixels of the game, on wider and on upright screens more. The land goes on from column -176 to 880, which is enough for 32:9.
- **The sky** consists of layers that each lie so and so far away. They are laid out for the camera's place at the end of the title, `Backdrop::find` says where they are for another one. So they move against each other when the camera sinks down to the clearing. When the storm ends, its clouds break up around the moon first.
- **Sharpness** is a row of the picture, as in the rooms. What lies on the ground has its own row, what stands that of its foot, and the layers of the sky one that is chosen by hand. The menu asks for more blur and for rows in which nothing is.
- **The flat pictures** do not change, so they are drawn once. Those of light and shadow show as much of the land as the camera sees, in steps of 16 pixels, so that nothing crawls while it moves.
- **Its canvas** has the pixels of the window, in the lighter qualities 2 to 4 for one of the game (`Vista::canvas_for`). Nobody sees the first pictures of the title, so an unknown computer is measured there, and a change of quality waits for such a moment.
- **Without a window:** `tools/title_pictures.py setup` takes the pictures for the page that is shown while the original is loading, `wide FOLDER` those for the home page. *After the place has changed they have to be taken again.* Any other view of it: `--do "690 page NovaStill_Place" --do "690 set global NovaStill.x 300"`, see `tools/stage/scripts/NovaStill.gml`.

## Quality

| | Smallest | Light | Full |
| --- | --- | --- | --- |
| Models, moods, lamps, halos, embers, lens, leaves and blades in the wind, rain, puddles, the eye that follows Link | yes | yes | yes |
| Trees and bushes | pictures on nets that the wind bends | the same | every leaf by itself |
| The meadow | pictures on cards that the wind bends | the same, in the shadows of the floor | every blade by itself, wet ones shine. It lies where Link has walked |
| Light on what stands | at its corners | at its corners | for every pixel, with the relief of its drawing |
| Figures | one light for each, a dark side, legs in water | and round, lit from two sides | every lamp for every pixel, metal, ice, fine structure |
| Light on level floors | from a canvas with a point for 4 x 4 pixels | from one with a point for each, with the relief of the drawing | for every pixel of the screen |
| Shadows | where something touches the floor | and of the main light | and of four lamps |
| Water | the game's own tiles in the colours of the others (`tint_of` in `water.h`), with foam and a bank | its own colours, shore and waves | and a bed, a web of light, glitter |
| Rings on puddles and water | drawn with the rain | by the shader | by the shader |
| The castle behind the forest in the puddles | yes | yes | yes |
| Other things in water, puddles and polished floors, fine structures, panes of light on the floor | | | yes |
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
| Scenery | `props`, `prop_builder`, `prop_shapes`, `pieces`, `solids`, `forms`, `solid_things`. The outer wall of the castle: `rampart`, `rampart_stones` |
| What grows | `plants`, `crowns`, `plant_page`, `growth`, `meadow`, `meadow_builder`, `meadow_pictures`, `planter`, `trail`, `wind` |
| Figures | `figures`, `figure_page`, `figure_light`, `figure_matter` |
| Light | `lighting`, `lamps`, `mood`, `light_map`, `shadows`, `mirror`, `structure`, `matter`, `night`, `fog`, `torches` |
| Water and lava | `water`, `falls`, `rings` |
| Weather and effects | `storm`, `rain`, `rain_drawing`, `effects` and its parts, `particles`, `particle_drawing`, `bands`, `marks`, `sparks` |
| Moments | `staging` and its parts, `stage`, `glows`, `moment`, `far_castle` |
| The place of the title | `vista`, `clearing`, `castle`, `masonry`, `backdrop`, `weather`, `place_parts.h` |
| How well it is drawn | `quality.h`, `quality_choice`, `fitting` |
| Threads of water and prints of feet on wet ground | `rills`, `prints`, `mud_shaders.h` |
| Small helpers | `vector.h`, `chance.h`, `own_chance.h`, `soft_noise.h`, `paint.h`, `made_pictures`, `shader_tools.h` |

## What it costs

Averages of 400 steps through the rooms of a floor, or of the title while its storm ends, at 640 x 480 (`test_view_frame`). Targets are never entered twice. Reads are those that the shaders really do, for each pixel of the screen, and the most in one picture.

| Floor | Quality | Calls | Targets | Draws | Corners | Screens filled | Reads | at most |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| the title, in every view | smallest | 399 | 11.0 | 42.6 | 39,034 | 7.6 | 12.7 | 14 |
|  | light | 579 | 13.0 | 59.5 | 88,589 | 9.0 | 17.6 | 19 |
|  | full | 936 | 15.0 | 110.1 | 628,476 | 11.7 | 28.5 | 30 |
|  | best | 911 | 15.0 | 107.9 | 628,550 | 18.8 | 30.4 | 33 |
| 0, the forest in the storm | flat picture | 160 | 4.0 | 30.7 | 17,511 | 12.4 | 13.0 | 16 |
|  | smallest | 438 | 14.1 | 57.5 | 42,480 | 6.3 | 10.9 | 13 |
|  | light | 586 | 16.1 | 70.1 | 54,739 | 6.7 | 11.5 | 14 |
|  | full | 633 | 19.1 | 80.4 | 48,431 | 9.6 | 36.4 | 41 |
|  | best | 632 | 19.1 | 76.2 | 52,433 | 12.4 | 44.3 | 47 |
| 6, the village | flat picture | 197 | 4.0 | 30.9 | 23,031 | 11.2 | 11.6 | 15 |
|  | smallest | 655 | 14.7 | 83.4 | 65,889 | 7.0 | 12.3 | 16 |
|  | light | 840 | 16.9 | 102.4 | 84,308 | 7.6 | 15.0 | 22 |
|  | full | 1005 | 19.7 | 132.0 | 86,314 | 11.0 | 43.3 | 50 |
|  | best | 1005 | 19.7 | 132.0 | 86,241 | 14.7 | 51.8 | 62 |
| 10, the mines | flat picture | 223 | 4.5 | 39.7 | 21,661 | 13.1 | 13.9 | 21 |
|  | smallest | 571 | 15.6 | 72.3 | 50,363 | 8.3 | 13.3 | 20 |
|  | light | 668 | 18.1 | 78.4 | 55,564 | 8.6 | 14.6 | 24 |
|  | full | 787 | 21.1 | 96.5 | 54,702 | 11.7 | 38.6 | 53 |
|  | best | 788 | 21.1 | 96.5 | 54,744 | 14.8 | 45.1 | 63 |

**The limits** are 17 reads in the smallest quality, 26 in the light one and 85 in the full one, on the mean of every floor. A Mali-G31 at 480 MHz can do about 52 for each pixel of 640 x 480 in a sixtieth of a second, and its shader core has as many cycles for it. So the two lighter ones take less than a third of that, about as much as the flat picture. *Not measured:* a real Mali-G31.

What keeps it cheap:

- Nothing is drawn twice except shadows and mirrored pictures, and only where something can be seen of them.
- The small canvases of the flat pictures, of light, water and shadows have the same size on every screen.
- What needs many steps, like the wind, is worked out at corners. What needs reads is behind an `if` on what a place is: puddles only on bare ground in the rain, water only near a shore.
- Meshes of rooms and rain are sent once, and drawn with few calls.

On an Intel Arc B390 a picture takes 0.3 to 0.5 ms in the lighter qualities, 0.6 in the full one and 1.1 in the best one.

## Tests

- `test_view_cells`, `test_view_relief`, `test_view_props`, `test_view_plants`: what tiles mean, walls, scenery and what grows, without a window and without the game.
- `test_view_meadow`, `test_view_rampart`, `test_view_rills`, `test_view_prints`: where grass grows and lies, the castle's outer wall, threads of water and footprints.
- `test_view_light`, `test_view_quality`: lamps, moods, the choice of quality, the size of the scene.
- `test_view_night`: clouds and lightning. No stroke more than the game has, none longer, and nothing that jumps.
- `test_view_place`: the title's place. Everything stands where it should, rain lands on it, the sky moves less than what is near.
- `test_view_wind`, `test_view_rain`: the gusts, and that every splash and every ring has its drop, at its place and in its step.
- `test_view_particles`: what flies through a room stays between its walls and comes to rest on the floor.
- `test_view_stage`: what a moment may ask of the picture, the camera that comes near, the way through a hole in a wall, the castle in the puddles.
- `test_draw_recordings`, `test_draw_tiles`: what the view needs of `draw/`. The second one compares pictures and needs the game.
- `test_view_shaders [REFERENCE]`: whether every shader works in every quality, also with the least that a graphics processor may offer.
- `test_view_frame REFERENCE FOLDER [FLOOR] [WIDTH HEIGHT] [shaders | hardware]` runs the recorded game through ten rooms, or shows today's title if FLOOR is `title`, and counts what the view asks of OpenGL. It fails if a target is entered twice, if a picture takes more than it should, or if something is left behind when the view is switched off. `shaders` shows every target and shader, `hardware` measures this computer's graphics processor.
- That the view never changes the game: run a recorded tour with `HD2D="1"` and `"0"` in `options.ini` and compare what the game writes.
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
