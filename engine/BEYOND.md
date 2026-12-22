# The engine of Dungeons of Infinity and Beyond

This folder is an independent fork of [gmRunner 0.3.1](https://github.com/KliffDesaix/gmrunner/tree/4094404046e5824584c8ba171024bc9d268697d8) (commit `4094404046e5824584c8ba171024bc9d268697d8`). The import commit `fe90986` holds the unchanged source, so `git diff fe90986 -- engine` shows every later change. Bring in upstream fixes one at a time after reading them.

The engine and all code linked into it, including `game/`, are licensed under the [GNU GPL, version 3 or later](LICENSE). Third-party notices are in [licenses/](licenses/README.md). It contains no game data. The player's own game file supplies that at run time.

## Why it is here

GameMaker's bytecode was too slow for a view that rebuilds a room as a 3D model, and it cannot reach the graphics chip directly. The engine still runs the game's scripts, so everything keeps working while single parts move to C. Every version of the game runs on it.

| Path | Language | Contents |
| --- | --- | --- |
| `game/` | C11 | This game's own code. `engine.h` is everything it may use |
| `game/hd2d.c`, `game/hd2d_shaders.h` | C11 | The HD-2D view |
| `game/relief.c` | C11 | The raised model of a room's floors and walls. Plain data in and out, tested by `tests/host/test_relief.py` |
| `game/props.c` | C11 | Houses, trees, furniture and other scenery made of tiles, and how they stand. Tested by `tests/host/test_props.py` |
| `game/rooms.c` | C11 | Reads the level and keeps the models of the rooms around the player |
| `src/native/` | C++17 | Joins `game/` to the engine |
| `src/` | C++17 | Loader, script interpreter, runtime, renderer and platforms |

## Moving a part of the game to C

1. Read the script or event in the decompiled game. `engine_replace(e, "gml_Object_oName_Step_0", function)` runs a C function in its place. `call_original` still runs the game's version.
2. Look names up once in `game_open`. Game values belong to the engine and stay valid until game code runs again.
3. Keep the GML version until `python3 -m tests.portable.compare` shows the same state and pictures with both.
4. Drawing must never change the game, use its random numbers or its sounds.

C++ exceptions must not cross a C function. `call_original` keeps an error until the C function has returned.

## GameMaker's rules

The game was written and balanced in GameMaker 2024.6. Its own handheld player was run beside this engine with the same scripts, inputs and random seeds. Where they differed, the engine now does what GameMaker does:

- **Random numbers** follow the same sequence, so a seed builds the same floors.
- **Positions, speeds and directions** have single precision, and `Single.h` has the sine, cosine and arctangent that GameMaker's player uses.
- **Collisions** use its rounding of boxes, masks, points and circles, which depends on the distance from the room's corner. The order in which an area lists its hits stays the order of creation. GameMaker takes it from a search tree.
- **Numbers and texts** follow its kinds (real, whole number, yes or no), its cut to whole numbers, its divisions and its two decimals.
- **Comparisons** of numbers allow the game's epsilon. A text next to a number counts as the number it starts with. Lists, arrays and maps search by the same rules, each with its own precision.
- **Lists of instances:** new ones go to the end, and everything that slept or woke moves when the phase of the step is over. `with` goes from the newest to the oldest, but through exactly two instances of an object from the oldest.
- **Events:** alarms run by their number and then by instance. Pictures advance at the start of the step, together with Animation End. A new sprite with fewer pictures starts at its first.
- **Drawing order:** an instance that changes its depth or wakes up is drawn first among its new neighbours.
- **Instances that are gone:** `variable_instance_get` and `variable_instance_set` still reach sleeping ones and those destroyed in the same step.
- **A function without `return`** gives `undefined`, and `exit` does too.

The tour in `tests/portable/` visits the rooms of a floor and logs what every object does. With the same seeds both players wrote the same log on every floor, and also while the same random buttons walked and fought through eight of them. Two kinds of steps differed, both because of the search tree above: a leaf that touched a door frame and a wall at once, and a sword that hit two enemies at once.

Not reproduced, because this game does not depend on them: the order of a struct's names, the kind `ref`, the last digit of some sines, the text of dates, reading an instance through a stored `self` after it is gone, and `instance_change` in the middle of a phase.

## Changes from gmRunner

- Own code in C: `game/`, `src/native/` and the hooks that call it.
- [GameMaker's rules](#gamemakers-rules) for random numbers, precision, collisions, kinds of numbers, texts, lists of instances and the order of events.
- Names used by sequences no longer take the numbers of the game's own variables. `variable_instance_get(id, "visible")` found nothing.
- Enemies keep their kind, weapon, strength and size when a room is entered again. The game copies these from an instance it has just destroyed, which found nothing. Skeletons then stayed in their jump for good.
- Sprites without a speed of their own play 30 pictures a second instead of 60.
- Compressed buffers and saves are really compressed.
- Handhelds: the window reports the size of the display, and the player is built for the glibc of every PortMaster firmware.
- Collision masks in games made with GameMaker 2024.6 or newer cover only the sprite's bounding box. They were read as the full sprite, which gave thirteen sprites a wrong shape, among them every sword.
- Things created during play go to the front of their layer's list, so older ones are drawn over them, as in [GameMaker](https://github.com/YoYoGames/GameMaker-Bugs/issues/10290). They were added at its end, which drew torches, pots and machines over Link.
- `game/` can draw a tile layer in place of the engine, or pick for each of its tiles what the engine shows there. The renderer asks before it draws a layer that `game/` has claimed.
- Repeated shader values no longer end a drawing batch.
- Browser: the `player` target, pauses while loading, page controls, half-size world canvas on touch devices and loops that WebGL accepts.
- Android: private storage, this game's touch controls, phone vibration and controller buttons by their place instead of their letter.
- Windows: folder creation, environment and SDL's start code with MinGW.
- The touch buttons follow the web player's positions, with A on the right.
