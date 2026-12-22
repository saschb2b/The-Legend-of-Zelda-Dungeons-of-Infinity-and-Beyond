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

Good order while building: `language`, `probe/v probe/w`, `probe/collide probe/masks probe/edge`, `lists probe/order probe/steps`, `trace`, `tour/1`, all tours and walks, `pictures`, `screens`.

`tools/check.py` keeps what each case wrote under `.build/check/NAME`, with the exact command in `command.txt`. For pictures it puts GameMaker's, ours and the difference side by side.
