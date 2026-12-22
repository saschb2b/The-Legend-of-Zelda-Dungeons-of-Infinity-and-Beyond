# The system: program, input, sound, files

## Platforms

First: Linux handhelds with 64-bit ARM (PortMaster, ROCKNIX), Linux, Windows, the browser (Emscripten) and Android. Then: Nintendo Switch, iPhone, PS Vita, PlayStation 4 and 5.

SDL2 is the only library the engine needs, 2.0.14 or newer: window, OpenGL ES context, controllers, touch, sound output, files of the program. All calls to SDL stay in `system/`, and so does everything that differs between platforms. Below that, code is the same everywhere. No threads except SDL's sound callback and, where it helps, one that decodes music.

The picture uses OpenGL ES 2.0 (WebGL 1). On a PC a normal OpenGL context with the same functions also works. OpenGL functions are loaded with `SDL_GL_GetProcAddress`. Newer versions (ES 3) may be used where present, but nothing may need them.

The browser calls a function for each frame and must never be blocked. So the program is `start()`, `frame()` and `stop()`, on every platform.

## Time

The game runs 60 steps a second, whatever the display does (`game_get_speed`, `room_speed` can change it). A display with another rate shows the newest finished picture. After a pause of more than a quarter of a second the clock starts anew instead of catching up. `current_time`, `get_timer` and `delta_time` come from the system's clock, with `--fast` or `--steps` from the number of steps, so that tests always give the same result.

## Command line

```
beyond [options] FOLDER
```

`FOLDER` holds the player's unpacked game: `game.droid` (the game file), `audiogroup1.dat`, `audiogroup2.dat`, `data/` and `options.ini`. Files are looked for in the save folder first, then there, whatever the case of their letters. Writing always goes to the save folder.

| Option | Meaning |
| --- | --- |
| `--saves DIR` | Save folder. Default: the platform's own for the app |
| `--screen WxH` | Size of the window. Default: the whole display |
| `--window` | A window instead of the full screen |
| `--seed N` | `randomize()` uses this number |
| `--steps N` | End after N steps, with the clock running on steps |
| `--input DOWN:BUTTON:UP,…` | Controller buttons held in the steps `DOWN <= n < UP`. A controller called "Script" is connected from the start |
| `--shots N,N,…` | Save the picture shown at the end of these steps as `shot_N.png` |
| `--shots-to DIR` | Where |
| `--set OBJECT.NAME=NUMBER@STEP` | Set a variable of every instance of an object at the end of a step |
| `--game FILE` | Another game file than `game.droid`, for the test copies |
| `--fast` | As fast as possible, no waiting for the display |
| `--hidden` | No visible window and no sound device (SDL's `offscreen` and `dummy` drivers) |
| `--mute` | No sound |
| `--strict` | Stop with code 3 at the first script error |
| `--time` | At the end say how long steps, scripts, collisions and drawing took: average, median, slowest |

Steps count from 0. Step 0 is the first one that runs events of the first room, the object `oNovaStage` of the test copies then has `Frame` 0. Buttons by number: B 0, A 1, X 2, Y 3, L 4, R 5, ZL 6, ZR 7, SELECT 8, START 9, left stick 10, right stick 11, up 12, down 13, left 14, right 15.

`show_debug_message` writes its text as one line to the standard output, right away and without anything around it. The engine's own messages and script errors go to the standard error output. Exit codes: 0 done, 1 cannot start (with one line that says why), 3 script error with `--strict`.

## Input

- The state of buttons, sticks, keys and pointers is taken once before each step. `pressed` and `released` compare with the step before. A press that begins and ends within one step still counts as pressed for one step.
- The game contains the Input library, which reads controllers through `gamepad_*`, the keyboard through `keyboard_*` and the pointer through `mouse_*` and `device_mouse_*`. It decides by itself which device is in use. Do not replace it.
- GameMaker's button numbers: `gp_face1` 32769 (south), `gp_face2` 32770 (east), `gp_face3` 32771 (west), `gp_face4` 32772 (north), `gp_shoulderl` 32773, `gp_shoulderr` 32774, `gp_shoulderlb` 32775, `gp_shoulderrb` 32776, `gp_select` 32777, `gp_start` 32778, `gp_stickl` 32779, `gp_stickr` 32780, `gp_padu` 32781, `gp_padd` 32782, `gp_padl` 32783, `gp_padr` 32784, axes `gp_axislh` 32785, `gp_axislv` 32786, `gp_axisrh` 32787, `gp_axisrv` 32788. Triggers count as pressed from half way and give their value through `gamepad_button_value`.
- Buttons go by their place, not their letter. The game's prompts name them Nintendo's way (B south, A east).
- `gamepad_set_vibration(device, left, right)`: SDL's rumble. On Android without a controller the phone itself.
- `gamepad_get_description` and `gamepad_get_guid` give SDL's name and GUID, `gamepad_get_mapping` its mapping. `gamepad_remove_mapping` and `gamepad_test_mapping` may do nothing.
- Touch: the engine draws and reads the touch controls itself (later, from the current Android app). For now a touch is the pointer.
- Losing the focus releases every button. `os_is_paused` is true for the step after it, `window_has_focus` says whether it is there.

## Sound

- 188 sounds: 19 in `game.droid` (4 Ogg, 15 WAV), 129 effects in `audiogroup1.dat`, 40 pieces of music in `audiogroup2.dat` (Ogg Vorbis, 23 minutes). Effects are decoded once, together about 20 MB. Music is decoded while it plays, from memory.
- The mixer runs in SDL's sound callback at the device's rate, 16 bit or float, stereo, with blocks of about 10 ms. It must never wait for the game: commands go through a small queue without locks. Rates are changed with linear interpolation or better. The sum is limited softly instead of cut.
- `audio_play_sound(sound, priority, loops, gain, offset, pitch, …)` gives the number of the voice. The other functions take a sound (all of its voices) or a voice. At most 128 voices, the one with the lowest priority makes room.
- Loudness: voice gain × sound's volume × group gain × master gain. `audio_sound_gain(what, gain, milliseconds)` moves there in a straight line and stays valid for voices that start later when `what` is a sound.
- A voice that has ended is no longer playing at the next step. With `--steps` or `--mute` a voice's time runs with the steps, so that `audio_is_playing` always gives the same answers.
- `audio_group_load` loads at once and `audio_group_is_loaded` says yes from the next step on.
- `Sound_X` names are assets, `asset_get_index` finds them.
- When the program is paused or in the background, sound stops and goes on afterwards.

## Files

- Saves: `Users` (an ini with base64, zlib and JSON), `nova-menu.ini`, `options.ini` and a few more. The game writes `Users_Temp` first and renames it. `file_rename` replaces an existing file. A file is complete on disk before it replaces another one.
- Ini files: the names of sections and keys, quotes, order and unknown lines must survive reading and writing, because players keep these files between versions. `ini_open` reads the whole file, `ini_close` writes it if something changed.
- `buffer_compress` gives a zlib stream, `buffer_decompress` reads one. `buffer_save` writes the buffer up to its used size.
- `environment_get_variable`, `parameter_string`, `os_get_info`, `os_get_language`, `os_get_region`: real answers, or an empty text and an empty map. `extension_exists` is false.
- In the browser the save folder must be written to its database after a change (`FS.syncfs`).

## Tests

`tools/check.py` runs the recorded cases against the program, see [TESTS.md](TESTS.md). Parts that work on plain data (numbers, boxes and shapes, the mixer, PNG, zlib, ini) also have small tests in `tests/` without the game.
