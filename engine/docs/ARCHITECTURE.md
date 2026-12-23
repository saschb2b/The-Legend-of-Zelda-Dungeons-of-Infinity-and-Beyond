# Architecture

One program, `beyond`, runs the game file that the player already has. It reads the file, gives every part of it a form that is fast to use, and then runs the game's scripts, world, picture and sound at 60 steps a second. Nothing of the game is inside the program.

What counts, in this order: the game behaves as in GameMaker's own player, it runs smoothly on weak handhelds, the code is easy to read and change, it builds for every platform.

## Folders

Each folder is a library of its own in the build. A folder may only use those left of it in its line.

| Folder | What it does | May use |
| --- | --- | --- |
| `core/` | Texts, numbers, random numbers, trigonometry, zlib, base64, PNG, reading bytes, log. No knowledge of the game | |
| `data/` | The game file as plain structs: sprites, sounds, objects, rooms, code … | core |
| `script/` | Values and their memory, translation of the bytecode, the interpreter, errors, the table of functions | core, data |
| `sound/` | Mixer, WAV and Ogg Vorbis | core |
| `draw/` | OpenGL: textures, surfaces, shaders, batches. Then sprites, text, shapes and tiles on top of them | core, data |
| `system/` | SDL: window, input, sound device, files, clock, platform differences | core |
| `world/` | Instances, lists, events, rooms, layers, cameras, collisions, sequences | core, data, script, draw |
| `library/` | The functions that scripts call, one file for each subject | all of the above |
| `app/` | Command line, start, the frame loop, test options, `main` | all |
| `third_party/` | `stb_vorbis.c` (public domain) | |
| `tests/` | Small tests of single folders, plain programs that return 0 | |
| `tools/` | Python: the game file, the bytecode, the comparison with GameMaker | |

There are no global variables. One `Engine` struct owns the parts (`Game`, `Memory`, `Scripts`, `World`, `Drawing`, `Mixer`, `Files`, `Input`, `Clock`) and is passed on by reference.

## Decisions

**Values** have 16 bytes: a kind, and a real, whole number, or pointer. Texts, arrays, structs, methods and instances live in memory with a counter of references. A `Value` in C++ keeps its counter right by itself (constructor, destructor, move), so library code cannot leak or use freed memory. Structures that point at each other in a circle are found by a collector. It compares each counter with the references that come from other containers: what has more of them is held from outside, by a variable of the program, a ds_list or anything else, and stays with all it leads to. So nobody has to tell it what is in use. It only runs between two steps, when enough was made since the last time, and best while the game changes rooms. What has outlived it, mostly the game's data, is left alone until much more has come together.

**Large data** that scripts read from JSON, 47 MB at the start, stays in a tight form. An array or struct in it gets its content when somebody looks into it. Nobody has to know: `Value::array()` and `Value::structure()` see to it.

**Texts** never change once made. They hold UTF-8 bytes, their length in bytes and characters, and a mark when both are equal, so positions in plain texts need no search. The game file's texts are made once at the start.

**Names of variables** are numbers. Global variables get a fixed place. Instances and structs describe their variables with a shared *shape* (which name has which place), and every instruction that reads or writes a variable remembers the last shape it saw and the place it found. The next time only the shape is compared. GameMaker's own variables of an instance (`x`, `sprite_index`, `alarm` …) are fields of `Instance`; reading a plain field costs no function call. Writing goes through a setter where something else depends on it.

**Scripts** are translated on their first call from GameMaker's stack code to instructions with registers. Each place on GameMaker's stack becomes a register, copies that only feed the next instruction disappear, comparing and jumping become one instruction, and kinds known in advance (constants, results of comparisons) need no check. Locals, arguments and temporary values share one block of registers per call. Arguments are not copied: the caller's registers are the callee's arguments. The interpreter jumps from instruction to instruction with computed `goto` where the compiler has it, and with a `switch` elsewhere (browser). The translated code is plain data, so that machine code can be made from it later.

**Errors** do not use C++ exceptions. A function reports an error in the running context and returns. The interpreter looks after each call, unwinds to the script's own `catch` or ends the event.

**Order must not depend on chance**: never on addresses, on the order inside a hash table or on the time of day.

**Floats**: `-ffp-contract=off`, no fast-math. See [LANGUAGE.md](LANGUAGE.md#numbers-that-must-match).

**Memory** goal: under 150 MB with everything loaded. **Start**: under two seconds on a handheld.

## The functions of the library

```cpp
Value string_length(Call& call) {
    return call.text(0).characters();
}
const Function text_functions[] = {
    {"string_length", 1, 1, string_length},  // name, fewest and most arguments
```

`Call` gives the arguments (`call[0]`, `call.real(0)`, `call.whole(0)`, `call.text(0)`, `call.count()`), `self`, `other` and the engine, and `call.fail("…")` reports an error. Reading an argument as another kind follows [LANGUAGE.md](LANGUAGE.md#values). At the start the program looks up every function that the game file names and lists the ones it lacks. Calling one of those is a script error, not a crash.

The game names 439 functions, the test scripts some more. `functions.json` in the reference folder lists them with their numbers of arguments and how often they are used. Write what is on that list, nothing else. Leave out compatibility with other GameMaker versions: this engine runs this one game file and later versions of our patch.

## Style

- C++17, `namespace beyond`. No exceptions, no RTTI, no iostreams, no `std::function` in code that runs in every step. The standard containers are fine.
- Files stay under about 600 lines and hold one subject. Headers say in a comment what a caller must know, with units and who owns what. Code comments say why, not what.
- Names are plain English words, written out: `picture_count`, not `picCnt`. Types `LikeThis`, functions and variables `like_this`, constants `kLikeThis`.
- Warnings are errors: `-Wall -Wextra -Wpedantic -Wshadow -Wconversion` for GCC and Clang. The code must build with GCC 10, Clang 14, MinGW and Emscripten, for 32 and 64 bits.
- Every number of the game file is little-endian and may be unaligned. Read it through `core`.
- Nothing is written that is not needed yet. No abstract base classes with one implementation.

## Building

```
cmake -S engine -B .build/engine -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build .build/engine
engine/tools/check.py language
```

`-DBEYOND_CHECKS=ON` adds the address and undefined behaviour sanitizers. `cmake --build DIR --target script` builds one folder, `test_script` its tests.
