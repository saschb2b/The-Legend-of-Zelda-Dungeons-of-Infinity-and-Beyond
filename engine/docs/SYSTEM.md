# The system: program, input, sound, files

## Platforms

First: Linux handhelds with 64-bit ARM (PortMaster, ROCKNIX), Linux, Windows, the browser (Emscripten) and Android. Then: Nintendo Switch, iPhone, PS Vita, PlayStation 4 and 5.

SDL2 is the only library the engine needs, 2.0.14 or newer: window, OpenGL ES context, controllers, touch, sound output, files of the program. All calls to SDL stay in `system/`, and so does everything that differs between platforms. Below that, code is the same everywhere. No threads except SDL's sound callback and, where it helps, one that decodes music.

The picture uses OpenGL ES 2.0 (WebGL 1). On a PC a normal OpenGL context with the same functions also works. OpenGL functions are loaded with `SDL_GL_GetProcAddress`. Newer versions (ES 3) may be used where present, but nothing may need them. Mesa, the driver of most PCs with Linux, allows more than the standard. The browser is strict, so a mistake may only show there: for example, a window usually has no alpha and then cannot be copied into a texture that has it.

The browser calls a function for each frame and must never be blocked. So the program is `start()`, `frame()` and `stop()`, on every platform. `run()` in `system/program.h` calls them, in the browser it returns at once and `main()` ends. The page learns the exit code through `Module.onExit`. The browser build needs these options for linking: `-sUSE_SDL=2 -lidbfs.js -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=1MB -sEXIT_RUNTIME` (the usual stack has only 64 KB). On Windows `SDL2::SDL2main` has to be linked before SDL2, it turns the command line into UTF-8.

