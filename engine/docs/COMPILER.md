# The scripts as C++

The game's scripts lie as text in `game/`. When the program is built, `compiler/` turns them into C++. So a function of the game is a function of the program: it runs faster, and nothing has to be translated on the player's device.

GameMaker's bytecode and the interpreter are still needed for what `game/` does not have: the libraries Input and XZip, which stay in the original's file, and the events of Input's objects. Both ways call each other without knowing it. With `beyond --interpret` everything is interpreted that the game file has, so that both can be compared.

## Building

| Option of CMake | |
| --- | --- |
| `-DBEYOND_SCRIPTS=DIR` | The folder with the scripts, `names.json` and perhaps `additions.txt`. If left out, it is `game/` beside the engine. Or a folder with C++ files that the compiler has made before (it has a `tables.cpp`), for a machine without Python. If it is empty, `-DBEYOND_SCRIPTS=`, the program has no scripts and interprets those of the game file. The [comparison with GameMaker](TESTS.md) needs that, because the scripts in `game/` are newer than the recordings |
| `-DBEYOND_COMPILE_OPTIONS=…` | More options for the compiler, with `;` in between |
| `-DBEYOND_SCRIPT_OPTIONS=…` | More options of the C++ compiler for the scripts only, with `;` in between. `-Os` halves them in the package for handhelds, and they are not measurably slower |

The compiler needs nothing but Python 3.9. It runs again when a script, `names.json`, `additions.txt` or the compiler itself has changed. It writes 24 files of about the same size and `tables.cpp`, and leaves those alone that stay the same. `numbers.json` beside them remembers which script went to which file and which number stands for which name, so a change in one script compiles one or two files again.

By hand:

```
engine/compiler/compile.py --scripts game --names game/names.json --additions game/additions.txt --out DIR
engine/tools/check_source.py game           only looks for mistakes, with --unused also for functions that nobody calls
```

Scripts can lie in one of two layouts: `scripts/NAME.gml` and `objects/OBJECT/EVENT.gml` as in `game/`, or all in one folder under the names of their code in a game file, `gml_GlobalScript_NAME.gml` and `gml_Object_OBJECT_EVENT.gml`.

`names.json` holds the names of the original's objects, sprites, sounds … in their order, and nothing else of the game. So the build needs no copy of the game. `tools/asset_names.py GAME_FILE game/names.json` made it. A name's place is its number, those of `additions.txt` come behind. At the start the program compares the names in its code with the game file, and refuses to run if they differ: `this program was made for another version of the game: its object 12 is …`.

**Words.** `Say("play.curse.buy", {count: 3})` asks for a [text of the game](TEXT.md). `texts.py` runs first and makes the English ones of `game/text/en` a part of the program. The compiler then puts numbers in the place of the key and of the names of the values, so nothing is searched while the game runs.

These mistakes end the build, each with its file and line: what is no GML, functions and enums that nobody defines or that are there twice, texts that do not exist or have other values, too many arguments, variables that nobody sets, members that an enum lacks, events of objects that do not exist, constants and variables of GameMaker that the engine does not have. With `--lenient` they are only reported, and calling such a function is an error of the script when it happens.

`--leave-out PATTERN …` leaves scripts in the game file. That is always done for the two libraries, except for a script of theirs that `game/` has itself, like `__input_config_verbs`.

## How it works

| File in `compiler/` | |
| --- | --- |
| `compile.py` | The command |
| `source.py`, `../tools/gml.py` | Find the texts and read them into trees, with macros put in |
| `names.py`, `constants.txt` | Assets, GameMaker's own variables and constants, members of structs that come from the game's data |
| `library.txt`, `library.py`, `direct.h` | The functions of the library: arguments, answers, effects, and short ways to the busiest ones |
| `texts.py`, `words.py` | The words of the game: the table of the English ones, and what a script asks for |
| `program.py` | The whole game: functions, enums, global variables, members, who calls whom |
| `reader.py`, `parts.py` | What every name in a function means. Makes *parts* out of the trees: `parts.py` lists them |
| `inference.py`, `kinds.py` | Which kinds of values each part and variable can have |
| `effects.py` | What each part reads and changes, whether it can fail, whether the order matters |
| `locals.py` | Which local variables may be read too early, and where C++ declares them |
| `expressions.py`, `statements.py`, `functions.py`, `cpp.py`, `output.py` | Write the C++ |

