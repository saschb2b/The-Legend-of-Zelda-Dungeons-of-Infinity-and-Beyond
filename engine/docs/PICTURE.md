# The picture

What the drawing functions put on the screen. GameMaker's manual says what each function takes. The recorded pictures of the same calls in GameMaker's own player (`pictures/*`) say which pixels come out, and whole screens of the game (`screens/*`) say how it all fits together.

## From the room to the display

The game draws in this order (`world/picture.h`). The numbers are those of the Draw events in OBJT.

1. The window gets black, then Pre-Draw (76), onto the window
2. For every visible view, onto `application_surface` (1600 x 900 in this game): the view's camera and port, Draw Begin (72), then the layers from the highest depth to the lowest with everything on them (backgrounds, tile maps, sprites, sequences, instances with Draw, 0), Draw End (73)
3. Post-Draw (77), onto the window. Only `oInit` has it, and leaves the first room there
4. `application_surface` onto the window, as large as possible without changing its shape, if switched on. The dungeon switches it off with `application_surface_draw_enable(false)`
5. Draw GUI Begin (74), Draw GUI (64), Draw GUI End (75), onto the window. In the dungeon and the menu the game draws its final picture here

An invisible instance gets no Draw event. An object without a Draw event draws itself like `draw_self()`. Drawing happens once for every step while the program keeps up. A step that has to catch up may leave it out, but `--shots` and tests always draw. When the room changes in one of these events, it does so after all instances had theirs, and the rest of the frame is left out. A step in which the room has changed is not drawn at all.

