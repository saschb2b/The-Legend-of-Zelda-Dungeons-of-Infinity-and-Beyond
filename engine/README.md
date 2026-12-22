# The engine of Dungeons of Infinity and Beyond

`beyond` runs Dungeons of Infinity on handhelds, PCs, phones and in the browser. It is our own program from the first line. It needs the player's own copy of the game and contains nothing of it: at the start it reads the game file, its pictures, sounds, rooms and scripts, and translates the scripts into its own fast form.

| Read | For |
| --- | --- |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Folders, decisions, style, building |
| [tools/gamefile.py](tools/gamefile.py), [tools/bytecode.py](tools/bytecode.py) | The game file and its bytecode, as programs that check what they read |
| [docs/LANGUAGE.md](docs/LANGUAGE.md) | What the scripts mean |
| [docs/WORLD.md](docs/WORLD.md) | Steps, instances, layers, collisions |
| [docs/PICTURE.md](docs/PICTURE.md) | Drawing |
| [docs/SYSTEM.md](docs/SYSTEM.md) | Platforms, command line, input, sound, files |
| [docs/LIBRARY.md](docs/LIBRARY.md) | Details of the functions |
| [docs/TESTS.md](docs/TESTS.md) | The comparison with GameMaker's own player |

## Where it comes from

- No code was taken from another engine or player. The rules in `docs/` were measured with GameMaker's own player and our own test scripts, or stand in GameMaker's public manual. The code was written from these pages by people and agents who did not look at the source of any other player for GameMaker games.
- Other people's work in it: SDL2 (zlib licence, linked) and `third_party/stb_vorbis.c` (public domain).
- The game belongs to Justin Bohemier. The engine does nothing without the player's own copy of it.
