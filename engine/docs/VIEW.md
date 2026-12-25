# The HD-2D view

The rooms as models under a tilted camera, lit by their own lamps. Players see the game like this unless they choose the flat picture in the options (`global.NovaHDView`). The code is `view/`, a library of its own. It reads the world, draws with `Graphics` and never changes the game: the same buttons give the same log with and without it.

Rules for everything that is changed here:

- The game's drawings come first. If an effect and a clear sight of Link, an enemy, a shot or an item are at odds, the figure wins.
- What can be seen in the flat picture can be seen here, at least as well. Dark rooms show as far as the game says.
- Whoever moves by himself, and what is small and picked up, stays a drawing in pixels. Light on it is no finer than those. All the rest is world: as fine as the leaves, blades and puddles before the castle, on every floor and in every quality ([DIRECTION.md](../../docs/DIRECTION.md), *Picture*).
- Nothing jumps. What enters or leaves the picture, a lamp or the mood of a room, fades. Only where the game's camera jumps itself, everything starts anew.
- What moves, comes or goes by itself counts the steps of the game and not the pictures (`passed.h`). A slow computer draws only every second or third step, and nothing may be slower there.
- The flat picture stays as it was, and with the option off all of this costs one comparison for a layer.

## How a picture is made

The game draws as always, with all of its scripts, as often and in the same order as without the view. `Picture::other` (`world/picture.h`) tells `HdView` before and after every layer and before every single thing on it. So the view gets everything sorted twice: by floor and by thing.

1. **Before the first layer** (`begin_view`) it finds the rooms that the picture needs and goes on building their models (`rooms`), and aims the camera.
2. **While the game draws its layers** the target is one canvas with the *flat pictures* (`atlas`), one for each floor: lower floor, upper floor, what is over the player, the ceiling. The game's tile layers go there as they are. In a dark room its shader works out the light of all lamps for every pixel of each of them. The two lighter qualities do that at the corners of the tiles (`tile_light`), which is at most 5 of 255 beside a lamp and nothing elsewhere. The tiles of scenery are left out of them and go to two pictures of their own (`TileChoice` in `draw/tiles.h`). Of water and lava only the shape is kept. What an instance draws is not drawn but recorded (`Graphics::begin_recording`), together with the place where it stands (`things`). While it draws, `Drawing::filter` asks about every sprite: the game's own round shadows are left out, and somebody else in its picture becomes a thing of its own. Everything above the ceiling is recorded, too.
3. **After the last layer** (`end`) it sorts what stands from the back to the front, chooses the lamps, mixes the moods, and then draws the picture:

| | Target | What | In quality | Code |
| --- | --- | --- | --- | --- |
| a | flat pictures | wall lights, switches, marks and other things that are part of a floor. Below the floors the tiles of the ceilings, and a cell for each solid thing | all | `scene`, `roofs`, `solid_things` |
| b | page of figures | everybody who stands like a card, in a cell of its own. From that how round the parts of a body are | all | `figure_page` |
|  | page of plants | a picture of every kind of tree, bush, tuft and flower that a room shows. Only once on a floor, and again when it begins to rain or stops | smallest, light | `plant_page` |
| c | structure | the skins of all surfaces: from where the drawing is read, how high it is there and how bright. All of it when the camera has gone some way, and otherwise what has changed. Solid things have a canvas of their own | all | `structure`, `skins`, `thing_skins` |
| d | water | how far every place in it is from the shore. Only when the camera has gone some way | all | `water` |
| e | shadows | what moves: where it touches the floor, its shadows and the marks of what is in the air, seen from straight above. In the lighter qualities also what stands still | all | `shadows` |
| f | light | how much light falls on the level floors | smallest, light | `light_map` |
| g | mirror | what stands, upside down, if there is anything that mirrors. In the lighter qualities only the castle behind the forest | all | `mirror` |
| h | scene | everything, see below | all | `scene` |
| i | small canvases | the scene blurred, and from that glow, halos, beams and mist | all | `lens` |
| j | `application_surface` | all of it through a lens: sharp in the middle, soft at both ends, haze, dark corners, colours. Then what was recorded above the ceiling | all | `lens` |

**Why in this order.** Handhelds draw in small tiles. Each change of the target makes them write all of it to memory and read it back when it is entered again. So every target is entered once in a picture, cleared, filled and left. The game's own order would ask for a change at each of its four floors. That is why the flat pictures share one canvas, and why things are recorded: they can only be drawn when the floor under them is in the scene and all lamps are known.

**From the back to the front.** There is no depth buffer, handhelds would have to pay for it and half transparent edges would need the order anyway. `Scene::draw_floors` draws this, always for all rooms that are seen:

1. The glow behind the rooms, what lies around and below them, or the night sky, and lava.
2. The lower floor with its walls, what hangs on them, then what stands there. Water that falls has its place among that, in the row where it lands.
3. The upper floor with its walls, in the same way, and mist over wet ground.
4. In rooms whose walls rise from the lower floor in one piece: what stands on the lower floor, and only now the walls between both.
5. What stands on the upper floor, in the night of the forest with sheets of fog and the castle's torches in between, each in its row. Then once more, faintly, who is hidden by it (`Standing::draw_hidden`).
6. What is over the player, like the frames of doors, and who stands on that.
7. The tops of the walls, water that falls over an edge, signs on roofs, light in the air, and what flies above everything.
8. Rain.

What stands is sorted by the row of the floor that it touches. Scenery comes in rows of tiles, things between them (`each_from_the_back`). Whatever makes a new kind of thing has to find its place in this list, and never needs a second pass.

**Canvases.** This is what every channel of them holds. All numbers go from 0 to 1.

| Canvas | Pixels | Red, green, blue | Alpha |
| --- | --- | --- | --- |
| flat pictures (`atlas`) | six of 352 x 304, one pixel for each of the game: what the game's camera shows, 48 more on both sides and 56 above. Below them the stones of walls, 120 rows for solid things and the paints of what is built | the colour as the game draws it, so a dark room is dark in it, but without the black lines | whether something is drawn there |
| ceilings (`roofs`), only where a room has none of stone | 32 of 24 x 24 | the tile of a room's ceiling, three by three times | whether something is drawn there |
| page of figures (`figure_page`): the picture | 512 x 384, one for each of the game | the colour, black lines in a dark tone of what is beside them | whether something is drawn there |
| and the shape of that, not in the smallest quality | the same | red and green: the slope to the right and down, 0.5 for none. Blue: how far it stands out from the lines around this part of the body | whether it is metal |
| page of plants (`plant_page`), smallest and light | as fine as the scene | the colour in the tone of the area, with the light that falls on each leaf | how much of the pixel is covered |
| structure (`structure`), full and best | laid out like the flat pictures, 3 texels for each of their pixels in both directions, 33 MB | red and green: from where the drawing is read, 0.5 for its own place, but on the ground how much it shines and what it is made of (see *The ground*). Blue: how high the surface is there | how much brighter than the drawing it is, 0.5 for as bright |
| the same in smallest and light | 2 texels, two bytes for each, 7 MB | red and blue: from where the drawing is read. Green: how bright it is there, with the light from the top left in it | none |
| prints in mud, full and best | one of 352 x 304 for the upper floor | red and green: the slope, 0.5 for none | how dry it is |
| water (`water`) | three of 352 x 304: on both floors, and the lava. What it is made of is a quarter and half as fine | red: its shape. Green: the same with soft edges. Blue: how many of eight rows it is below the bank in the north | the shape with very soft edges, which is how far from the shore it is |
| shadows (`shadows`) | two of 352 x 304, the lower floor on the left and the upper one on the right | red: what takes some of all light, a foot on the floor and the mark of what is in the air. Green: shadows of the first and third lamp, blue: of the second and fourth. In smallest and light green is the light that falls in through windows, and blue how much of its red the pane has kept | shadow of the main light |
| what stands still in the light of lamps (`lamp_shade`) | both floors with 32 pixels more around them, a point for 4 x 4, in full and best for 2 x 2. All of it twice: for the first four lamps and for the others. In full and best the shaders find it on the canvas of the shadows, below them | up to which height nothing of the light of the first, second and third lamp arrives, 1 for 64 pixels | of the fourth |
| what floors throw back (`thrown_light`) | both floors, a point for 8 x 8 pixels, in full and best for 4 x 4 and below the last one | half of that light | how much of the light from all sides gets there |
| light (`light_map`), smallest and light | both floors like the shadows, in the smallest quality a quarter of that in both directions | half of the light that falls there | how much of the main light shines white there |
| mirror (`mirror`) | two of 256 x 224, times 1 or 2 in both directions. In smallest and light one | what is seen in it, with its light | how much of the pixel is covered |
| scene (`scene`) | see below. A very large one is made smaller once before the lens reads it | four fifths of the light that comes from there | the row of the picture in which it stands, 0 far away and 1 close by. Nothing in the smallest quality |
| lens (`lens`): the scene out of focus | 256 x 224 on every screen, so that the blur looks the same everywhere | the scene, blurred | how much shines there |
| the finished picture while it is small, only with a single pixel for one of the game | as many as the scene | the picture | nothing |
| and the air | 128 x 112 | what glow, halos and beams add | how thick mist is, only in full and best |

What lies in textures that no canvas has made is written where they are made: noise, grain and leaves in `made_pictures.h`, how far the next wall is in `wall_map.h`, what stands still in the main light in `room_shade.h`, skins in `skin_texture.h`.

The game says how large it shows the room (`NovaShownWidth`, `NovaShownHeight` of `oRender`). The finished picture has exactly these pixels, so nobody stretches it: `application_surface` and the game's own `NovaFrame` keep their logical sizes and get as many real pixels as it takes, not the same number across and down (`Graphics::set_detail`). How large the scene is before the lens depends on the quality (`fitting`):

| Quality | Scene |
| --- | --- |
| smallest, light | whole steps, 2 to 4 pixels in a row for one of the game. The smallest gets fewer than the screen could show where there is no time for them, and a single one where two were too slow |
| full | the pixels of the screen. On one with fewer than 448 rows twice as many. On a large one it begins with 4 for one of the game, and gets finer in steps as far as there is time (`quality_choice`) |
| best | the same, and one and a half times that in both directions as long as this is not more than 2160 rows. The lens takes the mean, which makes edges smooth |

So a pixel of the game is not a whole number of pixels wide. `sharp` in `shaders.h` gives it an edge as soft as one pixel of the target, in the full qualities measured with derivatives at every place.

**A single pixel for one of the game** (`kCoarseSteps`, `Frame::is_coarse`) is there for the weakest chips. Nothing between two of its own pixels can be shown there, so whatever the game draws in pixels is laid exactly on them: a figure has the size of the flat picture however far away it stands, and lies on whole pixels (`TiltedCamera::in_pixels`). It keeps every pixel that way. What the player holds or carries moves by the same as the hero (`Stand::borne`), or the sword would tremble in the hand. The camera does not come nearer in a moment of the game, the lens works at the size of the scene as well, and only then `kEnlarged` makes the finished picture of it, with edges as sharp as those of the flat view. Slanted edges of walls have steps there. Writing, status and menus are drawn later and are as fine as ever. The title has no pixels of its own to keep: it is enlarged softly, from 400 x 300.

The scene is kept at four fifths of its brightness (`shown`), so that what shines can be brighter than white and the glow finds it. Its alpha is not needed for blending. It says the lens in which row of the picture something stands (0 far away, 1 close by). So a figure is as sharp as the floor at its feet, and a high wall as sharp as its foot. The last row belongs to what a moment holds up (`Standing::mark_of`): the lens keeps it sharp and lays neither haze nor glow over it.

## Places and heights

All coordinates are those of the game's room, in its pixels. z is the height over the upper floor. The lower floor lies at -22, walls rise to 34.

**The camera** (`camera`) looks from the south, 34 degrees off the vertical, from 460 pixels away. A little above the middle its picture is as wide as the flat one. What stands is drawn upright with the shape that it has in the flat picture. In a room it stands still. Until December 2026 the eye moved a little against Link's place, to show depth. The floor stayed and everything high leaned to and fro with every step, and the owner asked why the walls sway like trees in the wind. *Whoever wants to know where the picture shows a point asks `TiltedCamera::project`*, also the game: the scripts `NovaHD_Point`, `_Follow`, `_Shift`, `_Beside`, `_Cover`, `_Uncover` are functions of `library/view.cpp` here and help it to put what lies over the picture (a message's arrow, the circle that closes around Link) at the right place.

*From one room to the next* the game pushes its camera on by the same number of pixels in every step, and stops it at once. This one takes the same time and has the same beginning and the same end (`HdView::ahead`, `TiltedCamera::passage`), but sets off at half that speed, so that the hero stays in the picture, and arrives softly. The two are never further apart than an eighth of the way. All places that are told to the game are those of this camera. A room that comes into the picture lights up within ten steps (`RoomModel::present`). Under the open sky it is there at once: no wall lies between the two, and one half of a field or a cliff would be black. The one that has been left goes at once as well, as soon as only its cliffs and crowns reach into the picture.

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

**The walls of a dungeon are built of stones** (`wall_courses`, `wall_runs`). Whoever looks along a wall at the side sees the ledges of its stones, not their fronts. So a wall is laid in courses that step back from its foot to its top, on all four sides, and the last one is the crown on its top. `wall_styles` says how each kind of dungeon does it, and there the design is the game's: one knows a place by the crown of its walls. The castle, its basement and the prison have long smooth blocks in three steps below a pale ledge, the temple stone that hangs down in folds below a wavy crown, the sewers and the ruins chipped blocks below a crown with a square eye in each of its blocks, the fortress smooth blocks below a crown that breaks up into thorns, the catacombs and Lanmola's walls two rows of large round stones below a pale ledge, and Moldorm's walls pebbles below rocks whose points hang over the room. The mines are hewn out of the rock: upright lumps, and along their top a rough edge of unequal pieces, where nothing is laid and nothing is cut to size. The last floor lies among the pieces of the fortress in the sheet, but has walls of its own, long smooth steps of slate (`kLastWalls`). The lower half of tall walls has bricks, or pebbles that get smaller and darker towards their foot. Pebbles do not fill their course: each is round above and below, and beside it one sees a dark plane behind it (`StoneCut::loose`). Caves have no courses. A low wall in the south, behind which nobody shall disappear, has the same courses, and they lie there as steps. A stone is a small net with round edges. It has one of five tones of the game's own drawing, and what the game draws over a wall besides, a stain or a picture, is seen on it as it is. A run of wall ends in a corner of the room, at a corner that stands out, or upright beside a door, and joints never lie over each other.

*No two stones are alike.* In its row one is longer than the next, one stands out a little and another has sunk back (`varied` and `stands` in `StoneCut`). What is finer than their faces is done for each pixel (`stone_shaders.h`): a corner of a stone says in the fraction of its u and v where on that stone it is (`WallCourses::kPlain`), so the shader knows how far the next joint and the next edge are. Joints are deep, dark and never straight, edges have chipped or are worn light. A picture that the view paints for itself gives all worked stone the same traces: chisel marks, flakes and small holes (`make_grain`, its fourth part), but no cracks. Plain stone bodies show them, too, so pillars, doors and tables come from the same hand. On top of that something grows or lies on the stones, more of it in joints and on ledges: moss, rust, dust (`wall_growth`). In Lanmola's walls it is no growth, but the plum shade that the drawing has at the foot of every cream stone (`WallGrowth::low`). In the lighter qualities the joints and the light edges are left, without a single read of a picture. Stone that the game has drawn smooth keeps little of all this (`wall_roughness`): thin joints, and no moss.

*Around a lower floor* the wall is as thick as the game draws it. Its bricks lie around that floor like those of the drawing, dark, so that nobody takes them for a floor (`WallFaces::find_brick`). They are as high as the upper floor and have its light, not that of the tops of walls. In the catacombs, the mines and Moldorm's rock they are pebbles (`has_pebbles`): the shader lays two of them in the place of each brick, round and not two of them alike, and the row furthest from the lower floor is the lightest, as in the drawing. The edge of an upper floor is built of the same ones. The top of a thick wall is filled with smaller and darker stones between those of its two sides (`WallFaces::find_fill`). What stands between two floors is high from its northern edge on (`Walls::raise_masses`).

*A thin pale line runs around the whole room.* It is the outer edge of the tops of walls, as in the drawing (`WallStones::kOfEdges`), and where a wall at the side is cut in the south it goes down its profile to the low wall (`add_profile`). A room stands out from the dark around it by that line. The ways to other rooms have none, nor have walls that are only their drawing, as in shops. Tops of walls have no light but that of their room, and the line has a little more than they (`left_there` in `relief_shaders.h`).

