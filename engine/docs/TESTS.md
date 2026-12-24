# Comparing with GameMaker

GameMaker's own handheld player was run with our test scripts, seeds and buttons, and wrote down what happened. `tools/check.py` runs the same cases in our engine and compares line by line and pixel by pixel. That is the definition of correct.

Whoever does not have the recordings can run the small tests, the ones that need no game. GitHub does it for every change, built with GCC and with Clang. `python3 tools/beyond.py check` in the root of the repository runs them together with everything else that a change needs ([GUIDE.md](../../docs/GUIDE.md)):

```
engine/tools/small_tests.py .build/engine
```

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

The scripts in `game/` are newer than the recordings, so `check.py` needs a program that has none and interprets those of the test copies:

```
cmake -S engine -B .build/plain -G Ninja -DCMAKE_BUILD_TYPE=Release -DBEYOND_SCRIPTS= && cmake --build .build/plain
engine/tools/check.py language
```

The usual program does it as well if it is told to: `check.py --program .build/engine/beyond --with=--interpret`. The small tests are the same in both.

`check.py` calls a case `ok` if everything is equal, `near` if it only differs where `tools/known.json` explains it, and BAD otherwise. That file is the list of all differences that stay, with the reason and the lines or the number of pixels that may differ. It has the order of names in a struct's JSON and the bytes of a compressed buffer (`language/*`), one spike (`tour/7`), and in pictures what graphics processors round differently.

In `tour12/13` and `walk/1` the game itself has a mistake and GameMaker's player ended with an error. Ours has to end in the same step.

`tests/core_numbers.cpp` and `tests/world_shapes.cpp` ask the functions of `core/` and `world/shapes.h` directly what `language/random`, `shuffle`, `math`, `strings` and `probe/collide*`, `masks`, `edge`, `motion`, `v*` hold. They need no running engine, only the reference folder: `DIR/test_world_shapes .build/reference`. `tests/recordings.h` reads the recorded lines, also for further tests.

`DIR/test_data_game .build/reference` reads every game and sound file of the reference folder, and damaged copies of them. `tests/data_compare.py DIR .build/reference` compares every number that `data/` reads with `tools/gamefile.py`, and the pictures, zlib and base64 of `core/` with Python's (it needs Pillow).

The original and our additions need `original/game.droid`, `original/zeldadoi.zip` and `additions/` in the reference folder. The last has the additions as they were for the recorded game, in the present format.

- `tests/data_compare.py DIR .build/reference additions` packs these and `game/`, and calls `test_data_additions`. The original with the old pack has to be the recorded game: every number, every pixel, the length of every sound. Every word of the list is broken once, then the whole pack at random. Python then compares every value of the original with the pack of today, done a second time from the text and the pictures. `DIR/test_data_additions damage .build/reference PACK 4000` with `-DBEYOND_CHECKS=ON` looks for wrong memory.
- `DIR/test_draw_additions .build/reference DIR/compare/additions/old.pack DIR/compare/additions/new.pack` draws the new sprites, fonts and tiles with Mesa's software renderer.
- `DIR/test_core_archive` makes ZIP files, whole and in pieces, hostile and damaged. `tests/data_compare.py DIR .build/reference archive` compares with Python's `zipfile`.
- `DIR/test_system_package [FOLDER]` reads small packages. `DIR/test_system_package all FOLDER UNPACKED` compares every file and many searches in the real one with what `unzip` made of it.
- `DIR/test_app_setup [FOLDER]` makes `zeldadoi.port` from a small package, in pieces of all sizes, broken off, damaged, with a full disk, and measures the memory. `DIR/test_app_setup package zeldadoi.zip zeldadoi.port [FOLDER]` does it with the real one, `slow` instead of `package` only says how long the program stands still, for a slow disk like one that Docker makes with `--device-write-bps /dev/DISK:10mb`.
- `DIR/test_app_run .build/reference FOLDER zeldadoi.zip PACK` also installs the real package and runs the game out of it.

