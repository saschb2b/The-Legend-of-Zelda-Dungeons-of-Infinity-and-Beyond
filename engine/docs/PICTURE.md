# The picture

What the drawing functions put on the screen. GameMaker's manual says what each function takes. The recorded pictures of the same calls in GameMaker's own player (`pictures/*`) say which pixels come out, and whole screens of the game (`screens/*`) say how it all fits together.

## From the room to the display

The game draws in this order. The numbers are those of the Draw events in OBJT.

1. Pre-Draw (76), onto the window
2. For every visible view, onto `application_surface` (1600 x 900 in this game): the view's camera and port, Draw Begin (72), then the layers from the highest depth to the lowest with everything on them (backgrounds, tile maps, sprites, sequences, instances with Draw, 0), Draw End (73)
3. Post-Draw (77), onto the window. The game draws its final picture here: it switches GameMaker's own copy off with `application_surface_draw_enable(false)`
4. `application_surface` onto the window, if switched on
5. Draw GUI Begin (74), Draw GUI (64), Draw GUI End (75), in the coordinates that `display_set_gui_maximise` set

An invisible instance gets no Draw event. An object without a Draw event draws itself like `draw_self()`. Drawing happens once for every step while the program keeps up. A step that has to catch up may leave it out, but `--shots` and tests always draw.

- A view shows its camera's part of the room in its port. The rooms have two visible views in the dungeon: view 0 shows 400 x 225 in the whole surface, view 1 the playfield of 256 x 224 at 288,0 four times as large.
- The surface is cleared before the first view with the room's background colour (`Background` layers without a sprite fill the view with their colour).
- Rooms have no old style backgrounds or tiles.
- A layer can have scripts that run before and after it is drawn (`layer_script_begin`, `layer_script_end`). The game sets its lighting shader for tile layers there. They run with `event_type` and `event_number` of Draw, and also for layers that are empty.
- An effect layer (kind 6, or `layer_set_fx`) changes what was drawn so far in the view: what lies on the surface goes through the effect's shader back onto it. `tools/gamefile.py GAME json` shows the definitions under `filters`: names, types and defaults of the settings. `convertValueToTimeModulated` settings are multiplied by the time in seconds. `fx_create`, `fx_set_parameter` and `layer_set_fx` do the same from scripts. The room lists a setting with several numbers once for each of them.
- Tile maps: a tile is its number in the low 19 bits, mirrored with bit 28, flipped with bit 29, turned by a quarter with bit 30. Mirroring and flipping come first, then the quarter turn clockwise, as the game's own `DrawTileBlock` shows. Tile 0 is empty. The tile set's pictures stand in its texture with a border of 2 pixels around every tile, `tile_ids` gives for each tile the picture in each frame of the animation, which moves on every `frame_length_us`.
- Sprites on a layer (kind 3) and background layers play their own pictures.
- A sequence draws its tracks from the last to the first. A track's `position`, `scale`, `rotation`, `origin`, `blend_multiply` and `image_speed` change along the keys, in straight lines for interpolation 1. A key with `length` shows its picture for that long. Check the order and the maths with `screens/title*` and `screens/death*`.

## State

Colour, alpha, font, alignment, blending, filter, shader, world matrix and surface target stay as set until something changes them, across events and objects. The view sets projection, port and world matrix anew.

- `draw_set_alpha` keeps 256 steps: `floor(alpha * 255) / 255`. `draw_set_halign` and `draw_set_valign` outside 0 to 2 become 0. *Measured.*
- Normal blending is source alpha and one minus source alpha for all four channels.
- `surface_set_target` sets a projection of the surface's size. `surface_reset_target` brings back the one before, with its view.
- Textures are not filtered unless `gpu_set_texfilter(true)` is set.

## Sprites, text, shapes

Everything in this section is *measured* with `pictures/*`, unless it says otherwise. `test_draw_pictures` draws them again and compares every pixel.

**Colour and alpha.** Colours are 0xBBGGRR. Alpha becomes `floor(alpha * 255)`. `draw_sprite`, `_part` and `_stretched` use the alpha that is set, the `_ext` forms only their own. The colour that is set never colours a sprite. *Assumed:* the functions for surfaces do the same.

**Corners.** Every picture is two triangles, 0 1 2 and 2 3 0, clockwise from the top left. A corner that lies `x, y` from the origin comes to `X + y sin a + x cos a`, `Y + y cos a - x sin a`, added up in this order. The angle is `degrees * 0.0174532925` in 32 bits. The player ran on ARM, where a product and a sum are rounded together (`single::fused`). Such last bits matter where the middle of a pixel lies exactly on an edge or between two pixels of a texture, for example at 45 degrees or at half positions.

**Sprites.**
- A picture is stored without its empty border (TPAG: place on the page, size, and where that part lies in the full picture). Everything is worked out for the full picture. Parts are cut to what the picture has.
- `image_index` cut to a whole number picks the picture, modulo the number of pictures. `-1` is the picture of the calling instance.
- An active nine-slice (`nine_slice.enabled`) counts in every function, also without scaling. The borders keep their size. The left and the top one come first. If the room is too small for both, the right and the bottom one begin behind them and are cut. The modes for left, top, right, bottom, middle are 0 stretch, 1 repeat, 2 mirror, 3 blank repeat, 4 hide, but the game only uses 0 and 1. Repeating begins at the left or top with the full size, the last one is cut. A negative scale mirrors the whole.
- Sprites made of surfaces keep the pixels as they are, all four channels.

