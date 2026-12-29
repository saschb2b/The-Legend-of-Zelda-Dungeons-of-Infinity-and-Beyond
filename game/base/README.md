# The original tables

Rooms, objects and sizes by Justin Bohemier, from version 1.1.6, with his permission.

These tables describe the game before [our additions](../../engine/docs/ADDITIONS.md).
The build packs them with the [room templates](rooms) and [floor plans](plans).
The program takes the scripts from the compiled game. The two PortMaster
packages supply the same sheets, masks, sounds and controller lists.

[The media reader](../../engine/data/media.cpp) lists the byte positions in
each package. Sheet sizes stop after the last PNG chunk. The checksums here
cover exactly the bytes the game uses. A different script or extra picture
in the download has no effect on the game.

## Following an entry

In [objects.txt](objects.txt), find `oTitle`. In [rooms.txt](rooms.txt), search for
`oTitle` again. The line `instance 100000 oTitle 120 16 …` puts it at (120, 16).
The line `instances 100000` puts that instance on the layer above the line.

In [sprites.txt](sprites.txt), `sArcade_Pitfall` has one frame, 274. Look for
`rect 274` in [rectangles.txt](rectangles.txt). Its drawing occupies 22 by 40
pixels on sheet 17. It starts one pixel from the left in the 24 by 40 sprite.

## Reading the rows

Order gives each entry its number, starting at zero. Scripts and saves use these
numbers. Keep the order in [names.json](../names.json). A dash alone means no
text or script. A line ends at `#`. Flags use 0 for off and 1 for on.

| File | Fields in order |
| --- | --- |
| [settings](settings.txt) | Game and window settings, room order and last instance number. Shader and filter names keep their slots |
| [rectangles](rectangles.txt) | Sheet number, byte length through PNG IEND and SHA-256. A rectangle gives its number, sheet, source and target (x, y, width, height each), then full width and height |
| [sprites](sprites.txt) | Size, origin, inclusive box (left, top, right, bottom), speed and unit (0 per second, 1 per step). Flags give transparency, smoothing, preload, box mode and separate masks. Slices follow additions with enabled last. Frame rows join in order. Masks give count and SHA-256 of their combined bytes |
| [tilesets](tilesets.txt) | Rectangle and sprite, tile size, borders, columns and tile count. Timing gives frame count and microseconds per frame. A tile repeats its own number unless an animate row gives its frames |
| [fonts](fonts.txt) | Face, size, bold, italic. Character range. Rectangle and scale. Ascender offset, ascender, spread and line height. Glyph rows give character, x, y, width, height, advance and offset. Kern rows give the preceding character and adjustment |
| [sounds](sounds.txt) | Group names, then checksums for group zero. File name, type, flags and effects. Group and index in it, volume, pitch and duration |
| [objects](objects.txt) | Optional sprite, parent, invisible and persistent. Objects start managed, visible, at depth zero, with no solid flag, physics or separate mask sprite. Events give kind, number and script name |
| [paths](paths.txt) | Smooth, closed, precision. Each point gives x, y and speed in percent |
| [sequences](sequences.txt) | Playback mode, speed, unit and length. Tracks give kind, name, name number, traits and creation flag. A key gives time, length, stretch and disabled, then channel and value pairs. Each track ends with `end` |

### Rooms and layers

- Room flags give the flag word, persistent, background colour and draw background.
- A view starts as in additions. After the port size come enabled, port x and y, borders, speeds and object to follow.
- Instances give ID, object name, x, y, creation code, scales, image speed and index, colour, angle and code before creation.
- Layers give name, ID, kind, depth, position, speeds, visibility, effect enabled and effect name. Properties give kind, name and value.
- Kind 1 has a background with visibility, foreground, sprite, tiling on each axis, stretch, colour, first frame, speed and unit. Kind 2 lists instance IDs. Kind 3 lists sprites with name, number, position, scales, colour, speed, unit, frame and angle. Kind 4 has a grid with tileset, columns, rows and initial tile. Kind 6 carries an effect.

## Checking against 1.1.6

From the repository root, with the original game file and a pack that matches the
compiled scripts, run the following. Choose a new folder for the first command.
It refuses any other game file. The second command checks the committed tables
with the C++ reader before and after additions and with compiled scripts when present.

```sh
python3 -I engine/tools/base.py GAME_FILE build/original-tables
build/test_data_game base GAME_FILE game/base PACK
```

The test takes script data, shader bodies, filter definitions, masks, sheet bytes
and recordings from the supplied original. Only names, measurements, settings,
references and checksums belong here.