- The GUI is as large as `application_surface` and lies where that lies in the window. `display_set_gui_maximise(xscale, yscale, x, y)` lays it over the whole window, with so many pixels for one of its units, 1 without arguments. A scale of -1 takes that back.
- A view shows its camera's part of the room in its port. The rooms have two visible views in the dungeon: view 0 shows 400 x 225 in the whole surface, view 1 the playfield of 256 x 224 at 288,0 four times as large.
- The surface is cleared before the first view with the room's background colour (`Background` layers without a sprite fill the view with their colour).
- Rooms have no old style backgrounds or tiles.
- A layer can have scripts that run before and after it is drawn (`layer_script_begin`, `layer_script_end`). The game sets its lighting shader for tile layers there. They run with `event_type` and `event_number` of Draw, once in every view, and also for layers that are empty. The manual has them run around every drawing event of a layer. The scripts of this game ask for Draw themselves, so the engine only runs them there.
- An effect layer (kind 6, or `layer_set_fx`) changes what was drawn so far in the view: what lies on the surface goes through the effect's shader back onto it. `tools/gamefile.py GAME json` shows the definitions under `filters`: names, types and defaults of the settings. `convertValueToTimeModulated` settings are multiplied by the time in seconds since the first picture of the room. `fx_create`, `fx_set_parameter` and `layer_set_fx` do the same from scripts. The room lists a setting with several numbers once for each of them.
- Tile maps: a tile is its number in the low 19 bits, mirrored with bit 28, flipped with bit 29, turned by a quarter with bit 30. Mirroring and flipping come first, then the quarter turn clockwise, as the game's own `DrawTileBlock` shows. Tile 0 is empty. The tile set's pictures stand in its texture with a border of 2 pixels around every tile, `tile_ids` gives for each tile the picture in each frame of the animation, which moves on every `frame_length_us` and begins with the first picture of the room. Animation frames wrap into `[0, frames)` for any timestamp, and `TileSet::find` rejects out-of-range frames (`test_draw_tile_frames`). *Measured* with `screens/field` and the floors.
- Sprites on a layer (kind 3) and background layers play their own pictures.
- A sequence that a script has made is drawn after the instances of its layer. Its tracks are drawn from the last to the first. A key shows its picture while `time <= now < time + length`. `position`, `scale`, `rotation`, `origin` and `blend_multiply` (each of its four bytes) go in straight lines from key to key for interpolation 1. Which picture of the sprite is seen: the sum of `image_speed` since the key began, times the sprite's speed divided by the sequence's. All of it *measured* with `screens/title` and `screens/death`. When a sequence moves on is in [WORLD.md](WORLD.md#paths-curves-sequences).

## State

Colour, alpha, font, alignment, blending, filter, shader, world matrix and surface target stay as set until something changes them, across events and objects. The view sets projection, port and world matrix anew.

- `draw_set_alpha` keeps 256 steps: `floor(alpha * 255) / 255`, worked out in 32 bits. So a fading title at 0.39999999999999963, which is what steps of 0.05 make of 0.4, has 102 of them and not 101. `draw_set_halign` and `draw_set_valign` outside 0 to 2 become 0. *Measured.*
- Normal blending is source alpha and one minus source alpha for all four channels.
- `surface_set_target` sets a projection of the surface's size. `surface_reset_target` brings back the one before, with its view.
- Textures are not filtered unless `gpu_set_texfilter(true)` is set.

## Sprites, text, shapes

Everything in this section is *measured* with `pictures/*`, unless it says otherwise. `test_draw_pictures` draws them again and compares every pixel.

**Colour and alpha.** Colours are 0xBBGGRR. Alpha becomes `floor(alpha * 255)`. `draw_sprite`, `_part` and `_stretched` use the alpha that is set, the `_ext` forms only their own. The colour that is set never colours a sprite. *Assumed:* the functions for surfaces do the same.

**Corners.** Every picture is two triangles, 0 1 2 and 2 3 0, clockwise from the top left. Only the pieces of a nine-slice are 3 0 1 and 1 2 3. A corner that lies `x, y` from the origin comes to `X + y sin a + x cos a`, `Y + y cos a - x sin a`, added up in this order. The angle is `degrees * 0.0174532925` in 32 bits. The player ran on ARM, where a product and a sum are rounded together (`single::fused`). Such last bits matter where the middle of a pixel lies exactly on an edge or between two pixels of a texture, for example at 45 degrees or at half positions.

**Sprites.**
- A picture is stored without its empty border (TPAG: place on the page, size, and where that part lies in the full picture). Only those of [our additions](ADDITIONS.md#in-the-program) keep it. Everything is worked out for the full picture. Parts are cut to what the picture has.
- `image_index` cut to a whole number picks the picture, modulo the number of pictures. `-1` is the picture of the calling instance.
- An active nine-slice (`nine_slice.enabled`) counts in every function, also without scaling. The borders keep their size. The left and the top one come first. If the room is too small for both, the right and the bottom one begin behind them and are cut. The modes for left, top, right, bottom, middle are 0 stretch, 1 repeat, 2 mirror, 3 blank repeat, 4 hide, but the game only uses 0 and 1. Repeating begins at the left or top with the full size, the last one is cut. A negative scale mirrors the whole.
- Sprites made of surfaces keep the pixels as they are, all four channels.

**Surfaces** are drawn like sprites with the origin 0, 0. But a part is not cut to the surface: beyond the edge the last pixels go on. `surface_copy` and `_part` copy all four channels without blending.

**Shapes.**
- A filled rectangle is the quad from `x1, y1` to `x2 + 1, y2 + 1`. It is not sorted, so with `x2 < x1` it gets narrower.
- Lines, filled triangles and the outlines of rectangles and triangles are moved to the right and down by 0.01 in the units of the view, not of the screen. The pictures allow 0.0084 to 0.013. Filled rectangles, circles and ellipses are not moved, nor are the outlines of circles and ellipses.
- Lines are OpenGL's lines of width 1 between those places. They cover the smaller end but not the larger one. They stay one pixel wide in every view. A line without length draws nothing.
- The outline of a rectangle is four such lines and one more pixel on every corner, which shows with alpha: corners are covered 3 times at the top left, twice at the top right and bottom left, once at the bottom right. The outlines of the other shapes are plain lines from corner to corner.
- Circles and ellipses have 24 corners, the first at angle 0, unless `draw_set_circle_precision` changes it. An ellipse lies between its two corners without the `+ 1` of rectangles. Triangles have their corners where the script says.

**Text.**
- Fonts of the file carry an offset, an advance and kerning for every character. Kerning moves the picture and what follows, but `string_width` does not count it.
- Letters of file fonts are drawn with one more pixel around them than the file says. That shows with scaling and at half positions.
- Sprite fonts take their characters from a sprite's pictures. With `prop` a letter is as wide as its picture without the empty border, and is drawn from there. Otherwise all are as wide as the sprite. `sep` adds to it. A space only moves on, even if the sprite has a picture for it. A space without a picture is as wide as the sprite.
- The height of a line is that of the highest letter. An empty text has width and height 0.
- Lines break at the last space with which they still fit into `w`. That space disappears. `sep` is the way from line to line, -1 the font's own. Both count before scaling.
- Centring cuts halves in natural size: `x - floor(width / 2)`, `y - lines * floor(height / 2)`. *Assumed* for another `sep`: `floor(height / 2) + (lines - 1) * floor(sep / 2)`. A text with a scale is moved by exact halves (`screens/setup`, `screens/options-controls`). *Assumed:* the same for one that is only turned.
- With a scale every letter begins where the one before ended: its advance times the scale is added to the place in the room and rounded to 32 bits there. Adding up first and scaling then gives other pixels.
- For characters that a file font lacks it shows the box (9647). Sprite fonts leave them out.

**Blending.** `bm_add` is source alpha and one, `bm_max` source alpha and one minus source colour, `bm_subtract` zero and one minus source colour, each for all four channels.

**Matrices.** `matrix_build` turns around y, x and z, then scales, then moves. A product adds up its four parts from the last to the first.

## Shaders

SHDR holds eleven shaders as GLSL ES 1.00, complete with GameMaker's header. The names the engine must fill: `gm_Matrices[5]` (view, projection, world, world × view, world × view × projection), `gm_BaseTexture`, `gm_AlphaTestEnabled`, `gm_AlphaRefValue`, `gm_PS_FogEnabled`, `gm_FogColour`, `gm_VS_FogEnabled`, `gm_LightingEnabled` and the lights (all off). Vertices are `in_Position` (3), `in_Colour` (4 bytes), `in_TextureCoord` (2). `Shader::list_uniforms` sorts active uniforms by name before assigning uniform indices and sampler stages, so different graphics drivers give every shader the same handles (`test_draw_shader_order`).

Effect shaders take their corners as they are, from -1 to 1. They also use `gm_pSurfaceDimensions` and `gm_pSurfaceTexelSize` (of the picture that they change), `gm_pCamOffset`, `gm_pTime` and `gm_pPreMultiplyAlpha` (0 for whole views), and for a setting that is a texture a second name with `TexelSize` behind it. The offset is the view's place in the room, in units of the room and not in pixels. *Measured* with the water of the title. On a PC 0.2 % of its pixels differ from the recording: the filter looks up a noise picture between its pixels, and there Mesa cuts the result to 8 bits on an ARM processor and rounds it on a PC. On an ARM processor every pixel is equal.

Three of the ten in the original are replaced by [ours](ADDITIONS.md#shaders). The engine changes the others in one place (`draw/shader.cpp`): they ask for `mediump`, which is too coarse for places in a large surface on handhelds that have such numbers. They get `highp` where the hardware has it. The browser's WebGL takes only loops with constant limits. The original's `shd_PixelRender` has one without, so it does not run there, and neither do the recorded test copies.

All shaders are written in GLSL ES 1.00, those of the game, of the additions and of the engine. A normal OpenGL takes that if it has `GL_ARB_ES2_compatibility`. One that has not, as on macOS, gets every text in GLSL 1.20 from the same place: without precisions, and with the derivatives, which always exist there. So a shader may use nothing that only one of the two languages has.

No shader says how fine the colours are that it gets from a texture, so the driver may choose 16 bits a number. Mesa does that on a PC, and in dark rooms, where the lighting shader multiplies them, one pixel in fifty is darker by one step. In the recordings they have 32 bits. Pictures that are compared with them therefore ask for 32 (`OpenGL::fine_colours`). For players the choice stays with the driver, because it is faster and nobody sees it.

**A number of 16 bits ends at 65504.** What is larger is endless, and the sine of that is no number. `gl_FragCoord` is one of those whatever a shader asks for, and so is the sum of it and constants. So it goes into a variable first, which has the precision of the shader: `vec2 at = gl_FragCoord.xy;`. AMD's chips and most phones count like that, Intel's chips with 32 bits. Mesa's own renderer does it on every PC (`LIBGL_ALWAYS_SOFTWARE=1`), so whoever writes a shader that counts with places can see it there, in a picture as large as a display.

**What all corners of a face have in common is not quite the same at its pixels.** A 2 at each of them may arrive as 1.9999999, on some pixels and not on others. `mod(kind, 2.0) < 0.5` is wrong there, and one sees bright dots or thin lines. So whoever sends a whole number asks halfway between two of them: `mod(kind + 0.5, 2.0) < 1.0`. Only 0 stays 0. Just as open is what OpenGL gives for the root of a number below 0, `pow` of one, `normalize` of nothing or a `smoothstep` between two ends that are the same: one chip shows nothing of it, the next one dots. `test_view_sums` looks for both.

## A lost context

Phones and browsers may take the OpenGL context away with everything that is in it, mostly while the game lies in the background, and give a new one later. Android's SDL says so with `SDL_RENDER_DEVICE_RESET`, a browser with `webglcontextlost` and `webglcontextrestored`. All three end up in `Window::context()`, and `App::waits_for_context` does the rest: from the loss to the first picture in the new context no step of the game runs and its sound is silent.

Every context has to give its own texture size limit before the engine can make any pictures. Nobody keeps a list of what has to be made again. `Graphics` makes everything that lies on the graphics chip, so it brings everything back, and **all numbers stay as they are**. (`Screen` and `TouchPicture` have a few things of their own and simply begin anew.) Where a context can be lost, `Graphics` keeps a copy of every pixel and every corner that it is given (`keep_copies`). A texture, a mesh or a program is made again when somebody draws with it: so a room that nobody sees costs nothing then, and the first picture has only what it needs. On other systems there are no copies.

What was *painted* on the graphics chip has no such copy:

- **Canvases** of the engine are there again with nothing on them. Who keeps something there for more than one picture asks `is_blank` before he uses it. That is the question that he asks at the beginning anyway, so there is nothing else to think of. If somebody forgets it, `log.txt` says "something is drawn with a surface of 512 x 512 that has lost its picture with the context".
- **Surfaces of scripts** are gone, and `surface_exists` says so, as in GameMaker. A script that keeps one asks that every time.
- **Sprites that scripts have made of surfaces** come back as they were, because nobody makes them twice (`Fate::kSaved`). Their pictures are read when the program leaves the display, and one of them every half second if there is a new one, for a loss that nobody has announced. Reusing or resizing a surface discards the old copy.
- **The pages of the game file** are read from the file again. A copy of them would be 20 MB.

The shaders of the last pictures are translated before the game goes on, all others on the side as at the start. Rooms that wait may take half of the memory that they have elsewhere, because there are two of everything.

`--lose N` does all of this on a PC, `tools/lost.py` compares the pictures after it with those of a game that has lost nothing, and `test_draw_lost` tries each kind of thing by itself.

**The new context can also be of the other kind**, an ordinary OpenGL after an OpenGL ES: on Windows [HDR needs that](HDR.md#windows). Then `OpenGL::load` asks everything anew, and the translated programs that are kept for the next start begin again, because neither kind can take those of the other. `BEYOND_OPENGL=changes python3 engine/tools/lost.py` tries the whole game with it on Linux.

### A context for HDR

When the player switches [HDR](HDR.md) on for the first time, or the window comes to a display that has it, the program asks for a new context itself (`app/new_context.cpp`). Then it is not only the same again. The view has other shaders for light that is brighter than white, and a driver that has never seen them needs some seconds for them (14 on a Radeon RX 7900 XTX with Windows, 5 to 13 on a notebook with an Intel Arc B390). So `Play::change_light` leaves those for ordinary light out, `Play::prepare_again` makes the others in portions of 25 ms, and `Play::draw_aside` sends the first picture in portions as well, to a canvas that nobody sees, because some drivers end their work on a shader only there.

The player sees the window of the question that follows ("Keep HDR?") with "Preparing HDR" in it, and after 0.7 seconds the light that waits before the title, with a line that grows. So where the driver knows the shaders nobody sees the light, and the question comes in a window that is already there. Where the game has come to a display with HDR by itself the same window only says that it gets ready, and nobody is asked. No step of the game runs meanwhile. The window answers between any two portions, and `log.txt` says how long it did not at most. That is as long as the driver needs for its slowest shader, or for the pages of the title's landscape, which come in one piece.

`BEYOND_OPENGL=hdr` goes this way on Linux: OpenGL ES at first, and an ordinary one when HDR is wanted. `tests/first_hdr.py` does it by the clock.

## Speed

The game was slow on handhelds. The lighting shader (`shd_PixelRender`) adds up the lights in use, up to 48, for every pixel of every layer, and the script calls set about 20 uniforms for each. So:

- Do not send a uniform, texture, blend mode or matrix again that has not changed. Compare before ending a batch.
- One driver mixes up the uniforms of a shader (`OpenGL::mixes_uniforms`). On an AYN Thor Max (Adreno 740, Android 13) the floor took on the colour in which an enemy flashes when it is hit, and kept it (issue #52), though nobody had ever switched that on in its shader: the scripts' `Color_Tint` is told to every shader that has it, and `Color_Status` was 0 there from the beginning. The shader does not read the fourth number of `Color_Tint`. If the driver puts `Color_Status` in its place, whoever tells the colour switches it on, and a PC with such a made-up driver shows the player's pictures; we had no such device to look at it. So with the Adreno chips of the seven hundreds nothing is drawn with a shader that has switches: each setting of its `uniform bool` is a shader of its own with `true` or `false` in the text (`switches.cpp`), translated early like all others. The first drawing with a shader in a picture tells it everything anew, and after a vector or a matrix all that is smaller is told once more. The pixels are the same to the last bit, even if each vector spoils all that is smaller (`test_draw_shaders`). `BEYOND_CHIP="Adreno (TM) 740"` in the environment takes any chip for one of those, for tests and pictures.
- One vertex buffer for each frame, filled from the start. No allocation while drawing.
- The quads of a net have their knots in common, but each comes with four corners of its own. `Graphics::add_mesh` finds those that are the same to the last bit (`shared_corners`) and sends each of them once, so a chip works them out once: a tree of the title's forest has 54 corners in the smallest quality instead of 160. Nothing changes in the picture. Leaves and blades of grass have nothing in common and stay as they are.
- A tile layer keeps the vertices around each view on the graphics processor. It only builds them again when the view has moved out of them, when a script has changed a tile there or when an animated tile moves on.
- Sprites, letters and tile layers that lie past an edge of the view are not sent (`Graphics::is_beside`). In view 0 that is nearly everything.
- Texture pages are small here: all 81 pages have 20 MB as RGBA. At the start the engine puts them together on one sheet of 2048 x 2048, only the tiles and the noise of a filter keep pages of their own. So a dungeon with 14 tile layers and 200 objects that each set the lighting shader takes about 90 calls of OpenGL (`test_draw_speed`).

Look for the weakest target: a handheld with a Mali-G31 and 4 cores of 1.3 GHz (Cortex-A35), 640 x 480.

**What a picture of a dungeon room takes.** `test_library_frame` goes through 10 rooms of a floor and measures 300 pictures. On the 13 floors:

- 95 to 147 calls of OpenGL for a picture on average, 12 to 25 of them draw. The most were 197.
- 0.11 to 0.25 ms of processor time on a PC, without the graphics driver's drawing, and 0.08 to 0.16 ms for the step before it. A Cortex-A35 takes about 15 times as long, so 2 to 4 ms and 1 to 2 ms of the 16.7 that there are.
- About 80 % of the picture's processor time are the game's scripts: the Draw events, and with 30 % the scripts of the layers, which set up the lighting shader anew for each. Collecting and sending everything to OpenGL takes 9 %. Putting instances in order of their depth does not show up at all.
- The lighting shader runs for 2.2 to 2.6 million pixels: the playfield has 1024 x 896 of them, and each is worked out 2.7 times. Only 1 % are transparent. View 0 hardly adds to that: it only has the panels for status and map beside the playfield. The two copies that the game makes of the finished picture come on top.
- With Mesa's software renderer a picture of a bright room takes 40 ms of all cores together at best, a dark one with nothing but Link's light 75, one with 8 lights more 136. So light costs more than everything else.

**What could be saved on a Mali-G31.** The scripts and OpenGL's calls leave it enough time, its pixels are what it lacks. Nothing of this is written for the flat picture, and nothing was measured on such a device. The first two do not give exactly the same pixels, so the owner has to decide.

- Draw the playfield half as large. All art has blocks of 4 x 4 pixels, and the display has 640 x 480. A surface that calls itself 1600 x 900 and has 800 x 450 pixels inside leaves a quarter of the work (`Graphics::set_detail` can do that now). Things between two units would move in steps of half a unit. The HD-2D view draws the layers with one pixel for each block, a sixteenth of the work. Its smallest quality needs less than the flat picture on a display of 640 x 480.
- Work out the light once for a picture and not for every layer: it only depends on the place in the room, and all layers have the same lights. A small surface of 256 x 224 could hold it, and the shader would look it up. A dark room would then cost about as much as a bright one.
- Compile the lighting shader once more for the state in which light, palette and tint are all off, which most layers of bright rooms have. The pixels are exactly the same. The software renderer gains 13 %.

## HD-2D

Unless the player chooses the flat picture, the rooms are raised models under a tilted camera, lit by their lamps. [VIEW.md](VIEW.md) says how `view/` does that. Everything on this page stays as it is with it: the game's scripts run as often and in the same order, and menus, status and messages are drawn as always. It joins in at one place, `Picture::other`:

- `begin` is asked for every view. With `true` the others are called, too: `before` and `after` around each visible layer, `element` right before every single thing on it (instance, tile map, background, sprite, sequence), when the shader and the layer's scripts are set, `end` after the last layer. With `false`, or without anybody there, a layer costs one comparison.
- If `element` says `true`, the picture does not draw that thing. An instance's Draw event may change something in the game, so it has to run all the same: `draw_element` does it for the one who has taken it.
- `Graphics` can *record* what such an event draws, and draw it later, somewhere else and as often as needed (`begin_recording`, `draw_recording`). A recording remembers the commands with all uniforms, textures and matrices. It can be drawn with another shader, with a second version of its own shader (`add_variant`), or as plain shapes for shadows (`draw_shapes`). It is gone with the picture that it was made in: whoever ends a picture calls `end_picture`, and nobody has to remember more. A `Recording` that somebody still has then is empty, and a build with the sanitizers names him. As long as one was kept, every picture would send the vertices of all pictures before it again.
- `Graphics` can also keep the rest of a picture from one moment on and draw it once more over other rooms (`keep_rest`, `end_rest`, `draw_rest`), for the pictures [between two steps](VIEW.md#between-two-steps) of a fast display. Several pictures beside each other in one window have one such rest each, and what lies over all of them has its own. What lies between `tie` and `untie` goes with a place in the rooms and can be moved by whole pixels then.
- What a window shows around the game's picture comes from the view as well. The game's surfaces stay as large as they are, and a script of ours asks for it with `NovaHD_DrawAround` before it draws the game's picture over its middle. On a phone with buttons the picture has only a part of the window, and `Picture::whole` tells the view how large all of it is. `NovaHD_GoBeyond` lets a script draw there for a moment (`Picture::view_gui`).
- A surface can have more or fewer pixels than its size says (`set_detail`). So the game goes on with its 1600 x 900 units while the view fills the window's pixels.