What the C++ code calls is in `script/`: `native.h` and the headers it includes (short functions for the usual case), `rules.h` (everything else, the same functions that the interpreter uses), `now.h` (what running scripts always need, at a fixed address), `native_code.h` (the tables of functions and events, and how they get into the game).

**Kinds.** A value of a script can be a number, a text, an array … The compiler gives every expression and every variable the set of kinds that it can have, over the whole game: arguments get those of all calls, answers those of all `return`s, a member like `hp` those of everything that any script writes into an `hp`. What is always a number becomes a `double`, always true or false a `bool`, always an int64 (enums) an `int64_t`. Everything else is a `Value`. A function that is also used as a value, by `method`, `script_execute` or as a callback, takes anything, and so does one whose name appears in a script that stays in the game file.

Two things come from outside and have to be written down: members of structs that come from JSON (`FROM_DATA` in `names.py`), and what the library's functions answer (`library.txt`). A script that puts the name of a member together at run time (`struct[$ name] = …`) is not seen either. Variables of structs, instances and `global` always hold a complete `Value`. So a wrong kind can lead to a wrong result or an error of the script, but never to damaged memory. `--check-kinds` finds it, see [below](#finding-a-mistake).

**Variables.** GameMaker's own ones are fields of `Instance`. Global ones have a fixed place in a list. Others are found through the shape of their struct, which the code remembers at `at.NAME`, one place for each variable in each function.

**Calls** of functions with a known name are calls in C++. `self` and `other` are only passed on if the function or one that it calls needs them, as an `Instance&` if they always are one.

## Reading the C++

This script

```gml
/// How bright it is at a place, from 0 to 1.
function Light_At(x, y, night = true) {
    var sum = 0;
    with (oLamp) {
        if (!is_lit) continue;
        var d = point_distance(self.x, self.y, x, y);
        if (d < reach) sum += 1 - d / reach;
    }
    if (night) return min(sum, 1);
    return 1;
}
```

becomes

```cpp
// scripts/Light.gml:2
double Light_At(double x, double y, bool night) {
    static constexpr Here<double> here{"Light_At", "scripts/Light.gml"};
    static struct {
        Place is_lit{0}, reach{1};
    } at;
    if (failed()) return {};
    double sum = 0;  // 3
    for (Instance& lamp : Each<Instance>(oLamp)) {
        IF(5, !yes(get(lamp, at.is_lit))) {
            continue;
        }
        const double d = point_distance(get_x(lamp), get_y(lamp), x, y);  // 6
        IF(7, less(d, get(lamp, at.reach))) {
            sum += 1 - d / real(get(lamp, at.reach));  CHECK(7);
        }
    }
    if (night) {
        return min(sum, 1);  // 9
    }
    return 1;  // 10
}
Value run_Light_At(Call& call) { return Light_At(call.real(0), call.real(1), call.yes(2, true)); }
```

- Numbers in comments and in `CHECK(7)`, `IF(5, …)` are lines of the script.
- `run_NAME` is the way in for everybody who does not know the arguments: the interpreter, the world, `script_execute`.
- `get`, `set`, `change` (for `+=`), `make` (for `a[i] = …`, where the array may be new) reach variables. `get_x(who)`, `set_x(who, value)` reach GameMaker's own ones.
- `add`, `less`, `equal` … stand where the kinds are open. Two numbers are added with `+`. Comparing always asks a function, because numbers that are nearly equal count as equal (`less(a, b)`).
- `real`, `yes`, `text` … turn a `Value` into the type that is needed, as the scripts' rules want it.
- Functions inside of others are called `OUTER_name`, a function without a name gets one from what it is stored in.
- Scripts may use every name but those of GameMaker's constants and owners (`all`, `noone`, `self`, `other`, `global`), which nothing of ours may be called: in one build folder it can be right, in the next one wrong (`tests/native_together.py`). One that already means something, in C++, in our headers (`Place`, `Call`) or in what the compiler writes itself (`less`, `value_1`), gets a `_` behind it, and one that begins with `__` a `u` in front. `cpp.py` reads the headers for this each time, so a new name in them needs no entry anywhere. Macros of the system can come from anywhere, so a file takes back those that it needs as names, with `#undef` at its beginning.
- `Lent` arguments are those of library functions: the value stays with the caller, nothing is counted. `Given` are the arguments of a function that uses `argument[n]`.
- `value_1`, `value_2` … are parts that had to be worked out first.