`DIR/test_world_stage .build/reference FOLDER [CASE …] [--time]` runs recorded cases like `check.py`, but in one process, without a window, a graphics driver and sound: also in a debugger and with `-DBEYOND_CHECKS=ON`, where `lists`, `probe`, `trace` and a few of `tour` and `walk` should report nothing after a change in `world/`. Without a name it takes `lists`, `probe` and `trace`. It shows the first lines that differ and leaves out pictures. OpenGL is there replaced by functions that do nothing, and all pixels that are read back are white (`tests/blind_gl.h`), because the game makes masks out of surfaces that it has filled with white. `--time` says how long the steps took without the drawing, and the questions about collisions in them.

This is also the test for other processors, because it needs nothing but the reference folder. Of a build for the browser (32 bits) node runs it, like most small tests: `node DIR/test_world_stage.js .build/reference FOLDER lists probe trace tour walk`. A build for ARM runs with `qemu-aarch64`, a tour takes some ten seconds. On both every case is equal, with the scripts of the game file and with those that were [compiled into the program](#the-scripts-as-c).

The programs for Windows run on Linux with Wine, a hidden display (`Xvfb`) and Mesa. All small tests that are built for Windows are right there, and the cases are as on Linux: give `check.py --program` a script that says `exec wine beyond.exe "$@"`. What to look at when one is not: the functions of Microsoft's and MinGW's C library, which come close where others are exact (`core/fused.h`) or lack something (`strftime` with `%e`).

An emulated phone shows what only Android can do wrong: whether the program and `engine/android/` find each other, the buttons, the clipboard, the network. It needs `-gpu swangle`, because the emulator itself ends with the first pictures of the game if it draws with its older `swiftshader`. In an app that is made with `android:debuggable="true"` `adb shell run-as io.github.saschb2b.beyond` reads `files/log.txt` and puts `zeldadoi.port` beside it. `adb shell settings put global auto_time 0` and `adb shell cmd alarm set-time 1420070400000` make it 2015, so that no certificate is valid any more: the original has to come all the same.

`test_world_bodies` and `test_world_tree` need neither the game nor the recordings. They ask the boxes of instances and their search tree for hits after thousands of random changes, and compare with looking at each instance by itself.

`tests/script_values.cpp` and `tests/script_calls.cpp` need neither the game nor the recordings: values, circles, shapes and JSON, then calls, errors, `with` and constructors in small scripts that are written in GameMaker's instructions (`tests/script_maker.h`). The others need the reference folder:

- `DIR/test_script_translate .build/reference` translates every script of the four games. `DIR/test_script_translate show GAME NAME` prints a function, GameMaker's instructions with ours below them.
- `DIR/test_script_battery .build/reference` runs the start codes and the parts of `language` and `probe` that try the language. `tests/script_library.h` has stand-ins for the world and the functions of other folders.
- `DIR/test_script_speed .build/reference` measures the start, a new dungeon, a step of everything in it and some functions. With a name as second argument it prints which instructions and functions ran how often.
- `DIR/test_script_nonsense .build/reference` runs all code of the game with values that make no sense, while the functions of the library give anything, fail and change what they can. Afterwards nothing may be lost or let go of twice. Run it after every change in `script/`, also with `-DBEYOND_CHECKS=ON` and with other seeds (second argument). It needs Linux. `test_native_nonsense` does the same with the scripts as C++ code, see [below](#the-scripts-as-c).

For numbers, texts and data there are two tests. Both run on the real game file and write to `FOLDER`, which has to be empty:

- `DIR/test_library_data .build/reference FOLDER` runs the start codes and `INIT` and says how long they take. Then it runs all parts of `language` and the parts `w*` of `probe` in one go, and compares what they write byte by byte with the recordings. With a part of a name as third argument, like `math`, it runs only those and prints every line that differs. It leaves out what is known to differ: three lines with the order of a struct's names and one with the size and checksum of a compressed buffer.
- `DIR/test_library_files .build/reference FOLDER` asks what no recording has: lists, maps, queues and grids at and beyond their ends, all types of buffers, checksums, text files, large JSON files read ahead and kept, ini files that players have edited, an old `Users` file with base64, zlib and JSON, names of files, the calendar from 1970 to 2101.

`tests/library_engine.h` makes an `Engine` for the tests of `library/`: the real game file, no window, no OpenGL, no sound device. `DIR/test_library_system .build/reference FOLDER` calls all functions for sound, controllers, keyboard, pointer, window and system like a script does, and says which names of the game nobody knows. `DIR/test_app_run .build/reference FOLDER` runs the whole program several times in a row: game files that are missing or damaged, the options for tests, script errors, the end. Both write to `FOLDER`.

`DIR/test_library_frame .build/reference FOLDER [FLOOR]` goes through the rooms of a floor (1 to 13) as `screens/floor-*` do, with Mesa's software renderer and no window. It counts the calls of OpenGL and measures the processor time of the pictures, and tries the place where the HD-2D view takes over layers and single things. `FOLDER` has to be empty, else an earlier game goes on. The results are in [PICTURE.md](PICTURE.md#speed).

The HD-2D view has no recordings of GameMaker to be compared with, because it is ours. These look after it ([VIEW.md](VIEW.md#tests)):

- `test_view_cells`, `test_view_relief`, `test_view_props`, `test_view_shapes`, `test_view_plants`, `test_view_light`, `test_view_place`, `test_view_quality`, `test_view_arcade`, `test_view_wind` and `test_view_rain` need neither the game nor a window: what tiles mean, walls, scenery, pots and chests, lamps, moods, the title's place, the choice of quality, the small games on the screens of the arcade, their light and its carpet, wind and rain.
- `test_view_hangings` hangs every light, curtain and decoration everywhere on the walls of some small rooms: nothing may lie beside its wall, behind another one or over a top. With the folder of room shapes in `ROOMS` it takes these.
- `test_view_rooms` looks for every light, curtain, decoration and door of a room: none may be hidden, and each has its wall. It also looks at the room from where the camera stands and counts the places where nothing is, gaps between two stones for example. With a folder of rooms that the stage command `keep` has written in `KEPT` it goes through these.
- `test_view_stones` builds a small room of every kind of dungeon, with one floor and with two, with cracks and pilasters on all four walls: no gaps, nothing that reaches out over the floor, not too many faces, and the same stones each time. Every corner knows its place on its stone, stones differ in length unless the game has drawn them smooth, and the pattern on them fits at its edges. Folds and thorns hang along the whole wall and end where their style says. Every block of a crown with eyes has one in its middle, the ledge above is cut at the same places, and the pale line around a room has no gap and leaves out the ways to other rooms. Each rock of a crown of peaks has its point before the wall and its light face on the wall's top, round boulders stand out furthest in their middle, and the upper faces of pebbles fall away towards their ends. No mark on worked stone is long enough to be taken for a crack, and only the bricks around a lower floor have the light by which the shader knows them. The walls of the last floor take part like those of every kind.
- `test_view_doors` builds the frames and leaves of doors, posts, rails, low walls, borders with their steps, rims and the fronts of cells for every kind of dungeon and on all four walls: they keep to their place and leave the way free, no face is there twice, and the lighter qualities have fewer.
- `test_view_models` builds every piece of furniture, every pillar and statue and nearly every decoration of every kind of dungeon, the large carvings of the fortress, the guards of the doors to a boss, and what lies on furniture: they have the colours of their own drawing, and bottles, tools and bones lie on the tops, neither in them nor above them.
- `test_draw_kept_programs` asks what comes out of the file with translated shaders when it is whole, cut off, damaged or from another driver. `test_draw_graphics` does the same with a real driver.
- `tools/lost.py [PLACE …] [--quality 0,1,2,3,4]` takes the OpenGL context away in a room, at a door, in the bag, the map, the title and more, and compares every picture after it with a game that has lost nothing ([PICTURE.md](PICTURE.md#a-lost-context)). It has to say "same" everywhere. `test_draw_lost` does it without the game.
- `test_draw_recordings` tries what the view needs of `Graphics`: drawings that are kept and drawn later, shaders in place of others, meshes, surfaces with less detail. No game, no window.
- `DIR/test_view_shaders [REFERENCE]` asks OpenGL ES 2 to take every shader of the view in every quality, and counts what each needs: no graphics processor has to offer more than eight textures and eight rows of numbers from the corners to the pixels. With `old` as its last word it asks an OpenGL 2.1 that is like that of macOS.
- `DIR/test_view_frame .build/reference FOLDER [FLOOR] [WIDTH HEIGHT] [shaders | hardware]` goes through the rooms of a floor like `test_library_frame`, in all four qualities. It counts what the view asks of OpenGL, and fails if it asks for too much or leaves something behind. With `title` for FLOOR it plays today's title and not the recorded game: that needs `original/game.droid` and the pack that `tools/scene.py --build` has made in `DIR/stage`. `DIR/test_view_frame ORIGINAL FOLDER FLOOR WIDTH HEIGHT DIR/stage/beyond.pack` plays the game that players have, and there `6:7` for FLOOR stays in that one room and goes to nine places of it.
- `DIR/test_view_growth .build/reference FOLDER [MINUTES]` stays for a while in the title, the menu, the storm, a room in every quality and in the flat view, the village and the arcade, and changes between them. No picture may send more vertices than those before it, nothing may be made again and again without being removed, and the memory stays what it is. No picture may have to wait for a shader, and the title only goes on when its place is there. It needs what `test_view_frame … title` needs.
- `NovaUI_Check` runs in the game and asks what messages, names and prices over the picture have to keep to ([INTERFACE.md](INTERFACE.md#looking-at-it)).
- `tests/own_rooms.py DIR/beyond DIR/stage/beyond.pack ORIGINAL [FLOOR …]` plays floors with the rooms that we have built anew and with the author's ([ADDITIONS.md](ADDITIONS.md#rooms-of-our-own)). Every other room has to be the same: what is in it, its tiles, its doors, and what the game answers there with the same dice. The room that has the door to ours, and no other, has things of ours before it.
- `tests/walks.py DIR/beyond DIR/stage/beyond.pack ORIGINAL [--view]` lets Link walk from the door of the arcade to everything that there is to do, and back. He has to arrive, soon, on a way that is wide enough for two, and where a machine has a screen it has to open. `PLACES` in it lists the rooms and their things.
- With and without the view the game has to write the same. Put `HD2D="1"` or `"0"` into `options.ini` of a recorded case and compare what comes out.

`tests/network.py DIR` loads from a server that does wrong whatever a server can do wrong (`tests/bad_server.py`: slow, broken off, led in a circle, a certificate of tomorrow …), once with `curl`, once with GNU's `wget`, once with BusyBox's. It looks whether the bytes, the reason and the program that loads are right, and that no call takes longer than a tenth of a second. The same for a program for Windows, with a container that trusts the test's certificate: `tests/network.py --with CERTIFICATE docker exec NAME wine test_system_download.exe`.

What the app does with it ([SYSTEM.md](SYSTEM.md#the-app)) is tried in three steps:

- `test_app_first_start`, `test_app_update_steps`, `test_app_releases`, `test_app_standstill` and `test_app_first_page` ask what decides, without a network, a window or a clock. `test_library_pace` and `test_library_device_report` do the same for what a device says about itself, and `test_system_device` prints what this one is called. `test_app_releases LIST VERSION` prints the notes since this version out of a real answer of GitHub. `test_app_home` starts a few times in a folder of its own, ends as it should or not, and reads both logs.
- `tests/first_start.py DIR [zeldadoi.zip]` and `tests/updates.py DIR` run small programs that load the original and a new version of themselves from the bad server. They are killed at any moment, started twice at once, get a full disk, a folder without permission, a network that comes back. Afterwards `zeldadoi.port` is right or not there at all, and a program is there that starts, the old or the new one. `updates.py --with` does it on another system, like `network.py`.
- `tests/opened_by_player.py DIR/beyond zeldadoi.zip PACK` opens the whole program without a folder: B while it loads, the first start, a later one that must not ask anybody and takes the level data that was kept, damaged ones, a damaged game, no network, and at the end a new version that the player installs from the menu. After each start it looks how the log ends and whether the one before is kept. `--with` runs it on another system too.

All three are part of `tools/small_tests.py` but for the last one, which needs the original.

`tests/system_*.cpp`, `test_app_options`, `test_app_setup`, `test_app_screen` and `test_app_touch` need neither the game nor the recordings, and no window appears. With `-DBEYOND_CHECKS=ON` the ones that open a window (`test_app_screen`, `test_app_touch`, `test_app_run`) end with a report of 500 to 900 bytes that were never given back. These are Mesa's. `test_system_clock` plays against simulated displays, `test_system_clock all` prints what it found for each. `test_system_controllers` makes controllers inside SDL (2.24 or newer). `test_system_touch_controls` puts the buttons for touch screens on some 1,500 screens, compares their places and movements with those that Chrome gave the website's, and lets random fingers play for a million steps. A picture with them: `beyond --touch 3 --screen 2400x1080 --hidden --steps 100 --shots 99 FOLDER`. `test_system_files full FOLDER` fills a small disk, for example one that Docker makes with `--tmpfs /small:size=2m`.

The sound thread and the game's thread share the mixer without locks. After a change there build with `-DCMAKE_CXX_FLAGS=-fsanitize=thread` and run `test_sound_threads`, `test_sound_mixer` and the program itself for a minute, without `--hidden` and `--steps`, because these leave the sound device out. `TSAN_OPTIONS=ignore_noninstrumented_modules=1` keeps the graphics driver's threads out of the reports, on new kernels it only starts with `setarch -R`. There is nothing to report now.

Good order while building: `language`, `probe/v probe/w`, `probe/collide probe/masks probe/edge`, `lists probe/order probe/steps`, `trace`, `tour/1`, all tours and walks, `pictures`, `screens`.

Pictures were recorded with Mesa's software renderer and are only compared with it. Every pixel has to be the same, to the last step of its colour. A graphics card rounds differently, with it nearly every picture differs by some hundred pixels, and with a processor that cannot multiply and add in one step (FMA) some twenty differ in each. For everything else the graphics card gives the same results and is 40 times faster:

```
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy engine/tools/check.py language lists probe tour trace walk                 about a minute
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 engine/tools/check.py pictures screens     about ten minutes
```

The player that was recorded ran on a 64-bit ARM processor with Mesa 22.3. On a PC some of the picture cases are `near`, because Mesa rounds in other places there. `tools/check_arm.sh REFERENCE BUILD CASE …` makes a computer like the recorded one inside Docker, with an emulated processor. There every pixel that we compared is the same: all of `pictures/*`, the menus, the water of the title and the fading titles of the floors. It is slow. Take it for a picture that differs on a PC when nobody knows why: if it also differs there, we have a mistake.

The recordings were made with a file `patch-version.txt` (`2.2.4`) beside the game, which the menu shows. `check.py` puts it into the save folder.

`tools/check.py` keeps what each case wrote under `.build/check/NAME`, with the exact command in `command.txt`. For pictures it puts GameMaker's, ours and the difference side by side.

`tools/random_play.py PROGRAM PROGRAM` plays all floors with random buttons and compares what two programs write: one with interpreted and one with compiled scripts, or one with a change and one without it. `--things` also gives Link items and puts enemies beside him, `--view` switches the HD-2D view on. No recording says what is right there, but it runs more of the game than the cases do. With one program that was built with `-DBEYOND_CHECKS=ON` it looks for mistakes in the engine. The script errors that it lists are mostly the game's own: `--things` gives it combinations that its author never saw.

`tools/soak.py` lets today's game play itself for a long time on every floor: Link walks from room to room, fights, uses what he has, opens pages, dies and begins again, with another hero, size and quality in every game, some of them on a phone that turns or with an OpenGL context that gets lost. It is the only test on the real clock, and it holds the program for a moment again and again. All others count steps, so in them a gliding camera stops at the same few places every time, and an endless loop at the places between them was in `main` for a day. When nothing is heard of a program for 30 seconds the tool says in which function it is. Two minutes on every floor are enough for a change in `view/` or `library/`, and half an hour for a release: `--minutes 10 --seeds 1,2`.

## The scripts as C++

For this comparison the program needs the scripts of the test copies. `scripts/copies.py engine` in the reference folder writes them as text, each copy with its `names.json`: `scripts/oracle`, `scripts/pictures` and `scripts/trace`. Each becomes a program of its own:

```
cmake -S engine -B .build/oracle -G Ninja -DBEYOND_SCRIPTS=$PWD/.build/reference/scripts/oracle \
  '-DBEYOND_COMPILE_OPTIONS=--lenient;--leave-out;LinkSprites_*;__LinkSprites'
cmake --build .build/oracle
engine/tools/check.py --program .build/oracle/beyond language lists probe tour tour12 walk
```

`pictures` is for the cases `pictures` and `screens`, `trace` for `trace`. `trace` was recorded with an older test script, so more has to stay in its game file: add `;__Init;__Users;DialogueBoxes;oInit;oRender;oNovaStage;oNovaProbe;oNovaChild;oNovaOther`. What is left out is interpreted. `--lenient` is there because these scripts have some mistakes of the author, like a call of a function that he never wrote.

`test_world_stage` in the same folder has these scripts, too. `check.py --with=--interpret` runs the same program with its interpreter. Both ways have to write the same files, whether a case is equal to GameMaker or not: give each a folder with `--keep` and compare them with `diff -r -x command.txt`. Over all 146 cases only the words of two error reports differ (`tour12/13`, `walk/1`).

- `tests/native_mistakes.py` needs nothing. It lets the compiler read scripts with every mistake that it knows, and looks whether it names the right line.
- `tests/native_names.py [COMPILER]` needs a compiler for C++. It calls functions, variables, enums and objects of a script like everything that already has a meaning in C++, in our headers or as a macro, some 2,900 names, and lets C++ check the code. `--every-way` tries each name for each kind of thing.
- `tests/native_together.py [COMPILER]` puts all scripts into one C++ file and compiles it, because a build spreads them over some files and an argument called like a constant can be right there for weeks.
- `tests/native_shaders.py` needs nothing. It reads the shaders and asks that every variable outside of their functions has a constant value where it is declared. What has none is different in every run and on every graphics chip: black specks where no branch sets it.
- `tests/native_bytecode.py GAME_FILE SCRIPTS NAMES.json` needs no program. It compares how the compiler has read the scripts with GameMaker's bytecode of the same scripts: every constant, variable, call and operator in its order. Of the recorded game all 3587 pieces of code are equal, those of the libraries included. Of the test scripts 3 are not, because GameMaker has worked out `7 div 2` and `-1 / 3` itself and makes a struct inside of an array somewhere else. Give it the same `--leave-out` as above.
- `tests/native_library.py` compares `compiler/library.txt` and `compiler/direct.h` with the tables of `library/`: missing functions, numbers of arguments, short ways without a test.
- `DIR/test_native_direct .build/reference FOLDER` calls the busiest functions of the library by their short way and by their long one, with 146,000 combinations of arguments. Then it starts a second game in the same program.
- `DIR/test_native_nonsense .build/reference [SEED]` runs every function and event of the C++ code with values that make no sense, in a program that was built with the scripts of `oracle`. For those of `game/` give it a folder whose `game/oracle.droid` is the original game file, with our additions beside it as `game/beyond.pack` (`tools/additions.py`). The functions of the library do their worst, but only what `library.txt` allows them: a function that changes variables without saying so there can leave the C++ code with a value that is gone. Run it with `-DBEYOND_CHECKS=ON` after every change in `script/native*`, `direct.h` and the half of the compiler that writes C++.
- `DIR/test_native_join` needs no game. It puts C++ code into a small game that has scripts of its own: which names have to agree, whose events count, and that both kinds of code call each other.