- *Eyes* (`wall_friezes`) are cut out of the blocks of a crown: a ring with a sunken middle, a boss on either side and a raised edge at both ends. They are faces and not a picture, so they are there in every quality. The joints of the ledge above lie over those of the blocks (`WallCourse::joined`). Some have lost a piece of their ring. Where the drawing has something else on the wall, there is a plain block instead.
- *The rock itself* (`crags`, `wall_crags`) are the walls of the caves and the village's cliffs. They have no courses. The game draws their boulders in rows (`kCliff`): large ones above, whose tops are light, and smaller and darker ones towards the foot. They are the cells of a net whose knots lie not quite evenly, and each has three flat sides that fall back from its peak: one that looks up, one to the left and one to the right. Which of the drawing's five tones a side has says the way it looks. The shader takes the clefts for joints, so all it does with stones it does there, too. Under the open sky they are as light as the drawing has them (`Scene`, `kSunnyRock`), below ground they are what the lamps make of them. There the sides that turn their back to the sun have the light of the warm ground before them (`in_its_shade` in `stone_shaders.h`): with nothing but the blue of the sky the cliffs at the left of a room would be grey, and in the game all four sides are the same beige.
- *A band of boulders* (`crests`) runs around everything that lies below a cliff, on all four sides, as in the game. Of a cliff that falls away from us, or that we look along, nothing else can be seen, for the model has only its upper edge there. They are the same net of cells (`Crag::Wall::lies`), but they lie on the turf: small ones along the edge, large ones behind them as in the drawing, and gaps between. Their west sides are light and their tops brown. The turf grows where none of them lies, and keeps its light up to the end of the room, except beside a way into a room with a ceiling: there its last three tiles run out into the dark around that one (`kCellDusk`), or one would see it end like a cut model on the way. Where the model of the next room begins there is no boulder (`Crest::is_cut`), or one would see half of it while the camera goes there. In the flat picture there is turf below them all, so each says itself which of the five tones its sides have (`rock` in `relief_shaders.h`), and so do the tops of the wall's own boulders.
- *Peaks* (`wall_friezes`, too) are rocks that get narrow downwards. The upper face of each is light, has a pale worn edge, and lies on the wall's top, with light as if it leaned towards the room: flat at the outer edge of the room, and with a point over the floor that is never at the same place. Tops of walls are drawn after all that hangs on their fronts, so that face has two parts: one on the top (`add_crests`), and its point, which belongs to the front (`add_peaked`) and hides no torch. In a low wall the light face looks at us from the front.
- *What hangs* (`wall_fringes`) is a course as well, but it lies before the stones and ends in the air: waves, folds that have a point in their middle, and thorns, of which the wider ones are the longer ones. Where it ends lies its shade. All its heights are parts of the wall's, so a low wall has the same thorns, lying on its steps. Around a corner that stands out goes half a fold on either side, and beside one a thorn hangs straight.
- *Cracks* (`wall_cracks`) are grooves with a lip that run over all courses. Some of them show where a bomb opens a wall, so they are as easy to find as in the flat picture, and nothing of our own may look like one: no line in a stone, nothing that glows in a wall.
- *Pilasters* (`pilasters`, `models_pilasters`) stand on the floor before their wall. In the north they lean with it, and their rings stay level, so that they hide no floor. In a wall at the side they stand upright, for the wall leans back from there: their foot ends where the floor begins, and the higher up, the further the shaft stands out of the stones. Their head is as long as it is wide, and where the crown of the wall is further back, a stone goes from there into it. In the sewers and the ruins its rim runs around their heads as a pale line. On a low wall they lie on its steps (`laid_on_steps`), with the foot towards the floor and the head on the rim. They are as dark as the wall behind them.
- *Doors* have a frame that stands out, two piers and a lintel (`door_frames`, `models_doors`). Every kind of dungeon has its own: gems between claws of gold, a grille, stones that hang down like a scalloped cloth, two eyes of the crown, horns around a gem, leaves of stone below a pale ledge, waves, a frame of timber whose corners are cut, and the peaks of the crown around a gable. Where walls are built like the game's, frames, pillars, rails, borders and skulls take the tones of their wall (`wall_paint`), and are as smooth as it. In a low wall the whole frame lies on the steps, with the lintel on the rim, so that whoever goes through is seen. What closes them (`door_leaves`) stands back in the opening and moves: an iron shutter with a face goes up behind the lintel, the halves of a locked door turn around their hinges, and in a wall at the side, where one could not see that, they get narrow. `door_drawing` draws it with the way behind. That of an exit has stairs which wind down to the left, as wedges in the stone of the wall with a pale edge each, and every next one lies deeper in the dark (`way_shaders.h`). The light on them is that of the game at their place, so in a dark room they are as dark as all the rest.
- *Guards* (`door_carvings`) stand on either side of the door to a boss: something that has lain down in its pillar, coil upon coil, with one large wet eye that looks up at whoever comes, in the stone of the prison, of Lanmola's and of Moldorm's walls, or the two halves of a great head whose mouth is the door, with a mane in thick folds and a wide red eye each. The game draws them a tile deeper than the wall. Here they stand before it and are as high.
- *Lights* (`wall_lights`) are a cream plate between stones of the wall, with two bowls of silver on a bent bar, and in caves a niche between two piers with two bowls of iron. At the side the bowls hang further up, where the wall has gone back far enough that none is over the floor. In a low wall the plate lies on the steps, and the bowls stand on the rim and burn above it. What hangs in a corner of the room is cut where the next wall begins (`WallFrame::cut`).
- *Where Link can walk there is floor.* Nothing that has a height stands where the game lets feet be, and what the game calls a wall or a solid thing looks like one. In December 2026 pillars, lights and banners of low walls stood out into the room, he walked over them, and the owner said at once that it looks wrong. The game's walls end where ours have their foot, so everything on them stays behind that line, in the south, at both sides and in the north. At a side a wall leans back twelve pixels up to its crown, and what hangs there is only half as deep as in the north. What lies on a low wall is nearer to us than everybody before it, so it is drawn after them (`group_on_wall`) and covers their feet, never the other way round.
- *Rails* around upper floors (`rails`) and the *borders* of platforms (`borders`) are put together from pieces that go on from tile to tile. The game knows two rails: a smooth round bar between hollow posts, and a row of studs between posts with a point. Each kind of dungeon has one of them, made of what is there: a coping on vases, a pipe, loaves of sandstone, logs, studs of rough, glazed or polished stone. The ring of stones around the hole of the sewers is one as well (`rims`). The floor within it stays the drawing. The steps of a platform (`kStep`) are slabs that lie aslant on the floor, for the game has the platform no higher than what is around it. The *low walls* that divide a room (`parapets`) are the two of the game, each built once for all its tiles: a row of polished drums on a kerb, between pillars with a ball or a stud, and cushions of stone over a woven base, between pillars that end in a low pyramid with an eye.
- `tests/view_stones.cpp` looks at every kind from where the camera stands: no hole between two stones, and nothing that reaches out over the floor. `tests/view_feet.cpp` does the second for all that is on them.

**Everywhere else the ground slopes** (`slopes`): under the open sky and in caves. The distance to the nearest open floor becomes height.

The lower floor rises to the upper one below every edge, so no gap opens. Stairs are laid of slabs between two smooth rails, which go down with them and have a light edge on either side, between boulders in caves and between drums in the temple (`stairs`). Where they lead down to the north one sees them from behind: there each step has a worn light edge and throws its shade on the next one.

Level floors are quads as long as a row of tiles of the same matter. *Light at their corners says nothing about the middle.* Everything that is worked out at corners has to be for faces that stand, and floors get theirs for each pixel or from a canvas.

**Rooms** (`rooms`, `room_builder`): every room that touches the picture has a model, and those that the hero can come to are built before he does (see *How a room gets ready*). A model is built anew if its tiles have changed, for example when a door opens or a bomb breaks a wall. The game writes tiles all the time, mostly the same ones again, so each model remembers a mark, one number made of all its tiles (`mark_of`), and only a room with another one is read again. Where a picture hangs on its wall and how much light walls keep from a place are found once for as long as the models are the same (`answers.h`): a hall full of things that stand still asks for them in every picture. A room that is entered or left fades (`RoomModel::present`).

## What a tile of the sheet means

`sheet` says what the view knows of the game's tile sheet, which is 156 tiles wide and 100 high. The table `kBlocks` has rectangles of it, in tiles, each with a shape:

| Shape | What the view does with it | Rows |
| --- | --- | --- |
| `kFlat` | nothing, it stays painted on the floor. Everything that is not in the table | |
| `kStand` | puts it upright on its lower edge, facing the camera, like a sprite | empty pixels between the picture and that edge |
| `kBars` | a piece of the front of a cell. The whole front is found and built at once (`jails`): a sill, bars of iron with two bands, and a beam as high as the walls. What is no whole front stands like `kStand`, but only 0.83 times as high. Either way the bars cover as much of the floor behind them as in the flat picture, and the prisoner is seen over them | the same |
| `kFront` | the wall of a house or the front of a counter: upright, 1.65 times as high as its picture, because the drawing shows it from above | tiles down to its foot, 0 if the tiles below say it |
| `kTop` | the level top above such a front, with sides | the height of its front in tiles |
| `kRoof` | a top that slopes up from its edges | the same |
| `kLow` | a rail, a low wall, the border of a platform or the rim of a hole | |
| `kSlope` | the side of the castle's outer wall, which leans outwards | the height of that wall |
| `kLog` | one log of a bridge | 2 if it lies across the way |
| `kBuilt` | a part of a bridge or a bank of the village, which are found and built as a whole | |
| `kStairs`, `kSmall` | stairs, crystals and mushrooms. They have tables of their own | |
| `kStep` | one of the steps before a platform | |

The last number says on which layers this counts: the same tile can be a roof over the player and a wall below.

**Whole pieces.** A table that is cut out along its drawing looks like a card. So `kPieceTable` (`pieces.cpp`) knows most of the furniture as a whole, with the parts it is made of (`solids.h`): boxes, round pots, balls, bars that lie, cards. Each part says which columns and rows of the picture are its top and which are its front. What is drawn becomes the top and the front, and the sides show the pixels at its edge, but not where the same piece stands beside it. `forms.cpp` does the same for things of the game that are as solid. `kUponTable` has what stands on furniture.

**Turned and forged.** Pots, blocks, torches, machines and the like have a shape of their own (`thing_shapes.cpp`, and `built_shapes.cpp` for the larger ones). `ShapeMaker` puts them together: `turn` lays rings around an upright axis, as a potter does, `draw_out` draws a line out from the left to the right side, as for a lid, its bands and the boards of a sign, `spread` is cloth, `add_spike` a spike. `lay_down` tips over what stands: so a roller is made, and it turns as far as it rolls. An edge is soft, sharp or a little round. The game's picture lies on the body so that from the camera it looks as drawn, without its black outline: a ring says which part it shows, or `fit` lays the picture over all of them. What is drawn only one pixel wide, like the golden rim of a pot, takes one colour, since a ring of pixels would not go around it, and is made thick enough to be seen. *A body is first the thing of the game.* Lay the flat picture beside it: its silhouette, its main colours and the ornament by which one knows it have to be there, the eyes of a skull, the lock of a block, every gem of a rock (`kGemRocks`). Where the game draws a thing the other way round, its body is turned as well (`Form::mirrored`). What a player knows by its colour, or shall find, keeps that in every area (`kKeeping`). The camera, a mirror below and the light each see other sides, so a body has three lists of faces. `tests/view_shapes.cpp` tries every shape: no holes, nothing beside its picture, back to front. A piece of the room can have such a body, too: a block that can be pushed stands among others that are only tiles, and nobody shall see which one it is. The plate below a pot is so low (`kLies`) that the shadows on its floor fall on it. A higher body would only find its own there.

**What stands there and shoots.** The face of Medusa, the cannon with a muzzle to each side and the statue whose eye goes around its head never leave their place, so they have bodies (`still_things`). Those that wake up and walk stay figures. A body takes its colours from the picture of that moment: a statue that has seen the player flashes red here as well. The eye is a sprite of its own in the statue's Draw event, and so are the two posts of the last gate (`Things::kPart`). Each becomes a body where the game draws it, and the pupil looks to where the game's eye looks.

**Carts of the mine** (`mine_carts`) are a tub of riveted iron on four wheels. The game draws a heap of lumps in it, in one of nine colours, with a bright dot on each. Here they are the same crystals that grow in the walls (`crystals`): each has a point in the lighter colour of its picture and a bright dot on that. They lie so close that each stands in others, so it is their faces that are drawn from the far ones to the near ones, and the front of the rim after them. Which load it is, how far its wheels have turned and which way it rolls is one number, the frame of its form (`MineCart::number`). In two of the four steps of its wheels it sinks a little, as in the game.

**Globes with snow.** On the 25th of December the game puts them in the place of its pots, some with a snowman and some with a fir. `snow_globes` makes the glass from light and shade alone (`Matter::kShade`), drawn in their order: its far side, the snow with what stands in it, then its near side with a bright rim and the gleam of a window. The figure leans back, so the camera, which looks down on it, sees it from the front as the game draws it. Its green is one of the paint box: the dark green of the picture counts as a black line and is taken out. A few flakes sink in every ball. They have a list of faces for each step (`ShapeFaces::flakes`), of which `solid_things` draws one, as time goes by. Below the ball lies the low case that the game draws on that day, on the map of the decor and not on that of the plates.

**Chests** (`chest`) are built of boards, bands, rivets and a lock, in the colours of their pictures, and have an inside. The lid turns around its hinges when the game changes the picture, for as long as he looks into it. Six kinds: the wooden one, the large one, three presents and the box of a key. The game's darkness is not in their paint, so `shown_at` says how much of one is seen in a dark room.

**Modelled.** The furniture of dungeons, what lies on it and what hangs on their walls have models in `models_….cpp`, one file for some floors each. It is one function for each drawing, which puts it together with a `Modeller`: blocks with round edges, turned and tapered shapes, balls, rods, cords, plates with any outline and bent surfaces. Each part takes its colour from one pixel of the game's drawing, so the same model serves for every floor that has this drawing in other colours. The space it stands in says where it is: `space_on_floor`, or `space_on_wall` for all four walls. In the lighter qualities the same parts have fewer corners. To add one, write the function, enter it in the `FloorModels` of its floor and give the piece in `kPieceTable` the height of its top, since things that stand on it find their place through that. Rooms have furniture either way round (`Prop::mirrored`): the model is built once and turned around with its picture. What a room has several times is built once and moved (`PropBuilder::place_model`). Pillars and statues (`models_pillars.cpp`) take the place of the floor tiles below them, so they have a foot of stone that covers all of these. The places where Link fuses Kinstones or charges his lamp (`models_stations.cpp`) are level on top, since he climbs them. The large carvings of the fortress and the blocks with a red mask, by which one knows the last floor, are in `models_great.cpp`. A mask lies in a black hollow and has four tones of red and pale brows, so that one sees a face at first sight, also at 640x480.

*Pale stone steps back.* Many drawings have far lighter stones for doors, pillars, rails and lights than for the walls. The view leaves them less light (`kQuiet` in `carvings.h`), and the palest colour of a drawing is only for edges. Otherwise a rail would be the brightest thing in its room.

*The design of furniture is its drawing's.* Who knows the game knows the castle's table by its inlay, the barrel by its hoops, a chest of drawers by how many it has. So a model has all of that where the drawing has it, row by row, in the drawing's main colours, and only the making is ours: round edges, grain, wear, light. The camera looks down, so a row of a front is 1.79 high and a row of a top 1.21 deep. `Case` in `furniture_shelves.cpp` counts in rows, `drawn_line` and `as_drawn` (`models_parts.h`) say where on a table a row is, and give a space that leans back towards the camera, for faces and beasts that have to look as they are drawn. Black lines are not taken over: a joint, a shade or a darker edge is in their place. A paint is a pixel of the drawing as it is, also a black one, because `Outlines` leaves the tiles of this furniture alone (`Hand::kClear` in `skin_hands.cpp`). Wood keeps its warm brown in every area (`tones.cpp`). What is carved out of one stone, a face or an arch, is one surface, and its brows, lips, lines and joints lie on that (`sculpted.h`).

**Painted by the view.** What has a colour of the view, and not one from the game's pictures, says so in its corners (`Props::kOnCanvas`, which `painted()` adds). The game's darkness is not in that colour. So the shaders of bodies and of their mirrored pictures get to know the round lights that the game draws in its dark rooms (`Lighting::patches`), and make it as dark as the picture of the floor beside it, for every pixel, in the lighter qualities for every corner. Such a body has no drawn shades either, so what looks towards these lamps gets more of their light than a floor, and what turns away less. Nothing is to be done for that when a new body is built. These lights have the colours of the game's: beside a red one grey stone is dark and red. The tops of walls and the stones around a lower floor get their darkness in the same way. The flat picture has the top of a wall three tiles behind its foot, and what is high on a body further up. So both count as further away from every light (`shown_further`), or the small one in an open door would make the crown over it shine. What has the colour of *one pixel* of the game's picture, as most furniture has, would be as dark everywhere as the place of that pixel. So the shaders divide by how much of that place the game shows, and multiply with how much of this one (`beside`): the near edge of a tomb is as light as in the flat view, and its far end lies in the dark.

**The village is built after the game's drawings.** Of a house the tiles say where it stands, how large its roof is, what covers it, and where its front has a door and windows (`find_houses`). The rest is put together with a `Modeller`. *The design is the game's, the making is ours*: outline, proportions, main colours and ornament are those of the drawing, and whoever knows the game knows each house at first sight, also in a picture as small as a stamp. What we add is body, material, light, wear and fineness. So whoever changes one lays the flat picture beside it. The game has no chimneys, no dormers, no timber frames, no moss on roofs and no tiles in many tones, and neither have these houses.

| What | Where | How |
| --- | --- | --- |
| Fronts | `house_fronts` | low, and the brightest part of a house: cream plaster over large quiet blocks, on a wider foot, with corners that are cut off. Windows with a lamp behind their lattice, two short shutters, a light sill and a small woven roof, and a door between two rough posts. Others are of rubble or of cut blocks. A dark line lies below the rim of the roof |
| Roofs | `house_roofs` | a thick rim of wood with round corners, smooth outside and with small square teeth on its inner side, which lie on the roof; calm slopes of one colour, a light batten where two of them meet, and on top a field in a golden moulding. It is arched (`Roof::arch`), so that light runs over it. Others are of a few long boards, each from one end to the other, with a light upper edge and the dark of the next board below it, whose grain goes around the eyes of the wood in large waves as in the drawing. Two or three petals or leaves lie behind the rim where something grows close beside it (`House::fallen`) |
| The jeweller's house | `golden_shop` | a front like a small stage: a golden frame whose posts end in scrolls, around dark blue cloth with golden stars and a chequered strip. The front below it is dark, with gold only where the game has it: columns of old gold beside round windows in rings of slate violet, a door of golden planks, and on both sides of that a heavy curtain of the same violet with light on its folds. Each ends in a roll on the ground, no higher than one's ankles, because one walks past it |
| The hut in the south | `reed_hut` | a mat of reed with a light band around it, on four pillars with faces. It is no house: `find_huts` finds it by the mat, and each pillar comes as late as whoever stands beside it. Where its way in is dark (`Props::is_dark`) the view shows no door, as the game does not either |
| Signs of shops, doors | `village_signs` | things of the game with a body (`forms.cpp`). A sign finds its height through `Props::roofs`. All are carved from wood in the four tones that the game has for them. Only the gem of the jeweller is red |
| The weathercock, the gate | `village_square` | everybody who has played the game knows these two, so their numbers are pixels of its drawings: a heavy bird of old copper whose long beak hangs down, with a wing that rises and a mint wind wheel behind its tail, on a foot that goes outwards; and one long mint stone with slanting shoulders and a crest of shells, on two short columns. The golden sun turns mint to cream and slate to pink, so their colours in the paint box are a little bluer than drawn |
| Statues, graves | `village_stone` | pieces of `kPieceTable` that `find_village_body` knows. Only three quarters of their tiles have to be there, because the level has a wrong one here and there |
| Troughs, benches, fences | `village_wood` | the same |
| Palisades, bridges, the stakes along the river | `palisades`, `bridges` | found by their tiles and built as a whole |
| Tables, beds, shelves, stoves, barrels, boulders | `furniture_…` | the same table. Each kind has one body with the front and the top of its drawing, and the game's room says how it is turned (`PropCell::turned`, for those that the level has as in a mirror) |
| Counters of shops and taverns | `counters` | a chest of brown wood with a row of raised panels, and over it a heavy cloth of dark red with a braid of rose. The level lays them from tiles, so they are built tile by tile: `counter_tile` says of each where the cloth ends, and the braid runs along there, around every corner. What stands out comes after all tiles of its row, or the next one would cover its end |
| What stands on them | `furniture_things` | by the first tile in `kUponTable`, on the height that the body below it has there |
| Portrait, skull, masks | `trophies` | hang on the wall like the banners of the castle |

A body is only as good as the piece it stands for: the game walks on its tiles and lays things on its top, so it is neither wider nor higher than the picture, and `tests/view_houses.cpp` tries both for each of them. Its seed is its place in the room, so two tables of one kind differ in their boards and scratches, but not in their form.

**The mines** are built the same way, of rock that breaks into flat faces (`rocks`):

| What | Where | How |
| --- | --- | --- |
| Tracks | `tracks` | rails on sleepers, with bends, all in the light brown of the rock, as the game has them: that is what tells them from the ground. Where no floor is below them, beams and trestles carry them |
| Crystals | `crystals` | six sides and a point, each side cut flat. They grow out of the wall in groups of a thick one and two small ones (`add_grown_crystals`), or stand on the floor. Their light on the rock is a soft quad behind them (`kGleams`), which all come first, or it would lie over the crystal beside it |
| Beds of coals | `coal_pits` | a basin of iron with eight corners, whose edge is red hot. The tiles of the rim say how large one is, and the coals lie as the game has drawn them (`kHeap`), in a large basin several times. Paint in a fire has to be dark: the game's lamp over it is stronger than any other light |
| Bridges of logs | `logs` | each log by itself, on two ropes |
| Walls | `crags`, `wall_crags` | no courses, but the rock itself, one from the floor to the top: upright blocks above, then smaller lumps |

The slates of a roof are no geometry. `lay_tiles` in `body_shaders.h` finds the row, the plate, its worn lower edge and the shade below that from the place on the slope, so they are as fine as everything else in every window. They are large, and differ by a few hundredths in tone and in gloss: from afar a roof has one colour. Moss and lichen on old stone (`kMossy`) come from there as well. The colours are close to those of the game's tiles, from a paint box on the canvas with the flat pictures (`paint_box`): a house reaches far beyond the part of the room that is in the picture, and beyond it there would be no tile to take a colour from. The front of a house is drawn before whoever stands in its doorway, and its roof after him (`Props::Wall`).