A handheld without a window system (SDL's driver `KMSDRM`) may have its display built in on its side. The program then draws into a texture and turns that. It takes the angle from Linux's text console, which has to be turned too. `BEYOND_TURN=90`, `180` or `270` (degrees clockwise) in the environment overrides that. `BEYOND_OPENGL=normal` skips OpenGL ES, to look for errors in drivers.

## Time

The game runs 60 steps a second, whatever the display does (`game_get_speed`, `room_speed` can change it). A program never wakes up at exactly the same moment, so dividing the time that has passed would give some pictures two steps and others none, which the eye sees. `Clock` counts the refreshes of the display instead. If its rate is within 5 % of the game's speed (57.2 to 63.1 Hz), every picture shows exactly one new step. A display with another rate shows the newest finished picture. A faster one gets the last picture again (`Screen::show_again`), so that it goes on setting the pace. Before a picture there are at most 4 steps, what a slow device misses beyond that is forgotten. After a pause of more than a quarter of a second the clock starts anew instead of catching up. While the window is minimised or the app in the background nothing runs. `current_time`, `get_timer` and `delta_time` come from the system's clock, with `--fast` or `--steps` from the number of steps, so that tests always give the same result.

## Command line

```
beyond [options] FOLDER
```

`FOLDER` holds the player's unpacked game: `game.droid` (the game file), `audiogroup1.dat`, `audiogroup2.dat`, `data/` and `options.ini`. Files are looked for in the save folder first, then there, whatever the case of their letters. Writing always goes to the save folder.

| Option | Meaning |
| --- | --- |
| `--saves DIR` | Save folder. Default: `beyond` in the place that the system has for apps, like `~/.local/share` or `%APPDATA%` |
| `--screen WxH` | A window of this size. Default: the whole display |
| `--window` | A window instead of the full screen. With this or `--screen` the game's own setting for the full screen changes nothing |
| `--seed N` | `randomize()` uses this number |
| `--steps N` | End after N steps, with the clock running on steps |
| `--input DOWN:BUTTON:UP,…` | Controller buttons held in the steps `DOWN <= n < UP`. A controller called "Script" is connected from the start |
| `--shots N,N,…` | Save the picture shown at the end of these steps as `shot_N.png` |
| `--shots-to DIR` | Where |
| `--set OBJECT.NAME=NUMBER@STEP` | Set a variable of every instance of an object at the end of a step |
| `--game FILE` | Another game file than `game.droid`, for the test copies |
| `--fast` | As fast as possible, no waiting for the display |
| `--hidden` | No visible window, no sound device, and only the controller of `--input`. Needs an SDL with the `offscreen` driver, which the ones for Windows and of Debian 11 lack. The browser does without |
| `--mute` | No sound |
| `--strict` | Stop with code 3 at the first script error |
| `--time` | At the end say how long steps, scripts, collisions and drawing took: average, median, slowest |
| `--help` | List the options |

Steps count from 0. Step 0 is the first one that runs events of the first room, the object `oNovaStage` of the test copies then has `Frame` 0. With `--steps`, `--fast` and `--shots` every step has its picture, and a slow PC runs slower instead of leaving pictures out. Buttons by number, with Nintendo's names: B 0 (south), A 1 (east), Y 2 (west), X 3 (north), L 4, R 5, ZL 6, ZR 7, SELECT 8, START 9, left stick 10, right stick 11, up 12, down 13, left 14, right 15.

`show_debug_message` writes its text as one line to the standard output, right away and without anything around it. The engine's own messages and script errors go to the standard error output. Exit codes: 0 done, 1 cannot start (with one line that says why), 3 script error with `--strict`.

## Input

- The state of buttons, sticks, keys and pointers is taken once before each step. `pressed` and `released` compare with the step before. A press that begins and ends within one step still counts as pressed for one step.
- The game contains the Input library, which reads controllers through `gamepad_*`, the keyboard through `keyboard_*` and the pointer through `mouse_*` and `device_mouse_*`. It decides by itself which device is in use. Do not replace it.
- GameMaker's button numbers: `gp_face1` 32769 (south), `gp_face2` 32770 (east), `gp_face3` 32771 (west), `gp_face4` 32772 (north), `gp_shoulderl` 32773, `gp_shoulderr` 32774, `gp_shoulderlb` 32775, `gp_shoulderrb` 32776, `gp_select` 32777, `gp_start` 32778, `gp_stickl` 32779, `gp_stickr` 32780, `gp_padu` 32781, `gp_padd` 32782, `gp_padl` 32783, `gp_padr` 32784, axes `gp_axislh` 32785, `gp_axislv` 32786, `gp_axisrh` 32787, `gp_axisrv` 32788. Triggers count as pressed from half way and give their value through `gamepad_button_value`.
- Buttons go by their place, not their letter. The game's prompts name them Nintendo's way (B south, A east).
- `gamepad_set_vibration(device, left, right)`: SDL's rumble. On Android without a controller the phone itself.
- `gamepad_get_description` and `gamepad_get_guid` give SDL's name and GUID, `gamepad_get_mapping` its mapping. `gamepad_remove_mapping` and `gamepad_test_mapping` may do nothing.
- Touch: the engine draws and reads the touch controls itself (later, from the current Android app). For now a touch is the pointer.
- Losing the focus releases every button. `os_is_paused` is true for the step after it, `window_has_focus` says whether it is there. After a pause it stays false for one more step, because the Input library only believes in the focus again after a step without it.
- The Input library brings a list of controllers for SDL (`data/controller_db/sdl2.txt`) and would read raw buttons by it, whose numbers differ from ours. `Files::set_stand_in` gives it an empty list, then it uses GameMaker's numbers.
- A controller that comes back gets its old slot. A joystick that SDL does not know gets the usual order of buttons.
- Within the dead zone a stick gives 0, beyond it rises from 0 again: with a zone of 0.2, 0.5 becomes 0.375 (the manual's example). What GameMaker begins with is not known, the game sets 0.
- The game never reads typed text. Phones and Wayland only report it after `keyboard_virtual_show`.

## Sound

- 188 sounds: 19 in `game.droid` (4 Ogg, 15 WAV), 129 effects in `audiogroup1.dat`, 40 pieces of music in `audiogroup2.dat` (Ogg Vorbis, 23 minutes). All have 44100 frames a second. The WAV files hold plain 16 bit samples in one channel. 19 of the Ogg files have two channels, the other 154 one. All files with the same number of channels have the same tables in their headers, so that one decoder can play them all.
- In the list of sounds the pitch is 0 for all Ogg files and 1 for the WAV files, and the length is 0 for the WAV files. Do not use either. The volume is right.
- The last page of an Ogg file says how long it is. ffmpeg (8.0) makes 61 of the files 128 frames shorter and 13 up to 1014 frames longer. Xiph's own library agrees with the files, and so does `sound/`.
- WAV files play from the bytes of the game file. An Ogg file up to 6 seconds plays from its compressed bytes the first time, while the sound thread also decodes it for all later times (12 MB if a player hears every one of them). Longer ones, which are all music, are always decoded while they play.
- The mixer runs in SDL's sound callback, 16 bit or float, stereo, with blocks of about 10 ms. It must never wait for the game and never allocate memory: orders go through a small queue without locks. It adds up all voices at 44100 frames a second and changes only the sum to the device's rate, with a good filter. The sum is limited softly instead of cut.
- A sound with one channel is as loud on both sides as it is in its file. (Not compared with GameMaker, there is no recording of its sound.)
- `audio_play_sound(sound, priority, loops, gain, offset, pitch, …)` gives the number of the voice. The other functions take a sound (all of its voices) or a voice. At most 128 voices, the one with the lowest priority makes room.
- Loudness: voice gain × sound's volume × group gain × master gain. `audio_sound_gain(what, gain, milliseconds)` moves there in a straight line and stays valid for voices that start later when `what` is a sound. A gain also moves on while its voice is paused.
- A voice that has ended is no longer playing at the next step. With `--steps` or `--mute` a voice's time runs with the steps (`Mixer::advance`), so that `audio_is_playing` always gives the same answers. A step is 735 frames.
- `audio_group_load` loads at once and `audio_group_is_loaded` says yes from the next step on.
- `Sound_X` names are assets, `asset_get_index` finds them.
- When the program is paused or in the background, sound stops and goes on afterwards (`Mixer::sleep`, `Mixer::wake`). `SoundDevice` does this by itself for a window that is minimised and an app in the background.
- There may be no device, or it may go away. `SoundDevice` then takes the next one. As long as `update()` says that none plays, the voices' time has to run with the steps.
- SDL gets a power of 2 for the size of a block. With other numbers SDL 2.32 writes behind its own buffer.
- `tests/sound_compare.py` plays every sound and some scenes and compares them with what ffmpeg decodes.

## Files

- Saves: `Users` (an ini with base64, zlib and JSON), `nova-menu.ini`, `options.ini` and a few more. The game writes `Users_Temp` first and renames it. `file_rename` replaces an existing file. A file is complete on disk before it replaces another one.
- Ini files: the names of sections and keys, quotes, order and unknown lines must survive reading and writing, because players keep these files between versions. `ini_open` reads the whole file, `ini_close` writes it if something changed.
- `buffer_compress` gives a zlib stream, `buffer_decompress` reads one. `buffer_save` writes the buffer up to its used size.
- `environment_get_variable`, `parameter_string`, `os_get_info`, `os_get_language`, `os_get_region`: real answers, or an empty text and an empty map. `extension_exists` is false.
- In the browser the save folder is a copy of a database. `Files` writes it there 0.3 seconds after the last change (`FS.syncfs`), and nothing may be read before `Files::ready()`.
- An Android app cannot list its assets. If the game lies there, the names of its files have to stand in `beyond-files.txt` in the same folder, one in each line.

## Tests

`tools/check.py` runs the recorded cases against the program, see [TESTS.md](TESTS.md). Parts that work on plain data (numbers, boxes and shapes, the mixer, PNG, zlib, ini) also have small tests in `tests/` without the game.
