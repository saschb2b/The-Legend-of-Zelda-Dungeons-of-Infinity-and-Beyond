# The engine of Dungeons of Infinity and Beyond

`beyond` runs Dungeons of Infinity on handhelds, PCs, phones and in the browser. It is our own program from the first line. It needs the player's own copy of the game: at the start it reads the pictures, sounds, rooms and everything else from the game file. Only the scripts are part of the program, with the few pictures and sounds that came after version 1.1.6. They lie in [`game/`](../game/README.md), because their author gave them to this project, and become C++ when it is built.

| Read | For |
| --- | --- |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Folders, decisions, style, building |
| [tools/gamefile.py](tools/gamefile.py), [tools/bytecode.py](tools/bytecode.py) | The game file and its bytecode, as programs that check what they read |
| [docs/LANGUAGE.md](docs/LANGUAGE.md) | What the scripts mean |
| [docs/COMPILER.md](docs/COMPILER.md) | How the scripts become C++, and how to read it |
| [docs/WORLD.md](docs/WORLD.md) | Steps, instances, layers, collisions |
| [docs/PICTURE.md](docs/PICTURE.md) | Drawing |
| [docs/VIEW.md](docs/VIEW.md) | The HD-2D view: how the rooms become models with light |
| [docs/HDR.md](docs/HDR.md) | Displays with HDR: what is brighter than white there, and the way to them |
| [docs/INTERFACE.md](docs/INTERFACE.md) | What lies over the picture: messages, hearts, prices, prompts |
| [docs/MENUS.md](docs/MENUS.md) | The pages: menus, options, pause, map |
| [docs/PARTY.md](docs/PARTY.md) | Up to four heroes on one couch: whose moment it is, their controllers, their picture |
| [docs/SYSTEM.md](docs/SYSTEM.md) | Command line, input, sound, files |
| [docs/PLATFORMS.md](docs/PLATFORMS.md) | What a player opens on each system, where the game comes from, and how new versions come |
| [docs/LIBRARY.md](docs/LIBRARY.md) | Details of the functions |
| [docs/ADDITIONS.md](docs/ADDITIONS.md) | What our version adds to the original game |
| [docs/TESTS.md](docs/TESTS.md) | The comparison with GameMaker's own player |

## Where it comes from

- No code was taken from another engine or player. The rules in `docs/` were measured with GameMaker's own player and our own test scripts, or stand in GameMaker's public manual. The code was written from these pages by people and agents who did not look at the source of any other player for GameMaker games.
- Other people's work in it: SDL2 (zlib licence, linked) and `third_party/stb_vorbis.c` (public domain).
- The game belongs to Justin Bohemier. The engine does nothing without the player's own copy of it.