**What it is made of** (`matter.h`): stone, wood, iron and so on, 29 kinds. Each has how much it shines and how sharply, how high its drawing stands out, and which of the four fine structures it shows. `kPatches` gives the tiles of the sheet their matter, `kMadeOf` in `thing_types.cpp` the things.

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
| Hedge | small round ones in pairs on a twig | fresh and light | cut flat, with a darker edge and small white dots (`hedges`) |
| Roof of leaves | three points, like ivy | full green | in round lobes (`lobe_at`), as thick as the game draws it. The leaves hang down their sides, between them it is dark, and a few small white blossoms stand on them (`hedges`) |
| Round tree in a tub | the same, smaller | dark and cool | a clipped dome with a ring cut into it, from whose middle a knob looks out (`clipped`) |
| Pink tree in a tub | none, it is all blossoms | dusty rose | the same dome, with a star around its ring |
| Red bush, yellow bush | none, they are all blossoms | light middles in a dark red rim, and bands of orange below a tip that is nearly white | two domes in a row, and a small one, on stakes |
| Violet flowers | narrow and silvery | silver green | single heads on stalks (`garden`) |
| Cactus | ribs with spines | dark | one body with a large blossom |

*Whoever adds a plant gives it a leaf and a green that nothing beside it has.* On floors 6 and 10 there is no wind (`mood`), so all of them stand still there. Mushrooms belong to the meadow. Those of the mines are as low and stout as the game draws them. They keep the colours of their drawings in every light and shine a little by themselves, because on the brown rock they are all that is cool.

**Every area has plants of its own** (`flora`). The game draws one bush and one kind of flowers for all floors, and one has to know them again on each of them. So the bush that Link cuts and carries is a leaf green ball of eight lobes everywhere (`lobed`), dark in the creases between them and lightest in the middle. What makes one area differ from the next are its leaves and its shade of that green: small and cool in the castle, soft like moss in the basement, smooth and wet in the sewers, lush in the village, few and thick in the desert, like ivy in the ruins, broad in the water temple, dusty in the mines. Only the forest has a wilder one. The flowers are violet with a yellow heart, as in the game. `kFloras` says for each floor which kind it is, its colours, and what grows by the wayside. The colours are given to the shaders with the floor (`Look::put_plants`), so a plant costs the same on all of them, and the page of plants is drawn again on another floor. All colours outside the forest are a little closer together (`Flora::calm`).

**By the wayside** (`wayside`), on ground without a lawn, there is dry grass, moss and a few stones: at the edge of a path, at the foot of walls and fences, between cobbles. Some places have much of it, long stretches have nothing, and nothing is higher than a knee. In dungeons only moss grows, in the colour of the area, in the ruins and the sewers also grass between the slabs. In the mines nothing does, for the game has nothing there but bare rock. `growth` knows the edges of the paths. Houses have none of it. In the village a few petals lie before every bush in blossom, and here and there a leaf, and nothing grows on slabs or stepping stones, nor before a light that hangs on a southern wall. The turf over the village's cliffs is short, dark and still, because the game has nothing there (`Wayside::still`), and no stones are laid below it. In a dark room all of it gets only the light of lamps (`Strength.z`), as everything else there. *No edge of grass is a line*: blades hang over it where it falls to the side, and grow out of the rock right below it where one looks at it from the south (`grow_cliff`).

**A crown** (`crowns`) is not one ball: some boughs bulge and leave dark gaps between them, each has a time of its own in the wind, and its leaves have three sizes. There are `kTreeVariants` of every tree, and a place in the room chooses one. A gust pushes the crown away, it stays there and swings back. The foot of a trunk never moves.

**The castle's outer wall** (`rampart`) is not raised tile by tile. Its cells only say where it runs. Along that line `Rampart` builds a plinth, a front with buttresses, a coping, a way with battlements and a round tower at the corner. Its stones are painted at the start in the colours of the game's wall (`rampart_stones`): courses, moss and slits. *The place that a bomb opens is part of the wall itself* (`kBreach`), not the game's flat picture laid over it (`ThingType::built`). Its crack has the outline by which one knows it from the game, a stem from above, a ring around a piece of the wall and two short feet, but it runs along the joints and one looks into it. After the bomb there is a hole with broken stones around it, blocks that lie before it, and the light from inside. What the game puts on the wall or draws over it finds its place as before. In the rain water runs down between the stones. `threads` says where, for the paint and for the water.

**What hangs on walls**, shields and banners and pipes, comes forward from them (`carvings`, `hangings`). The lights and the curtains of roots, which change while one looks, have models of their own (`wall_pictures`, `wall_roots`, `wall_things`). A curtain of roots is two bundles beside each other, as the game draws it: each has a thick strand at either side, and between them two that cross before a third one. They come out from behind the edge of the wall. In the better qualities grooves wind around them, and thin ones grow between them. All of them stand on a `WallFrame`: a drawing on one of the four walls as its own small room. It also knows where its wall ends. In the flat picture two walls meet in a corner at 45 degrees and what hangs there is cut in half. In the room they lean back, so it is cut where the other wall stands before it.

## Skins

The game's drawings have 16 x 16 pixels, and what the view builds itself is as fine as the screen. So that both look as if they were made by the same hand, every surface of a room has a **skin**: round and clean outlines, shades that run into each other, stones that stand out from their joints, are cut by hand and worn at their edges. Nobody draws it. It is made from the drawing.

**A skin is a map and no picture.** It is three times as fine as the game's pixels, in the lighter qualities twice, and says for each of its texels from where the flat picture is read, how high the surface is there, and how much brighter it is than the drawing. So the picture stays the canvas that the game draws, with its darkness, its palettes and everything that happens there.

`Skins` makes it room by room, in small steps before every picture (see *How a room gets ready*). Until the skin is there the room stays as it is drawn. It comes when every drawing in the room is painted **once**, and a better one when each is painted for every place of the pattern. In a large room, like those of the village, what one sees comes first. `SkinStore` keeps what is painted, so a room that one comes back to has its skin at once, and `SkinPages` brings it to the graphics processor. The skin of a dungeon's room is 20 to 30 ms of work, that of a room of the village 90 to 240, which is a tenth to a quarter of all that a room needs. It takes 0.3 to 3 MB. The most of all is 43 MB in full quality, canvases included, where four rooms of the village meet. That is meant so: each of them needs about a thousand cells, a smaller skin would be coarser than the plants that stand on it, and whoever walks on finds the next room ready. In the lighter qualities the canvases are 25 MB smaller. What moves has no skin, and nothing of the stones below shows through it: tiles with several pictures, and the moving floors, which the game draws over the floor of the room (`leave`). For each of the flat pictures

1. `RoomPicture` lays the tiles over each other on the processor, the way the game does.
2. `Outlines` takes the **black lines** away. A line is what is dark and so thin that it is gone if everything dark is taken off that has no room for 3 x 3 pixels. Every pixel of one gets the colour of what it belongs to, and the skin has a groove there in a darker tone of that. A line stands for shade, and this world has its own.
3. `OwnTones` finds the stones, boards and roof tiles of the drawing by the seams between them. Each gets a **tone of its own** and leans a little to some side, and where a surface is larger the years have left soft stains. Without that a wall looks printed, because it is the same tile again and again. **Equal things look equal**: on what stands on a floor (`ThingTiles`) the tones begin at the first tile of the thing, they are half as strong, and there are no stains.
4. Then it is cut into cells as large as a tile. What no face of the room shows is left out (`ShownTiles`): walls of stones, furniture and houses have bodies, which take no more than the colours of single pixels from their drawings. A cell with the four pixels around it is a *patch*. The same patch at the same place of a pattern of 4 x 4 tiles is painted once and kept, so a room needs a few hundred. In walls of stone runs a crack here and there.
5. `SkinPainter` paints a cell. At each texel the pixels nearby vote for their colour, those along the drawing more than those across. The winner says where the outline runs, and the picture is read from the middle of those that resemble it, so nothing of the neighbour comes in. Bright stands out, dark lies deep. `FineStructures` add what is finer than any drawing: cuts of the chisel, the fibres of wood, the marks of a hammer. It is form and hardly colour, and never a noise.

What the second and the third step change has to be in the flat pictures themselves. `Skins::draw_over` lays it over each of the game's maps when that has just been drawn, with the game's own shader, so it gets dark with the room.

`Structure` lays the skins of all rooms in the picture onto a canvas like that of the flat pictures. A room that has got another skin is painted again there, only on those of the flat pictures that show something of it (`Skins::places_of`), and so is every place that the game draws over since the last picture or does no more. All of it is when the camera has gone some way: 30 pixels to a side or 15 up or down, because the flat pictures show that much more than the camera, and the canvas begins a little further on where it goes. While no room in the picture has a skin nothing is painted at all, except for the ground in the two best qualities, which has its own from the first picture on. The shader gets a single pixel then, repeated everywhere, that stays the square that it is. `read_skin` in `skin_shaders.h` is all that a shader needs: it gives the place where to read the picture, and `slope_there` and `depth_there()` for the light. The lighter qualities get two bytes for a texel and don't ask how high it is. For them the light on that, from the top left, is in its brightness already.

**Things** that belong to the world, pots, blocks, bushes that are cut to a ball, have pictures of their own in the game, and nobody knows these before one is seen. `ThingSkins` reads one back when the next picture begins, makes its skin, and all that look the same share it.

**What you can do with it**

- *Choose the hand for a tile.* It is treated like what it is made of (`kPatches` in `sheet.cpp`, `matter.h`). For letters, signs and small dots that tell the player something there is `Hand::kClear` in the table of `skin_hands.cpp`, which leaves their lines and has no structure. `Hand::kShelf` leaves the shade between dishes, books and bottles, which is no line either. Nor is that between rocks that lie upon each other, `Hand::kRocks`. And `bands_of` says which pixels of a tile are iron bands, whatever the drawing shows there: barrels have some.
- *Leave something out.* `Hand::kSquares` in the same table keeps every pixel of a tile as it is. For what the game draws onto a floor or a wall in this picture there is `Structure::leave(place, part of the room)`. Tiles that move, what grows and water never had a skin.
- *Give a matter another structure.* `FineStructures::of` says which one it has, and a new one is a function of a place that gives a height and a tone. How much the tones of its parts differ is in `much_of` in `own_tones.cpp`. Both change how light a thing is, but never its hue: that belongs to the light of the area. Walls, their tops, door frames and furniture that are built of plain bodies have no skin. They get the same structures from a repeated picture (`make_grain` in `made_pictures.cpp`), and `matter.h` says how much of which.
- *Paint finer than the game's pixels.* Whoever paints pictures for a room himself (`RoomModel::stone_picture`) can give the skin with it: `RoomModel::stone_skin`, `SkinPainter::kBestFine` texels for a pixel in both directions, with the channels of `SkinPainter::kLevel`. Then nothing is made up for it.
- *Look at it.* A pattern belongs to its place in the room and never to time or the camera, or it swims.

## The ground

What one walks on is the largest surface of every picture. It has a place of its own in this view, `ground_*`, because a skin that is made from the drawing alone stays a print. The drawing says which stones lie where and what pattern a floor has. How they are cut, laid and worn, what lies between them and what has gathered in the corners is made here, room by room, and no stone is there twice.

1. `ground_reader` finds it in the tiles: which pixels are ground and of what **kind**, which stones the drawing has there with their outlines, and what goes on below blood, bones and leaves. Its tables name the tiles. Whatever is not in them keeps the skin that everything has. A path lies over the ground of a garden, a cave or a mine, and ends softly in it.
2. `ground_use` finds out how it is used: how far the next wall is, what lies in corners, and where one walks from door to door. There stones are smooth and shine, joints are full of dust, pile lies flat and sand is trodden. *The middle of a room is quiet, and what is rich lies along its walls.*
3. `ground_slabs` lays the stones, each with its own outline, tilt, height and tone. The edge of each runs halfway to its neighbours (`kShared`), as it is drawn (`kDrawn`), in rows (`kCourses`) or like scales (`kScaly`). Fewer stones than the drawing has are larger ones (`fewer`), and how many are missing may change from place to place (`patchy`).
4. `ground_looks`, with `ground_soft` for sand and earth and `ground_cloth` for carpets and inlays, says for every texel how high it is, how much it shines, whether it is metal, and its colour. `ground_litter` lays straw, leaves, bones, shells, chips, ore and roots along the walls, `ground_remains` the blood and the bones that the game has drawn.
5. `ground_painter` puts all of it together and makes a picture with one pixel for each of the game and a skin that is three times as fine, twice in the lighter qualities. That is most of the work for a room (see *How a room gets ready*), so it is done line by line. What has to be known of the whole room before is found in steps of its own, none of them longer than half a millisecond on a PC: `GroundReader` reads the tiles, `ground_fields` finds what changes softly from place to place (how far the next wall is, where water would stand), and `ground_edges` whose stone each texel is and how far its edge. What somebody sees comes first, also if he comes while it is being painted (`begin_with`, `finished`). What is finished goes to the graphics processor in strips (`GroundWork`), and a room that is built anew while one walks on the same tiles keeps all of it.

   **What nobody can see is not painted.** The game's floors go on below walls and other floors, and that is half of them all (`GroundPlan::hidden`, `find_hidden` in the reader). Some tiles are kept around whatever is open, for the edges of upper floors and for the light that comes over a wall. Where one sees more than before, because a wall has been blown up, the floor is painted anew.

`Scene::lay_ground` lays the picture over that of the game's floor when this has just been drawn, with the game's own shader, so it gets dark with the room and everything the game draws on it lies above it. `Structure` lays the skin below those of all other tiles. Where nothing but ground is seen, a room needs no other one there.

**What is a body** and not only a height in the skin (`ground_form`, `ReliefBuilder::set_ground`): a carpet is 1.4 pixels thick, sand lies in long waves and in heaps against the walls (in small pieces there, or one would see the corners of tiles in their outline), blades stand on a sunk plate. `Rooms::ground_at` knows these heights, so feet, shadows, things and drops are on them. Nothing else is higher than a pixel.

**A pit** is the darkest thing on its floor, however small it is. Its sides go down in stones of the same hand as the walls, with the light of the room on them, and then fade into black (`out_of_pit` in the shader), never into haze or into the colour of the air. In caves these are boulders (`WallStones::side`). Its rim is as light as the floor beside it, and as dark in a dark room.

**What the game lays there as a thing**, floors that move, switches for feet and warps, has a picture and a skin of ours as well: `ground_pieces` paints them, `Things::find_piece` finds them, and `floor_pieces` lays them in place of the game's drawing, but only on ground that we have painted. `HdView::lay_piece` does that in the middle of the game's own drawing, so they get dark with the room. The picture of a floor that moves has no pattern along its way. Its skin says where it goes (`GroundStyle::moves`), and the shader moves that by the way the game has gone (`Moved`), so its lines stay sharp. It looks the same on every floor and in every light, because one has to know it at once: plates of cool steel between two black rails, with light zigzags as the game draws them. So it takes on nothing of the tone of an area and little of the colour of a lamp, and no light that has been in water plays on it, or one would not see where it goes. A switch under a pot lies on the plate of that pot, which is a body here and would hide it. So it is a body as well, a copper knob (`ThingShape::kKnob`) that goes down under a foot. While the pot stands there it is left out (`Things::is_under_pot`), so that this pot looks like all others.

**What has been left on a floor** (`ground_remains`) is where the game has drawn it and as plain as there: blood is red on every stone, also on red ones and in the light of a red lamp, wet in the middle and dry at its edges, and bones and skulls are the lightest thing on their floor. These are pale and round with a dark line around them. All of it shows a little of what light there is (green in the skin), but in a dark room only where a lamp has found it.

**What the skin of the ground says.** Its matter is `kGround`. Red is how much it shines and green whether it is metal, both from the middle up. Below the middle green is light of its own, for warps, for what has been left there, and for joints beside lava. Red says there how soft it is: feet sink into sand, dust and carpets and leave prints. Further below it says that a floor moves, and where to. Blue is how high it is, alpha how bright. In a dark room light of its own is only seen where a lamp has found it, or it would give away what the game hides.

**What it looks like** is a table, `ground_styles.cpp`, with a line for each kind: the stones, their shape and tint, the joint, what creeps over it, what lies about, how damp it is. **The design is the game's**: size, form and pattern of the stones are read from its drawing, and so is their hue. The table only says how bright a floor is, and how full of that hue after all the years (`Tint::full`). What is ours is the body: joints, edges, wear, damp and shine. Where the drawing runs on without a joint, so does the floor (`Laying::seamless`).

| Floor | Its ground |
| --- | --- |
| 1 | cut slabs of green slate, large dark ones with a light ring and small light ones between them, polished on the ways, in the lower halls rose tiles with squares in their raised frame; wine red carpets with golden cords, an inlay of red stones in brass |
| 2 | round petrol cobbles in wet earth, moss and puddles, water that trickles along the walls |
| 3 | small olive brown cobbles as close together as in the drawing, straw in the corners, in the lower cells green ones with moss and water between them |
| 4 | old grey green stone, carved all over with a woven pattern, dust that keeps the prints of feet, bones |
| 5 | clay with snakes that run on over all of the floor, petrol above and brown below, worn by water, with a green film in the furrows |
| 6 | trodden earth with pebbles, a pavement of mint green field stones, single stones as steps, golden boards in the houses and rugs with fringes |
| 7 | olive sand in waves, which keeps the prints of feet (`GroundStyle::keeps`, `prints`), and below it tiles with eight sides, which stay grey: only pale dust lies between them |
| 8 | even round cobbles, violet above and grey below, roots that come out below the walls, dry moss, leaves and chips |
| 9 | glazed tiles, sage green like shells and blue like ribbons, under a film of water |
| 10 | trodden earth with large stones and small ones around them, and brown rock in lumps as they are drawn, soot, coal, a little ore. Beside lava its joints glow |
| 11 | sharp plates of blue black basalt, and red rock in lumps like clouds, both as they are drawn. Beside lava their joints glow |
| 12 | wine red tiles with squares in their light frame, and others with a line across each corner |
| 13 | grey slates that lie over each other, and a row of light stones where a roof ends over nothing (`GroundPlan::drops`), so that nobody walks off by mistake |

Along the walls of every floor runs its border (`kKerbs`), with the ornament and in the colours of the drawing: bricks, a chain of bones, a cord, a zigzag, a key pattern. It stays legible, so sand and moss leave at least three quarters of it free.

*Another floor for an area* is another line in the table. *Another kind of tile* needs one in `ground_reader.cpp` first. `tests/view_floors.cpp` paints every kind and tries what must hold for all of them: nothing so high or so deep that a foot hangs in the air, the same picture every time, the same colours in every quality.

**What has points** (`Matter::kBlade`, `blade_shaders.h`): the blades in a floor, blocks with spikes, standing or moving, and rollers. The game draws them nearly white on black, so that one sees them from the other end of the room, and so they are here. Every part has the colour of one pixel of the game's picture. It takes on neither the tone of an area nor the colour of a lamp, and is light on the side towards us wherever the lamps are: polished steel in which one sees the whole room. Where the game is dark they are as dark as there. A blade in the floor is a quad that turns to us, two for a tile, where the game draws them (`GroundForm::kBlades`). The shader gives it its form: one side in the light, one in the shade, a glint on the point and a thin line of shade beside it. They stand on a plate that is darker than any floor. A block is a square body of steel with a light rim. On its dark lid lies a light plate, and from there thin spikes run over the rim as they are drawn, each with one side in the light (`ShapeMaker::add_spike`). The paint of a roller is never darker than the game's, but it is a round beam in the light of its room (`on_paint`): its own colour above and on its left with one light line along it, dark red on the other side. Outlines cannot be read for that: they are gone from the pictures of things. `beyond.py tell` says how far each of them is from the floor around it. None may fall below the flat view.

**It never lies.** What moves, a hole, a switch and spikes have to be seen before anything else on a floor. What the game draws over it stays as it is drawn (`Structure::leave`). A crack says that a bomb opens something, so no stone has one, no line runs around a puddle, and no joint glows but beside lava. No puddle is so small and round that it looks like a hole (`GroundFields::drain`), nor so dark: water shows what little light there is (`flood` in `ground_looks.cpp`).

## How a room gets ready