**Surfaces** are drawn like sprites with the origin 0, 0. But a part is not cut to the surface: beyond the edge the last pixels go on. `surface_copy` and `_part` copy all four channels without blending.

**Shapes.**
- A filled rectangle is the quad from `x1, y1` to `x2 + 1, y2 + 1`. It is not sorted, so with `x2 < x1` it gets narrower.
- Lines are OpenGL's lines of width 1 between the given places, moved by about 0.01 pixels to the right and down. They cover the smaller end but not the larger one. They stay one pixel wide in every view. A line without length draws nothing.
- The outline of a rectangle is four such lines and one more pixel on every corner, which shows with alpha: corners are covered 3 times at the top left, twice at the top right and bottom left, once at the bottom right. The outlines of the other shapes are plain lines from corner to corner.
- Circles and ellipses have 24 corners, the first at angle 0, unless `draw_set_circle_precision` changes it. An ellipse lies between its two corners without the `+ 1` of rectangles. Triangles have their corners where the script says.

**Text.**
- Fonts of the file carry an offset, an advance and kerning for every character. Kerning moves the picture and what follows, but `string_width` does not count it.
- Letters of file fonts are drawn with one more pixel around them than the file says. That shows with scaling and at half positions.
- Sprite fonts take their characters from a sprite's pictures. With `prop` a letter is as wide as its picture without the empty border, and is drawn from there. Otherwise all are as wide as the sprite. `sep` adds to it. A space only moves on, even if the sprite has a picture for it. A space without a picture is as wide as the sprite.
- The height of a line is that of the highest letter. An empty text has width and height 0.
- Lines break at the last space with which they still fit into `w`. That space disappears. `sep` is the way from line to line, -1 the font's own. Both count before scaling.
- Centring cuts halves: `x - floor(width / 2)`, `y - lines * floor(height / 2)`. *Assumed* for another `sep`: `floor(height / 2) + (lines - 1) * floor(sep / 2)`.
- For characters that a file font lacks it shows the box (9647). Sprite fonts leave them out.

**Blending.** `bm_add` is source alpha and one, `bm_max` source alpha and one minus source colour, `bm_subtract` zero and one minus source colour, each for all four channels.

**Matrices.** `matrix_build` turns around y, x and z, then scales, then moves. A product adds up its four parts from the last to the first.

## Shaders

SHDR holds eleven shaders as GLSL ES 1.00, complete with GameMaker's header. The names the engine must fill: `gm_Matrices[5]` (view, projection, world, world × view, world × view × projection), `gm_BaseTexture`, `gm_AlphaTestEnabled`, `gm_AlphaRefValue`, `gm_PS_FogEnabled`, `gm_FogColour`, `gm_VS_FogEnabled`, `gm_LightingEnabled` and the lights (all off). Vertices are `in_Position` (3), `in_Colour` (4 bytes), `in_TextureCoord` (2).

Effect shaders take their corners as they are, from -1 to 1. They also use `gm_pSurfaceDimensions` and `gm_pSurfaceTexelSize` (of the picture that they change), `gm_pCamOffset`, `gm_pTime` and `gm_pPreMultiplyAlpha` (0 for whole views), and for a setting that is a texture a second name with `TexelSize` behind it. *Assumed:* the camera's offset counts in pixels of the surface.

The engine changes the texts in two places (`draw/shader.cpp`). The browser's WebGL only accepts loops with constant limits, which the one for palettes in `shd_PixelRender` does not have. And nine of the eleven ask for `mediump`, which is too coarse for places in a large surface on handhelds that have such numbers. They get `highp` where the hardware has it.

## Speed

The game was slow on handhelds. The lighting shader (`shd_PixelRender`) runs a loop over up to 48 lights for every pixel of every layer, and the script calls set about 20 uniforms for each. So:

- Do not send a uniform, texture, blend mode or matrix again that has not changed. Compare before ending a batch.
- One vertex buffer for each frame, filled from the start. No allocation while drawing.
- A tile layer keeps the vertices around each view on the graphics processor. It only builds them again when the view has moved out of them, when a script has changed a tile there or when an animated tile moves on.
- Texture pages are small here: all 81 pages have 20 MB as RGBA. At the start the engine puts them together on one sheet of 2048 x 2048, only the tiles and the noise of a filter keep pages of their own. So a dungeon with 14 tile layers and 200 objects that each set the lighting shader takes about 90 calls of OpenGL (`test_draw_speed`).
- The largest part of the work is left to the graphics processor: `shd_PixelRender` works out the light for every pixel of every layer, also for transparent ones.

Look for the weakest target: a handheld with a Mali-G31 and 4 cores of 1.3 GHz (Cortex-A35), 640 x 480.

## HD-2D

The engine will also offer a view that shows the rooms as a tilted model with depth, light and blur. Its own code draws with OpenGL directly into a surface. The drawing layer must be able to hand over its OpenGL state and take it back (`suspend`, `resume`), and a tile layer must be able to leave its drawing to that code.
