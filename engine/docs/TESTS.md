# Comparing with GameMaker

GameMaker's own handheld player was run with our test scripts, seeds and buttons, and wrote down what happened. `tools/check.py` runs the same cases in our engine and compares line by line and pixel by pixel. That is the definition of correct.

The recordings and the test copies of the game contain parts of the game, so they are not in the repository. They lie in `.build/reference` (while the engine is being written: `own-reference` next to this checkout):

| Path | Contents |
| --- | --- |
| `game/` | The unpacked game: `game.droid` with our patch, sound groups, `data/`, `options.ini`. Beside it the test copies `oracle.droid`, `pictures.droid`, `trace.droid`: the same game with an object `oNovaStage` that runs our test scripts, and with the fixed seed 7 in `Init` |
| `cases/NAME/case.json` | Which copy, how many steps, which buttons, which pictures |
| `cases/NAME/given/` | Files for the save folder, mostly `nova-stage.txt`: one command a line, `STEP COMMAND …`, run in End Step of that step |
| `cases/NAME/expected/` | What GameMaker's player wrote. `log.txt` holds the marked lines of its output |
| `scripts/` | The game's scripts as readable GML, and the test scripts. Only for understanding and searching errors. Never copy from them into the engine or its documents |
| `functions.json` | Every function the game and the tests name |

| Cases | What they cover |
| --- | --- |
| `language/*` | Arithmetic, comparisons, conversions, texts, arrays, JSON, buffers, random numbers, shuffling. Test script: `scripts/tests/battery.gml` |
| `probe/*` | Instance variables and their setters (`v*`, `vars`), rules of functions (`w*`), collisions in thousands of random cases (`collide*`, `masks`, `edge`, `hits`), motion, pictures over time, order of events, instances that are gone (`dead*`). Test script: `scripts/tests/probe.gml` |
| `lists/*` | Instance lists while instances are made, destroyed, put to sleep and woken in every event |
| `pictures/*` | Each drawing function on a surface, saved with all four channels. Test script: `scripts/tests/pictures.gml` |
| `trace/*` | Every random number and choice of the floor builder on several floors |
| `tour/*`, `tour12/*` | All rooms of every floor, half a second each. A line sums up position, picture, scale and more of all objects by name. Test script: `scripts/tests/tour.gml` |
| `walk/*` | Eight floors with random buttons: walking, fighting, items |
| `screens/*` | Whole pictures of menus, rooms and effects at 1280 x 960 |

A case that is known to differ says why under `known`.

`tests/core_numbers.cpp` and `tests/world_shapes.cpp` ask the functions of `core/` and `world/shapes.h` directly what `language/random`, `shuffle`, `math`, `strings` and `probe/collide*`, `masks`, `edge`, `motion`, `v*` hold. They need no running engine, only the reference folder: `DIR/test_world_shapes .build/reference`. `tests/recordings.h` reads the recorded lines, also for further tests.

`DIR/test_data_game .build/reference` reads every game and sound file of the reference folder, and damaged copies of them. `tests/data_compare.py DIR .build/reference` compares every number that `data/` reads with `tools/gamefile.py`, and the pictures, zlib and base64 of `core/` with Python's (it needs Pillow).

`tests/script_values.cpp` and `tests/script_calls.cpp` need neither the game nor the recordings: values, circles, shapes and JSON, then calls, errors, `with` and constructors in small scripts that are written in GameMaker's instructions (`tests/script_maker.h`). The others need the reference folder:

- `DIR/test_script_translate .build/reference` translates every script of the four games. `DIR/test_script_translate show GAME NAME` prints a function, GameMaker's instructions with ours below them.
- `DIR/test_script_battery .build/reference` runs the start codes and the parts of `language` and `probe` that try the language. `tests/script_library.h` has stand-ins for the world and the functions of other folders.
- `DIR/test_script_speed .build/reference` measures the start, a new dungeon, a step of everything in it and some functions. With a name as second argument it prints which instructions and functions ran how often.
- `DIR/test_script_nonsense .build/reference` runs all code of the game with values that make no sense, while the functions of the library give anything, fail and change what they can. Afterwards nothing may be lost or let go of twice. Run it after every change in `script/`, also with `-DBEYOND_CHECKS=ON` and with other seeds (second argument). It needs Linux.

`tests/system_*.cpp` and `tests/app_*.cpp` need neither the game nor the recordings, and no window appears. `test_system_clock` plays against simulated displays, `test_system_clock all` prints what it found for each. `test_system_controllers` makes controllers inside SDL (2.24 or newer). `test_system_files full FOLDER` fills a small disk, for example one that Docker makes with `--tmpfs /small:size=2m`.

Good order while building: `language`, `probe/v probe/w`, `probe/collide probe/masks probe/edge`, `lists probe/order probe/steps`, `trace`, `tour/1`, all tours and walks, `pictures`, `screens`.

`tools/check.py` keeps what each case wrote under `.build/check/NAME`, with the exact command in `command.txt`. For pictures it puts GameMaker's, ours and the difference side by side.
