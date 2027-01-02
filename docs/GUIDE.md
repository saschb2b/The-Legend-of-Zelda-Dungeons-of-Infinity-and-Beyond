# The guide

What a task needs, by key. `python3 tools/guide.py` lists the keys, `python3 tools/guide.py stage cost` shows these sections, `python3 tools/guide.py find pot shadow` searches all documents. How the game should look is in [DIRECTION.md](DIRECTION.md), whose keys the same tool knows.

Times and costs were measured on 23 December 2026, on a PC with 16 cores.

## Start: from nothing to a picture, and from a wish to what one reads

`python3 tools/beyond.py shot village --at 6:2` is all that a fresh clone needs. It fetches the original game from PortMaster once (46 MB, checked), builds the engine (some minutes the first time, then seconds) and leaves `build/scenes/village/sheet.png`. If a program is missing on this PC, it says which.

`tools/beyond.py` is the one door to all tools of the game. Without a word it lists its commands, `COMMAND --help` explains one. As the MCP server `beyond` it has `shot`, `gallery` and `world`, which answer with the picture.

A wish can need several rows of this table. The skills `look`, `bodies`, `engine`, `parts`, `release`, `pr-description` and `review-pr` are files in `.claude/skills/`, for agents that do not load them by themselves.

| The wish is about | Keys | Then |
| --- | --- | --- |
| Whatever one sees | Always `picture` `real` `world` `judge` `stage`, and its topic: `materials` `light` `water` `plants` `weather` `figures` `effects` `dungeons` `ground` `floors` `village` `moments` | The section of that topic in [VIEW.md](../engine/docs/VIEW.md) |
| - hearts, messages, hints, menus, map | the same with `interface` `discovery` `decisions` | [INTERFACE.md](../engine/docs/INTERFACE.md), [MENUS.md](../engine/docs/MENUS.md) |
| - something solid: another one, a better one, one that is there twice | the same with `bodies` `materials` | The skill `bodies` and [BODIES.md](../engine/docs/BODIES.md) |
| - the title, the logo | the same with `title` | |
| Rules, items, enemies, shops, saves | `scripts` `discovery` `decisions` | Rules, balance and controls: ask first |
| A word, a sentence, another language | `words` `discovery` | [TEXT.md](../engine/docs/TEXT.md) |
| A mistake: a crash, a wrong step, a script error | `mistakes` `engine` | |
| A function of GameMaker | `functions` | [LIBRARY.md](../engine/docs/LIBRARY.md) |
| Sound, input, files, updates, speed | `engine` | [SYSTEM.md](../engine/docs/SYSTEM.md) |
| Up to four heroes on one couch or online | `scripts` `engine` | [PARTY.md](../engine/docs/PARTY.md), [ONLINE.md](../engine/docs/ONLINE.md) |
| A phone, a handheld, the browser | `platforms` | For phones [SYSTEM.md, Touch screens](../engine/docs/SYSTEM.md#touch-screens) |
| Bringing finished work to `main` | `checks` `pull` | The skill `pr-description` |
| The pull request of somebody else | `checks` | The skill `review-pr` |
| Several agents at once, each piece a pull request | `checks` `pull` | The skill `parts` |
| A release | `release` | The skill `release` |

**Checkouts.** Several agents work in checkouts of their own (`git worktree add`). All of a clone share `.build/shared` of the main one: the original game, the compiler's cache, older programs to compare with, and the places for heavy work. On one PC run builds for five sixteenths of the processors at the same time, games for five eighths, and one emulator of a phone. Everybody else stands in line. A checkout has one turn at a time: its second command waits behind the first one of all others, so put scenes that belong together into one. One turn is one build with its tests, or games for a quarter of an hour. The tools do that by themselves, and a long check keeps its places for some minutes. So start nothing heavy beside them: `tools/beyond.py run COMMAND …` is for what has no command of its own, `run --build` for a long build, `run --phone` for the emulator. With `LIMIT=SECONDS` above 900 it stands in the line for what is long. What a command in a place starts runs in the same one. `FIRST=1` before a command finds some places more. It is only for what everybody waits for. Everything that a checkout makes is in its `build/`, which git ignores. `clean` says what of older work can go.

## Stage: any moment of the game as a picture or a film

A scene begins with a new adventure and presses buttons by itself, without a window. On a floor everything stands from step 200 on, so commands and buttons come after it, and the first picture at 260. The forest before the castle is there at once: leave `--at` out. 60 steps are a second.

```sh
python3 tools/beyond.py shot room --at 5:3                             # floor 5, room 3
python3 tools/beyond.py shot room --at 5:3 --quality 0                 # the flat view. 1 smallest, 2 light, 3 full, 4 best
python3 tools/beyond.py shot room --at 5:3 --before                    # beside the program before the changes of this checkout. --base COMMIT: beside that one
python3 tools/beyond.py shot boss --at 7:boss --do "1 safe" --shots 300,420
python3 tools/beyond.py shot walls --at 1:4 --do "204 clear" --do "205 dress a b light"
python3 tools/beyond.py shot doors --at 1:4 --do "204 clear" --do "205 doors 2"
python3 tools/beyond.py shot item --at 1:4 --do "205 give Hookshot" --do "206 equip Hookshot" --input 230:2:236 --shots 240,250
python3 tools/beyond.py shot hearts --at 1:4 --do "205 give HeartPiece 0 12" --do "206 call HealthAdd 9.5 0" --do "206 give Rupee 0 9999"
python3 tools/beyond.py shot message --at 1:0 --do "215 call MsgBox Hello_there"    # with a 1 behind it: a question
python3 tools/beyond.py shot evening --at 6:1 --do "1 day 12 31"                    # as on that day. Without it as today: snow, fireworks and parcels have their dates
python3 tools/beyond.py shot midnight --raw --do "1 day 1 1 0 3" --shots 700        # and at that time
python3 tools/beyond.py shot title --raw --shots 100,400,700,1000
python3 tools/beyond.py shot menu --raw --do "2 menu" --shots 60
python3 tools/beyond.py shot phone --at 1:4 --size 2400x1080 -- --touch 3
python3 tools/beyond.py film storm 150:450
python3 tools/beyond.py film sword 225:285 --at 1:4 --do "204 clear" --input 230:0:234,255:0:259
python3 tools/beyond.py film bomb 205:420 --at 1:4 --do "204 clear" --do "206 spawn oBomb 40 0"
python3 tools/beyond.py film death 205:505:2 --at 1:4 --do "205 call HealthAdd -20 0"
python3 tools/beyond.py film pots 230:330 --at 1:6 --do "204 clear" --do "205 beside oPot -20 2" --do "210 face right" --input 235:1:241,270:1:276
python3 tools/beyond.py film begin 60:560 --raw --sound --input 130:1:132,180:1:182,230:1:232    # with what is heard
python3 tools/beyond.py film pots --crop 860:300:240:240:2             # a piece of the film that is there, in 24 moments
```

- `shot --help` lists all commands for `--do` and all buttons for `--input` (`DOWN:BUTTON:UP`). A step may have several of them.
- On a phone fingers press: `-- --touch 3 --fingers DOWN:X:Y:UP,…` with pixels of the window. `--input` is a controller, and that makes the buttons on the glass go away. Two sticks and a mouse: `--sticks`, `--mouse` ([SYSTEM.md](../engine/docs/SYSTEM.md)).
- `auto …` lets somebody press the buttons himself: `auto walk 128 60`, `auto door left`, `auto fight`, `auto take oItem_Heart`, `auto play` for a whole floor with everything on it. All orders stand at the top of [NovaBot.gml](../engine/tools/stage/scripts/NovaBot.gml). What he pressed is in the log, so `--input` can play it again.
- `call`, `let`, `set` and `get` reach every function and variable of the scripts, `set oBoss_Lanmola:ID=2 vx 0` one of several. What the stage lacks is added in `engine/tools/stage/Create_0.gml`, which is never part of a release.
- A player has at most 16 hearts and 9999 rupees. `give` goes on beyond that without a word.
- `find oPot 1 2` says in which rooms something stands (`game/names.json` has the names of all objects), `find dark 7` which rooms are of a kind: dark, shop, treasure, hidden.
- Everything is in `build/scenes/NAME`: `sheet.png`, `shot_STEP.png` at full size, `log.txt` with the answers of the commands, `film.mp4`, `strip.png`. What `--before` compares is `build/pairs/NAME.png` or `.mp4` and stays when the scene is played again. *Open the pictures at full size.* A sheet hides what is wrong.
- `gallery 5 8` makes every room of two floors, `--before` with the old one beside each. `world` makes one room of each area on one sheet, `--before` with the old sheet above it, and lists what sticks out of all rooms, the worst first.
- `tell 11` measures everything in the rooms of a floor, and their doors, here and in the flat view, and shows what is harder to see here, or easier. `--before` tells only what has become worse.
- `--kinds` of `shot` and `gallery` lays beside a picture what everything on it is, each kind of thing in one plain colour ([VIEW.md](../engine/docs/VIEW.md#what-belongs-together)).
- `play 9:15` opens the game for a person.

## Bodies: every solid thing of the view on one page

`python3 tools/beyond.py bodies` writes `build/bodies/index.html`, and all of them on one picture, `all.png` beside it. It opens from the disk. Each body is there once, alone and in plain light: a model that turns under the mouse, all sides, its states, the game's drawing of it, the file and the function that build it, its triangles, on which floors it stands and how often, and what a machine finds wrong with it. It has the back there that the game only builds for an eye that goes around it (`engine/view/all_around.h`). The page draws itself with the functions of the game, so it is never out of date. It shows the game's drawings: it stays on this PC and goes into no pull request.

Not there is what only the graphics processor paints: windows, meadows with their mushrooms, water, fire and the screens of the machines. Nor are the trees of the title and the stair between two floors.

```sh
python3 tools/beyond.py bodies throne               # the thrones in a few lines, and all their sides on build/bodies/found.png
python3 tools/beyond.py bodies castle/              # all of an area on one sheet, for whoever cannot turn the page
python3 tools/beyond.py bodies add_ring             # everything that this function has a part in
python3 tools/beyond.py bodies throne --rooms       # also pictures of where it stands, with light: the original, today, the smallest quality
python3 tools/beyond.py bodies weathercock --films  # and two seconds of it as it moves there
python3 tools/beyond.py bodies --base origin/main   # what looks different from there, before and after: build/bodies/changed.html
python3 tools/beyond.py bodies --leaning            # what does not stand upright, the worst first, with pictures from the side
```

- **Look there before you build something.** `all.png` shows at a glance what there is. `Parts` on the page has every function that builds, what its comment says, and all bodies that it has a part in. A part that exists is not made a second time. `Much like another one` there lists the functions that somebody has copied, `The same words in several files` the small helpers that are there again, `Two for the same drawing` those that build what the game draws with the same lines.
- **Beside the original.** `Original and today` at the top of the page puts what the game draws beside what stands there now, if somebody has taken pictures with `--rooms`.
- **From all sides.** At first it stands there `In its order`, as the game draws it for its own camera. Once you turn it, all of it is there, as for an eye that goes around. `From the side` at the top shows whether each stands upright.
- **What a change reaches** is the same list: whoever changes a part looks at all of its bodies, with `--base`.
- **A new body** is on the page by itself if one of the view's tables has it (`pieces.h`, `forms.h`, `village_models.h` …). What has no table gets a few lines in `engine/catalogue/`. It needs a name in `engine/catalogue/names.cpp`: where one meets it and what it is, like `castle/blue-throne`. A name never changes, because notes and pull requests use it.
- **Notes of your own** stand beside a body if they are in `build/bodies-notes/notes.json`: `{"castle/door": {"today": "good", "around": "weak", "notes": ["it has no back"]}}`. `today` is what one sees in the game, `around` how it looks from all sides, each `good`, `weak` or `wrong`.
- **How clean its form is:** `Mesh` below the model shows every edge and each fault in its colour, `Far level` what Low and Medium have. Beside it are the numbers with their limits ([BODIES.md](../engine/docs/BODIES.md)). `Most to spare first` says where work helps most. Who builds one takes the skill `bodies`.
- **Two small tests** go through all of them. `catalogue_bodies` fails if one has no name, hovers over its ground, reaches out over its drawing, has a pattern drawn out to stripes, or if one sees into it from any side. `catalogue_meshes` fails if its form gets a fault that it had not. What was so before is in `engine/tests/known_bodies.h` and `known_meshes.h`, which only get shorter: `beyond.py bodies --mended` takes off what you have repaired. If a merge meets a conflict there, take either file and call it again. `build/test_catalogue_meshes tell throne` prints the numbers.

The first time it builds a program of its own. Where each body stands it reads from all rooms of four adventures, half an hour once for all checkouts. After that a change takes a minute, and without one a question takes seconds. `--count` reads them again.

## Places: which floor and room has what

`--at FLOOR:ROOM` counts the rooms of the dungeon with `--seed 6`, which all tools take if nothing else is said. Other seeds have other rooms, only the village is always the same. The names and characters of the floors are in the key `floors`.

| What | Where |
| --- | --- |
| Start, boss, stairs down | `--at N:start`, `--at N:exit`, and `--at N:boss` on the floors 3, 7, 11 and 13 |
| Rooms to save in | Before the floors 4, 6, 8, 10 and 12: `--at s4` |
| Village outdoors | 6:0 to 6:4, large and scrolling. 6:5 a sandy corner |
| Shops, houses, pub, arcade | 6:11 to 6:14, 6:8, 6:9 and 6:16 to 6:18, 6:19, 6:7. The library is 6:15 |
| Caves of the village | 6:6 dark, 6:10 with torches, 6:28 with the gem pond, 6:22 and 6:23 dark |
| Mines with lava, rails, green water | 10:0 forge, 10:1 bridge of logs, 10:3 |
| Two floors in one room | 4:3, 4:7, 5:3, 5:6, 7:5, 8:5, 8:18, 9:5, 9:12, 11:5, 12:15, 12:42 |
| Blocks that rise and sink | 4:12, 5:12, 12:12 |
| Rolling spikes | 7:6, 8:16, 9:11, 11:16, 12:26 |
| Dark rooms | `find dark 7` lists those of floor 7 |
| Nothing but a pit, into which he falls at once | 3:0, 3:2, 7:25, 7:27, 8:24, 8:25, 9:24, 9:25, 9:27, 11:25, 11:27. Black in the flat view, too |

One picture shows 256x224 pixels of the game. Most rooms have 256x256, some are longer.

## Data: what the layers, tiles and numbers of the game mean

**Layers** of a room with their depths, from the front to the back: ObjsHighest 100, Tiles_Ceiling 200, Tiles_Highest 300, ObjsHigher_Upper 400, Tiles_Higher 500, Objs_Upper 600, ObjsDoors_Upper 700, ObjsFloor_Upper 800, Tiles_Decor_Upper 900, Tiles_Walls_Upper 1000, Tiles_StairMonumentsDecor 1100, Tiles_StairMonuments 1200, Tiles_Water_Upper 1300, Tiles_Floor_Upper 1400, then the same for the lower floor from ObjsHigher_Lower 1500 to Tiles_Floor_Lower 2200, Tiles_Pit 2300, Tiles_Lava 2400, Starfield 2500, Background 2600.

**The tile sheet** is 156 tiles wide and 100 high, a tile has 8 pixels. `python3 engine/tools/sheet.py .build/shared/original/game.droid OUT.png LEFT TOP RIGHT BOTTOM` shows a part of it with the numbers of its columns and rows (from another checkout with the path of the main one). `--do "205 tiles LEFT TOP COLUMNS ROWS"` says which tiles lie at a place.

**Doors** (`oDoor`): `Status` 0 open, 1 closed, 2 locked, 3 entrance, 4 exit, 5 main entrance, 6 and 7 closed and locked half, 8 and 9 secret closed and open, 10 curtain.

**The hero** (`oLink`): x and y are at his feet, `Facing` is up 1, down 2, left 3, right 4, `FloorLevel` upper 1, lower 0. His states are the enum `LinkState`. His picture is put together at runtime from tunic, hat, shield and more. There are nine heroes, `--character 0` to `8`.

**Light** in the data: every room has up to 48 lamps, `Rooms[i].Lighting` says that it is dark in the flat view and shows only what these reach.

**All pictures** of the original and ours share one texture of 2048 rows, of which 1864 are used.

## Scripts: changing what the game does or draws

`game/` has the game's source, [its README](../game/README.md) says what lies where. It becomes C++ when the program is built. A mistake is named with file and line in `build/build.txt`. No argument or variable is called like a constant of GameMaker (`all`, `noone`): that can be right in one build folder and wrong in the next one.

- Files of the author keep his names and his style, with tabs and `_Local`. Change little in them. Functions of ours begin with `Nova` and lie in files of their own, with four spaces and `snake_case`.
- Rules, numbers, timing and chance stay as they are unless that is the task, and then it is a question for the owner first. A Draw event never changes the game. Never ask the game's random numbers for something that is only seen.
- What differs in the HD-2D view asks `NovaHD_On()`. The flat view keeps the drawing of the author.
- Before changing a function that many call look at all callers, at objects that inherit, at what happens when an instance is gone. `Item_SetIndex`, for one, also serves the stand for Kinstones, which has no `Class`.
- A test that makes another floor by itself wakes all instances one step before (`instance_activate_all`), as the stairs do. `Dungeon_Clear` leaves enemies that sleep where they are.
- Saved games keep their format. Numbers of items, floors and characters stand in them, so nothing is renumbered.
- `draw_set_color` colours text and shapes, never sprites. Pictures are filtered only after `gpu_set_texfilter(true)`. Whoever changes a shader, a blend mode, alpha or alignment puts it back.
- A new picture, sound or shader needs a line in `game/additions.txt` ([format](../engine/docs/ADDITIONS.md)).
- Which functions of GameMaker there are says `engine/compiler/library.txt`. For others see `functions`.

`same` proves that a change of the drawing leaves the game alone, `tour` goes through all pages.

## Words: whatever a player reads, in every language

Everything that a player reads stands in `game/text`, English in `en/`, each other language in one file. [TEXT.md](../engine/docs/TEXT.md) says how it works, [TRANSLATING.md](TRANSLATING.md) what translators need.

- **A new text** gets a key, a note and its English in `game/text/en`, and its words in every language of the game. The note says where one reads it, who says it and how much room there is. The script says `Say("play.curse.buy", {count: left})`, the program `texts.say(text::start_ready)`. The build stops if key or values do not fit.
- **Another English** is changed there and nowhere else. `python3 tools/beyond.py text` lists what other languages lack or have from before. `text keep KEY` if the translations are still right, `text drop KEY` if the meaning has turned.
- Whole sentences, never pieces that are put together. Room for words twice as long. No words in pictures.
- What the game compares, saves, sends or writes into its log has a name of its own, which nobody reads.
- `python3 tools/beyond.py tour --language xx` goes through all pages in a made-up language with long words and finds what is cut off or stands in no file. `shot NAME --language fr` shows a scene in French.

## Engine: how it is changed

The rules of the clean room are in [AGENTS.md](../AGENTS.md) and come first. They hold for the history, too: old states of `platforms/` have pieces of gmRunner in them, and so has what builds of the old patch have left in `.build/`.

| Read | Before changing |
| --- | --- |
| [ARCHITECTURE.md](../engine/docs/ARCHITECTURE.md) | Anything: folders, decisions, style |
| [LANGUAGE.md](../engine/docs/LANGUAGE.md), [COMPILER.md](../engine/docs/COMPILER.md) | Values, how scripts run and become C++ |
| [WORLD.md](../engine/docs/WORLD.md), [PICTURE.md](../engine/docs/PICTURE.md) | Steps, events, collisions, drawing |
| [SYSTEM.md](../engine/docs/SYSTEM.md) | Command line, input, sound, files |
| [VIEW.md](../engine/docs/VIEW.md) | The HD-2D view |
| [TESTS.md](../engine/docs/TESTS.md) | What the recordings are and which test covers what |

- **What is right** says the recording of GameMaker's own player, then GameMaker's manual. What is only believed is marked *assumed* in the documents.
- **The recordings** hold parts of the game, so they are never in the repository. `python3 tools/beyond.py check cases` finds them, or says that they are not here (`BEYOND_REFERENCE` names a place). Then say in the pull request that the cases were not run.
- **Compilers.** GCC 15 takes things that GitHub's Clang 18 and GCC 13 refuse: names that hide others, a list without a name that is gone before the loop over it begins. `build` finds most of that within seconds, `strict` builds with these very compilers. That takes long, so where several share a PC (`git config beyond.common`) a `check` without names leaves it to GitHub. Handhelds are built with GCC 10, 32 bits, Windows and the browser count as well.
- **Memory.** After changes in `script/`, `world/` or the building of models build once with `-DBEYOND_CHECKS=ON` in a folder of its own and run the scene or `engine/tools/random_play.py` with it. Then delete the folder.
- **Time.** After changes in `view/`, `library/` or what is done between two pictures let the game play itself: `python3 -B engine/tools/soak.py`. It is the only test with a real, uneven clock, and says where a program hangs.
- **Weak handhelds** decide how much something may cost. A Cortex-A35 takes about 15 times as long as this PC.
- Tell in the document of the folder what the next one has to know. Correct what is wrong there in the same commit.

## Functions: one of GameMaker's is missing or wrong

1. **Is it there?** `python3 tools/guide.py find NAME` says so, from `engine/compiler/library.txt`, which has every function with its numbers of arguments. If it is, the mistake is elsewhere, or there is none: the answer, the kinds of its arguments, a call with too many.
   - *Try it* before you write anything. Put `function NovaTry() { show_debug_message(NAME(…)); }` into a new file in `game/scripts/`, play `shot try --at 6:2 --do "205 call NovaTry"`, read `build/scenes/try/log.txt`, and remove the file again.
   - `python3 tools/beyond.py check cases` compares with GameMaker's own player within a minute, if its recordings are here.
   - *If it is there and right, there is no pull request.* Tell the owner what it answers and what could look like a mistake, and ask where they saw one.
2. **What has to come out** says GameMaker's manual, and [LIBRARY.md](../engine/docs/LIBRARY.md) what recordings showed beyond it. Never look at how another player does it. What the manual leaves open goes into LIBRARY.md as *assumed*.
3. **Only what a script calls** is written, or what a recorded case asks for. A function that nobody needs is not.
4. **Write it** in the file of its subject in `engine/library/`, with a row in the table at its end, and its name in the right group of `engine/compiler/library.txt` ([how](../engine/docs/COMPILER.md#changing-it)).
5. **Test it** in `engine/tests/library_files.cpp`: `test.expect("NAME", {arguments}, answer);`, also with empty texts, places outside, wrong kinds. `python3 tools/beyond.py tests library_files native_library` runs that in seconds and compares the tables. Then `check cases` once more.

## Mistakes: finding what is wrong

1. **Repeat it.** The same seed, the same commands and the same buttons give the same game in one view. The flat view and the HD-2D view only agree from a room on (`--at`), not from the title, where the fades of the HD-2D view take longer. So a report becomes one line of `shot`. Keep that line for the pull request.
2. **Look for the first wrong step**, not for the last: `--do "STEP state"` says what the game thinks, `log.txt` has the script errors with their chain of calls.
3. **Whose is it?** With `--quality 0` it is not the view. With `--before` it is not this change. With `--with=--interpret` in `engine/tools/check.py` it is not the compiler.
4. **What only happens in motion**, a jump, a flicker, something that comes too late, is found by `film`, which names the steps.
5. **Crashes at random** are memory: a build [with the sanitizers](../engine/docs/TESTS.md#with-the-sanitizers) names the line.
6. **Specks that differ from run to run**, on one kind of graphics chip only and none with `LIBGL_ALWAYS_SOFTWARE=1`, are a value that nobody sets, or a division by nothing. `twice` finds them and marks the pixels. Colour those whose value is not a number (`!(x >= 0.0)`), then look for a variable outside of `main` that is only set in one branch. Every such variable gets a value where it is declared.
7. **Then a test** that fails without the correction, where a program can tell (key `tests`).

## Tests: where a new one belongs

| It is about | Place | Runs with |
| --- | --- | --- |
| Tools and documents of the harness | `tests/host/test_*.py`, no downloads, no libraries | `python3 -m unittest discover` |
| Plain data and rules of the engine | `engine/tests/FOLDER_NAME.cpp`, a program that returns 0. If its `int main()` takes no words it runs everywhere, also on GitHub | `tools/beyond.py tests NAME` |
| Functions that scripts call | `engine/tests/library_files.cpp` | `tools/beyond.py tests library` |
| Pages and buttons | A walk in `engine/tools/tour.py`, with a word for a new page in `State` of `engine/tools/stage/Create_0.gml` | `tools/beyond.py tour NAME` |
| A number of the game: damage, steps, pixels, prices, amounts, odds, who may what | A line in `engine/tests/rules/GROUP.txt`. `--write` writes them all, and `git diff` then says what has changed | `engine/tests/rules.py build/beyond build/stage/beyond.pack ORIGINAL [GROUP]`, 20 seconds |
| Ways, keys, fights, a floor or the whole game as one plays it | `engine/tests/whole_game.py`, with somebody who plays by himself | `engine/tests/whole_game.py build/beyond build/stage/beyond.pack ORIGINAL`. One floor: `shot … --at 8 --do "300 auto play" --shots 9000` |
| Texts, prices and names over the picture | `engine/tools/stage/scripts/NovaUICheck.gml` | `shot … --do "215 call NovaUI_Check"` |
| What stands at the picture, in windows of other shapes | `engine/tools/stage/scripts/NovaShapeCheck.gml` | `engine/tests/every_window.py build/beyond build/stage/beyond.pack ORIGINAL`, with `--size 1280x1440` for one |

How something looks has no test. Keep the line of `shot` or `film` that shows it, and put it under **Proof** in the pull request.

## Cost: what a picture may ask of a handheld

Reads of textures for each pixel of 640x480, on the mean of every room of a floor, are the measure: **17 in the smallest quality, 26 in the light one, 85 in the full one.** `cost 1 6` prints them, `--before` says how much of it is new, `--shaders` shows every canvas and shader. Outdoors (0, 6) is the most expensive, 10 has the most liquids.

- One change should add at most 0.5 reads in the smallest quality, 1.5 in the light and 6 in the full one. Whoever needs more saves it elsewhere first. For a portion with the work of many only the limits count.
- Corners are cheaper than pixels, a canvas with one point for each pixel of the game is cheaper than the scene. What the smallest qualities cannot have in this way they get as a simpler shape, or not at all.
- Corners count as well on weak chips: a forest was drawn with 70,000 of them and is now made of pictures on nets in the two lighter qualities.
- A picture takes at most 0.3 ms more of the processor because of one topic (`shot … -- --time`). Building a room's model must not get slower: `cost 7 --before` says how many milliseconds a new room takes. A handheld needs 15 times as long, and that is a jerk in a door.
- OpenGL ES 2: at most 8 textures and 8 varyings, no depth buffer, every canvas entered once in a picture. [VIEW.md](../engine/docs/VIEW.md) says why.

## Checks: what a change has to pass

`python3 tools/beyond.py check` looks at what has changed, runs what this table asks for and says in a few lines what is right, wrong or was left out. The logs are in `build/check/`. What was right and has not changed is not run again. After a small repair name the checks that it can reach, `check tests cost`, and say in the pull request which commit the others ran on. Put it into the background: all of the view takes 10 to 20 minutes on a busy PC. Change no files while it runs. Whoever wants to go on commits first and does so in a second checkout (`git worktree add DIR HEAD`). If there is time for one check only, it is `same`.

The last column is for you. No program sees that something is ugly.

| Files | Checks | What only somebody who looks can say |
| --- | --- | --- |
| `engine/view/*` `engine/draw/*` | `clang` `build` `tests` `strict` `same` `twice` `cost` `gallery` | Every place where the change shows, in motion and at three sizes (key `judge`). `build/pairs/world.png`: is it still one world (key `world`)? If it is about floor 7, `cost 7 --before` |
| `engine/app/*` `engine/system/*` `engine/main.cpp` `engine/CMakeLists.txt` `engine/third_party/*` | `clang` `build` `tests` `strict` `same` | The package of a platform that the change is for (key `platforms`) |
| `engine/core/*` `engine/data/*` `engine/script/*` `engine/world/*` `engine/library/*` `engine/sound/*` `engine/compiler/*` | `clang` `build` `tests` `strict` `same` `cases` | |
| `engine/tests/*` `engine/tools/*` | `clang` `build` `tests` `strict` | |
| `engine/tools/stage/*` `engine/tools/tour.py` | `build` `names` `tour` | |
| `game/*` | `build` `names` `same` `tour` `rules` | Every page and message that the change touches, with and without the view |
| `*.sh` | `shell` | |
| `web/*` `platforms/*` | | The package that it is for (key `platforms`), or the site |

For a single test, use `python3 tools/beyond.py tests online` or `python3 tools/beyond.py tests "view_owners 6"`. A prefix like `view_` samples the rooms. The full name `view_owners` checks them all. For a comparison, `python3 tools/beyond.py fresh hold 18:00 "compare the room"` pauses `fresh merge` in this checkout until that local time today or `fresh free`. A stamp still reports an old checkout.

`diff` and `python` always run. `same` says whether the view leaves the game alone, also with fingers on a phone and on the last evening of the year: 0 wrong is the only good answer. The usual date is 10 May. Try `python3 tools/beyond.py same 6 --day "12 31 20"` for a particular evening. Before the random buttons it crosses four doors where there are rooms, and the lighter qualities draw every third step. Use `--doors 0` for the first room alone. `twice` takes the same pictures two times, and one pixel that differs is a mistake (key `mistakes`). `gallery` takes every room of the game, lays today's areas below those from before the change, names an area whose colours have moved away from what the direction wants, and with `tell` the things that are now harder to see than in the flat view, or easier. `cases` compares with the recordings and is left out where these are missing.

GitHub builds with GCC 13 and Clang 18 and runs `tests` without the game. It sees no picture, runs no `same`, `twice`, `cost`, `tour` or `cases`, and no handheld. So these are run before the pull request, and whatever could not be run is named in it.

## Pull: the request that brings work to main

[PULL-REQUESTS.md](PULL-REQUESTS.md) has all of it: the one shape of every request with an example, how its pictures are made and where they lie, commit messages, and what happens until it is merged. The skill `pr-description` leads through it, and its script says what is still missing in a text. See [AGENTS.md](../AGENTS.md#pull-requests-and-merging) for when to ask first and how to enable auto-merge.

## Decisions: what the owner has settled about controls and pages

Keep these unless asked to change them. See `interface` for layout.

- Use the **printed button labels** or choose SNES positions. A interacts, confirms and enters shops. B swings the sword and closes without buying or submitting. X uses the item. Y opens the map.
- **Android** touch and controller one share a hero. Controller two can join. [Companion](PLATFORMS.md#android) mirrors the pad. Taps equip, use and drop during play. Map timing stays unchanged.
- **Two sticks** starts on under **Options > Controls**, outside Accessibility. From above, Link faces the main direction of the left stick. Aim the right stick to strike while walking. Hold to repeat. B stops Link to charge as on SNES. Behind Link, the right stick controls the camera.
- **Keys** include WASD to walk, J/K/L for B/A/X and all original keys (`NovaKeys.gml`). Show the key in use. K or Alt accepts the marked answer. J or Escape declines.
- **Up and down win:** a press between two directions never changes a setting.
- **Fixed buttons:** Confirm (`nova_confirm`), Back (`nova_back`) and Pause (`menu_access`) never move on remap. Other page buttons follow the player, using X or L/R on conflict (`NovaPageButton.gml`). Remapping changes one action, swaps conflicts and marks departures from `__input_config_verbs()`.
- **Hints** show the bound button: one word and glyph, at most three per row. Never name the cross (except leaving a machine), a button's letter or its place. In HD-2D all sit on one glass strip at their thing or lower right. In-game hints hide after two uses and return when Link stands still (`NovaKnown.gml`).
- **Glyphs** are Kenney's *Input Prompts*, Double, always those of the controller in use, with their names, checksums and licence. They are never redrawn or replaced.
- **The drawing of the controller** in the options is our own: quiet, every button in its place, nothing traced, no makers' signs or names.
- **Words:** *Status* is the panels at the sides, *Close* leaves something, *Back* goes to the page above. *Equip* puts an item on X, *Use* uses it at once, *Actions* lists everything.
- **First choice:** what the player has asked for, as in the original. Never dropping, deleting, starting over, quitting with a loss, giving away hearts or magic.
- **Main and Pause share Options.** Settings explain themselves and apply immediately. Defaults asks before resetting one tab. Nested pages keep tabs, show parent names and use B for *Back*. Questions use dialogs over their page.
- **About** thanks everyone credited in *Dungeons of Infinity*. Credit *Beyond* separately.
- **Menu text** under Accessibility offers Clear (default) or Classic pixel letters.
- **New adventure** starts with one press, the first on the title. Explain the selection. Hero's Path is the default, Explorer's Path one step left, Second and Master Quest right.
- **Co-op** separates Split-screen from Online. Keep LAN available offline. Ask once about internet play at the first main menu. [Play now](OPEN-DUNGEON.md) allows automatic hosting. Boss fights start on Solo.
- **Players** owns Delete. Continue uses the selected player's save.
- **[Explorer's Path](../engine/docs/MENUS.md#saving-a-room)** offers unlimited room retries and saving from Pause. Switching from Hero's Path lasts this adventure.
- **Tents** save on every path. On one-life paths *Suspend and quit* allows one return. Death ends the run. Explain any loss on exit. Keep [floor recovery](../engine/docs/MENUS.md#saved-at-the-stairs).
- **The picture:** the whole 256x224 playfield in 4:3 on every screen, its camera never widened. Around it the HD-2D view shows the place, nothing that helps. Options: square pixels, whole steps, [behind Link](../engine/docs/VIEW.md#an-eye-behind-the-player).
- **Display > Split screen** defaults to Dynamic. Always split gives each local player a view even up close, except in [shared scenes and games](../engine/docs/PARTY.md#their-picture).
- **In every window** what a player looks at in a fight stands at the picture, never in the corners ([INTERFACE.md](../engine/docs/INTERFACE.md#in-every-window)).
- **The status display** stays through the way from room to room. Four-digit rupees and full rows of hearts fit. No hint for what the player cannot do.
- **Side panels** stand beside or below the picture where they fit. Elsewhere the status button lets them come in over it, and they start closed.
- **Arcade machines** have their own screen effect. The CRT effect is CRT-Lottes and belongs to the flat view.
- **Balance** is the game's own. The likeness to the SNES game is chosen case by case: keep combat balance, spin, hitboxes and protection after damage unless the user requests changes. What follows it is in [game/README.md](../game/README.md#where-it-comes-from).
- **3.0 starts clean** (25 December 2026: "there are no players yet"). Nothing that we publish is there for a version before `v3.0.0-beta.1`, no name, file, folder or step. From that one on each version goes on with the saves of the one before.

## Platforms: handhelds, PCs, phones and the browser

Handhelds come first: the Retroid Nova with 1280x960 and the Retroid Pocket Flip 2 with 1920x1080 are the devices for reference, weaker ones with 640x480 the measure for cost.

- **New 3DS** always draws rooms in HD-2D. On the [companion screen](PLATFORMS.md#new-nintendo-3ds), use the stylus for the map, items and gear. The buttons control the hero.
- [engine/docs/PLATFORMS.md](../engine/docs/PLATFORMS.md) says what a player opens on each system with the new engine, and `python3 platforms/build.py android|handheld|linux|switch|web|windows --version X.Y.Z` makes these packages in Docker, on a Mac also `macos` and `ios`. CI makes all of them for every change of the engine, the game or the packages, and starts each one on its system, but the one for the Switch. They are what a release has.
- `python3 platforms/serve.py` brings the page for the browser to this PC and to phones in the same network.
- `tests/platforms/` tests what decides in the packages. The scripts beside the tests are started by hand and leave pictures to look at. `start.py` plays the package of the system in front of you, says in which function it is if it hangs, and lets it bring itself up to date, from a stand-in for GitHub or with `--online` from GitHub itself, `android.sh`, `browser.mjs`, `handheld.sh`, `switch.sh` and `windows.sh` one in an emulator, Chrome, an emulated ARM processor, another emulator and Wine. There `setup.sh` also installs, replaces and uninstalls it. `android_update.sh` and `browser_update.mjs` go from one version to the next with the saves of a player, as that player does, and look whether the adventure goes on. `android_hdr.sh` gives the emulated phone [a display with HDR](../engine/docs/HDR.md#phones-and-tablets). `sign.py` signs apps for them, `original.sh` gets the original for one in Chrome. `hard_end.py` ends the game while it saves, as a device does that is switched off. `simulator.py` needs a Mac and plays the app for iPhone and iPad in its Simulator. Run the one for your platform when you change how something is installed, updated or saved.
- [docs/PLATFORMS.md](PLATFORMS.md) is the page for players: which file, the first start, updates and saves on each system.
- **Screens to look at** when something is about sizes and edges:

  | Screen | `--size` |
  | --- | --- |
  | Handhelds: the smallest, and those for reference | `640x480`, `1280x960`, `1920x1080` |
  | Other handhelds, between 8:7 and 16:9 | `1240x1080`, `1620x1080`, `1920x1152`, `2560x1440` |
  | A square one, a PC, a very wide window | `720x720`, `2880x1920`, `2560x1080` |
  | A high monitor, or a window over half of a wide one | `1280x1440` |
  | A phone held across and upright | `2400x1080`, `1080x2400`, each with `-- --touch 3` |
  | One with a notch | `2532x1170` with `-- --touch 3:141:0:141:63` |
  | A tablet | `2048x1536` with `-- --touch 2` |

- **As large for the eye.** 640 pixels of the smallest handheld are nine centimetres. The number behind `--touch` says how many pixels are a 160th of an inch. So what has 14 pixels at 640x480 needs 14 x 0.89 x 3 = 37 on a phone with `--touch 3`.
- Nothing here can say how fast a real device is, whether its driver takes a shader, or which button lies where. Say so.
- **On a real handheld** (ROCKNIX) the ports lie in `/storage/roms/ports`, and what is only tried belongs into `/storage/.cache/`. EmulationStation answers there at `http://127.0.0.1:1234`: `/runningGame` says `NO GAME RUNNING` if nobody plays, `/reloadgames` reads the list again, `/launch` starts the start script whose path it is sent as text. `source /etc/profile; grim FILE.png` takes a picture, in which a part can be missing: take several, and look at the screen itself before you call it a mistake. Copy `log.txt` and the saves before the next start, and compare the saves with those from before.
- **Qualcomm chips.** The start script leaves the choice of the driver to Mesa. That of version 2.2.4 set `MESA_LOADER_DRIVER_OVERRIDE=msm` and `GALLIUM_DRIVER=freedreno` where `/sys/module/msm` is there, and only there, because devices with Mali do not start with it. Nobody has seen yet whether the devices for reference need that. The line `Graphics:` in `log.txt` says what draws.

## Release: what players get

A release is made only when the owner has approved it. The skill `release` leads through it, `release --help` lists its steps, and [TESTING.md](TESTING.md#release-procedure) has their reasons. What is merged into `main` reaches nobody before that, not even the home page.

The seven [pre-releases of 3.0](releases/pre-releases.md) led to 3.0.0. A new release needs the owner's approval.

Whoever changes something that players will notice writes an entry for it in the same pull request, `changelog.d/AREA/TOPIC.md`, in their words ([how](../changelog.d/README.md)). `python3 tools/changelog.py` prints what the next release holds, and [docs/releases/overview.md](releases/overview.md) says how its page is written from that.
