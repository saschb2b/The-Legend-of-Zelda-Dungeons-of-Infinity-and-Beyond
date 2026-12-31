# Architecture

One program, `beyond`, runs the game file that the player already has. It reads the file, gives every part of it a form that is fast to use, and then runs the game's scripts, world, picture and sound at 60 steps a second. The game's scripts are part of the program, as C++: their author gave them to this project ([COMPILER.md](COMPILER.md)). Its pictures, sounds, rooms and everything else are not.

What counts, in this order: the game behaves as in GameMaker's own player, it runs smoothly on weak handhelds, the code is easy to read and change, it builds for every platform.

## Folders

Each folder is a library of its own in the build. A folder may only use those left of it in its line.

| Folder | What it does | May use |
| --- | --- | --- |
| `core/` | Texts, numbers, random numbers, trigonometry, zlib, ZIP files, base64, PNG, checksums, reading bytes, log. No knowledge of the game | |
| `language/` | The words of the game: reads a language's file, counts by its rule, says a text, and chooses the language ([TEXT.md](TEXT.md)) | core |
| `data/` | The game file as plain structs: sprites, sounds, objects, rooms, code … Puts [our additions](ADDITIONS.md) into them | core |
| `script/` | Values and their memory, what the scripts' C++ code calls, translation of the bytecode, the interpreter, errors, the table of functions | core, data |
| `sound/` | Mixer, WAV and Ogg Vorbis | core |
| `draw/` | OpenGL: textures, surfaces, shaders, batches. Then sprites, text, shapes and tiles on top of them | core, data |
| `net/` | Invitations and the wire between two players | core, sdl, system (Linux AppImage with Epic, Switch and Android) |
| `system/` | SDL: window, input, sound device, files, clock, loading from the network, the program's own file, platform differences | core |
| `world/` | Instances, lists, events, rooms, layers, cameras, collisions, sequences, and how a whole frame is put together (`picture.h`) | core, data, script, draw |
| `view/` | The HD-2D view: rooms as models, scenery, lamps, shadows, the lens ([VIEW.md](VIEW.md)) | core, data, script, draw, world |
| `library/` | The functions that scripts call, one file for each subject | all of the above |
| `compiler/` | Turns the game's scripts into C++ ([COMPILER.md](COMPILER.md)). Python, except for short ways to the busiest functions of the library | all of the above |
| `app/` | Command line, [the app that a player opens](SYSTEM.md#the-app) (first page, loading the original, new versions), start, the frame loop, test options, `main` | all |
| `catalogue/` | No part of the game: every body of the view alone, by its name, for a page that shows all of them (`tools/bodies.py`) and for a small test | core, data, script, draw, system, world, view |
| `android/` | The Java part of the Android app | |
| `third_party/` | `stb_vorbis.c` (public domain) | |
| `tests/` | Small tests of single folders, plain programs that return 0 | |
| `tools/` | Python: the game file, the bytecode, the comparison with GameMaker | |

There are two global variables. `now` (`script/now.h`) is what running scripts always need, where their C++ code can reach it without a pointer. `log_file()` (`core/log.h`) is the file that gets the messages for people besides the error output. One `Engine` struct (`library/engine.h`) holds the parts (`Game`, `Memory`, `Scripts`, `Random`, `Data`, `World`, `Drawing`, `Picture`, `HdView`, `Mixer`, `Files`, `Input`, `Window`, `Clock`) and is passed on by reference.

## Decisions

**Values** have 16 bytes: a kind, and a real, whole number, or pointer. Texts, arrays, structs, methods and instances live in memory with a counter of references. A `Value` in C++ keeps its counter right by itself (constructor, destructor, move), so library code cannot leak or use freed memory. Structures that point at each other in a circle are found by a collector. It compares each counter with the references that come from other containers: what has more of them is held from outside, by a variable of the program, a ds_list or anything else, and stays with all it leads to. So nobody has to tell it what is in use. It only runs between two steps, when enough was made since the last time, and best while the game changes rooms. What has outlived it, mostly the game's data, is left alone until much more has come together.

**Large data** that scripts read from JSON, 47 MB at the start, stays in a tight form. An array or struct in it gets its content when somebody looks into it. Nobody has to know: `Value::array()` and `Value::structure()` see to it. A copy of it (`StructCopy`) is as tight and leaves the original closed. The app reads the JSON a part at a time while its first page goes on, and keeps this form in a file, so that only the first start has to do that ([SYSTEM.md](SYSTEM.md#files)).

**Texts** never change once made. They hold UTF-8 bytes, their length in bytes and characters, and a mark when both are equal, so positions in plain texts need no search. The game file's texts are made once at the start.

**Names of variables** are numbers. Global variables get a fixed place. Instances and structs describe their variables with a shared *shape* (which name has which place), and every instruction that reads or writes a variable remembers the last shape it saw and the place it found. The next time only the shape is compared. GameMaker's own variables of an instance (`x`, `sprite_index`, `alarm` …) are fields of `Instance`; reading a plain field costs no function call. Writing goes through a setter where something else depends on it.

**Scripts** become C++ when the program is built. For comparisons the interpreter can run the scripts in a game file. It translates them on their first call from GameMaker's stack code to instructions with registers. Each place on GameMaker's stack becomes a register, copies that only feed the next instruction disappear, comparing and jumping become one instruction, and kinds known in advance (constants, results of comparisons) need no check. Locals, arguments and temporary values share one block of registers per call. Arguments are not copied: the caller's registers are the callee's arguments. The interpreter jumps from instruction to instruction with computed `goto` where the compiler has it, and with a `switch` elsewhere (browser).

**Errors** do not use C++ exceptions. A function reports an error in the running context and returns. The interpreter looks after each call, unwinds to the script's own `catch` or ends the event.

**Order must not depend on chance**: never on addresses, on the order inside a hash table or on the time of day.

**Floats**: `-ffp-contract=off`, no fast-math. See [LANGUAGE.md](LANGUAGE.md#numbers-that-must-match).

**Memory** goal: under 150 MB with everything loaded. **Start**: under two seconds on a handheld. *Measured* on a PC with the scripts of `game/`: 152 MB after 77 floors, or 231 with the files of the program and what it shares with the graphics driver. While the game reads its level data these are 194 for a moment. To open the game takes 0.3 seconds, to read the level data, 47 MB of JSON, 0.24 at the first start and 0.02 at every later one, because the app keeps what comes of it. The game's own `INIT` needs 0.004 after that. A Cortex-A35 takes about 15 times as long, so there it misses the goal. But the first page goes on all the time: whatever takes long calls `meanwhile` after each of its parts, and `App::go_on` draws the page again if the last picture is a while ago.

## The functions of the library

```cpp
Value string_length(Call& call) {
    return call.text(0).characters();
}
const Function text_functions[] = {
    {"string_length", 1, 1, string_length},  // name, fewest and most arguments
```

`Call` gives the arguments (`call[0]`, `call.real(0)`, `call.whole(0)`, `call.text(0)`, `call.count()`), `self`, `other` and the engine, and `call.fail("…")` reports an error. Reading an argument as another kind follows [LANGUAGE.md](LANGUAGE.md#values). At the start the program looks up every function that the game file names and lists the ones it lacks. Calling one of those is a script error, not a crash.

The game names 439 functions, the test scripts some more. `functions.json` in the reference folder lists them with their numbers of arguments and how often they are used. Write what is on that list, nothing else. Every function also has its place in `compiler/library.txt`. Leave out compatibility with other GameMaker versions: this engine runs this one game file and later versions of our patch.

## Style

- C++17, `namespace beyond`. No exceptions, no RTTI, no iostreams, no `std::function` in code that runs in every step. The standard containers are fine.
- Files stay under about 600 lines and hold one subject. Headers say in a comment what a caller must know, with units and who owns what. Code comments say why, not what.
- Names are plain English words, written out: `picture_count`, not `picCnt`. Types `LikeThis`, functions and variables `like_this`, constants `kLikeThis`.
- Warnings are errors: `-Wall -Wextra -Wpedantic -Wshadow -Wconversion` for GCC and Clang. The code must build with GCC 10, Clang 14, Apple's Clang, MinGW and Emscripten, for 32 and 64 bits.
- Every number of the game file is little-endian and may be unaligned. Read it through `core`.
- Nothing is written that is not needed yet. No abstract base classes with one implementation.

## Building

```
cmake -S engine -B .build/engine -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build .build/engine
```

The scripts in `game/` become part of the program ([COMPILER.md](COMPILER.md)). With `-DBEYOND_SCRIPTS=` it has none and interprets those in the game file, which the [recorded cases](TESTS.md) need.

`-DBEYOND_CHECKS=ON` adds the address and undefined behaviour sanitizers ([TESTS.md](TESTS.md#with-the-sanitizers)). `cmake --build DIR --target script` builds one folder, `test_script` its tests.

## File byte order

`Bytes` reads little-endian numbers even on the Wii U. Use `write_little` for their bytes on disk. A native copy is only safe for a sequence of bytes such as RGBA pixels. `test_core_bytes` checks unaligned numbers and a compressed buffer on either byte order.