**Order.** GameMaker works out the arguments of a call from the last to the first ([LANGUAGE.md](LANGUAGE.md#values), Order). C++ does not promise any order. So if one part changes what another one reads, the compiler puts those that come first into `value_1` … before the statement. `conflict` in `effects.py` decides that.

**Errors** set a flag, `failed()`. After that nothing has an effect any more: functions of the library do nothing, variables keep their value. So the code only has to look after each statement that can fail, before a decision and in loops. `CHECK(line)` notes the place for the report and leaves the function. A function that is called with a failed argument leaves at once. Functions that cannot fail are called without `CHECK`.

**A loop over instances** (`Each`) goes through those that were there at its start, as `with` does.

## Joining the game

`join(code, game, error)` (`script/native_code.h`) runs before the scripts are loaded. It compares the names, and gives each object that has scripts its events: they take the place of all events that the object has in the game file ([ADDITIONS.md](ADDITIONS.md)). The start codes of the scripts follow in the order of the original, new ones behind them. From then on every function has one entry in the table of functions, with C++ code or bytecode or both, and whoever calls it finds the right one there.

Only one game can run at a time, because the code keeps what it remembers in variables of its own. Another one can follow in the same program: `now.game` counts them, and what was remembered in an earlier one is looked up again.

## What it brings

Tours of all 13 floors on a PC (Core Ultra X7 358H), in milliseconds, with everything that the library does for the scripts:

| | C++ | interpreted |
| --- | --- | --- |
| The scripts of a step, average of a tour | 0.110 | 0.163 |
| … on the quickest floor (1) and the slowest (12) | 0.068, 0.156 | 0.107, 0.243 |
| … of a quiet step (the median) | 0.047 | 0.062 |
| … of the longest step, which makes the dungeon | 42 | 65 |
| The scripts of a picture, average | 0.140 | 0.184 |
| … of a quiet picture | 0.047 | 0.072 |
| Start of the program | 76 | 78 |

Of the processor time of a tour, 10 % are the scripts themselves and 7 % is the interpreter, which Input still needs: 8,200 instructions in every step. If Input was in `game/` as well, a quiet step would take 0.029 ms. That has been tried, and all cases stay equal. The rest is the library, the memory of values and the graphics driver.

The scripts are 7.2 MB of machine code and 0.6 MB of constants on 64-bit ARM. The compiler takes 5 seconds, and building the whole program 2 to 3 minutes with 3 jobs, each with up to 0.4 GB of memory.

## Finding a mistake

An error of a script names the function, the file and the line, as with the interpreter. If the game does something wrong without an error:

1. Is it the C++ code? Run the same with `--interpret`. The game file has to have the same scripts, as the test copies do (see [TESTS.md](TESTS.md#the-scripts-as-c)). `tools/check.py --program PROGRAM --with=--interpret CASE` runs a recorded case that way.
2. Which kinds? Build with `-DBEYOND_COMPILE_OPTIONS=--check-kinds`. The program then says when a value has a kind that the compiler has ruled out for it, and where.
3. Did the compiler read the script as GameMaker does? `tests/native_bytecode.py` compares every constant, variable, call and operator with the bytecode, in their order.
4. Does a function of the library do something else when called by its short way? `test_native_direct`, `tests/native_library.py`.
5. `-DBEYOND_CHECKS=ON` finds wrong memory.

To look at the code of a script, search the folder `scripts/` in the build folder for its file and line, as in `grep -n "oLamp/Step_0.gml:3" scripts/*.cpp`. In a debugger the functions are `beyond::game::NAME`.

## Changing it

- **A new function of the library**: write it in `library/` and put its name into `library.txt`, in the group for what it does and answers. If in doubt take the stronger effect (`free`, `looks`, `acts`, `changes`, `runs`) and `?`. `tests/native_library.py` says what is missing or different.
- **A short way**: an `inline` function in `direct.h` with the same name, and a line in `tests/native_direct.cpp`. It pays off for functions that do less than the call itself. `place_meeting`, shaders, tile maps and drawing have none on purpose.
- **A constant of GameMaker**: `constants.txt`. **One of its variables**: `OWN` in `names.py`, and the field or function in `script/variables.cpp` or `library/`. A function that reads one must not change anything, both ways of running scripts rely on that.
- **Data from a new JSON file** whose members scripts also write or use as numbers: `FROM_DATA` in `names.py`.

What scripts of ours have to look out for:

- `instance_create_layer(…, struct)` needs the struct in curly braces, or a local variable that was given one, so that the compiler sees which variables the instance gets.
- The values of an enum have to be whole constants.
- A function of the library wins over a function of the game with the same name.
