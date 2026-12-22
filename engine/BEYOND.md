# The engine of Dungeons of Infinity and Beyond

This folder is an independent fork of [gmRunner 0.3.1](https://github.com/KliffDesaix/gmrunner/tree/4094404046e5824584c8ba171024bc9d268697d8) (commit `4094404046e5824584c8ba171024bc9d268697d8`). The import commit `fe90986` holds the unchanged source, so `git diff fe90986 -- engine` shows every later change. Bring in upstream fixes one at a time after reading them.

The engine and all code linked into it, including `game/`, are licensed under the [GNU GPL, version 3 or later](LICENSE). Third-party notices are in [licenses/](licenses/README.md). It contains no game data. The player's own game file supplies that at run time.

## Why it is here

GameMaker's bytecode was too slow for a view that rebuilds a room as a 3D model, and it cannot reach the graphics chip directly. The engine still runs the game's scripts, so everything keeps working while single parts move to C.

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
3. Keep the GML version until `python3 -m tests.portable.compare` shows the same state and pictures with both. ROCKNIX uses GameMaker's own player and still needs it.
4. Drawing must never change the game, use its random numbers or its sounds.

C++ exceptions must not cross a C function. `call_original` keeps an error until the C function has returned.

## Before ROCKNIX can use it

- On a full screen `window_get_width` and `window_get_height` must report the display. They report the game's own 1600×900 window, so a 4:3 screen gets the 16:9 layout between black bars.
- The installer has to write the game file that `platforms/gmrunner.py` prepares, and the launcher has to start the player from `tools/portmaster/build.sh` with the existing saves.
- The device suite has to pass on a 4:3 and a 16:9 device.

## Changes from gmRunner

- Own code in C: `game/`, `src/native/` and the hooks that call it.
- Collision masks in games made with GameMaker 2024.6 or newer cover only the sprite's bounding box. They were read as the full sprite, which gave thirteen sprites a wrong shape, among them every sword.
- Things created during play go to the front of their layer's list, so older ones are drawn over them, as in [GameMaker](https://github.com/YoYoGames/GameMaker-Bugs/issues/10290). They were added at its end, which drew torches, pots and machines over Link.
- `game/` can draw a tile layer in place of the engine, or pick for each of its tiles what the engine shows there. The renderer asks before it draws a layer that `game/` has claimed.
- Repeated shader values no longer end a drawing batch.
- Browser: the `player` target, pauses while loading, page controls, half-size world canvas on touch devices and loops that WebGL accepts.
- Android: private storage, this game's touch controls, phone vibration and controller buttons by their place instead of their letter.
- Windows: folder creation, environment and SDL's start code with MinGW.
- The touch buttons follow the web player's positions, with A on the right.
