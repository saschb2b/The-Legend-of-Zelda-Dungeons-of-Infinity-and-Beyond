# What our version adds

The pictures and sounds come from the original game, which the player's device downloads from PortMaster. The build reads the [room templates](../../game/base/rooms/README.md) and floor plans from `game/base/` and packs them with the additions. The scripts are not part of it, see [COMPILER.md](COMPILER.md). Neither are the corrections of the room templates and dungeon plans, they are a script, `game/scripts/NovaData.gml`, and so is [the one room that is ours](#rooms-of-our-own).

`game/additions.txt` lists the additions, what the author changed and added after 1.1.6, which he allowed us to use, then what is ours. `tools/additions.py` checks it, also against the original, and packs it with its files into a ZIP: `additions.txt` first, pictures and sounds stored as they are, shader texts and models deflated. Beside them lie the [languages](TEXT.md) of `game/text`, one file for each. The program reads this file after [the base tables](../../game/base/README.md) and changes the structs of `data/game.h`. From then on nobody has to know what came from where.

## Where the pictures and sounds come from

Run `python3 tools/beyond.py assets` from the root, even before the first build. It reads the base tables and the release additions. It counts every named sprite, sound, font and tileset once. Masks, loose media such as models and setup pictures, and the source pages for other alphabets have their own rows. It cannot see what the renderer draws from code or tell which room uses a picture.

- `python3 tools/beyond.py assets rain` finds a name or file. The numbers are frames or tiles, starting at zero. A volume or speed change leaves the media alone. A picture may be ours while its collision mask still comes from the download.
- `python3 tools/beyond.py assets --csv > assets.csv` writes one row for each source still in use by each asset. When a sprite borrows frames, the `original` column gives their source sprite and frame numbers in playback order. Startup still reads the original sheets and checks the sound banks.
- `python3 tools/beyond.py assets --origin unknown` lists the work still to investigate. The credits name many artists without saying which files each made.

Record a finding in [asset-origins.txt](../../tools/asset-origins.txt). Write the origin, the path to the evidence and the exact paths of the files it covers. For an original slot use `base/sprite/NAME` or `base/sound/NAME`. A new file replacing that slot starts as unknown. Review the evidence when redrawing a file in place. Button pictures get their licence by matching the checksums in their manifest.

Use `beyond` for our own work, `licensed` for others' work with documented permission, `zelda-derived` for adaptations and `nintendo` only with evidence for the specific original. Leave the line out when in doubt. The summary counts an asset with several origins as `mixed`. The source of a file alone cannot establish authorship.

## The format

An entry begins at the start of a line with its kind and name. Its settings stand below, moved in, with spaces between the words. `#` begins a comment. If the original has an entry of this kind and name, the settings change it. Otherwise it is new and gets the next number behind the original's, in the order of the file. New entries belong at the end of their kind, because numbers may stand in saved games.

```
sprite sSwordSpinSpark          a new sprite needs size, origin, box and a picture
  size 16 16                    width and height in pixels
  origin 8 8                    x and y
  box 0 0 15 15                 left, top, right, bottom, the last two are inside. It collides as this box
  speed 20                      pictures a second, 30 if left out
  slices 0 2 0 5  0 0 0 0 1     nine-slice: widths left, top, right, bottom, then the modes left, top, right, bottom, middle
  picture 0 pictures/a.png      its first picture. An existing number is replaced, the next one is added
  pictures 4 pictures/b.png     all of its pictures at once: in rows from left to right, as many as fit into a row
  apart                         this file stays a texture of its own, for a shader that reads around in it

tileset Tileset
  tiles 321 322 477 478 pictures/c.png    these tiles are replaced, in the file they lie in rows from left to right

sound Sound_SwordSpin
  file sounds/Sound_SwordSpin.wav    Ogg Vorbis or WAV. Only a new sound needs one
  volume 0.7                    1 if left out
  group audiogroup_SFX          audiogroup_default if left out

shader shd_CRT
  vertex shaders/shd_CRT.vsh
  fragment shaders/shd_CRT.fsh

object oSwordSpinSpark
  sprite sSwordSpinSpark        none if left out
  parent oEffects               none if left out
  depth 0                       also: persistent, solid, invisible

room Room_Menu
  height 300                    or width
  view 0 0 -38 400 300 1600 1200    number, x, y, width, height, width and height of its port

file touch/controls.png         comes along as it is. Scripts read it like a file of the game, for example with sprite_add,
                                buffer_load and file_exists. The program reads this one itself: the buttons on touch screens
file models/lanmola/tortoise.glb      and these, too: figures that are carved (VIEW.md, "Carved")
```

- What comes piece by piece and is not whole yet stands in `game/later.txt`, in the same form. No release has it, only the copy that `tools/stage.py` makes for tests and pictures. Scripts ask with `file_exists` whether it is there. It is switched on by moving its lines into `additions.txt`.
- An object's events are the scripts in `game/objects/NAME/`. They take the place of all events the object has in the original. An object without such a folder keeps the original's, that is how the Input library stays.
- Everything not named stays as GameMaker's defaults: visible, depth 0, not persistent, not solid, collides with its sprite.
- A picture with a size of its own has to come with all pictures of its sprite.
- Fonts made of sprites (`font_add_sprite_ext`) measure how wide the visible part of a picture is. The pictures of the original are cut to it, for those from here the program has to look.