The model of a room, the pictures of its plants, the floors that are painted for it and the skins of all the rest are 35 to 70 ms of work on a PC in the two lighter qualities, 70 to 170 in the full one and up to 180 for the large rooms of the village. More than half of that is for the floors, and a small handheld needs ten times as long. Nobody waits for that. It is done in small pieces before the pictures, long before the hero comes, and one place knows what there is to do and how much time there is for it: `Workshop`.

**In which order.** What is missing in a room that the player sees comes first. Then come the models of all rooms that the hero can come to, in the lighter qualities with the pictures of all plants that they show, and then their floors and skins, those behind the nearest door first. `ways` finds them: it knows how far he has to go to each door of the floor, and what is closed counts like a detour. Last of all come the better skins, in which no two tiles are the same.

**How much of it before a picture.** A test always does the same, counted in what things take on a PC, so that a scene looks the same whenever it is played. For a player it is what the last pictures have left of a sixtieth of a second (`SpareTime`), at most 8 ms, and `WorkPace` learns for each kind of work how long it takes on this computer. There is more time

- where a page lies over the rooms, or the next door is less than a second away and the room behind it is not ready: as much as makes one picture late, not two,
- where a room in the picture has no model at all, or nobody sees the rooms, because the hero is on a stair or the picture is black: 40 ms with the picture itself,
- for the first picture of a room that he did not walk to: 250 ms with all that comes before it, for that room and nothing else.

While nobody sees the rooms not even the one that he is in has to be there (`RoomModels::Sure`): the game needs a third of a second and more on such a device to make a floor, and that is no moment for a model as well.

**What comes late comes softly.** A floor that is finished in front of the player fades in within a quarter of a second. That is the way out and not the rule. What he sees of both floors is painted before all the rest and shown as soon as it is there, for a room is twice as high as the picture (`GroundWork::begin_with`). The relief of the ground comes with the rest.

**What changes.** Doors open and shut all the time, and each of them changes tiles in the rooms on both of its sides. The model of such a room stays in the picture until there is a new one (`RoomModel::is_old`), which takes a few pictures even in front of the player. The new one keeps the floors if these are still the same (`RoomBuilder::find_ground`), and the skin only gets the cells that are new. So that this is little work, the store of skins has the cells of the rooms that he needs next (`Skins::set_order`); of all others there are only the finished textures.

**What stays.** Rooms that he has left keep everything, so one that he comes back to is ready. All that wait may take a 32nd of the memory of the device, from 16 to 128 MB (`memory_for_rooms` in `library/view.cpp`), and the one goes first that was left first. Only the two nearest ones stay whatever they take: one of the village in full quality has almost 50 MB.

