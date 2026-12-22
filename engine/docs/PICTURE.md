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
- An effect layer (kind 6, or `layer_set_fx`) changes what was drawn so far in the view: what lies on the surface goes through the effect's shader back onto it. `tools/gamefile.py GAME json` shows the definitions under `filters`: names, types and defaults of the settings. `convertValueToTimeModulated` settings are multiplied by the time in seconds. `fx_create`, `fx_set_parameter` and `layer_set_fx` do the same from scripts.
- Tile maps: a tile is its number in the low 19 bits, mirrored with bit 28, flipped with bit 29, turned by a quarter with bit 30. Tile 0 is empty. The tile set's pictures stand in its texture with a border of 2 pixels around every tile, `tile_ids` gives for each tile the picture in each frame of the animation, which moves on every `frame_length_us`.
- Sprites on a layer (kind 3) and background layers play their own pictures.
- A sequence draws its tracks from the last to the first. A track's `position`, `scale`, `rotation`, `origin`, `blend_multiply` and `image_speed` change along the keys, in straight lines for interpolation 1. A key with `length` shows its picture for that long. Check the order and the maths with `screens/title*` and `screens/death*`.

## State

Colour, alpha, font, alignment, blending, filter, shader, world matrix and surface target stay as set until something changes them, across events and objects. The view sets projection, port and world matrix anew.

- `draw_set_alpha` keeps 256 steps: `floor(alpha * 255) / 255`. `draw_set_halign` and `draw_set_valign` outside 0 to 2 become 0. *Measured.*
- Normal blending is source alpha and one minus source alpha for all four channels. `bm_add`, `bm_max`, `bm_subtract`, `gpu_set_blendmode_ext` and `_ext_sepalpha` follow the manual and `pictures/blend`.
- `surface_set_target` sets a projection of the surface's size. `surface_reset_target` brings back the one before, with its view.
- Textures are not filtered unless `gpu_set_texfilter(true)` is set.

## Sprites, text, shapes

- A sprite's picture is stored without its empty border (TPAG: place on the page, size, and where that part lies in the full picture). Everything is worked out for the full picture.
- An active nine-slice (`nine_slice.enabled`) also applies to `draw_sprite_ext`, `draw_self` and scaled instances, not only to the stretched functions. The modes for left, top, right, bottom, middle are 0 stretch, 1 repeat, 2 mirror, 3 blank repeat, 4 hide.
- `image_index` cut to a whole number picks the picture, modulo the number of pictures.
- Fonts from a file carry an offset, an advance and kerning for every character. Sprite fonts (`font_add_sprite`, `_ext`) take their characters from a sprite's pictures: `prop` uses each picture's own width, `sep` adds to it.
- `draw_text_ext` breaks lines at spaces so that they fit into `w`, with `sep` between lines (-1 for the font's own).
- Shapes: `draw_rectangle` covers `x1..x2` and `y1..y2` with both ends. Circles have 24 corners unless `draw_set_circle_precision` changes it. The recordings show which pixels lines and outlines cover.

## Shaders

SHDR holds eleven shaders as GLSL ES 1.00, complete with GameMaker's header. The names the engine must fill: `gm_Matrices[5]` (view, projection, world, world × view, world × view × projection), `gm_BaseTexture`, `gm_AlphaTestEnabled`, `gm_AlphaRefValue`, `gm_PS_FogEnabled`, `gm_FogColour`, `gm_VS_FogEnabled`, `gm_LightingEnabled` and the lights (all off). Vertices are `in_Position` (3), `in_Colour` (4 bytes), `in_TextureCoord` (2).

Effect shaders also use names such as `gm_pSurfaceDimensions`, `gm_pSurfaceTexelSize`, `gm_pCamera…`, `gm_pTimer`, `gm_pMousePos`. Read the shader texts for what they need.

The browser's WebGL only accepts loops with constant limits and index expressions of the loop's counter. Precision: the file's shaders ask for `highp` where the hardware has it.

## Speed

The game was slow on handhelds. The lighting shader (`shd_PixelRender`) runs a loop over up to 48 lights for every pixel of every layer, and the script calls set about 20 uniforms for each. So:

- Do not send a uniform, texture, blend mode or matrix again that has not changed. Compare before ending a batch.
- One vertex buffer for each frame, filled from the start. No allocation while drawing.
- A tile layer keeps its vertices and only builds again what a script has changed, in blocks of a few hundred tiles. Blocks outside the view are not drawn.
- Texture pages are small here: all 81 pages have 20 MB as RGBA. Sprites of the same frame should share pages. The loader may pack the pages into fewer large ones, up to 2048 x 2048.

Look for the weakest target: a handheld with a Mali-G31 and 4 cores of 1.3 GHz (Cortex-A35), 640 x 480.

## HD-2D

The engine will also offer a view that shows the rooms as a tilted model with depth, light and blur. Its own code draws with OpenGL directly into a surface. The drawing layer must be able to hand over its OpenGL state and take it back (`suspend`, `resume`), and a tile layer must be able to leave its drawing to that code.