## Reusing original frames

When a picture already exists in PortMaster, refer to it in `additions.txt`. The loader resolves every `original` line against the sprites as they were before any additions. For example, the new prisoner at index 11 moves the old drawing to index 12.

```
sprite sPrisoner12
  original sPrisoner11 0

sprite sHUD_Lamp
  original sHUD_Candle 0 1
  original sHUD_Lamp 0

sprite sItem_Lamp
  picture 0 pictures/sItem_Lamp_0.png
  original sItem_Lamp 0
```

With any `original` line the sprite starts with an empty list of pictures. Each line appends the named frames in order, starting at frame zero in the source. A number may occur more than once. A single `picture` still replaces a frame or adds the next one. Leave out `pictures` and `apart`. The full size must match, including transparent borders. The sprite keeps its own origin, speed and collision settings.

The packer checks names, frame numbers and sizes against the [base sprites](../../game/base/sprites.txt) or the game file supplied with `--original`. At startup the program reads each source sheet once for these additions. It restores the transparent margins that the original trimmed. The menu shader samples those edges, and stretching a cropped picture can round to a different pixel.

## In the program

`add_additions` (`data/additions.h`) puts a pack into a `Game` right after `load_game` has read the original. Both together are one `Game`: numbers, names and lists as if they came from one file. The texts that were put together live in it (`made`), and the bytes of the pack too if nobody else keeps them (`pack`).

- With the SDL flat renderer, the loader measures the borders on one decoded sheet at a time. It keeps the original PNG and the frames’ rectangles. The renderer can discard the pixels and recover an identical sheet with `read_page`. Tile patches stay on their original page.
- With OpenGL every new picture gets a texture page of its own size. `draw/` puts all pages together on its one large texture, so a new sprite between two old ones costs no drawing call. Together with those of the original they take 1785 of its 2048 rows today. Only a file of a sprite with `apart` stays as it is, like the 86 pictures of buttons, for which a second one would be needed.
- New pictures keep their empty border, as in the recorded game. The game shows its buttons so small that pixels of the screen lie exactly between two pixels of the picture. There rounding decides, and it only decides the same with the same corners. Cut to the visible part the buttons even lost their last row and column. Text leaves the border out, `TextureItem::empty_left` and the others say how wide it is.
- Replaced tiles are painted over the old ones on the page of their tile set (`Texture::patches`, `read_page` gives the result). A tile map is drawn as before, with one call.
- A new sound lies in the pack, whatever its `group` is. That only says which volume it follows. `Sound::file_group` says which file holds the sound: 0 for the game file and the pack.
- A sprite of the original that gets another `size` or `box` loses its masks and collides as that box.
- A `file` is there for every function that reads files (`Files::set_added`). One of the same name in the save folder goes first, one in the game folder does not.
- `view` changes the numbers of a view. Whether it is in use stays as it is in the original.
- Every line is checked again, also against the game: kinds, names, numbers, missing files, wrong pictures. A mistake ends the start with one line like `beyond.pack cannot be used: additions.txt:148: …`.
- It takes 2 to 4 ms on a PC. Unpacking the pictures is most of it. Making the textures takes as long as before.

## Rooms of our own

A room is the author's unless `NovaData_OwnRooms` (`game/scripts/NovaData.gml`) lists it: floor, number, name, and the room that has the door to it. Today that is one, the arcade of the village, 6:7, with its door in 6:1. Its plan is `game/scripts/NovaArcadeHall.gml`. Everything else stays, also the dice: with the same seed every other room has the same tiles, things, doors and answers. Only the room with the door may have something of ours, before that door: the sign of the arcade.

`tests/own_rooms.py` plays with our rooms and with the author's and compares all others. To build another room anew:

1. Add its line to `NovaData_OwnRooms`, and change its template and plan in `NovaData_Rooms` and `NovaData_Plans`, each behind `NovaData_IsOwn(name)`, so that the test can leave it out.
2. Keep the order and the number of the things in the author's list, because the dice follow it. What is new gets no line in that list: a script makes it when the author's things stand (`NovaArcade_Furnish`), and nothing there may ask `random`.
3. What one can buy, win and hear there stays, and so do the door and what the map shows. Two attractions of the arcade are ours, the tower with a bell and the cucco to ride. What they cost and give are the three numbers at the top of `NovaArcadeFair.gml`, and neither throws the dice.
4. Add its door and its things to `PLACES` in `tests/walks.py`, which walks to all of them.

## Games for one to four

A game that friends can join at any time is a child of `oNovaPlay`. The first lines of [NovaPlay.gml](../../game/scripts/NovaPlay.gml) say how to add one. It looks after each player from the press that brings him in until he can walk again, even if his controller goes or the party leaves the room. The game itself keeps its own rules and decides where everybody stands. Only those at the same game share its close view.