**When the OpenGL context is lost** ([PICTURE.md](PICTURE.md#a-lost-context)) nothing here has to begin anew. The models, floors and skins of all rooms are still known, and each of them goes to the graphics chip again when it is drawn. Only canvases are blank, so `Structure`, `ThingSkins`, `PlantPage`, `FigurePage`, `Water` and all others that keep something on one ask `Graphics::is_blank`.

**What it says.** At the end, and whenever the hero leaves a floor, `--time` and `log.txt` say how many rooms got ready, how much work that was, how many of them came too late, and how long the longest portion was. Every room that was not ready when the player saw it has a line of its own: "Room 12 of floor 3: ready after 340 ms, 120 of them in front of the player. 356 ms of work: model 40, shadows 14, floors 201, skin 101".

**Whoever adds something that a room needs** gives it a `Need` in `workshop.h`, with a function that does one piece of it. *No piece may take longer than half a millisecond on a PC*, because the picture waits until it is done: that is 5 to 8 ms on a small handheld. It must not matter in which picture it is done, and what it makes belongs to `RoomModel::serial`.

## Things

`thing_types.cpp` has lists of the game's objects by name. Whatever is not in one of them simply stands on its floor, throws no shadow and is lit like everything else. Only a mark on the floor belongs to all that is in the air (*Shadows*). An object belongs to a list together with its descendants, except for the lists that say how it is drawn.

| List | What it means |
| --- | --- |
| `kBodies` | throws shadows |
| `kKinds` | part of the floor or wall (switches, wall lights), spread over the floor, far below everything, a waterfall, covers the whole picture |
| `kMadeOf` | what it is made of. What is `kFire` shines by itself: no light and no shade on it, and it glows |
| `kPlaced` | may lie on a table, hang on a house or sit on a stool |
| `kLifted` | Link can carry it, and then it stands where he does |
| `kHeld` | his sword and his hookshot, which always stand where he does |
| `kFlying` | shots, and the sparks where they hit: a wall does not lift them |
| `kInFlight` | those of them that lie in the air like an arrow, and how high. There their mark lies below them. Whatever has a shadow of the game's own needs no line: that says where the mark is |
| `kSorted` | the game itself draws these by their position and not by their layer |
| `kFalling` | rain and leaves, which no lamp lights |
| `kHovering` | the game draws its shadow first and itself over it (`ThingType::hovers`): it stands where that shadow lies, however the game changes its layer |
| `kHosts` | its picture may show somebody else beside it: who plays at an arcade machine, pushes a cart or walks around it at a switch. That one stands by himself here |

Where something stands comes from its layer, its height from the relief there. What the game paints onto the floor belongs to that, but not what stands (`solid`), what he holds (`held`: a rod that points to the north) and what flies (`flight`: an arrow that has just left the bow, the rocks of the worms). Shadows and mirrored pictures begin at the lowest pixel of its drawing. What flies over both floors glides from one height to the other, and what flies over furniture is in front of it. A shot hits a wall as high as it flew. Who walks through a door is seen as deep as the opening goes, and then no more (`Stand::inside`). Whoever crosses a bridge of logs walks on the logs.

### Figures

Everybody who moves is a card with the game's own drawing, always turned to the eye. The light sees a small body. Every pixel stays a square, only the light on it is as fine as the screen.

**Taking a picture apart.** What a Draw event draws is one figure, however many sprites or scripts it takes, also if another object runs it. `HdView::leave_out` hears of every sprite in it. It leaves out the game's round shadows and the rings around who stands in water, for which the view has something better, and cuts the rest into pieces where one drawing shows things that stand in different places: a guest at an arcade, the player's shield and bow (`kGear`), every link of a chain (`kLink`), the eye of a statue and the posts of the last gate (`kPart`). At a switch of the mine the game draws a cart and the dwarf who walks around it as one picture for each of his steps. There the cart goes on as the body that it is, and `Things::cut_at_switch` cuts him out of a picture in which nothing covers him. `cart_turns` knows which one that is and where he stands.

**The page** (`figure_page`). Each figure gets a cell of its own, in which one pixel is one of the game, and four if it is turned or stretched. Everything after that needs one quad for a figure, in the scene, in every shadow and in mirrors. Only a cell with another drawing than before is drawn and worked out again (`kept_cells.h`): most of those who stand around have the same one for a while, and who walks only changes it from step to step. The canvas with the drawings of solid things does the same. `Graphics::picture_of` makes one number of all that a drawing depends on, and says 0 where nobody can know, for example if it shows a surface. The gaps on all sides of a cell are emptied with it, and a card looks for its side only in its own cell (`Cell`): next to it lies somebody else, or somebody who was there before, and one would see a thin line of him in the air. From the drawing the page works out

- its colours, without the black of the lines around it: they become a dark tone of what lies beside them, so they take part in the light
- how high every pixel lies, from the way to the nearest line, and out of that a slope. So each part of a body is round in itself, a face, an arm, a hat
- where metal is, for those in `kArmed`: what is grey or golden, but not of somebody who has been turned to stone and is grey all over (`Stand::has_metal`)

**The card** (`Figures::draw_card`, `kCardFull`) has a front and, a little behind it, a dark side of one to two pixels. Its light is that of everything else: the main light, the nearest lamps, the sky above and the floor below. `FigureMatter` says what somebody is like: gloss, metal, fine structure, how far light goes through, light of his own. How much light there may be at most is one number for all of him (`FigureLight::limit`), not one for each pixel, or his two sides would be the same beside a lamp. The same number raises all of his light where too little of it reaches the side that he turns to the eye, with a lamp behind him or in a dim room: everybody is about as light as in the flat view. `FigureMatter` comes from `kMadeOf` and `kClear` and from what happens to him (`Stand::Condition`): hit, frozen in a block of ice, burning, shocked, turned to stone. Whoever is hit, burns or is shocked gets other colours from the game for a few pictures, and these are what one has to see: his drawing shines by itself then (`shines`), and no light, lamp or gloss changes it. Whoever is turned to stone is as grey as the game draws him: he is matt, and of the colour of any light he takes on so little (`whitens`) that one only sees it on him beside a flame. A drawing already is as dark as its place, but the ice is painted around it, so `Shown` tells it how dark that is, or in the dark it would be a lamp. `kStatues` shine like stone as long as they sleep, and like what they are made of once they wake up. Their colours are the game's all the time, only a little paler while they sleep.

**In its place.** A figure keeps its own colours on every floor, it does not pass through the tone of the area. What ties it to the place is the shade: its black lines (`Shade` in `kPaintFragment`) and its side away from the light have the colour of the light from everywhere, and only where a lamp, a window or the moon reaches it does it become warm or white. In dark rooms the game has already lit its drawings, in red light too: `take_colour_away` leaves them as dark as the game made them, or else one would see who hides, but takes most of the colour of that light out again. `kept` makes bright colours brighter without making them pale, and what is white on a figure is a little lighter than any stone may be (`crest`). Shade and tones bring a figure closer to its floor than in the flat view. So everybody is a little lighter than the room, no coloured light makes him darker than white light would, and no light reaches his black lines (`under_light`). Beside a lamp or in his own flames he takes on only a part of what is there, what is pale the least, or a green robe would turn yellow and grey stone white. Of that part most goes to what is white or grey of him and hardly any to what has a strong colour (`known`), or blue armour would be pink beside a torch, and a gleam has half of the colour that it lies on, or it would be a grey film on every shell. With that he stands out from the floor on average as well as in the flat view, also in grey. The glow that the lens adds spares dark lines before something bright for the same reason. A large ball that is drawn with rings of its own, like the large worm, gets no form from the light (`ThingType::round`): it would find a part in every ring and draw stripes over it.

**On the ground.** A figure is darkest where it touches the floor, and its shadow goes from there away from the main light and from every near lamp. In the air it has a mark straight below it (*Shadows*). Shadows climb the walls and steps behind: a place on a wall looks up the point of the floor to which its light would go on (`climbing` in the shader of the relief). Whoever stands in the shade of something gets darker up to where that reaches, at most by a quarter where no lamp lights him, so that nobody has to look for him (`kInShade`). In the two lighter qualities all of him does. The hero blinks after a hit, but his shadow stays. What wades is cut at the surface (`Stand::Wading`): its legs are seen through the water, a wet line runs along it, and a ring around it. On its way through a wall it is seen through the opening only.

**The two lighter qualities** have the same shapes: the light one a main light and the strongest lamp from their sides, the smallest one light for the whole figure, brighter towards the top. `light_on` works it out for each figure.

**A new creature** needs nothing at all to stand, to be round and to throw a shadow if it descends from `oEnemy` or `oNPC`. Then

1. give it its matter in `kMadeOf`. Armour whose skin should stay skin goes to `kArmed` instead, with `kArmour`
2. add it to `kClear` if it is jelly or a ghost, to `kStatues` if it sleeps as one
3. if it hides, see that it draws nothing then, or draws with the shader's `Alpha`. Both take its shadow away as well
4. what it shoots belongs to `kFlying`, and to `kInFlight` if the game has no shadow for it. A chain goes to `kChains`
5. look at it in a dark room, beside a torch, in water, on the lower floor and on the way through a door, frozen, burning and as stone, and in grey beside the flat picture: it must stand out from the floor as well as there

**Nobody gets lost.** Link, and who stands close behind an edge of the floor above, are drawn again at six tenths after everything that may hide them, unless the flat picture hides them, too (`RoomModels::is_covered`).

**What the game hides stays hidden.** Things that lie ready somewhere are not drawn while later tiles or a waterfall cover all of them in the flat picture (`Things::is_out_of_sight`). Seen from the side, a gem that the village keeps behind a statue would look out beside it.

## Water and lava

`water` takes the shape of the game's own tiles and finds the way to the shore, for both floors side by side. The shader of the relief paints the surface with it (`water_shaders.h`): the bed that is seen through it, a bank in the north, foam at the shore, a web of light on the bed, rings. Lava is drawn before the lower floor and shines through where that is open. The red edge that the game draws around it is left out (`Sheet::is_lava_edge`). In the flat picture most of the broken edge around it lies below the walls, whose slopes take more room there. So lava goes on below that edge (`RoomModels::is_over_lava`), and the rock beside it shows the brown tiles instead of the red ones (`Sheet::cooled`): it is red here because the lava lights it. That light comes from a few places over it, no further apart than one reaches (`light_by_lava` in `room_builder`), and for two tiles around it the rock is as red as the game has painted it, in dark rooms, too (`from_lava`). As in the game it is one bright lake, the lightest thing of its floor: islands of orange that have just come up lie in a net of red. Two layers of them move over each other, and only a few thin flecks of crust drift on it.

**Every water is one of its own** (`look_of`): its colours, how clear it is, how fast it runs, how rough it is, and how soon one loses sight of its bed. That of the mines is green in the game, so everything of it is: its falls, its foam and the drops that fly out of it (`foam_of`). It is clear only close to the shore. *What shines on it is a light that it mirrors*, and small waves break that into short strokes that lie one below the other (`kStrokes`), in the colour of the light that falls there. White comes only from water that is torn. The basins into which one throws gems are the game's own drawing of water, a bright net over deep colour, and have that light on their bed (`Water::look_in`).

**Falls** (`falls`) are streams that run over an edge and down the wall: a brook with a bank, strands that are glass at the edge and turn white on their way, foam, and mist in which their foot is lost. All patterns are wider than a fall, or they would show a seam. In the mines they are an emerald curtain as in the game: four strands that are brightest at their top, where the light falls on them, and between them small waves that hang like cloth. *Water hides what lies behind it*: the game walks as far as its picture of a fall reaches, which is further than the wall. So it goes out from that in a bow as far as the picture does (`throw_out`), it is closed there, and stakes that the game has below its picture are not built (`Reader::is_behind_water`). In a dark room a fall is hidden as far as the game hides its place (`shown_there`); only the green water of the mines shines by itself, as it does there. In the village there is something to find that way.

The canvases are drawn again only when the camera has gone 16 pixels or a room has changed, and only in the parts where a liquid can be near.

All qualities pour the same water. The smallest has the colour of the stones on its bed instead of the stones, and one line of foam instead of two. That takes two reads of the noise for a pixel of water, and none where it is dry.

## Light

`lighting` collects what lights a picture, `mood` has the numbers for every floor.

**Lamps.** The game keeps up to 48 lights for each room and one for Link in the dark. Torches are white there and golden here, but only beside the flame. Further out their light has met walls and floors and is nearly white (`with_lamps`, `InTheDark::white`), so that a green floor is green in it, and violet stone violet. What the game lights red, its lava and its coals, stays as red as there, and so does the rock around it. A lit room also gets some light in its middle, a house daylight at its door, and Link a small lamp in the rain, which the flat picture does not have. The eight strongest near the picture count (`lamps`). One that comes or goes fades. What stands still keeps the light of all eight, what moves that of the four strongest (*Shadows*). The light comes from a place a little above the flame, so that it reaches the wall behind it, but its halo is around the flame. What a lamp stands on keeps nothing of its light.

**Dark rooms** (`Rooms[i].Lighting`) already have the game's own light in their flat pictures, exactly as far as it reaches. There the view adds nothing: its main light, haze, glow and the look of water fade out, only shadows and warmth of the lamps stay. It is one lamp everywhere: where it reaches, its light takes the place of the light from everywhere (`with_lamps`), and stone beside the flame turns warm whatever its colour is (`warmed`). Further out everything has its own hue and is as light as in the flat view (`in_a_dark_room`), so whatever that shows is found here, too. All of this law is in `dark_rooms`, and its test holds it to that. What we put over that picture does not have this darkness in it. Bodies get it by themselves (*Painted by the view*). The stones on tops and ledges and the sides of pits show only where lamps shine (`shown_there`), and what lies in a pit not even faintly elsewhere. All else, a chest, a glint, a bubble, takes only as much light as `Lighting::shown_at` says of its place, or it gives away what the dark hides. There a lamp of the game reaches 64 pixels times its size, measured in the flat view, and lights all the rest of its room with a hundredth of that. Rooms with many lamps live on it (`Lighting::everywhere`).

**Moods** (`kMoods`): light from everywhere and from one side, the glow behind the room, haze, beams, colours of the finished picture, and how much there is of polish, leaves, clouds, mist and so on. In the village light also comes back from the ground onto what stands upright (`ground`), or the fronts of its houses would be the darkest part of them. Between walls also how much falls in through windows and in which colour, and how much there is without them. There is one for each floor 0 to 13, the night in the rain and houses. Boss rooms make that of their floor harder and redder, the rooms in which the game saves warmer and calmer. All of a mood are numbers of the same kind, so two can be mixed: while the camera moves from one room to the next, the air has a part of both, as much as is seen of each.

**The evening of the village** is in its edges, its shade and its windows, and not in a veil. Its sun is golden and what comes from everywhere is blue, and on level ground the two together are nearly white. So stones that are mint in the game are mint, what faces the sun has a warm edge, and what it does not reach is cool. In that shade before the houses lies the light of their windows (`light_by_windows`). The sun is as strong at the edge of a room as in its middle: the rooms of the village have walls all around, but no roof, so they have no pool of light like those below ground (`Lighting::update_room`).

**What a surface does with it** (`kLight`, `kDull`, `kShine` in `shaders.h`): what is dull, what shines, and the surroundings that are seen in what is polished. All shaders ask the same functions, so a pot on a floor looks as if it stood there.

**Limits.** Too much light at one place would turn everything white, so the sum is limited softly (`limited`, `shoulder`). The light on a figure has at least 0.78 of its strongest colour in every other one where a lamp reaches it, so that a red one does not hide a green tunic, and 0.50 in the shade.

**The shaders** are texts in the headers `*_shaders.h`. `shader_set.cpp` puts them together from their pieces for each quality: `FULL` is defined in the two upper ones, `BEST` in the uppermost, `SMALL` in the smallest, each only where a text asks for it. What comes out the same in two qualities is one shader, and a change of the quality clears its uniforms. Things that the game draws with its own shader `shd_PixelRender` get a second version of that, with our light behind it. Rules: GLSL ES 1.00, at most eight textures (and one more for the corners where `Graphics::corners_read()` says so) and eight varyings, only ASCII, `smoothstep` from the lower to the higher edge, repeated textures with powers of two.

### The tone of an area

Every area is one world because everything in it passes through its tone before light falls on it: floors, walls, furniture, cloth, plants. So a barrel, a hedge or a carpet that is made tomorrow fits as soon as it stands there. **The colours are the game's, the light is ours**: wall, floor and the border between them stand against each other in the hues of their drawings, about two thirds as full, as stone is that has stood in the rain. What holds an area together is not one paint but its lamps, its shade and its air (`mood`).

A `Tone` (`tones.h`) says what becomes of white and of the six full colours. Every other colour lies between white and two of them and goes to the place between what these have become. What is darker stays as much darker, so drawings keep their lines. What is nearly white gets up to a third darker, because only what shines may be that light. This is arithmetic for each pixel and reads no texture.

**Where it is set.** `kTones` in `tones.cpp` has one line for each floor 0 to 13, `kHouse` the one for houses and shops. `Lighting::update_room` puts it into the room, `Look::put_room` hands it to the shaders. The colours that an area shall have in the end stand in the table of the areas ([DIRECTION.md](../../docs/DIRECTION.md)). A line made by `weathered` leaves every hue where it is and says only how much of its fullness is left: red, green, blue, yellow, cyan, magenta, then how light all of it is, and how much darker what is pale. All areas and the houses have such a line. That of the arcade still pulls all hues together. The forest and its night have `plain_tone()`, which changes nothing.

**Coloured light swallows colours**, so the light from everywhere is nearly white (`Mood::ambient`, `room`, `key`). Only where hardly any of it gets, in corners and below edges, it takes the colour of the shade (`Mood::dusk`): golden stone in a blue night is blue in the shade, and golden in the middle of the room and near a lamp. The basement and the prison are known by a row of tiles along their walls, rust red on petrol and green on olive. It lies where a floor is darkest, so there `Mood::corner` is high and `Mood::dusk` nearly white. Of a lamp, too, only the light beside its flame has a colour. `test_view_tones` lays the main colours of an area into its light and says whether each is within 25 degrees of its hue.

**Who sets which colour.** Paint comes from the drawings, as it is there: `wall_styles` names the tiles from which a wall, its ledge, its folds and its thorns take theirs, `ground_styles` has the stones of the floors, `water` its liquids, and `own_tones` what a surface has of its own. How an area weathers all of that is its line in `kTones`, how it is lit its line in `kMoods`. So whoever builds a wall takes the game's colour and thinks neither of age nor of light, and what is too loud or too dark on every wall of an area is changed here.

**A new shader** needs three things: `kFamily` in the shader of corners, where `find_family(number of the matter)` takes along how this matter behaves, `kToned` in that of pixels, and there `colour = toned(colour, family)` once, on the bare colour, before any light. In the light of a flame `warmed(colour, family, light)` follows. Before drawing, `Look::put_matter` and `Look::put_room` set the numbers. What is worked out on the processor asks `toned(room.tone, colour, matter)`.

**A new matter** gets a line in `kFamilies`: `much`, how much of the tone it takes on, `full`, how full of colour, and `light`, how light it is after that, on every floor in the same way. Is something too loud or too light everywhere, that line is the place, not the drawing. The last number, `own`, is for what a player can cut, lift, light or open: so far such light as has a colour does not change it. Clay stays clay under water, wood is as warm a brown as in the drawing, and roots over a way are brown and lighter than the green wall behind them. Below 0 a matter is dyed and keeps its colour beside a flame, too, where blue stone turns grey: a blue carpet is blue all the way to the lamp. The drawings do not say which floor is dyed or glazed, so the shaders take it for that the bluer it is (`underfoot`): violet cobbles and basalt for the most part, the tiles of the temple wholly. Green floors keep most of their colour, too, or the slabs of the catacombs would be brown around every lamp, and olive sand and cobbles more than half, or they would be orange. Grey stone stays grey, and only close to a flame it is warm: so a bar of fire stands out from the tiles of the worms' lair like nothing else there. In the blue shade outdoors every floor takes the colour of the sky. Painted walls have a number in the tone as well (`Tone::plaster`): in a house they are the lightest large thing after the windows. Lacquer is the darkest wood of a shop, and as smooth as a mirror: `sharp` above 0.95 shows no haze of the room, only its lamps, and in the best qualities the windows of the wall behind it (`windows_in_lacquer`).

**What keeps its own colours**: matters whose `much` is 0 (figures, armour, flames, glass, crystal, slime), and kinds of things that have to be told apart by their colour, by a line in `kKeeping` (`thing_types.cpp`): items, bombs, the blocks of the switches. 1 keeps all, 0.5 half, in the light of the area as well. Above 1 it is lighter than its room, too, like a sign that wants to be read.

**How one compares.** `../bin/gallery` takes a picture of every room, `../bin/world` lays one room of each area on a sheet, with the colours of all its rooms and a few numbers: `quiet` (the middle fullness of colours, below 20, over sand and fire up to 35), `two` (how much of the colour lies near the two strongest hues, 0.85 and more), the hues themselves beside those of the game, `full` (the fullest twentieth, 30 to 55). Each hue that has a quarter of all colour in the game has a quarter here. `--against` lays an older gallery above. `tools/kinds.py` says which kind of thing sticks out. The question to the sheet: could each picture be from the same film as the first one, and is every area known with its name covered?

### Light between walls

**Light has an origin that one sees.** A beam and every patch on a floor begin at something in the picture: a window, a hole in the ceiling, a lamp, a fire. Nothing shines in over the top of a wall, because one sees the walls end.

**Windows** (`windows`) are one family, and the view makes all of them: frame, recess, bars or lead, and the glass, which is the lightest thing of its wall. Some the game has drawn: the lattice of houses, the holes of the prison, the half round windows of the temple, whose gems of coloured glass sit in dark metal over a golden sill (`jewel_shaders`). Those are hangings with a `window`. Where an area wants light and has none, the view builds some into free pieces of the walls in the north and at the left. `windows_on` says which kind a floor has, `kShapes` its measures, `kLooks` (`window_drawing`) its frame and its sky. What one sees in the wall may have another form than what falls on the floor (`body_of`). The flat picture knows nothing of them, so nobody may take one for a door or a secret: they hang high up, always at the same places of a room, and keep away from doors, also the secret ones, from corners, lights, curtains and every tile that shows more than a bare wall. In the sewers and the ruins they are holes in the ceiling. Those one does not see, but the light falls straight down, and its patch shows what it came through: a grate, or leaves. The wall behind it is seen through its beam, so a hole moves aside where curtains or roots hang there, and where it cannot its beam is thin (`RoomWindow::veils`). Between leaves the sun falls in round spots (`between_leaves`), which run together in the middle of a hole and sway a little (`Stir`). Only every second room of the ruins has a broken roof, with one large hole off the middle or two small ones, by dice that always fall in the same way for a room (`dice_of`): what is everywhere is nothing special.

**The sun or the moon** (`sunlight`) stands behind the walls at the left and in the north, as outdoors. In one room its light has one way everywhere: the one by which the windows make the broadest patches on the floor. The sun is low, in houses and in the prison (`kLow`). The moon stands high (`kHigh`), so its light lies one or two tiles before the wall and is not much longer than the window: one has to know its shape in it. No window is built whose light would lie there as a thin line, or would meet a pillar or a curtain beside it. *A place is lit if the line from there back to the sun goes through the glass of a window.* The shaders work that out for every pixel of floors, walls and furniture (`sun_at` in `window_shaders.h`). So the light climbs over a table instead of going through it, and the pattern on the boards is that of the window above, because both ask `passes`. What stands upright gets the light without the pattern (`sharp_on`): on a pillar it would be nothing but splinters. On the processor `Sunlight::through` says the same for who walks through it. Windows at the right and beside a door have only the sky: glass that glows, a little cool light before it in houses, and no beam. `Mood::panes` and `Mood::sun` are the strength and the colour. The two lighter qualities draw the patches on the canvas of the shadows.

**Beams** (`sunbeams`) are sheets of light from the glass down to the floor, softer and weaker the further they get, and dust is seen only in them and near lamps.

**What comes from no side** has most of its light in the middle of the room (`Sunlight::broad`, `Mood::pool`), less in corners (`wall_map`, `Mood::corner`), and some that floors throw back in their own colour (`thrown_light`, `Mood::thrown`). What stands upright has less of all light than a floor. In the game a wall is as light as the floor before it, so where rough stones swallow too much, `Mood::walls` gives them more of what comes from no side: two thirds of the lightness that a wall has in the flat view are enough.

**Fires** (`fires`) burn where the game has drawn a hearth with its kettle, a stove, a hot plate, a forge or a candle, and nowhere else. The furniture is a body (`furniture_…`) that says where in it something burns (`find_hearth`, `Props::Fire`). `ember_shaders.h` has what moves there: flames around the kettle, embers behind the bars of the stove, heat that wanders through the coals. They light their surroundings like torches and go down when a moment does that with all fires (`Stage::fire_at`). Iron that is still hot, lava and the windows of the village in the evening give light the same way (`kShines`) and have no drawing here. The windows count less than all other lamps where only a few have room, and throw no shadows. The game has a red lamp of its own in some of these rooms, which gets the colour of fire in a lit one. Where somebody sells something from a rug (`Level::stalls`), a little more light lies on it, weak and wide and without a flame (`light_stalls`): in the game this rug is the lightest place of its room, and no corner may hide who stands there. In dark rooms the game itself has set two braziers on it.

`KEPT=FOLDER test_view_windows` goes through all rooms that the stage command `keep` has written: every window hangs on its wall and away from doors, every lit place has its window, no light goes through a wall, and a house has the sun or a fire. With `TELL=1` it lists them.

### Shadows

**They tell where things are.** A shadow begins at the foot of its owner, dark and sharp, and gets softer and lighter on its way. Who is in the air has a mark straight below him: there he will come down, and the gap between both is how high he is. In one place all shadows fall one way, and whoever walks into one gets darker in it. So nothing on a floor is dark without an owner, and nobody stands there without a shadow. `test_view_owners` goes through every room and looks for both.

**One light throws them** (`Lighting::Sun`, `Lighting::fall_in`). By day it stands at the upper left, and a shadow is half as long as a thing is high in its picture. In the evening of the village and between the stars it is as long. In a room with windows shadows fall as the light does that comes in there. All of them are shorter than such a light would make them, or that of one thing would lie on the next. A room without windows has its light from everywhere above, so there is only a soft dark around every foot (`AroundFoot`), and that of its fires. In the forest the moon and lightning jump from one side to the other. There nothing can be known before, and everything lays its shape down on the floor in every picture (`storm_shade`, `boughs`).

**How dark.** In the shade a floor is 0.54 times as light as beside it, between walls 0.58 times (`kShade`, `kShadeInside`). That is the same on every floor, in every quality and beside a lamp, or one would not learn to read it. A shadow takes the main light, and where that is too little, some of the light from everywhere (`find_shade`). Then the shader holds the sum to it (`as_dark`). What is gone is gone only once, so two shadows on each other are no darker than one. A mark is darker than every floor and every shadow.

**What stands still** is worked out once, before the hero comes. `height_map` knows for every pixel of a floor how high the room rises there. It reads that from the same corners that the graphics processor gets, so *whoever builds a wall, a table or a hedge has its shadow without a line of code*. For a lower floor the upper one is a wall, wherever that has a picture (`kCellCover`): its edge throws a shadow down there. Light gets below the crown of a tree. `room_shade` sends 24 rays from the disc of the sun over these heights, and 20 from the whole sky. One sweep finds a ray for all pixels at once, so it makes no difference how long a shadow is. What comes out is four numbers for every pixel: up to which height it lies in the shade, from which height on it is in full light, how much of the sky it sees, and how much of the main light arrives on what one sees there. So one read (`still_at`) says it for the floor, for the top of a table, for a wall and for the head of who stands there. `shade_maps` has them: 4 bytes for a pixel of either floor on the graphics chip, and as many for whoever asks on the processor. When a door opens or a wall falls the old ones stay until the new ones are done, and turn into these within a quarter of a second.

**What moves** (`moving_shade`) is a body to the light, not a picture: in each row as wide as its drawing and round, a box or a barrel if it is solid. For every place on the floor the shader goes back towards the light, through this body, once for each of some points of the light (`kMovingShadeFragment`). So the shadow has the shape of its owner, begins all around his feet and gets soft by itself. Its foot is drawn once more, narrow and dark (`draw_marks`). What stands on something as low as the plate below a pot or the logs of a bridge has its shadow there as on a floor (`Stand::flat`). The four strongest lamps throw such shadows, too, away from the flame, and these take the light of their own lamp only. One that gets another lamp fades over.

**Lamps and what stands still** (`fire_shade`, `lamp_shade`). Rays go out from some points of the flame over the same heights and note for every place up to which height nothing of its light arrives. What belongs to the lamp is not in its own way: the body that it stands on, the iron that holds it, and the wall right behind it (`free_own`). A place is 2 x 2 pixels, in the two lighter qualities 4 x 4. When somebody goes through a door, all lamps of the next room come into the picture at once, so this has to be quick: places that lie equally far out stand beside each other in memory, and a processor takes several of them at a time. The canvas stays as it is until a lamp changes or the camera has gone 32 pixels.

**What is in the air** (`air_marks`) has its mark as soon as it is 1.5 pixels high, as wide as it is itself, with an edge that is as sharp for a large one as for a small one, and only a little softer high up. It lies on floors and walls, and on tables, pots and bushes as well: they have no canvas, so their shaders get the four marks that may lie on them. What shines throws no shadow, but in the air it has a mark. Nothing has one over a hole.

**In the two lighter qualities** lamps throw no shadows of what moves. All else lies on the canvas of the shadows, so a floor needs no read more for it. In the smallest quality what stands still is in the skins of the floors (`Structure::keeps_shade`).

**Whoever adds something** needs this:

| | |
| --- | --- |
| a wall, furniture, a plant | nothing. `Props::kFeetLower` and `kFeetUpper` say where it touches the floor |
| a thing that stands or walks | a line in `kBodies`, if it does not descend from one that is there |
| what flies | the game's own round shadow says how high, and is left out. Without one a line in `kInFlight` |
| what shines, or lies flat on the floor | no line. A flame has no shadow |
| a shader on which shadows lie | `kStill` and `find_sky` before `light_up`, or `mark_above` for a top |

### What lies around the rooms

A room never ends in plain colour. Around and far below lies more of its area (`distant_places`): round towers with a lamp in some windows around the castle in the storm, halls on pillars below it, crypts with candles, sewers whose water glimmers, a village at dusk around the houses, crowns of trees and a round temple around the ruins, arcades under water, rock with fire in it, clouds and peaks around the tower. It is made up, always the same at the same place, and it is never the next room of the game, so nobody learns anything from it.

**Nothing there has an edge**, because all of it is far away and out of focus. It is painted with soft patches (`Patch`), like a picture with a round brush: some stand, some lie and some face the eye. A patch is a block with round corners, a ball, something that narrows towards its top, or a band. Its edge fades, the further down the wider. Light is patches as well, which are added to what is there: shafts, lamps as round discs, and the glow around them. Whoever builds something new there builds it of these, round and with few parts: a hard corner far away draws the eye more than everything in the room.

Each cell of 88 x 64 pixels has one thing on it and room around that. So the rows from north to south, each from its ends to its middle, are the right order without a depth buffer. The corners have a colour, with the light there in it already, and the way from the middle of their patch, from which the shader (`distant_shaders.h`) works out the edge: all of it costs no read. `distant_view` makes one mesh of the cells that the picture could show, and again when the camera has gone past one. The shader lets it sink into the air of the area, two thirds of it 110 pixels down, and it tells the lens that this is as far away as something can be. `Scene::mark_rooms` takes that back wherever a room lies before it: whatever draws a hole into a room has to be drawn there, too, as the openings of doors are. Around a dark room hardly more than the lamps is left. What may move there is what really moves: fire, water, clouds.

A new area gets a value of `Distance`, a line in `kDaylights`, and a function that builds one cell. `test_view_distant` says whether it keeps to its cell and has few patches.

### The night before the castle

As long as there is an `oIntro` and one is outside, the forest has a night of its own: a small warm lamp in a large cold world. All of it hangs on the uniform `Night` (`night_shaders.h`), which is 0 elsewhere.

**The moon** (`night`) stands low behind the trees, so the shadows fall towards the eye. `Night::moon` says how much of it comes through at a place: three waves of clouds that travel with the wind, and `Night::sky`, how far they are open, which changes within half a minute. The shaders work out the same (`moonlight`). *Whoever changes one changes the other.*

**Lightning.** The game counts down to its next stroke, so the view knows when it comes. It flickers behind the clouds, then the stroke is the main light for exactly the steps in which the flat picture has its flash: hard, white, with sharp shadows and drops that stand still. Its light fades for a third of a second and flares up once more, weakly. The clouds and what is far away keep it longest. After that the eye is blinded for a moment, and the moon comes back only then, so nobody sees the shadows turn. The view has as many flashes as the flat picture and none is brighter: the mean of its brightest picture is 107 of 255, that of the flat one 128.

**What is wet** (`soak`, `light_lines`) is darker and shines more, upper sides first, under crowns less. Every lamp draws a long soft line towards the eye on wet ground, puddles show the clouds, leaves have a second, small and hard light, and figures a thin rim of the sky.

**The mud** (`mud_shaders.h`) lies in soft lumps, which break the light of a lamp into many glints, and is smooth and dark around puddles. `puddle_at` in the shader and `Rings::water_at` say how much water has collected at a place. From 0.575 on that is a puddle. Threads of water run from one puddle to the next (`rills`): when a room is first seen, the lowest way over bare ground is looked for between them, and each puddle is connected only once. Link's feet leave prints (`prints`). They are pressed into the canvas of the slopes, where alpha says how wet a place is. So a print is a dent first, then a puddle like any other, and after some ten seconds the mud has closed over it.

**Fog** (`fog`) lies in slanted sheets behind each other, one every 32 rows, drawn in order with what stands there. So trees sink into it one row after the other, and the wood goes on where one sees nothing any more. It keeps away from the player, from other figures and from fire. From far away, in the title, it is calmer: hardly any small waves, no holes, and two colours only, that of the flames near the torches and that of the night.

**Two torches** (`torches`) hang beside the gate of the castle. The game does not have them, so they are found by the gate and its wall, and they are only light: nobody can light or take them.

*Readable first:* paths, trunks, edges and everybody who stands there can still be told apart when the pictures at 640 x 480 are looked at with 60 % of their brightness. What is darker than 24 of 255 is black on a small screen in a bright room. At night that is about a tenth of the picture in the mean and at most a fifth, also when a cloud lies before the moon. `graded` (`lens_shaders.h`) sees to it, with `Mood::night`: only what is darkest gets lighter, so the moon's path and the lantern keep their strength, and what is dark turns blue except the green of the meadow. Lamps at night are light with a colour, but never hide that of who holds them.

Another place gets such a night with `Lighting::set`: how wet it is, and a few clouds that pass.

**Turning points** of the game have a stage with light of their own, see below.

## Effects

What happens for a moment and is not a drawing of the game: blows, fire, smoke, dust, water, splinters, magic, the weather, and what goes on in a room by itself.

What holds for each of them:

- *One knows it from the game.* Its colour, its size and its outline are those of the drawing, at the same place and for as many steps: the white stars of a spin, of which thin golden crosses are left, the orange cross and the blue ball in a golden hoop where something turns into another thing, the skull in which an enemy ends and the four puffs into which that parts, the ball, the flares and the small fires of a bomb, two balls and a star out of a rod, the white strand that winds up a column of fire or ice, the four blue and violet parts of a great statue. Those are the signs (`signs`). Ours is what they are made of: light, gas, matter and air. Lay a new one beside the flat view, picture by picture.
- *It tells the truth.* The light behind a sword is as long as the sword reaches, a flame stands where it burns, the ring of a bomb ends where it does harm. The game's own picture may be left out where ours is better, but never what it tells.
- *What hurts is seen first.* A shot has a light core, a dark rim and a trail that is fainter than itself. Nothing of ours flies in front of it.
- *It is a piece of the thing itself, a spark, or soft light.* Nothing looks as if it could be picked up: no bright small grain lies still on the floor, and what has fallen is darker than what flies. Only matter has an edge. Light runs out into the air around it, or it looks like a sign cut out of paper (`show_stroke`).
- *Light swells and never strikes.* There is no flash and no shaking that the flat picture does not have. Nor does it take the colours of the one who stands in it: light in the air is drawn behind everybody in its reach (`behind`), and only what the game draws in front of somebody covers him.
- *It can be read in a tenth of a second and is over in one.* Only soot, frost and water stay a little longer.
- *The same thing looks the same everywhere, in the dust and the light of its area.*

`effects` looks at the instances that the view gets anyway (`see`, and `see_at_rest` for what is a part of the floor). A table, `kKinds`, names the objects for which it has something, each with a function of its own. That function sees the object in every picture, with the steps since it was seen first, and adds particles, lamps or bands of light. It also says whether the game's own picture of it is still shown. What the game never draws, like a medallion, the cape or a waterfall, is looked for in `end`. The effects never write to an instance, and their random numbers are their own. They stand still while the game waits, unless it waits to show something (`shows_something`). What is loose in the air also goes on while somebody talks, or he would stand in smoke that does not move.

| File `effects_…` | What it has |
| --- | --- |
| `signs` | what one knows an effect by, drawn by a shader of their own (`sign_shaders.h`): `add_star`, `add_cross`, `add_orb`, `add_burst`, `add_hoop`, `add_bolts`, a skull, and out of matter `add_puff`, `part_cloud`, `fan_out`. They have the four tones of the drawings, a deep rim, the colour, a paler one and a white core, and a little light around them. Only a ball of water has none (`ball_of_water`), and is as dark as its place. `later` lets them follow each other like the pictures of a sprite |
| `sword` | the light behind a blade, sparks at walls, cut grass, the loading of a spin, the beam, whose four stars are also what brings the hero back to life |
| `breaking` | bombs, pots, bushes, rocks, and the hidden doors that a bomb opens: they fall into blocks along their joints. A pot breaks into the four round pieces with two glazes that the game draws, and small ones. What is white in the game (a bone, the pendant) has no glaze, and the snow globes of the 25th of December leave glass and snow (`let_snow`). A bush falls apart into the leaves, needles, blades or petals of the plant that grows there (`flora_of`) |
| `fire` | flames, burning things, embers and smoke. All of them have the tongue and the colours of `fire_shaders.h`, as have the torches. Only a column has the four plain colours of the game, red at its edge, orange, yellow, and the white rope that winds up in it, or the same in blue for ice (`raise_column`) |
| `enemies`, `shots` | blows and defeats, those who come out of the ground, and what flies and hurts. A breath of light says where a shot began (`leave_muzzle`) |
| `items` | glints, and the sparkle when something is taken. What comes out of a chest is a moment (`staging_finds`) |
| `magic`, `ice`, `shock` | rods, canes, powder, cape, medallions, balls of glass, the boomerang and the hookshot. Ice grows and breaks, bolts are crooked lines that change |
| `water` | who wades, falls in or comes up, the crown that stands up where something falls into it (`show_crown`), the foam and the spray of waterfalls (`boil`), Zora and the white whirl with a dark eye out of which he comes (`show_whirl`), the two fans of strokes that he throws up (`show_fans`), the enemy that is water, which keeps its blue beside a lamp (`show_blue`) |
| `bosses` | the four great enemies, how a statue falls into its four parts, and the crystals of the last gate. Where the game lets something blink in several colours, each piece has one of them |
| `steps`, `walls`, `storm` | dust under feet and heavy things, the crack in the outer wall, curtains and roots that are drawn aside, blocks with a lock, plates in the floor, leaves in the storm |
| `dust` | what lies on the floors of an area (`kAreas`), its walls, and `stir_up`, which throws that up: dust, sand, soot with embers, or drops where it is wet. `blow_out` does the same from under the edge of what sinks or stops there. Whoever needs dust asks for it here. `as_there` gives a colour of the game's drawings as things have it in this area (`toned`), for whatever breaks: stones, shards, splinters. `cloud_there` only leans to it, for what hangs in the light: dust and smoke |
| `pieces` | what all of these are made of: `add_sparks`, `add_cold_sparks` (hard things on stone), `add_dust`, `add_chips`, `add_shards`, `add_cloud`, `add_ring`, `add_stain`, `cast_light` (a spell colours its whole room for a moment) and more |

**Particles** (`particles`) have a place in the room, a shape and a way: weight, drag, wind, bouncing on what the relief has there. What is hard sinks where there is water, and a ring opens. `add` lets one go, `show` puts one into this picture alone, for what always goes with its thing. `particle_drawing` sorts them between what stands in a room, and one shader draws all their shapes (`particle_shaders.h`), as fine as the screen. A trail is a **band** between two edges (`bands`), so it is the same behind a slow stroke and a fast one. Smoke and dust hang in the air for longer than the game's own drawings of them. So whatever puff is before the player is thin (`lets_him_be_seen`): nothing of ours hides him where the flat view shows him. On the lower floor of a tall room a particle needs `depth.tall`, or the walls hide it. *A place on a wall of the flat picture is not one in the room*: that wall is 48 pixels deep, and ours stands on 16. `RoomModels::find_place` says where something of the picture is, `find_hung` where a thing hangs, and `WallFace` where a wall begins and ends. *Nor is a pixel of an upright picture straight above its foot*: the picture faces the camera, and what is really high is closer to the eye. `on` and `over` give the place in the room that is seen there (`TiltedCamera::above`), `on_front` the one on a wall or a block. The quality says how many there may be, not what they look like: at a time 130, 260 and 420. That limit is for beauty alone. *What the game itself draws to tell something always comes*, however much happens at once (`Particles::kTells`, all signs have it), and dust, sparks and motes make room for it.

What the game draws over somebody who flies, his fire, the sparkles on ice or the cloud of a spell, is as high over the floor as he is, and in front of him (`lift`). The floor in its row of the flat picture is further back, and may be behind a wall.

A picture has eight lamps (`Lamps::kMost`). Those of the game come first and the small ones of effects last (`add_lamp`), so no room gets darker because much happens in it. Only the light of a spell goes before them (`cast_light`).

**Quiet life** (`life`, `wings`, `embers`, `glimmers`, `village_life`) is what a room does while nobody does anything. `all_floors` has the habits of each floor:

| Floor | |
| --- | --- |
| 0, 6 | pollen, now and then a leaf, birds and butterflies, in the village petals. In the storm nothing |
| 6 | besides that a few sparrows under the open sky that pick at the ground and fly up when Link comes near, and fish in the river, of which one sees the backs (`village_life`) |
| 1, 2, 3 | dust in the shafts of light from the windows and around lamps, a moth at a lamp, drops from the ceiling below ground |
| 4 | ash that sinks, dust that runs off a wall |
| 5, 9 | drops with a ring where they land, bubbles |
| 7 | sand that runs down a wall |
| 8 | spores that rise, a leaf |
| 10 | embers, steam out of the ground before a wall. In dark rooms what shines by itself (`glimmers`) |
| 11, 12, 13 | crystals of ice in the wind, red sparks that rise, stars that pass |

The dark rooms of the mines have ore whose specks glint as he walks by, and small crystals at the foot of a wall. Always the same ones in the same room, and always on its walls (`wall_face` finds them), so they say where the room ends. The light of a dark room is in the flat pictures, so lamps of ours show nothing there: what shall be seen has to shine by itself.

Nothing of it may be taken for an item, a danger or a sign. So it is small and dim, points of light are only seen before the dark (`darkness`), nothing begins close to anybody (`find_free`), and nothing moves towards the player. Where the game keeps a room dark it stays dark: what floats has `Particle::dims`, and what floats before the lens (`fringe`) is only as strong as `Lighting::shown_at` says of the place behind it.

**A new effect** gets a line in `kKinds` and a function in the file where its like is. First look at what the game does with the object, in slow motion, and at which step it hurts. Take the pieces that are there. Look at it at 640 x 480, on a light floor and in a dark room, with an enemy in it.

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
| `glows` | light that is only added (`glows`): a pool, a ring, a carpet that falls out of an opening onto the floor, to any side, with the shadow of whoever stands in it, a hole in the vault and the shaft below it, light that rises, rays, sparks, the floor behind a hole in a wall. It is over everything, or right over the picture of one thing (`on`), or right behind that (`behind`), which then keeps its colours |
| `sparks` | what flies in this moment alone: dust, crumbs, sparks (`Particle`) |
| `ways` | light that comes through a door from the next room: the way behind it glows |
| `found`, `brought_out` | what is held up. It keeps its own colours, whatever the room does and whatever shines around it (a heart is as red as in the flat view), and what a boss leaves has them also where the game draws it in the dark |
| `back`, `light`, `lamps` | how far the room steps back into the dark, and what its own light is multiplied with |
| `spot` | a place that stays as it is, while everything around it gets darker, blurred, grey, or warm |
| `tint`, `saturation`, `corners`, `veil` | the finished picture as a whole |
| `squares` | it falls into squares around that place, which stays whole. They grow by four becoming one, are cut like small stones that this place lights, and go out one after the other, the furthest first (`gone`) |
| `edges` | its edges dissolve in mist of the colours of this area, and what is in the air there drifts past: leaves, petals, drops, motes, embers (`fringe`), under a roof only dust. Leaves and petals are large so close to the lens: there are never more than two, along the upper and the lower edge, in the colour of what grows there. They turn over and over, and go faint where they show their edge instead of drawing a line. Only for what is special. Around a dark room it is dim, and where black bars follow, in a window of another shape, it runs out into black before them, and no light goes on there: the scripts ask `NovaHD_LightBeside` (`NovaSides_Light`), and that also goes out with a picture that gets dark. The mist can lie in another light than by day (`light`), close over everything (`closes`) and turn around the place of the spotlight (`whirls`) |
| `fires` | how far from the place of the spotlight torches burn. Those beyond it are out, with their flames, their light and what glows in their bowls |
| `stair` | the hero on the stair between two floors is seen instead of the rooms (`stairwell`) |
| `near`, `low` | the camera comes near to that place. It always comes back exactly, and never goes further away. With `low` it is the lower edge of the picture that stays, and everything rises: so a message has room below the hero where somebody hangs high above him |
| `castle` | how large the castle behind the forest is, which puddles show (`far_castle`) |

Rules for whoever stages something:

- *A moment keeps the game's picture of it*: what stands where, and the colours of the floor, the walls and everybody in it. Only light, lens and camera are ours. Lay the flat picture beside it: whoever stands out there stands out as far here, spikes too.
- *So light is nearly white*, a little colder or warmer than that of the area. In a colour of its own shines only a small thing, close around it: eyes, a crystal, a curse. A lamp in a strong colour that reaches over half a room paints its floor.
- *What matters keeps its own colours.* Rays and light that rises go behind it (`Staging::shine_behind`), whoever it is, and the air before it hardly shines: the halo of a lamp there is 0.1 at most, because it is laid over the picture like a pale veil. Those of the room step back with it. The test is his black lines: where they are grey, something shines before him.
- *Light has an origin that one sees*: a door, a fire, water, the thing itself. It falls from above only where the patch on the floor shows the hole through which it comes (`Glow::kHole`), straight down. Everywhere else it goes up from what shines (`kRise`).
- *Nothing takes time from the game.* What is seen follows a number of the game: the picture of an animation, the radius of a circle, how long somebody has been in a state. If that is too short for something, it is left out. There are two exceptions, the stair and the night in the tent. There the view lingers (`linger.h`): it asks for so many pictures in which [the game waits](SYSTEM.md#time), and any press ends that. So the moment has to look right with that time, without it and with any part of it. What the game counts stands still there, and `Ease` goes on. Players see these two again and again, so they are short, and nobody has to wait.
- What the game does not count itself goes softly to and fro (`Ease`), step by step, also while the game waits for an answer. On a slow device several steps lie between two pictures, and it goes on by as many (`Staging::update`), or its light would come too late. It has to look right as well if it is interrupted in any picture. After a jump of the camera nothing goes on that belongs to the place before.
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

- `begin_adventure` is the light that opens and the camera that goes back, 190 steps long. It starts anew in every picture in which `oIntro.State` is 2, that is while the game itself comes out of the black, and is over at once if there is no `oIntro`. So a new adventure that is loaded into the field without a fade begins with a full picture. Whoever wants it to begin otherwise only has to leave this function out: nothing else waits for it.
- `opens_`, `strikes_` and all the rest are counted by the view and only drawn. The game knows nothing of them. The hero can be moved when `oIntro` says so, not when the picture is open.
- During a lightning (`is_flash`) the light that opens lets everything be seen for 22 pictures. The first one is the game's, about 150 steps after the beginning, and it is the first to show the castle in the puddles: `Night` keeps it hidden until then.
- The castle in the puddles lies in the picture and not in the room, where most water shows it. `FarCastle` looks for such a place when nobody sees that: before the first stroke whenever it is dark, later in the moment of a stroke. While the camera travels it stays where it is, and the puddles pass over it. `Stage::castle` is its size, and 0 takes it away.
- The camera comes near with `Stage::near`, around the place of the spotlight. At 1 it is exactly the camera of the rooms, so a passage from another camera ends without a jump if it ends there.

The first floors (`staging_finds.cpp`, `staging_doors.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| A chest | `image_index` of `oItem_Treasure` or `oTreasureLarge` changes to 1 | the lid goes up, light comes out of it onto his face, the wall and the floor before it, and dust that has lain on it |
| Something is held up | an `oItem` that floats, or `oLink.ItemHolding` | the room steps back, a light of the thing's own colour over him, slow rays behind it. How much of it depends on what it is worth: `kRanks` has every class. A heart beats, rupees only glint. When he takes it, its light goes into him |
| A door falls shut behind him | `oLink.GoingThruClosedDoorID`, `Door::status` | light of the last room falls in with him and is cut off by the door. Dust under it. The room gets colder as long as something in it keeps him there (`oEnemyTrap`) |
| It opens again | `Door::status` | light falls in through all of them, and the room breathes out |
| A locked door | `Door::status` | a glint and golden sparks at the lock |
| A secret is found | `Door::status` | light comes through the dust, onto the rubble, and stays a while |
| A switch shows something | `visible` of a chest, a crystal or a warp | light that goes up from it, a ring, and dust |
| A curse | `oCursed`, `global.Cursed` | the room gets dark and cold, a light only on him and on who laughs at him, and that is the only one with a colour. Smoke goes into him, and he is grey. When the curse ends, the smoke leaves him again |
| The stairs | `oLink.DescendingPhase`, `image_index`, and after the change of the floors that he walks by himself | the light of the next floor comes up to him while the room goes dark around the door. Then one sees him on a stair in a round well, with his own warm light: above him is that of the floor he has left, below him that of the next one. The stones have the hue of the walls there (`kStoneOfFloor` in `stairwell.cpp`), gold in the castle and violet in its basement, and further down one after the other is from the next floor. He goes down into the dark, and his own light is the last that goes out. That takes a second and a half, and for the first half of it the game waits (`Stairwell::kLingers`): he walks on at his own pace, by the view's clock. The game makes the next floor under a black picture (below). Then the light of that floor finds him, and its room opens around the door through which he comes |

**Another floor comes under a black picture.** The game makes a floor within one step. On a small handheld that takes 0.17 to 0.7 seconds, and as long as it lasts the picture before it stands still. So that one must not show anybody in the middle of a movement. Before the step it is black for five pictures, because such a device leaves out up to three of four: on the stair (`Stairwell::leaving`, a test counts them) and in the circle that closes in the castle's wall and at the doors of houses (`close_circle`). After it a few more are black, in which the rooms get ready (`Workshop`). "Continue" makes its floor when the button is pressed, behind the last picture of the menu, and flies into the dark only then (`NovaReturn.gml`). The pages that end a run go black before it (`NovaOver.gml`, `NovaPause.gml`). The steps of the game are the same as ever: all that is in the time in which it moves the hero anyway, but for the first half of the way down the stair. To see what such a device shows: let the program run in real time with `--time`, stop it for nine of ten milliseconds (`SIGSTOP`, `SIGCONT`), and look at the pictures before the steps that it names as the longest.

What goes wrong, and what helps (`staging_states.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| He dies | the numbers of `oLinkDeath` | the last light is on him. While he turns, the room is red and dim, and one fire after the other goes out, the furthest first, each with its smoke. When he lies there it is cold. What the player decides is written over this picture |
| A pendant brings him back | `PendantAni`, `FadeToWhite` | the pendant and he are as bright as in the flat view. Light comes out from behind him and spreads, the fires burn again as it reaches them, and behind it the room has its colours |
| A fairy over her water | `oFairy_Health.DB_Started`, `Add` | everything steps back around her water, and drops of light go up from it. Her light wanders over to him and warms him. In this view she fades when she goes, in the flat one she flickers |
| A star makes him invincible | `oLink.State`, `LampLightR` and the others | the light around him follows the colours that the game gives him, but slowly and always as strong, so nothing flickers. A little of it stays behind where he runs, and it gets weaker when the music does |
| He falls over an edge | `oLink.State` | the edge breaks away under his feet, and the pieces go down with him. Where he finds himself again, dust goes up |

Bosses (`staging_bosses.cpp`). `look_at_boss` says in which of these phases a fight is:

| Phase | What is seen |
| --- | --- |
| He waits | the room is dim, and the only light falls on him, through holes in the vault. It stays there afterwards, weaker |
| He wakes | his eyes begin to glow, and dust comes down |
| The fight | the light of the room is back, a little less than elsewhere, and the eyes stay |
| He gets furious | a light in the colour of his eyes is around him, and the room gets a little darker and warmer |
| He breaks | a short light and pieces of what he was made of, for every explosion of the game |
| It is over | it gets warm. What he has guarded shines, and the light through the vault shows where he was |

All of them have these phases, and each a light of his own (`kTones`): day through a grate over each of the knights of stone, the sun through the broken vault on the sand of the worms, a pale shaft over the large worm, the stars over the wizard. All of these are nearly white, so that every room keeps what the game has painted: a green floor under blue knights, olive sand, basalt, grey slate with white spikes. Only the eyes are in another colour. What each does himself is in `staging_fights.cpp`, a function to look at him (`look_at_…`) and one for what is seen then (`face_…`):

| Boss | What is his own |
| --- | --- |
| The six knights of stone (`oBoss_Armos_C`) | their eyes begin to glow one after the other. When they jump, everything shakes loose above them. The last one is furious |
| The worms in the sand (`oBoss_Lanmola_C`) | first there is only sand, and some of it trickles from the edge of the hole in the vault. Where one comes up, the sand trembles before, and then it flies |
| The large worm (`oBoss_Moldorm`) | one hardly sees more than its outline, until two eyes open. A little light stays on it, because it is as dark as its room |
| The wizard (`oBoss_Aghanim`) | light runs into his hands before every shot, and rings where he goes and comes. His ball of gravity draws all light into it |

Places (`staging_places.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| The tent | `oSaveTent.DB_Started`, `oSaveTentFire.FireLit`, `oSave.Close` | evening comes while he is asked. When he lies in the tent it is night: the torches go out, a cold light falls in through the way on, and all that is warm is his fire and the tent. The night lasts two seconds. After 25 steps the game has made its page and saved everything, and only then it waits for the rest: the sign in the corner says "Saved", the camera comes a little nearer, and the page comes at the end (`NovaPicture.gml`). This is the picture that is kept with the saved game. If he goes on at once, it is morning when the page is gone: the torches burn again and the camera comes back, only his fire stays |
| The wishing stone | `oFairy_Queen` | the green water shines from below, light goes up from it, and in it she appears. The two gifts shine like the stone |
| A warp | `global.Mosaic_SizeIndex`, `Mosaic_Type` 0 | the room falls into squares that grow, as in the flat view, and he alone stays whole, in a column of light. They go out from the edges on. In the dark he comes to the other place, and there they light up again around him |
| He strikes somebody who is under current | the same with type 1 | the same squares without the dark, and light runs over the picture from him |
| Out into the open, and back under a roof | `relief.meadow` of the room | the eyes need two seconds: outside it is a little too bright at first, inside too dark. Where the camera goes from one to the other this begins on the way: a thin mist with petals, or half of the light, and both rooms stay to be seen in it. Every door that leads out lets the day fall in (`leads_out`) |
| A machine with a game | `global.ArcadeVP_Show`, `oArcades.State` | its screen goes on like a tube, large over the room and in the front of that machine (`NovaArcade.gml`, `NovaArcadeFront.gml`), and the room behind it goes soft and lies in the colours of that game |
| A new floor | after the stairs | its own mist and what is in its air at the edges, for five seconds |
| A gem in the pond | `oGem`, `oGemPondWater`, `oZora` | the water has the colour of the gem for a moment. After the second one it begins to shine from below, rings run over it, and Zora comes up in that light |

Those who talk to him (`staging_people.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| Somebody talks | `DB_Started` of whoever is near him while there is a message | the two stand in the light, everything around them steps back a little, and the camera comes near. How it looks around them depends on who it is (`kManners`) |
| The dead king | `oVillager_King.Alpha` | for as long as he is there it gets dark in the village, and light comes from him |
| The old woman and the letter | `oNPC_OldLady.State`, `TurningGreyAlpha` | while he reads to her it is warm, and there are only the two of them. Then the light goes out of the room as the colour goes out of her, and one small light leaves her and rises. The room stays like that |

The end (`staging_ending.cpp`):

| Moment | How the view knows of it | What is seen |
| --- | --- | --- |
| The last gate | `oCrystalEnd` | the hall goes dark, and the light of three crystals is in it. Each strikes the gate, and light comes out of the gate and swallows the picture, where the flat one turns white |
| The wizard is dead | `oAghanim_End` | for a moment nothing. Then morning comes: a warm light grows around the hero, a paler one shows who lies there, and small lights rise from the floor. When the flat picture goes dark, the last of the light stays on him |
| The last picture | `oAghanim_End.EndGraphics` | he stands on a hill before the castle and holds up what all of it was for, while it gets day behind him (`NovaEnd.gml`, `shd_NovaDawn`). The words come one after the other and are there before the game lets anybody go on |

A door that opens, or a chest that appears, is known because the view remembers the picture before. After a jump of the camera everything counts as it is.

## The place of the title

The title shows the beginning of the game: floor 0, where every adventure starts, before there is a game that has it. `Vista` (`vista.h`) draws both of its rooms at once, from far behind the hero and low over the crowns, so that one sees the whole way up to the cracked place in the castle's wall. It is behind the title and, out of focus, behind the main menu, also for players of the flat picture. Rooms, light, rain and lens are those of the game's own view. *So the title has no things and no light of its own: whoever makes floor 0 better makes the title better.* Only what lies out of reach is ours: the forest on the slopes at both sides, and the castle without an end behind the wall.

The scripts say in every step how it looks, and draw the hero for it (`NovaVista.gml`). The program has functions with the same names (`library/vista.cpp`). What happens when is in `NovaTitle.gml`, because it follows the music, and how the camera moves on into the menu in `NovaMenuPlace.gml`.

| What | Code |
| --- | --- |
| The tiles of the two rooms, which `tools/keep_floor.py` writes down from a running game, and who stands there. A `Level` reads that in the place of the game's data, and everything else takes it for the floor on which the player is | `kept_floor`, `kept_tiles.h` |
| How the land around them is shaped, where mist lies, and where rain can land | `valley` |
| That land with its meadow, the wall on the slopes, and trees with every leaf where the camera comes close to them. They become a part of the rooms' model | `surroundings` |
| The forest: where each tree stands, what it looks like, and how it is drawn. In the lighter qualities the trees of the rooms are among them | `woods`, `grove_looks`, `grove` |
| The castle without an end, the clouds between its towers and the lightning behind them. `tools/place_far.py` paints what its walls and roofs are made of | `heights`, `endless_castle`, `far_builder`, `far_parts.h` |
| Rain, what drips from leaves, and leaves in the wind | `weather` |

- **The camera** looks 73 degrees off the vertical (`TiltedCamera::take`), so there is a horizon. It shows 400 x 300 units of the menus, on wider and on upright screens more, and the land is wide enough for 21:9. `TiltedCamera::between` leads from there to the camera of the rooms, without a jump at the end.
- **A tall floor.** The flat picture of the upper floor has more rows than a room (`Atlas::high`), all of them at once. It does not change, so it is drawn once. The pictures of light and shadow show as much of the land as the camera sees (`Atlas::above`), less finely than in the game.
- **A tree of the forest** is a net of 40 quads or so with the depth of its crowns, and shows a picture of itself that is painted when the place is made: a few round crowns with real leaves, put together in twenty ways. So a crown is dark at its foot, light on its top, and keeps its shape while the camera passes. Each net is as narrow as its tree in every row (`GroveLooks`), because a chip works on the empty pixels of a net as well, and what is beside the picture is left out tree by tree (`Woods::is_seen`, `Props::grown`). Trees beside the way have every leaf in the better qualities, and in the lighter ones they are painted too. *On the flight each of them becomes the one that the game shows there* (`Props::kNearTrees`): leaves only grow where somebody sees them, so a crown that was made for the low camera would have smooth dark tops for the game's, which looks down on it. In the better qualities one tree after the other changes while the camera rises (`Grove::change_trees`), in the lighter ones all of them together.
- **Dark before light.** The wall with its two torches is the only warm place far away, and the mist before it shines. Crowns in front of it stay dark shapes: the glow lies behind them (`Valley::seen_past`), and the lens keeps what is dark from being washed out by it. The nearest trees are a dark frame at both sides of the way (`Frame` in the lens), which goes away with the low camera.
- **Air** makes the depth: mist lies between the rows of the forest, more and more of it to the north, and `Heights::air` is its colour. The scene knows for every pixel how far away it is, in alpha (`scene.h`), and the lens lays the last of the haze over what is near the horizon. Before the castle's wall the mist hangs in the air and leaves the grass dark (`Valley::haze`), or the slopes would be smooth pale planes that end in a straight line there. A painted tree carries the mist of its place in its corners, and loses most of it while the camera flies past, or its bark would be blue.
- **The shade of the forest** is painted once in the better qualities, some rows of trees in each picture (`StillShade`): that of the moon, and that of the next stroke of lightning, long before it strikes. It would be a third of all corners, and from so far away nobody sees that these shadows do not move. Only lamps still throw the shadows of leaves in every picture.
- **Its canvas** has the pixels of the window, in the lighter qualities as many for one of the game as the rooms have (`Vista::canvas_for`). While the camera flies and behind the menu (`swift`), they have as many as in the game's own rooms. Nobody sees the first pictures of the title, so the computer is measured there.
- **Nothing is made at once.** `Vista::prepare` makes a portion after the other while the title's light breathes in the dark: tiles, rooms, forest, castle, skins, the threads of water that will run when it rains. When the title stands still, and in the menu, `HdView::expect` does the same for the first picture of the game: it is the room in which the hero stands, or that where the last run was saved. That first picture still lies under the last one of the flight, so it only takes what the game draws, and the scene comes with the second one (`is_hidden_`).
- **A page of the menu** stands over the place as it was when the page came up. So its glass is made once and not in every picture, and there is time for everything else that has to be made.
- **Without a window:** `tools/title_pictures.py setup` takes the pictures for the page that is shown while the original is loading, `wide FOLDER` those for the home page. *After the place has changed they have to be taken again.* Any other view of it: `--do "690 page NovaStill_Place" --do "690 set global NovaStill.x 900"`, see `tools/stage/scripts/NovaStill.gml`.

**One flight.** The menu goes over into the game without a cut, because it is one place. A *passage* (`world/passage.h`, `NovaPassage.gml`) is a film of our own that runs beside the game's events: three functions, for a step, for a picture and for what lies on top. The first one answers what the game does meanwhile: go on, go on unseen, or stand still. So its steps, its dice and the player's time are the same as without the film. `NovaPassage_Stood` says how many steps that were, because buttons and pictures of a test go by the steps of the program (`tools/stage`).

- **A new adventure** (`NovaFlight.gml`): the game opens its first room behind the last picture of the menu, makes its floor in four steps, and waits. The camera flies down to the hero, between the crowns of old trees beside the path, and turns until it is the game's camera. When he has to walk in the game goes on, and over the last steps its picture comes up in the place of ours. In the HD-2D view both show the same, so ours stands still then and only the game's is drawn anew. Its first room keeps the quality of the title until the next room or page. A button makes the flight short. Leaves that come right before the lens hardly shine, and those on edge fade, or they would be long light blades across the picture. An eye below the crowns sees leaves and trunks: the dark inside of a crown is flat and black for it (`kPlantVertex`), or it would be a smooth ball under them. While the eye is low the tufts behind the hero are short, because one sees them around his head.
- **A saved run** (`NovaReturn.gml`): the game saves only behind the castle's wall, so the wall is open for a player who has such a run, in the title and in the menu too. The camera flies along the path and through the hole into the dark. Out of that the game's own picture opens.

What one hears is one place as well: the rain sets in with the one in the picture, goes on under the music of title and menu and on both ways, and hands over to that of the game's first room (`NovaTitleRain.gml`).

## The arcade of the village

The hall 6:7 is the one room that is ours ([ADDITIONS.md](ADDITIONS.md#rooms-of-our-own)). `NovaArcadeHall.gml` says what stands where, and both views show the same hall. For the game it is a dark room. So the flat pictures have its light in them, and the view adds what only it can do: bodies, glass, mirrors, halos, light on what moves. `Room.NovaArcade` gives the room a mood and a tone of its own (`kArcade`).

| What | How the flat picture has it | What the view makes of it |
| --- | --- | --- |
| Light that stands still | `sNovaArcade_Light`: one picture for the whole room, a pixel for four of it, which floor, walls and mats are multiplied with. `tools/arcade_light.py` paints it from the plan. *Run it again whenever something there has moved* | on the walls the same picture. On the floor and on what stands there the lamps of the plan (`NovaArcade_Lamps`), of which the eight nearest count. They come on top of what the game allows (`Lighting::add_lamps`), and each is something that one sees shine |
| The author's machines | his own pictures, in one light for each that is found out once (`NovaLight`) | `arcade_machines`, put together by `Joinery` (`arcade_joinery.h`) as a joiner would: his dark posts, the bright lid, the grey lip, his sign, screen, black stick, four buttons and ornament, each at its place in his picture, and from it all colours. Signs and ornaments are his as well, drawn again with a finer pen (`tools/arcade_marquees.py`), and lie on the canvas |
| What runs on their screens | his small screens, twelve by eight pixels | `ArcadeScenes` and `arcade_plays`: a game for each of them that plays by itself, 96 by 64 pixels, with the sprites of the game and the colours of his small ones: a light maze, a cucco that jumps, a swarm, a cave, cards, and Pitfall and Zerberk. Now and then it shows its name. The stage, the four races and the tables have their own. They lie on the canvas of the flat pictures below the paint box, and only those are drawn that somebody sees. The fronts of the claw machine and the drinks machine lie there as well, just as the game draws them, but with 4 x 4 pixels for each of his (`lay_front`): so one knows the claw, and it moves. Before it lie as many of his white balls as are left |
| The light of the screens | he draws his small ones one and a half times as bright (`NovaArcade_ShineScreen`), so nothing in the dark hall is brighter | every screen that runs (`kRuns`) shines more than all else (`shining` in `body_shaders.h`). Who plays there is laid onto the canvas a little darker (`ArcadeScenes::shade_of`), or in so much light white and green would be the same. `ScreenLight` is what falls out of them, in the colour of the game that runs just then (`ArcadeScenes::light`): a soft patch on the floor before the machine, an edge of light on head and shoulders of whoever stands in it, and a glow on lip, panel and glass around the screen. It needs none of the eight lamps, and no shader reads a texture for it |
| What we have added: pinball, races, balls, stage, tables, prizes | pictures in his manner, with the same posts, lids and grey lips | `arcade_machines`, `arcade_furniture`, `arcade_prizes` |
| The carpet | tiles (`tools/arcade_carpet.py`): his own pattern, a grey cord that runs aslant and chips of wool, and over it threads that shine, drawn without the game's light | `arcade_carpet` weaves the same lines into the skin of the ground, whose texels can have light of their own in the two best qualities. The others draw the threads as the flat view does (`NovaHD_Shines`). `tools/arcade_carpet.py` writes the lines down for it (`arcade_threads.h`). A room behind a door of the village is built in one picture, while it is dark, and the hall has four million texels: so `ArcadeCarpet::begin_row` asks once for each place of the pattern, and the texels only look there |
| Mats at the door and below the racers | pictures over the threads (`NovaArcade_DrawMats`) | the same as the carpet: `lay_mats` |
| The floor around the stage | polished stones | the ground `kWaxed`, which mirrors what stands on it. `Mirror::is_seen` leaves out what no such stone could show |
| Neon on the walls and along their feet | `sNovaArcade_Neon_…`, turned for the walls at the side, and a line | glass that is bent along the same lines (`arcade_neon`, `arcade_signs.h`). `tools/arcade_neon.py` paints the one and writes down the other. A tube that is out stays to be seen. The lighter qualities have no glow around it, so there all of it has the colour of its glass |
| The plates of the stage | drawn over the floor without the game's light (`NovaArcade_DrawPlates`): hers on the beat, his when he stands there | the same, and they lie in the mirror |
| Guests | people of the game in other clothes: a palette for each, `tools/arcade_people.py` | figures as everywhere |
| The door | from inside the evening on the mat, from outside an arch of tubes around it, their light on it, and the sign | `add_arcade_porch`: the same arch in glass, before the posts and below the rim of the roof, so nothing of the house lies over it. What it throws on posts, door and way are gleams (`gleams.h`), so it needs no lamp. The lighter qualities have no lens that makes those softer and get half of them. The sign on the roof is one of the village's own kind (`village_signs`). The flat front is left out (`oNovaArcadeFront`) |

A screen, a sign or a lamp is `Matter::kFire`: it shines and takes no light. What moves follows the clock of the hall (`oNovaArcadeFloor.Timer`), the stage in eighths of its tune. Nothing hangs from the ceiling, because it would lie before the hero.

While somebody plays, `NovaArcadeFront.gml` puts the front of that very machine around its screen, with the black stick and the four buttons of the author, and `Staging::play` leaves the hall behind it dark and out of focus. The author's machines have the same bodies and fronts in the pub, in the sewers and in every other room.

## Quality

| | Smallest | Light | Full |
| --- | --- | --- | --- |
| Models, moods, lamps, halos, embers, lens, leaves and blades in the wind, rain, puddles | yes | yes | yes |
| Trees and bushes | pictures on nets that the wind bends | the same | every leaf by itself |
| The meadow | pictures on cards that the wind bends | the same, in the shadows of the floor | every blade by itself, wet ones shine. It lies where Link has walked |
| Light on what stands | at its corners, and what shines white there of the main light | the same | for every pixel and every lamp, with the relief of its drawing |
| Figures | one light for each, a dark side, legs in water | and round, lit from two sides | every lamp for every pixel, metal, ice, fine structure |
| Light on level floors | from a canvas with a point for 4 x 4 pixels | from one with a point for each, with the relief of the drawing | for every pixel of the screen |
| Shadows of the main light, marks of what is in the air | yes | yes | yes, and softer the further they go |
| Shadows of lamps | of what stands still | the same | and of what moves, away from four lamps |
| What floors throw back, what lies around the rooms | yes | yes | yes |
| Light that falls in through windows | on the canvas of the shadows, on floors | the same | for every pixel of floors, walls and furniture, with the pattern of the window |
| Beams below windows | two sheets | two sheets | four |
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
| Leaves | show the sun of their floor in their pictures, wet ones the sky and the moon | the same | show them where they are now, and the lamps |
| Mud | flat, with threads of water | the same | lies in lumps that shine, and keeps the prints of feet |
| A rim around wet figures | | | yes |

The fourth quality, *best*, has everything of the full one and draws it finer, for computers with time to spare. In shaders `BEST` is defined for it beside `FULL`, and `is_full(quality)` is true for both.

**A new effect in the two lighter qualities** gets a simple version of the same shape, or it is left out. What can be worked out at a corner of a model or on a canvas of the flat pictures belongs there: these stay as small as they are when the screen gets larger. A level floor has the size of the picture, so every read in its shader counts for all pixels.

The player can choose (`global.NovaHDQuality`: 1 smallest, 2 light, 3 full, 4 best). 0 leaves it to the program (`quality_choice`).

**Nothing is translated or changed in quality while a player can act, and also not behind a page that they can close.** Only behind the first page, or in the black of a floor change, if it is really black there. If a quality is chosen by hand in the options, one short standstill at that press is fine.

- **The title waits in the dark**, with a small light and "Loading", until its place is made, every shader is there and the computer has been measured (`Vista::open`). No button does anything there. What was found then counts until the program ends.
- **A picture is measured when the chip is awake** (`steady_time`). One with little to do runs slowly to save energy: on the laptop of our first player a picture took 10 ms at first and 2.8 a moment later. So pictures are drawn one right after the other, for 0.05 seconds at once and 0.3 to 0.9 in all, until they no longer get faster. A picture may take 10 ms, the rest of a sixtieth belongs to the game.
- A computer that nobody knows begins with the light quality, and with the smallest one where a shader takes more than 30 ms in the mean: that has the fewest, so the title comes soon. What is too slow goes, and the next one is measured as well. If there seems to be time for something better (at most 8 ms, because that is an estimate) it is tried and measured at once, one step in each start. So a fast computer has the full quality in its first start and the best one from the second on.
- Nobody waits more than 8 seconds only for something better. Then it comes with the next start. What was tried and did not fit is left alone for six starts. As long as it is only tried the settings hold what there was before, so a driver that fails there does it once. What did fit in the last start and does not in this one is tried once more in the next: something else may have run on the computer.
- On a large screen the two upper qualities get more pixels as far as there is time, also one step in each start. Below the smallest quality there is nothing, so where that is too slow it gets fewer pixels: 2 in a row for one of the game where a screen with 720 rows asks for 3, which is more than twice as much work, and then a single one. That last step is only taken when pictures with two were measured and too slow, never because of an estimate, and also if the player has chosen this quality. It goes back only at the next start, and only if a picture takes less than 2 ms, because two in a row are four times as much work.
- **In the game** it only looks again if a fifth of the pictures in ten seconds come too late: nine pictures, one in fifteen. Then it only goes down. Fewer pixels come in the black of the next floor change. Another quality mostly comes with the next start, because its shaders are not there.
- A phone is turned while somebody plays. Then the quality stays, and only the number of pixels changes. What was found for the size before is kept, so turning it back asks for nothing. A new size begins with what the last pictures tell about it: nobody stands still for that.
- **What the player chooses** counts at once if its shaders are there. If not, the game stands still under the same small light until they are (`Play::holds`, `NovaLoading_Over`), but only 0.4 seconds after the press, because others come by on the way through the options.
- Where the processor draws in place of a graphics chip (`has_graphics_chip` knows such renderers by their names) it begins with the smallest quality, and takes nothing better than the light one by itself. Apple's renderer on a Mac without a chip needs 15 minutes only to translate the relief of the full quality.
- The result is kept in `options.ini`, `[Display] HD2DMeasured="QUALITY SCALE FINE RESTS"`: the quality, the size of the window for which it was found, how many pixels of the scene there is time for, and in how many starts something better is tried again (-1: this quality was not measured yet). `1 2 1 0` is a computer that has the smallest quality with a single pixel, in a window that could show two. Writing can take a second where the disk is busy, so it happens where nobody plays: before the title, in the black of a floor change, when another program covers this one, and at the end.
- Tests (`--steps`) never measure and always draw in full quality. `log.txt` and `--time` say what was measured, each time that something else is chosen, and at the end what it came to, in the words of the options: Low, Medium, High, Best. Another line says at every change how many pixels the rooms have. `--pixels N` draws the smallest quality with that many in a row for one of the game, for tests and pictures.

**No picture waits for a shader** (`shader_set`). A quality has 40 to 56 of them, our pages 27, and on a slow device each takes a tenth of a second or more. So whoever draws says before every picture what he needs (`ask_for`), and `ShaderSet::work()` makes what is missing while the title waits, for 25 ms between two pictures:

- Each shader comes in parts: both texts go to the system, they are joined, and the result is read. A system that translates on the side (`KHR_parallel_shader_compile`: browsers, Mesa) gets six at a time and is only asked for the result when it says that it is there. The three pictures that our shaders read again and again are made in parts as well.
- The ten that every page of ours needs come before the first step of the game, while the first page goes on (`Play::prepare`), because the scripts ask for them in one of the first steps. Then come those of all pages, of the title's place and of the quality.
- A single one can stop everything for a tenth of a second and more, and it cannot be divided. That is why all of them come so early: a page that lies still is no place for them, because the player closes it at that very moment.
- The longest ones are those of the full quality for the relief and for bodies, with 5,500 instructions each on an Intel chip. Together with that for windows they take 2.6 of the 3.9 seconds that the 17 shaders of only this quality need on a new laptop. Mesa's compiler needs 0.1 ms for an instruction of a short shader and up to 0.2 for one of these, so it is nothing like the renderer of a Mac without a chip, whose time grows with the square of the length. Of the drivers for Mali, Adreno and old Macs nobody has measured it, but `log.txt` names their longest standstills. What could be left out without another picture is little: 6 % of the relief is the light for the blades of spikes, which is in it a second time. The light of eight lamps is 40 %, windows are 18 %, water 12 and rain 15. Two shaders, one for rooms and one for the open sky, would each be a quarter shorter, but a player needs both within the first ten minutes.
- What is used without being asked for is translated at once, and the picture waits. `Graphics::late_shaders()` has their names, `--time` and `log.txt` tell them together with the three longest standstills in the twenty seconds after the original is there, and `test_view_growth` fails if there is one. A new shader of the view needs nothing but its place in `ShaderSet::Kind`. One that another part of the program adds goes with `ask_for()`, like those of the title's place.
- Mesa, Android and browsers keep what they have translated for the next start of the program. The drivers of many handhelds do not. There we keep it ourselves (`KeptPrograms`), in `shaders.bin` beside the saves, for the same driver and the same version of ours: 80 shaders then take a part of a second and not a quarter of a minute. What the driver refuses is translated again. `BEYOND_KEEP_SHADERS=1` keeps them on every system that gives them out, to try it, and `0` nowhere. `log.txt` says how many of them were kept and who does it.
- Tests do not wait: with `--steps` everything is made when it is first used.

## Interface

What lies over the picture, messages, hearts, names of places, prices, prompts and "Game Over", is drawn by scripts of the game in pixels of the screen: [INTERFACE.md](INTERFACE.md).

## Where is what

Every header begins with what it is for, and `*_shaders.h` have the shaders of what they are named after.

| | |
| --- | --- |
| The picture as a whole | `hd_view`, which the program calls, `scene`, `standing` and `rows`, `lens`, `camera`, `atlas`. `look` tells the shaders the light, `shader_set` puts them together, `shaders.h` has the pieces that they share |
| What the game says | `level` (rooms, doors, stairs), `things`, `thing_types`, `cart_turns`, `read`, `sheet`, `room_cells`, `cover` |
| Rooms that get ready | `workshop`, `ways`, `spare_time.h`, `ground_work`, `rooms`, and `room_builder`, one part of the work after the other |
| Their models | `relief`, `relief_builder`, `walls`, `wall_faces`, `wall_tops`, `roofs`, `slopes`, `stairs`, `wall_meshes` |
| Stones of dungeons | `paving`, `wear`, `wall_stones`, `wall_courses`, `wall_runs`, `wall_fringes`, `wall_friezes`, `wall_styles`, `wall_cracks`. Walls of rock: `crags`, `wall_crags`, `crests` |
| What one walks on | `ground.h`, `ground_reader`, `ground_use`, `ground_slabs`, `ground_styles`, `ground_looks`, `ground_soft`, `ground_cloth`, `ground_litter`, `ground_remains`, `ground_painter`, `ground_fields`, `ground_edges`, `ground_form`, `ground_paint.h`, `ground_pieces`, `floor_pieces` |
| On their walls | `carvings`, `carving_faces`, `hangings`, `pilasters`, `wall_frame`, `wall_pictures`, `wall_things`, `wall_lights`, `wall_roots` |
| Their doors | `door.h`, `doorways`, `door_frames`, `models_doors`, `door_leaves`, `door_drawing`, `door_carvings` for what stands beside those of a boss |
| Scenery | `props`, `prop_builder`, `prop_shapes`, `pieces`, `solids`, `forms`, `solid_things`, `still_things`, `mine_carts`, `snow_globes`, `chest`, `modeller`, `models`, `rails`, `parapets`, `jails`, `borders`, `rims`, `posts`. The outer wall of the castle: `rampart`, `rampart_stones` |
| What grows | `flora`, `plants`, `leaves`, `crowns`, `clipped`, `garden`, `hedges`, `wild`, `wayside`, `plant_page`, `growth`, `meadow`, `meadow_builder`, `meadow_pictures`, `planter`, `trail`, `wind` |
| Figures | `figures`, `figure_page`, `kept_cells.h`, `figure_light`, `figure_matter` |
| Light | `lighting`, `lamps`, `tile_light`, `mood`, `tones`, `light_map`, `windows`, `window_drawing`, `sunlight`, `sunbeams`, `dark_rooms`, `fires`, `fire_drawing`, `thrown_light`, `mirror`, `matter`, `night`, `fog`, `torches` |
| Shadows | `shadows`. What stands still: `height_map`, `room_shade`, `shade_maps`, `fire_shade`, `lamp_shade`. What moves: `moving_shade`, `air_marks`. The storm: `storm_shade`, `still_shade`, `boughs` |
| Around the rooms | `distant_places`, `distant_view`, `distant_shaders.h` |
| Skins | `structure`, `skins`, `skin_store`, `skin_pages`, `shown_tiles`, `thing_skins`, `room_picture`, `tile_pictures`, `thing_tiles`, `outlines`, `own_tones`, `skin_painter`, `fine_structures`, `skin_hands`, `skin_texture.h`, `skin_shaders.h` |
| Water and lava | `water`, `falls`, `rings` |
| The village and the mines | `houses`, `house_fronts`, `house_roofs`, `golden_shop`, `reed_hut`, `village_…`, `furniture_…`, `counters`, `palisades`, `bridges`, `trophies`, `tracks`, `crystals`, `rocks`, `coal_pits`, `logs`, `paint_box` |
| Weather and effects | `storm`, `rain`, `rain_drawing`, `effects` and its parts, `particles`, `particle_drawing`, `bands`, `fire_shaders.h`, `life`, `wings`, `embers`, `glimmers`, `village_life`, `wall_face` |
| Moments | `staging` and its parts (`_beginning`, `_doors`, `_finds`, `_states`, `_bosses`, `_fights`, `_places`, `_village`, `_people`, `_ending`), `stage`, `linger`, `glows`, `fringe`, `stairwell`, `far_castle` |
| The place of the title | `vista`, `kept_floor`, `laying`, `valley`, `surroundings`, `woods`, `grove`, `grove_looks`, `heights`, `endless_castle`, `far_builder`, `weather` |
| The arcade | `arcade_joinery`, `arcade_machines`, `arcade_scenes`, `arcade_plays`, `arcade_furniture`, `arcade_prizes`, `arcade_shapes`, `arcade_neon`, `arcade_signs.h`, `arcade_carpet`, `arcade_threads.h`, `screen_light`, `screen_shaders.h` |
| How well it is drawn | `quality.h`, `quality_choice`, `steady_time.h`, `fitting` |
| Threads of water and prints of feet on wet ground | `rills`, `prints`, `mud_shaders.h` |
| Small helpers | `vector.h`, `chance.h`, `own_chance.h`, `soft_noise.h`, `paint.h`, `made_pictures`, `shader_tools.h` |

## What it costs

Averages of 400 steps through the rooms of a floor, or of the whole title from its first cloud on, or of the way from there through the menu into a new adventure, at 640 x 480 (`test_view_frame`). No target is entered twice, but for one that the game itself enters again on floor 10. Reads are those that the shaders really do, for each pixel of the screen, and the most in one picture.

| Floor | Quality | Calls | Targets | Draws | Corners | Screens filled | Reads | at most |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| the title, in every view | smallest | 1747 | 9.4 | 205 | 155,719 | 8.0 | 10.3 | 12 |
|  | light | 2121 | 9.4 | 255 | 200,196 | 11.3 | 20.0 | 23 |
|  | full | 2894 | 11.4 | 325 | 802,804 | 22.4 | 33.7 | 41 |
|  | best | 2886 | 11.4 | 325 | 807,384 | 36.7 | 48.5 | 64 |
| the way into a new adventure | smallest | 972 | 9.4 | 120 | 96,408 | 7.6 | 11.7 | 13 |
|  | light | 1341 | 10.0 | 160 | 134,372 | 10.1 | 18.7 | 22 |
|  | full | 1940 | 11.3 | 219 | 718,166 | 22.1 | 33.0 | 45 |
|  | best | 1932 | 11.6 | 218 | 727,041 | 37.4 | 53.7 | 79 |
| 0, the forest in the storm | flat picture | 106 | 4.0 | 17 | 19,797 | 20.8 | 21.1 | 21 |
|  | smallest | 558 | 15.0 | 64 | 49,486 | 9.2 | 15.0 | 16 |
|  | light | 946 | 17.0 | 101 | 72,610 | 12.5 | 21.5 | 22 |
|  | full | 1403 | 18.0 | 164 | 561,533 | 21.1 | 36.5 | 38 |
|  | best | 1408 | 19.0 | 165 | 561,710 | 37.1 | 63.6 | 66 |
| 6, the village | flat picture | 119 | 4.0 | 16 | 18,873 | 11.2 | 11.6 | 15 |
|  | smallest | 1025 | 21.1 | 120 | 111,626 | 10.3 | 15.9 | 20 |
|  | light | 1228 | 23.1 | 134 | 159,906 | 11.9 | 19.6 | 28 |
|  | full | 1553 | 22.8 | 154 | 283,587 | 18.2 | 34.0 | 56 |
|  | best | 1559 | 23.8 | 155 | 283,591 | 27.6 | 56.6 | 86 |
| 10, the mines | flat picture | 143 | 4.5 | 20 | 17,732 | 13.1 | 13.9 | 21 |
|  | smallest | 994 | 21.7 | 109 | 124,835 | 12.1 | 16.5 | 24 |
|  | light | 1161 | 23.7 | 127 | 197,442 | 13.6 | 18.1 | 28 |
|  | full | 1272 | 23.8 | 132 | 261,997 | 18.7 | 31.2 | 55 |
|  | best | 1278 | 24.8 | 133 | 262,001 | 28.0 | 50.4 | 78 |

The other floors lie close together: 13 to 16 reads in the smallest quality, 14 to 19 in the light one, 27 to 34 in the full one, 44 to 60 in the best one, and 820 to 1180 calls in the smallest one. Their dearest pictures, rooms with much water, have 25, 26, 49 and 80. The tour goes through the same rooms every time, in every quality.

**The limits** are 17 reads in the smallest quality, 26 in the light one and 85 in the full one, in the mean of every floor. In the title and on the way into a new adventure they are 14, 26 and 85, for every single picture, and there are never more than twice as many corners as in the forest. `test_view_frame` fails above the limits of reads. The most expensive place is the forest in the storm.

**Weak chips.** Arithmetic holds them up, not reads. Mesa's own driver for Mali chips says how many steps our shaders take there, and it does so without such a chip (`../bin/mali`). A step is a multiplication and an addition at once. In the smallest quality a picture of 640x480 takes this many million of them, the mean of all rooms of a floor and the most in one of them:

| | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | title | flight |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a single pixel for one of the game | 89 | 71 | 69 | 75 | 75 | 87 | 79 | 72 | 93 | 96 | 77 | 108 | 95 | 71 | 132 | 125 |
| at most | 96 | 78 | 77 | 102 | 85 | 111 | 123 | 87 | 118 | 117 | 121 | 134 | 119 | 73 | 152 | 170 |
| two in a row | 216 | 164 | 152 | 171 | 156 | 208 | 185 | 169 | 211 | 229 | 173 | 262 | 220 | 146 | 196 | 214 |
| at most | 256 | 183 | 179 | 247 | 184 | 275 | 338 | 212 | 289 | 299 | 295 | 314 | 281 | 149 | 223 | 313 |

Two cores of a Mali-G31 at 650 MHz do 173 million for each of 30 pictures a second at best, and about 130 with what the driver, the memory and waiting take from that. So with a single pixel such a chip draws 30 pictures a second in nearly every room, and 40 to 60 in the ones that have light. With two pixels it would be 15 to 30. The game itself keeps its pace, and so does what moves by itself in the view. While a door shows two rooms a picture takes hardly more than in one of them, 65 to 95 million in the mean of a floor's doors, because both share the screen. *Not measured:* a real Mali.

A weak chip is better off with this view in the smallest quality than with the flat one: that is the game's own picture with the game's own shaders, whose lamps ask for up to 695 million steps in a dark room.

**The processor** works 0.2 to 0.3 ms on a flat picture, 0.5 to 0.6 on one in the smallest quality, 0.5 to 0.8 in the light one and 0.5 to 0.9 in the two others. The forest takes most, and the title 0.6, 0.8 and 1.4. That is in rooms that are ready, on one core of a new laptop, which is ten to fifteen times as fast as a Cortex-A35. Skins that are there take 0.03 ms of it. What painting them takes is in *Skins*.

What keeps it cheap:

- Nothing is drawn twice except shadows and mirrored pictures, and only where something can be seen of them.
- The small canvases of the flat pictures, of light, water and shadows have the same size on every screen.
- What needs many steps is worked out at corners, like the wind, and the mist at the edges in the smallest quality. What needs reads is behind an `if` on what a place is: puddles only on bare ground in the rain, water only near a shore.
- What grows is a picture in the two lighter qualities. Every leaf by itself would be 700,000 corners in the forest instead of 48,000.
- Meshes of rooms and rain are sent once, and drawn with few calls. Plants and other scenery have a shader each and stand behind each other row by row. Every second row begins with the other kind, which halves the changes between the two.
- What lies past an edge of a view is not sent (`Graphics::is_beside`). The game draws all layers once more for the view that only has the panels beside the playfield, and in the village that was a third of all calls of the flat picture.
- Nothing is read back in the middle of a picture. `Graphics::read_sent` gives what the last picture has left on a canvas, before that is painted over.

On an Intel Arc B390 a picture takes 0.4 to 0.6 ms in the lighter qualities, 0.7 in the full one and 0.9 in the best one. In the forest, where every leaf is drawn by itself, those two take 1.5 and 1.9.

## Tests

- `test_view_cells`, `test_view_relief`, `test_view_props`, `test_view_plants`: what tiles mean, walls, scenery and what grows, without a window and without the game.
- `test_view_shapes`, `test_view_hangings`, `test_view_figures`: turned and forged bodies, what hangs on walls, light on a figure and its place on the page.
- `test_view_meadow`, `test_view_rampart`, `test_view_rills`, `test_view_prints`: where grass grows and lies, the castle's outer wall, threads of water and footprints.
- `test_view_hangings`, `test_view_stones`, `test_view_rooms`, `test_view_feet`: what hangs on walls and the stones they are made of, on every place of some small rooms and in rooms as the game lays them, and that none of it stands where Link can walk. The stage command `keep` writes the shape of the room that one is in, and with a folder of these in `KEPT` the last two go through all of them.
- `test_view_skins`: lines go away and holes stay, every stone has its tone, structures go on past their edges, outlines are clean, and what must be read stays clear.
- `test_view_shown_tiles`: what lies on a face gets a skin, and what gives only its colour to a stone or a body gets none.
- `test_view_light`, `test_view_quality`, `test_view_steady_time`: lamps, moods, the choice of quality, the size of the scene, how long a picture takes when the chip is awake.
- `test_view_shade`: what stands still in the light, beside rays that go through every point of it one by one. Shadows are as long as the sun says, below a crown there is light, all furniture has one and a soft dark around its feet, and the edge of a room is in the light.
- `test_view_owners REFERENCE FOLDER [FLOOR …]` goes through every room of the game and through its great fights, or through the rooms of these floors, and lets one of each kind of thing appear in the village. Whatever stands has a shadow and is darkest at its foot, whatever is in the air has its mark, and nothing on a floor is dark without something in the way of the light. With `TELL=1` it lists all kinds and all that it finds.
- `test_view_tones`: in the tone of an area what is lighter stays lighter, colours that tell things apart still do, and some things keep their own.
- `test_view_dark_rooms`: nothing in a dark room is darker than in the flat view, a lamp has no ring around it, it is warm on every floor, and further out is the hue of the area.
- `test_view_distant`: what lies around the rooms is below them, keeps to its cells and is the same every time.
- `test_view_rows`: the rows in which scenery is drawn (`rows.h`) are all of a stretch, without a gap, and always have an end, for a camera on any fraction of a pixel. It stands on one only between two rooms, so a test in one room does not see such mistakes.
- `test_view_windows`, `test_view_sunlight`: windows of all rooms and fires of all houses (see *Light between walls*), and the way of the light from the glass to the floor.
- `test_view_night`: clouds and lightning. No stroke more than the game has, none longer, and nothing that jumps.
- `test_view_place`: the title's place. The land is level in the rooms, the forest goes on to every edge of every screen, nothing hides the torches and the cracked place in the wall, and rain lands on all of it.
- `test_view_arcade`: the games on the screens keep their own rules, something always happens there, each shows its name now and then, the steps on the stage come on the beat, and no two pictures lie over each other on the canvas. The light of each screen has the colour of what runs there, it is where the body of the machine has its glass, and it falls on who stands before it and on nobody else.
- `test_view_wind`, `test_view_rain`: the gusts, and that every splash and every ring has its drop, at its place and in its step.
- `test_view_particles`: what flies through a room stays between its walls and comes to rest on the floor, what is hard sinks in water, and what tells something finds room when there is none.
- `tests/signs.py PROGRAM PACK ORIGINAL`: whoever burns, is frozen or is beaten is seen in a pitch-dark room like in the flat view, each of twelve at once, and also who flies.
- `test_view_stage`: what a moment may ask of the picture, the camera that comes near, the way through a hole in a wall, the castle in the puddles.
- `test_draw_recordings`, `test_draw_tiles`: what the view needs of `draw/`. The second one compares pictures and needs the game.
- `test_view_shaders [REFERENCE]`: whether every shader works in every quality, also with the least that a graphics processor may offer, and also those that paint what everything is.
- `native_shaders.py`: every variable of a shader has a value where it is declared. One without a value is 0 on most chips and anything on others: black specks on some floors.
- `test_view_frame REFERENCE FOLDER [FLOOR] [WIDTH HEIGHT] [shaders] [software]` runs the recorded game through ten rooms, or shows today's title if FLOOR is `title`, and counts what the view asks of OpenGL. It fails if a target is entered twice, if a picture takes more than it should, or if something is left behind when the view is switched off. `shaders` shows every target and shader. The last number is the time that the graphics processor needs for a picture, so with `software` it says nothing.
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

With a single pixel for one of the game, at 640x480 and 720x480 beside two of them and the flat picture: thirteen rooms of nine floors, bright and dark, with their enemies, three bosses, the village, its pub and its arcade, the title, the flight and the first room, and in motion walking, a stroke of the sword and three doors. Whoever is recognised with two is recognised with one. Slanted edges of walls have steps, and the smallest things on furniture lose a little.

And on the last day before the first beta: one room of every floor, a save room and the first minutes at 1280 x 960, in the flat view and in the smallest, the light and the full quality beside each other, in colour and in grey. The shapes and the tone are the same in all of them, and whoever is seen in the flat picture is seen in each.

## Known and left

- Thin blue lines beside the green floors of the Water Temple count as water, a little.
- In the dark cave of the village the water beside the bridge has a lighter strip.
- What stands right behind tall furniture is partly hidden. The player shines through.
- A shot that is still deep in a wall's mouth is only seen when it comes out.
- What lies on a table has no dark edge there. In the two lighter qualities nobody who moves throws a shadow away from a lamp, and in none of them one on a wall.
- On the weakest handhelds, those with a Mali-G31, a few places stay a little below 30 pictures a second even with a single pixel for one of the game: two on the village's paths and one room of floor 11 take up to 136 million steps, and the forest behind the title 152 to 170. That is worked out from what a compiler says: nobody has seen the view on a real Mali.
