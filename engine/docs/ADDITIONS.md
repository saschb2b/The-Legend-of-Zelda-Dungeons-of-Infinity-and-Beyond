# What our version adds

The pictures, sounds, rooms and fonts come from the original game, which the player's device downloads. What our version adds or changes is small, 1.3 MB. It lies readable in `game/` and goes with the program as one file. The scripts are not part of it, see [COMPILER.md](COMPILER.md).

`game/additions.txt` lists everything. `tools/additions.py` checks it, also against the original, and packs it with its files into a ZIP: `additions.txt` first, pictures and sounds stored as they are, shader texts deflated. The program reads this file after the original game file and changes the structs of `data/game.h`. From then on nobody has to know what came from where.

## The format

An entry begins at the start of a line with its kind and name. Its settings stand below, moved in, with spaces between the words. `#` begins a comment. If the original has an entry of this kind and name, the settings change it. Otherwise it is new and gets the next number behind the original's, in the order of the file. New entries belong at the end of their kind, because numbers may stand in saved games.

```
sprite sNovaWallmaster          a new sprite needs size, origin, box and a picture
  size 24 23                    width and height in pixels
  origin 12 22                  x and y
  box 1 1 14 14                 left, top, right, bottom, the last two are inside. It collides as this box
  speed 15                      pictures a second, 30 if left out
  slices 0 2 0 5  0 0 0 0 1     nine-slice: widths left, top, right, bottom, then the modes left, top, right, bottom, middle
  picture 0 pictures/a.png      its first picture. An existing number is replaced, the next one is added
  picture 1 pictures/b.png over sItem_Gem 1
  picture 2 copy sHUD_Candle 0

sound Music_ClawMachine
  file sounds/Music_ClawMachine.ogg
  volume 0.7                    1 if left out

shader shd_CRT
  vertex shaders/shd_CRT.vsh
  fragment shaders/shd_CRT.fsh

object oNovaCandle
  sprite sNovaCandle            none if left out
  parent oItem                  none if left out
  depth 0                       also: persistent, solid, invisible

room Room_Menu
  height 300                    or width
  view 0 0 -38 400 300 1600 1200    number, x, y, width, height, width and height of its port

file touch/controls.png         the program itself reads this one: the buttons on touch screens
```

- `over SPRITE N`: the picture was drawn after one of the original. Where the file is empty (alpha 0), the original's pixel shows. A pixel with alpha 1 makes the place empty.
- `copy SPRITE N`: the same picture as in the original.
- An object's events are the scripts that carry its name, like `gml_Object_oNovaCandle_Create_0`. Everything not named stays as GameMaker's defaults: visible, depth 0, not persistent, not solid, collides with its sprite.
- Sounds belong to group 0.

## Shaders

The texts are written as in GameMaker's editor. The engine puts this in front, so a text does not declare it itself:

- vertex: `uniform mat4 gm_Matrices[5]` and the names `MATRIX_VIEW` 0, `MATRIX_PROJECTION` 1, `MATRIX_WORLD` 2, `MATRIX_WORLD_VIEW` 3, `MATRIX_WORLD_VIEW_PROJECTION` 4
- fragment: `precision highp float` where the hardware has it, else `mediump`, and `uniform sampler2D gm_BaseTexture`

They have to follow WebGL 1: loops with fixed limits, `break` is allowed, a global value may only be made of constants. Alpha test, fog and GameMaker's lights are not there, no script of the game uses them.

`shd_PixelRender` is the game's light shader, made faster: empty pixels end at once and lamps that are off are left out. It draws the same pixels as the original (400 random pictures and settings, largest difference 1 of 255). `shd_CRT` is written anew, because the game's text contains a part under the GPL. `shd_NovaCRT` is Timothy Lottes' shader, which is in the public domain. The button pictures are Kenney's, CC0 (`game/buttons/LICENSE.txt`).