## The table of ice

In the arcade hall (6:7), face the table between the lamps and take a pole. Push with the stick or drag anywhere away from the buttons. The first side to light five lamps wins. Leave with Back. There is no stake or prize.

- `NovaIce.gml` moves the blocks and the disc in four parts of each step. A moving block reflects the part of the disc's speed along the line between their centres. At the wood the block gives way so the disc can slip along the rail. The speed limit of 1.25 pixels per step leaves time to answer over a slow connection.
- `NovaPlay` looks after joining, leaving and returning to the room. When one or three people play, the boy who usually walks behind the table takes the spare pole. Losing a controller or leaving mid-game changes the sides as little as possible and keeps both scores.
- `tests/ice.py` plays through to five with one to four people, leaves from both ends, disconnects a controller and changes rooms and floors during play.

### The case and the ice

Two broad feet support a rectangular case of deep blue lacquer. Four brass shoes cap its corners. A cream rail runs round the opening, broken in the middle of either short side for a goal. There are five glass lights at each end of the far rail. The twelve bulbs on the front are warm, above a band of diagonal blue and white stripes.

The orange carp lies below the bubbles. Scratches and the track of the disc pass over it. The white at the edge is frost. Only the eye moves, following the passers-by or the disc during a game.

## Cucco Hop

At the foot of the stage in the arcade (6:7), choose *Play*. Each of the nine plates is a place of the stick, with the middle for letting go. A tap stays on its plate until the next tap or a push of the stick. The girl dances with one and steps aside for two. With three or four, whoever has waited comes on at the turn of the tune. Whoever has had enough can leave at any time.

The clock of the floor runs all the time. [NovaDance.gml](../../game/scripts/NovaDance.gml) takes four beats of each 32 for changing places, then asks where each hero is going at step 18 of every 24. A hop takes eight steps. The western steps turn left for right every other round and both turn up for down every two rounds. What they win together is a second note and feathers, with a cluck after four, running lights after eight and a shower for getting the last eight right. Nothing is saved. [dance.py](../tests/dance.py) plays it with the test player `auto dance [ROUNDS] [MISSES]`.

## Pool in the pub

The table in the back of the pub (6:19) is the author's furniture. Whoever stands before it can play, alone or with up to three friends, at any time and for nothing (`game/scripts/NovaPool.gml`):

- **The rules.** Everybody has three balls in his colour. Whoever has sunk his own and then the golden one has won. Whoever sinks one of his goes on, the next one puts a white ball that has fallen back where he likes, and a golden one that falls too early comes back. Somebody who takes a cue later gets his balls when the next turn begins, and those of somebody who goes home are taken away. Alone one plays for as few strokes as possible. The best round stands beside the scores of the machines (`NovaScores_Read`), on the device of whoever has played it.
- **One verb.** The stick turns the cue, holding the button draws it back, letting go strikes. A finger or the mouse does all of it in one go and pulls back from the ball. No dice are thrown: how hard and which way lies in the hand.
- **The balls** (`NovaPoolBalls.gml`) slide first and roll soon, meet, and come off the cushions with plain numbers alone, so [two devices](ONLINE.md) see the same (`tests/native_numbers.py`).
- **The heroes** (`NovaPoolHeroes.gml`) walk around the table on a track, out of the way of whoever plays, and hold their cues. Nobody strikes before he stands behind his.
- **What one sees** without the HD-2D view is `NovaPoolLook.gml`: the table five times as large over the darker room. `tools/pool_paint.py` paints it, and `tools/pool_sounds.py` makes the sounds. The other view goes [down to the table](VIEW.md#the-arcade-of-the-village).

`tests/pool.py` plays it. Nothing of it costs or gives anything. Keep it so: what one could win there is a question of balance.

## Shaders

The texts are written as in GameMaker's editor. The engine puts this in front, so a text does not declare it itself:

- vertex: `uniform mat4 gm_Matrices[5]` and the names `MATRIX_VIEW` 0, `MATRIX_PROJECTION` 1, `MATRIX_WORLD` 2, `MATRIX_WORLD_VIEW` 3, `MATRIX_WORLD_VIEW_PROJECTION` 4
- fragment: `precision highp float` where the hardware has it, else `mediump`, and `uniform sampler2D gm_BaseTexture`

They have to follow WebGL 1: loops with fixed limits, `break` is allowed, a global value may only be made of constants. Alpha test, fog and GameMaker's lights are not there, no script of the game uses them.

`shd_PixelRender` is the game's light shader, made faster: empty pixels end at once and lamps that are off are left out. It draws the same pixels as the original (400 random pictures and settings, largest difference 1 of 255). `shd_CRT` is written anew, because the game's text contains a part under the GPL. `shd_NovaCRT` is Timothy Lottes' shader, which is in the public domain. The button pictures are Kenney's, CC0 (`game/buttons/LICENSE.txt`).
