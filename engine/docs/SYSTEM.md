# The system: program, input, sound, files

## Platforms

Linux handhelds with 64-bit ARM (PortMaster, ROCKNIX), Linux, Windows, macOS, the browser (Emscripten), Android and the [Nintendo Switch](PLATFORMS.md#the-switch). Not yet: iPhone, PS Vita, PlayStation 4 and 5.

SDL2 is the only library the engine needs, 2.0.14 or newer (on the Switch also libcurl): window, OpenGL ES context, controllers, touch, sound output, files of the program. All calls to SDL stay in `system/`, and so does everything that differs between platforms. Below that, code is the same everywhere. No threads except SDL's sound callback and what a system needs [to load from the network](#loading-from-the-network).

The picture uses OpenGL ES 2.0 (WebGL 1). On a PC a normal OpenGL context with the same functions also works, also one that does not know the language of our shaders ([PICTURE.md](PICTURE.md#shaders)). OpenGL functions are loaded with `SDL_GL_GetProcAddress`. Newer versions (ES 3) may be used where present, but nothing may need them. Mesa, the driver of most PCs with Linux, allows more than the standard. The browser is strict, so a mistake may only show there: for example, a window usually has no alpha and then cannot be copied into a texture that has it.

The browser calls a function for each frame and must never be blocked. So the program is `start()`, `frame()` and `stop()`, on every platform. `run()` in `system/program.h` calls them, in the browser it returns at once and `main()` ends. The page learns through `Module.onOpened` that the game is there (`tell_opened()`), and the exit code through `Module.onExit`, once the last saves are in the database, so it may start the program again at once. The browser build needs these options for linking: `-sUSE_SDL=2 -lidbfs.js -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=1MB -sEXIT_RUNTIME` (the usual stack has only 64 KB). On Windows `SDL2::SDL2main` has to be linked before SDL2, it turns the command line into UTF-8.

A handheld without a window system (SDL's driver `KMSDRM`) may have its display built in on its side. The program then draws into a texture and turns that. It takes the angle from Linux's text console, which has to be turned too. `BEYOND_TURN=90`, `180` or `270` (degrees clockwise) in the environment overrides that. `BEYOND_OPENGL=normal` skips OpenGL ES, to look for errors in drivers, and `BEYOND_OPENGL=old` also gives it the shaders of macOS.

## Time

The game runs 60 steps a second, whatever the display does (`game_get_speed`, `room_speed` can change it). A program never wakes up at exactly the same moment, so dividing the time that has passed would give some pictures two steps and others none, which the eye sees. `Clock` counts the refreshes of the display instead. If its rate is within 5 % of the game's speed (57.2 to 63.1 Hz), every picture shows exactly one new step. A display with another rate shows the newest finished picture. A faster one gets the last picture again (`Screen::show_again`), so that it goes on setting the pace. Before a picture there are at most 4 steps, what a slow device misses beyond that is forgotten. After a pause of more than a quarter of a second the clock starts anew instead of catching up. While the window is minimised or the app in the background nothing runs. `current_time`, `get_timer` and `delta_time` come from the system's clock, with `--fast` or `--steps` from the number of steps, so that tests always give the same result.

**In two moments the game waits.** The HD-2D view shows the stair between two floors and the night in the tent for longer than the game has time for ([VIEW.md](VIEW.md#moments)). As long as it asks for that (`view/linger.h`) there are pictures without a step (`App::linger`). The game's clock stands still, its random numbers stay as they are, and it goes on as if nothing had been: a recorded run is the same with that time and without it. What moves by itself in the view has a clock of its own (`Staging::now`), music and sound go on. Whoever presses anything has seen enough, and it ends at once ([Input](#input)). It also ends when another window comes to the front. A scripted controller presses only in steps, so in a test it takes its whole time. For `log.txt` and `--time` its pictures are pictures like others, so nothing stands still, but they are no part of the table of steps. The flat view knows none of it.

## Command line

```
beyond [options] [FOLDER]
```

Without `FOLDER` the program is [the app that a player opens](#the-app): it has a folder of its own, loads the original game if that is missing, and looks for new versions when asked.

`FOLDER` holds the original game: PortMaster's `zeldadoi.port`, or what lies in it unpacked, `game.droid` (the game file), `audiogroup1.dat`, `audiogroup2.dat`, `data/` and `options.ini`. Files are looked for in the save folder first, then among those that [our additions](ADDITIONS.md) bring for this (`file`), then in `FOLDER`, then in the package, whatever the case of their letters. Writing always goes to the save folder.

| Option | Meaning |
| --- | --- |
| `--data DIR` | The folder of the app, only without `FOLDER`. Default: [the first that fits](PLATFORMS.md#where-things-lie) |
| `--from ADDRESS` | Where the original comes from, instead of PortMaster's server. Only `https`, or this computer |
| `--saves DIR` | Save folder. Default: `savedata` in the folder of the app, with `FOLDER` too |
| `--screen WxH` | A window of this size, which nothing changes. Default: the whole display |
| `--window` | Begin in a window, whatever the options say. The keys and the option for the full screen still change it |
| `--seed N` | The random numbers begin with this seed, and `randomize()` uses it again |
| `--steps N` | End after N steps, with the clock running on steps |
| `--every N` | With `--steps` or `--fast`: draw only after every N steps, as a slow device does. `--shots` and `--film` only see the steps that are drawn |
| `--pixels N` | The lowest quality of the HD-2D view (`Low`) draws the rooms with N pixels in a row for one of the game, 1 to 4, whatever there is time for. Without it a computer that is too slow for 2 comes to 1 by itself, and no other quality has fewer than 2 |
| `--impatient` | The HD-2D view shows no moment for longer than the game has [time](#time) for, as if somebody pressed a button each time |
| `--input DOWN:BUTTON:UP,…` | Controller buttons held in the steps `DOWN <= n < UP`. A controller called "Script" is connected from the start |
| `--controller KIND` | What stands on that controller, for looking at the hints: `nintendo`, `xbox`, `xbox360`, `playstation3`, `playstation4`, `playstation5`, `steamcontroller2015`, `steamcontroller2026`, `steamdeck`, `joy-cons`, `switch`, `handheld` for the buttons of the device itself, or `snes` for one that has no more than that of the SNES. What its buttons do stays the same |
| `--touch DENSITY[:LEFT:TOP:RIGHT:BOTTOM]` | As on a phone, with the [buttons on the screen](#touch-screens): pixels for each unit of a web page (3 on many phones), and pixels at the edges that a notch covers |
| `--turn N,N,…` | Turn that phone before these steps: the width and the height of the window change places, and its edges go with them |
| `--lose N,N,…` | Take the OpenGL context away before these steps and go on in a new one, [as phones and browsers do](PICTURE.md#a-lost-context) |
| `--fingers DOWN:X:Y:UP,…` | Fingers that lie on pixel X, Y of the window in the steps `DOWN <= n < UP`. Not with `--input`, whose controller makes the buttons go away. The game listens to them from step 30 on |
| `--shots N,N,…` | Save the picture shown at the end of these steps as `shot_N.png` |
| `--shots-to DIR` | Where |
| `--kinds` | Beside each of them `kinds_N.png`: what everything on it is, each kind in a colour of its own (`VIEW.md`, "What belongs together") |
| `--film FIRST:LAST[:EVERY] FILE` | Write the pictures shown at the end of these steps, or of every few of them, into one file, for [a program that makes a film](#films) |
| `--film-sound FILE` | Write what is heard from step 0 on into a file, for the same program |
| `--set OBJECT.NAME=NUMBER@STEP` | Set a variable of every instance of an object at the end of a step |
| `--game FILE` | Another game file than `game.droid`, for the test copies |
| `--additions FILE` | The pack with [what our version adds](ADDITIONS.md). Without it the program takes the one inside itself (`-DBEYOND_PACK=FILE`), or looks for `beyond.pack` in `FOLDER`, then beside itself. A game file that already has the additions (it has the object `oNovaScreen`), like the test copies, gets none |
| `--install PACKAGE` | Only make `zeldadoi.port` in `FOLDER` out of PortMaster's `zeldadoi.zip`, and end |
| `--fast` | As fast as possible, no waiting for the display |
| `--hidden` | No visible window, no sound device, and only the controller of `--input`. On Linux it needs an SDL with the `offscreen` driver, which that of Debian 11 lacks. Windows and macOS hide the window, the browser does without |
| `--mute` | No sound |
| `--strict` | Stop with code 3 at the first script error |
| `--time` | At the end, and with a `log.txt` after a minute of play too, say how long the start took, and steps, scripts, collisions and drawing: average, median, what one step in a hundred takes or exceeds, slowest. Below that is what the player sees: the time from one picture to the next, how many came late to the display, and the longest times without a new one. With `--fast` there is none of that, but how long the graphics chip went on drawing after each picture, which nobody waits for otherwise. Also what draws here, and with which quality the HD-2D view drew, and how it came to that. After the first twenty seconds, the three longest times in them for which the picture stood still, and the shaders that a picture had to wait for |
| `--count` | At the end say how often each instruction and each function of the scripts ran. This makes them slower. Only what is interpreted counts, with `--interpret` that is everything |
| `--interpret` | Run the scripts in the game file and not those that were compiled into the program ([COMPILER.md](COMPILER.md)) |
| `--help` | List the options |
| `--version` | Say the version and end. A program that starts at all on this device can do that |

Steps count from 0. Step 0 is the first one that runs events of the first room, the object `oNovaStage` of the test copies then has `Frame` 0. With `--steps`, `--fast`, `--shots` and `--film` every step has its picture, and a slow PC runs slower instead of leaving pictures out. Buttons by number, with the letters that the game means: B 0, A 1, X 2, Y 3, L 4, R 5, ZL 6, ZR 7, SELECT 8, START 9, left stick 10, right stick 11, up 12, down 13, left 14, right 15.

`show_debug_message` writes its text as one line to the standard output, right away and without anything around it. The engine's own messages and script errors go to the standard error output, and without `FOLDER` into `log.txt` in the folder of the app too, because a program that is opened with a click on Windows has no such output. Exit codes: 0 done, 1 cannot start (with one line that says why), 3 script error with `--strict`.

### Films

The file of `--film` has nothing but the pixels of the whole window, from the top left, 4 bytes for each: red, green, blue and alpha, which is always 255. When the first picture comes, one line on the error output says what `ffmpeg` has to know about it. A picture of 1280x960 has 5 MB, so it is better not to keep them: the file can be a pipe, and `-` is the standard output. Then `show_debug_message` writes to the error output.

```sh
beyond --hidden --fast --screen 1280x960 --steps 1201 --film 600:1200 - FOLDER | ffmpeg -f rawvideo -pixel_format rgba -video_size 1280x960 -framerate 60 -i - film.mp4
```

A picture takes about 5 ms this way, with `--shots` 7 (pixel art) to 80 ms (HD-2D view). If the window changes its size the film ends, with a message.

Where [the game waits](#time) the film gets those pictures, too, so it is longer than its steps, up to a second and a half each time. It does not wait before the first step of the film or after its last one. With `--impatient` a film is as long as its steps.

With `--film-sound` a file takes the place of the sound device (`app/soundtrack.h`): 48,000 times a second a number of 16 bits for the left and one for the right, so 800 pairs for each step, however long that took, and for each picture in which the game waits. It begins with step 0, whatever the film begins with. `ffmpeg -ss 10 -f s16le -ar 48000 -ac 2 -i FILE` reads it from step 600 on. `python3 tools/beyond.py film NAME FROM:TO --sound` does all of that.

## The app

What the player sees and gets is in [PLATFORMS.md](PLATFORMS.md). These parts of `app/` do it. Those in bold only decide: they get events and say what to show and do, without a network, a window or a clock, and have small tests.

| Part | |
| --- | --- |
| `Home` | Finds the folder of the app, opens `log.txt` and keeps the one of the start before. What `App` writes there about the device and the speed is in [PLATFORMS.md](PLATFORMS.md#what-a-device-says) |
| `Opening` | The time before the game begins: draws the first page, lets `Arrival` work behind it, and lies over the first pictures of the game until they are its own darkness |
| `Arrival` | Brings the original: from a package that lies there, or with a `Download` into `Setup`. **`FirstStart`** says when to begin, try again and give up, and what the page says about it |
| `FirstPage` | Draws. **`page_layout`** has the places for every size and shape of a window, `page_letters` the letters of the game |
| `Updates` | Does what **`UpdateSteps`** decides, with a `Download`, `NewProgram` and `Trial`. **`releases`** reads GitHub's list, **`plain_text`** its Markdown |
| `NewProgram` | Takes the program out of a package while its bytes arrive. Nothing is there before length and SHA-256 are right |

The scripts and `Updates` do not know each other. Both know `AboutProgram` (`library/program.h`): what the scripts have asked for, and how far it is. `app/` works on it between two pictures, for 6 milliseconds at most. The speed of the game is measured in the same way: a script says there which place it draws, and `App` when the picture was shown.

`system/own_program.h` has what a program can do with its own file. On Linux another file takes the place of a program that runs in one step, and the program is started anew with `exec`, so that a start script that waits for it does not notice. On Windows it gets another name first. It must be ours: with `ld-linux.so PROGRAM` the system says that `ld-linux.so` is running, so the first bytes of the file are compared with those in memory.

## Input

- The state of buttons, sticks, keys and pointers is taken once before each step. `pressed` and `released` compare with the step before. A press that begins and ends within one step still counts as pressed for one step.
- The game contains the Input library, which reads controllers through `gamepad_*`, the keyboard through `keyboard_*` and the pointer through `mouse_*` and `device_mouse_*`. It decides by itself which device is in use. Do not replace it.
- With a press on another device that library changes over, but it asks for the buttons there only from the next step on. A quick tap would be over by then. So `Input` lets the first press on another device last for two steps at least. It follows the player's hand like the library does. The controller of `--input` presses for exactly as long as it says.
- While [the game waits](#time) the program asks before each picture whether somebody has pressed something (`Input::take_press`): a key, a button, a stick, a click, a finger anywhere on the screen. The game never gets that press, however long it is held. What was held before goes on, also a stick that turns and a thumb that rolls over the pad, and what is let go in the meantime is let go.
- Until somebody presses something that library believes in the keyboard, also on a handheld, which has none. So the program says whose buttons the prompts show, by `NovaPad_Expected()` (`Input::shows_controller`): those of a controller that is there in the first three seconds, from the title on, until somebody types or clicks. One that is plugged in later has its turn with its first button. A handheld's own always counts. A mouse that only moves changes nothing, because Steam moves it with the trackpads of its controllers.
- Android's key for going back is Escape and SELECT of the controller in use, both for one step. In the game they mean the same. Escape alone would tell the library that there is a keyboard: the prompts would show its keys, and the next touch would only bring the buttons back.
- GameMaker's button numbers: `gp_face1` 32769, `gp_face2` 32770, `gp_face3` 32771, `gp_face4` 32772 ([where these four lie](#controllers)), `gp_shoulderl` 32773, `gp_shoulderr` 32774, `gp_shoulderlb` 32775, `gp_shoulderrb` 32776, `gp_select` 32777, `gp_start` 32778, `gp_stickl` 32779, `gp_stickr` 32780, `gp_padu` 32781, `gp_padd` 32782, `gp_padl` 32783, `gp_padr` 32784, axes `gp_axislh` 32785, `gp_axislv` 32786, `gp_axisrh` 32787, `gp_axisrv` 32788. Triggers count as pressed from half way and give their value through `gamepad_button_value`.
- `gamepad_set_vibration(device, left, right)`: SDL's rumble, on the Switch [the system's own](PLATFORMS.md#the-switch). For the buttons on the [touch screen](#touch-screens) the phone shakes itself.
- `gamepad_get_description` gives SDL's name and `gamepad_get_mapping` its mapping. `gamepad_remove_mapping` and `gamepad_test_mapping` may do nothing.
- `gamepad_get_guid` always gives "none". The Input library knows an Xbox One S by Bluetooth, Google's Stadia and a dozen others by their ids. It would read their buttons by the numbers of GameMaker's program for Windows, and would leave out some of a PlayStation 3. SDL has put them all in order before.
- A finger that is not on one of the buttons on the touch screen is a pointer. The remote control of a television is a keyboard.
- On computers F11 and Alt+Enter change between the full screen and a window, in every room and on the program's own page (`Window::take_switch`). The game does not hear them. Its scripts see the change through `window_get_fullscreen` and keep it in `options.ini`, `[Display] FullScreen`. `NovaWindow_Choice()` says whether there is a choice at all (`has_windows` in `system/platform.h`): not on handhelds, phones and in the browser.
- Losing the focus releases every button. `os_is_paused` is true for the step after it, `window_has_focus` says whether it is there. After a pause it stays false for one more step, because the Input library only believes in the focus again after a step without it. Android takes the focus away for a tenth of a second when the phone is turned, and the game would pause each time. So there it counts as lost when the app leaves the display, or after half a second.
- The Input library brings a list of controllers for SDL (`data/controller_db/sdl2.txt`) and would read raw buttons by it, whose numbers differ from ours. `Files::set_stand_in` gives it an empty list, then it uses GameMaker's numbers.
- A controller that comes back gets its old slot. A joystick that SDL does not know gets the usual order of buttons. What only looks like one to the system, a part of a keyboard or of a mouse, is left out (`is_no_controller`).
- Within the dead zone a stick gives 0, beyond it rises from 0 again: with a zone of 0.2, 0.5 becomes 0.375 (the manual's example). What GameMaker begins with is not known, the game sets 0.
- The game never reads typed text. Its input library calls `keyboard_virtual_show` whenever the window loses the focus. That would open a phone's keyboard on the screen, so it does nothing, as in GameMaker for Windows.

## Controllers

A acts and confirms, B swings the sword and goes back, X uses the item, Y opens the map. That holds for the letters on the controller in the player's hands, wherever they lie, and every hint shows the button as it looks there. `system/controllers.h` reads the devices. `system/controller_kinds.h` decides from their names and numbers, without a device, so tests can try all of it.

| The game | GameMaker | Nintendo | Xbox, Steam and what nobody knows | PlayStation | by places |
| --- | --- | --- | --- | --- | --- |
| A | `gp_face2` | A, right | A, below | Cross, below | right |
| B | `gp_face1` | B, below | B, right | Circle, right | below |
| X | `gp_face3` | X, above | X, left | Square, left | left |
| Y | `gp_face4` | Y, left | Y, above | Triangle, above | above |

- **The last column** is the SNES, whatever stands on the buttons: `Options > Controls > Buttons go by > Places`, for each player (`nova-menu.ini`, `[Controls] Player0ByPlace`). "Button hints" there says whose letters a controller has, for the device (`options.ini`, `[Controls] ButtonPictures`). `NovaButtons.gml` tells the program with `NovaPad_Choose(family, by_place)`. In the first beta of 3.0 the buttons went by their places at most controllers. Whoever had put actions on other buttons then finds them where they were: `NovaButtons_KeepOld` asks for that once.
- **What stands on it** (`kind_of`) follows from Valve's numbers, then from the lines of SDL's list that are meant for Nintendo's letters, from SDL's type, the maker's number and at last from words in the name. In a browser the numbers are a part of the name. There are twelve kinds in four families: Nintendo, Xbox, PlayStation and Steam. The device's own buttons are a kind too, with Nintendo's letters: those around the screen of a handheld or on a touch screen, and the Switch with both Joy-Cons at its sides. A controller that is plugged into a handheld or a phone is what it is.
- **Where they lie** (`places_of`). SDL's a, b, x and y are places: below, right, left, above (`SDL_GAMECONTROLLER_USE_BUTTON_LABELS` is 0). Not so everywhere: Linux' own driver names the upper button of Nintendo's controllers before the left one, Android names the buttons of a handheld by their letters unless it plays an Xbox controller, and the lists of handhelds with Linux mean what their comments say (next point).
- **Handhelds with Linux.** PortMaster brings a list of controllers, in `SDL_GAMECONTROLLERCONFIG` or, where that is empty (Miyoo, TrimUI, sometimes EmuELEC), in the file that `SDL_GAMECONTROLLERCONFIG_FILE` names. `Controllers::take_list` gives SDL this one text, without the lines for other systems: SDL looks for those only in a file, and some have the same GUID. `# nintendo layout` in it means the letters, for every controller in it: `a:` is the right button, `x:` the upper one. `# xbox layout` means the places. Without such a line it depends on who wrote it: PortMaster's own list names the buttons of the devices by their letters, what it makes of the settings of EmulationStation goes by the places. `goes_by_letters` tells the two apart by the numbers of the buttons. SDL's own drivers are off there (`SDL_JOYSTICK_HIDAPI`), because the list does not know their names. The start script changes nothing in it.
- **Which one is in the player's hands** (`Input::controller_in_hand`): the one that was used last, before that the first one there is, and without any the usual one: Xbox on a computer, its own on a handheld.
- **Scripts** ask `NovaPad_Kind()`, a `NovaPadKind`, and `NovaPad_Place(BUTTON)`: 0 below, 1 right, 2 left, 3 above. `NovaPad_Family()` is what the statistics ask for, `family_of(controllers.kind(input.controller_in_hand()))` in C++. `NovaGlyph(BINDING)` is the picture of a button in `sNovaButtons`, for a page `NovaUI_Glyph` draws it. So no text says "press A".
- **What it has.** `NovaPad_Has(BUTTON)` says whether there is such a button or axis on it at all (`Controllers::has`), by its line in the list. Small controllers have no sticks, and neither have many handhelds. PortMaster can have one line for those with and without them, but says how many there are in `ANALOG_STICKS`. Hints and the page of the controls ask for it with `NovaHint_CanPress`, and draw no stick that isn't there. Without a right stick to press, ZL opens Status (`NovaBinding_Here`). `--controller snes` tries one that has no ZL either, `ANALOG_STICKS=0` with `--controller handheld` one that has it.
- **The pictures** are those of Kenney's *Input Prompts*, unchanged, with the names that he gave them (`assets/buttons/`). `NovaGlyphs.gml` has a row for each kind. On the page of the controls and in the options `NovaPad.gml` draws the controller itself with lines (`Drawing::pen`). `NovaPadShapes.gml` has the shape of each kind: the corners of the right half of its body, which the line rounds, and the places of all buttons. They are ours, drawn from the shape of the real thing. No picture was traced, and the signs of the makers stay out.
- **`log.txt`** has a line for each that comes or goes, see [PLATFORMS.md](PLATFORMS.md#what-a-device-says). On the Switch, where eight are always there, only for those on which somebody has pressed something.

## Touch screens

Phones, tablets and browsers on them get buttons on the screen. `TouchControls` (`system/touch_controls.h`) knows their places, what the fingers hold and how the buttons look at each moment, in plain numbers without SDL and OpenGL. `TouchPicture` (`app/touch_picture.h`) draws them on top of everything. The website that came before was the model for all of it: its places and movements were read out of Chrome, and the tests compare with these numbers. Only the picture on an upright phone is higher here.

- The buttons come with the first touch, which does nothing else. On phones, tablets and in browsers without a mouse they are there from the start. A key or a click of the mouse hides them. While a controller is connected they are away, without it they come back. The keys for the volume and for going back do not count as keys.
- The game sees them as a controller called "Touch" in the first slot: A `gp_face2`, B `gp_face1`, X `gp_face3`, Y `gp_face4`, STATUS `gp_stickr`, the others by their name. After a controller has left, this slot stays empty for 10 steps, because the game's input library only sees another controller there if nobody was there for 5.
- While they are there, the game has a part of the window, and `window_get_width` and the pointers mean that part. In a wide window it has 16:9 and all of the height or the width, and the buttons lie over it and beside it. In an upright one it is above and the buttons are below. It has 4:3 there, the form of the room itself, because anything wider would only make the room smaller. When a phone is turned or a controller comes, the part changes, and the title, the menus and the floors follow at once (`--turn` tries it).
- Sizes are units of a web page, so that a button is as large as a thumb on every display. `Window::touch_screen` knows how many pixels one has: `devicePixelRatio` in the browser, a 160th of an inch on Android, a 96th on Windows, elsewhere one of SDL's units. In a window that is too small the buttons shrink until none lies on another.
- Scripts of ours ask `NovaTouch_Place(button)` where a button lies, in pixels of the game's part, and keep what one has to read out of the way ([INTERFACE.md](INTERFACE.md#on-a-phone)).
- `NovaTouch_SetAside(button)` says that the game has no use for a button in this picture (`TouchControls::set_aside`). It fades away and presses nothing, and a finger on its place belongs to the game. This has to be said for every picture again. Without it the button works at once and comes back by itself after a quarter of a second, because one message often follows another. So no script can forget to bring one back.
- `NovaTouch_Tapped()` says whether a finger has come in this step that lies on none of the buttons, also with a controller, and also the first one, which only brings the buttons. A click of the mouse counts as well. The title begins with it.
- `NovaTap_Take(x, y, width, height)` is for the pages, while they are drawn: whether such a finger, or a click, has come to this part of the picture, and how far from its left edge it is, 0 to 1, or -1. The first one who asks gets it (`Pointers::take_tap`), and it is forgotten with the next picture. A click while the pointer is hidden only shows the pointer.
- `gamepad_set_vibration` for "Touch" shakes the phone once, for 20 milliseconds and up to 110 more for more strength. Both motors are one there. iPhones have nothing that shakes for a web page.
- `touch/controls.png` comes from the [additions](ADDITIONS.md). Its texture (11 MB) is there only while the buttons are. Letters do not grow with their button, and STATUS has no symbol where there is little room, so the buttons with a word are put together from parts of the picture.

What an app and the web page have to give the engine:

| | Density | Covered edges | Shaking |
| --- | --- | --- | --- |
| Android | From the system | `int[] safeInsets()` of the activity: left, top, right, bottom in pixels | `void pulse(double strength)` of the activity, 0 ends it. The activity also ends it in `onPause` |
| Browser | `devicePixelRatio` | From CSS. The engine makes an element for that by itself. The page has to have `<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">`, without `viewport-fit` nothing is said to be covered | `navigator.vibrate` |
| iPhone app | SDL | Not yet, the buttons may lie under the notch | Not yet |

If the activity does not have these functions, nothing is covered and nothing shakes. The edges are asked for twice a second, because nobody says so when a phone is turned upside down.

The web page lays the canvas over the whole window (`width: 100vw; height: 100dvh`, not 16:9: the engine makes room by itself) with `touch-action: none`, and takes no part in the buttons. It has to keep the browser from its own ideas about long touches and swipes: `user-select: none`, `-webkit-touch-callout: none` and `overscroll-behavior: none` for the body, and no menu (`contextmenu`) on the canvas. The full screen needs a tap on something of the page, and so does sound, so the page keeps its button for that and the message while the game opens. That button must not lie on those of the engine, which leave room for it below R, and on an upright phone at the bottom in the middle. A page for players who want less movement (`prefers-reduced-motion`) needs nothing extra, the engine asks for that.

## Sound

- 188 sounds in the recorded game: 19 in `game.droid` (4 Ogg, 15 WAV), 129 effects in `audiogroup1.dat`, 40 pieces of music in `audiogroup2.dat` (Ogg Vorbis, 23 minutes). The 15 WAV files are ours. The original has 173 sounds, all Ogg, and those that our additions bring play from their pack. All have 44100 frames a second. The WAV files hold plain 16 bit samples in one channel. 19 of the Ogg files have two channels, the other 154 one. All files with the same number of channels have the same tables in their headers, so that one decoder can play them all.
- In the list of sounds the pitch is 0 for all Ogg files and 1 for the WAV files, and the length is 0 for the WAV files. Do not use either. The volume is right.
- The last page of an Ogg file says how long it is. ffmpeg (8.0) makes 61 of the files 128 frames shorter and 13 up to 1014 frames longer. Xiph's own library agrees with the files, and so does `sound/`.
- WAV files play from the bytes of the game file. An Ogg file up to 6 seconds plays from its compressed bytes the first time, while the sound thread also decodes it for all later times (12 MB if a player hears every one of them). Longer ones, which are all music, are always decoded while they play.
- The mixer runs in SDL's sound callback, 16 bit or float, stereo, with blocks of about 10 ms. It must never wait for the game and never allocate memory: orders go through a small queue without locks. It adds up all voices at 44100 frames a second and changes only the sum to the device's rate, with a good filter. The sum is limited softly instead of cut.
- A sound with one channel is as loud on both sides as it is in its file. (Not compared with GameMaker, there is no recording of its sound.)
- `audio_play_sound(sound, priority, loops, gain, offset, pitch, …)` gives the number of the voice. The other functions take a sound (all of its voices) or a voice. At most 128 voices, the one with the lowest priority makes room.
- Loudness: voice gain × sound's volume × group gain × master gain. `audio_sound_gain(what, gain, milliseconds)` moves there in a straight line and stays valid for voices that start later when `what` is a sound. A gain also moves on while its voice is paused.
- A voice that has ended is no longer playing at the next step. With `--steps` or `--mute` a voice's time runs with the steps (`Mixer::advance`), so that `audio_is_playing` always gives the same answers. A step is 735 frames.
- `audio_group_load` loads at once and `audio_group_is_loaded` then says yes. The game does not wait for its groups. The bytes of a group's file stay in memory as they are (10.5 MB for both), nothing is copied out of them.
- `Sound_X` names are assets, `asset_get_index` finds them.
- When the program is paused or in the background, sound stops and goes on afterwards (`Mixer::sleep`, `Mixer::wake`). `SoundDevice` does this by itself for a window that is minimised and an app in the background.
- There may be no device, or it may go away. `SoundDevice` then takes the next one. As long as `update()` says that none plays, the voices' time has to run with the steps.
- SDL gets a power of 2 for the size of a block. With other numbers SDL 2.32 writes behind its own buffer.
- `tests/sound_compare.py` plays every sound and some scenes and compares them with what ffmpeg decodes.
- `SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=out.raw beyond --window FOLDER`, with none of the options that make it silent, writes down what the whole program plays: 32 bit numbers, 48000 frames a second, left and right. *Measured*: the music of the title and of a floor is there as in the files, and the main part follows the beginning without a pause where the scripts wait for its end. SDL writes this file about 5 % faster than the time runs, so things that go by steps lie further apart in it.

## Files

- `zeldadoi.port` is a ZIP of 104,829,399 bytes whose 493 entries are all stored without compression. `Files` keeps it open and reads a file of the game with one read from its place in `assets/`. That takes as long as reading a plain file. Its CRC-32 is compared, because memory cards do get damaged: 17 ms for the 66 MB that a start reads, 3.5 % of the time until the game has read all of its data on a PC. A file that is damaged goes to the log and counts as one that cannot be read.
- `Files::add_package` takes a package whose bytes come from elsewhere than a file in `FOLDER`.
- The level data, `data_r` and `data_d`, are 51 MB of JSON. No picture can wait for that, so `JsonFiles` (`library/json_files.h`) reads it a part at a time while the first page goes on (`App::prepare`): 128 KB from the package, 64 KB of text, 64 KB of what is zipped, none of them longer than a millisecond on a PC. The scripts say at their start which files they will want (`beyond_expect_json(file)`) and ask for what came of them in `INIT` (`beyond_read_json(file)`). Whatever is missing then is done at once. With `--steps` nothing is read ahead.
- What came of them is kept in the folder of the app for the next start. The first line of such a file names its form, and size and CRC-32 of what it was made of, which stand in the list of the package and cost no reading. Behind it come [the values in their tight form](ARCHITECTURE.md#decisions), zipped in blocks. If the line is another one or anything is damaged, the file does not count and is made again. The line says nothing about the version of the program, so an update does not cost anybody a slow start. For that `kPackedForm` has to rise with every change of the form, and `test_script_values` fails if somebody forgets it. With `FOLDER` nothing is kept, so tests always read the JSON.
- *Measured* on a PC: at a first start both files take 0.24 seconds, in a dozen pictures of the first page that are as far apart as all others, and from the second start on 0.02. Then `INIT` needs 4 ms. Without this it was 210 ms at a first start and 36 at every later one, and the slowest handheld needs about 15 times as long. On a handheld 48 of the 66 MB that a start reads do not have to come from the memory card any more.
- `Setup` (`app/setup.h`) makes `zeldadoi.port` while its bytes arrive, either packed in `zeldadoi.zip` or as they are. It takes 0.7 MB of memory. The file is called `zeldadoi.port.new` until everything has come, is on the disk and has the right SHA-256. A program that is killed before that leaves only this one, and the next setup replaces it. On Linux the disk begins with every half megabyte at once. Without that the program stood still for 10 seconds at the end on a disk that takes 10 MB a second, now never longer than 0.2 (measured).
- Saves: `Users` (an ini with base64, zlib and JSON), `nova-menu.ini`, `options.ini` and a few more. The game changes some of them several times in one step: for the players it writes `Users_Temp` and renames it, and `file_rename` replaces an existing file. So `Files` only notes what is different, the game sees it at once, and after the step `Files::settle` brings it to the disk: every file once, and none that is as it was. A file that cannot be written stays as it was, and the log says why.
- For `Users` the program waits until its contents are on the disk, gives the file its name and waits for that too. The picture that says "Saved" comes afterwards. All else (settings, what the menus remember, the small pictures of places) gets its name as soon as its contents are on their way to the disk. When the power goes it may be as it was before, but never half of it. Windows and macOS promise this order only to those who wait, so there the program does.
- *Measured* with a library in front of the disk that counts who waits for it, and makes that half a second long: when the menu opens for the first time 8 waits before, now 2, and at every later start 2 before, now none. When an adventure begins 5 before, now 2. In a tent 5 before, now 2. For a change of an option and for leaving the options 1 before, now none.
- 3.0.0-beta.1 could be ended while there was no `Users`, so a start without it takes the players out of `Users_Temp`. A file that cannot be read makes place for a new one and stays beside it as `Users_Unreadable`.
- The program itself keeps one line in `options.ini`: `HD2DMeasured`, what the HD-2D view found out about this computer ([VIEW.md](VIEW.md#quality)). Beside the saves it keeps `shaders.bin`, the translated shaders, where the driver does not do that by itself. It may be deleted at any time: the next start takes longer then.
- Ini files: the names of sections and keys, quotes, order and unknown lines must survive reading and writing, because players keep these files between versions. `ini_open` reads the whole file, `ini_close` writes it if something changed.
- `buffer_compress` gives a zlib stream (not the same bytes as zlib, see [LIBRARY.md](LIBRARY.md#buffers)), `buffer_decompress` reads one. `buffer_save` writes the buffer up to its used size.
- `environment_get_variable`, `parameter_string`, `os_get_info`, `os_get_language`, `os_get_region`: real answers, or an empty text and an empty map. `extension_exists` is false.
- In the browser the save folder is a copy of a database. `Files` writes it there 0.3 seconds after the last change (`FS.syncfs`), at the end of the program and when the page is hidden at once. Nothing may be read before `Files::ready()`.
- An Android app cannot list its assets. If the game lies there, the names of its files have to stand in `beyond-files.txt` in the same folder, one in each line.

## Loading from the network

`Download` (`system/download.h`) loads an address while the program goes on. In every frame somebody takes what has arrived, and at the end it is known whether everything came or what went wrong, in the few kinds that a player can do something about. It begins at any byte. If the server begins at 0 all the same, it leaves out what is known already. It only loads from `https` and does not let itself be led away from there. This computer is the exception, for tests.

The server has to prove who it is with a certificate. Whoever knows the checksum of the file can do without that (`Download::Proof::kChecksum`): then any certificate is taken. Only the original game is loaded this way, and only after its certificate was refused. In the browser it changes nothing.

`Download::send` sends JSON there and loads the answer in the same way. The server always has to prove who it is. If the program ends right after it (`Message::is_last`), what it sends still gets there on Linux and macOS, where another program does it, and in the browser (`kOutlivesProgram`). `can_send()` says whether a device can do it at all: Linux needs `curl` or GNU's `wget`, and the certificates that everybody trusts.

There is no library for this that every system has, so each has a file of its own, behind the same `Download::Connection` (`system/connection.h`). A new system brings another one.

| System | What it uses |
| --- | --- |
| Linux, macOS | The program `curl`, or `wget` if there is no `curl`. It runs beside ours and writes into a pipe of 1 MB (64 KB on macOS). When that is full it waits, and so does the server. On Linux the system ends it together with our program, elsewhere it ends itself when nobody reads any more. It gets none of our open files, and `LD_LIBRARY_PATH` and `LD_PRELOAD` only if it does not start without them. What went wrong is told by its exit code |
| Windows | WinHTTP, with the proxies and certificates of the system, in a thread |
| Android | `HttpsURLConnection` in a thread (`android/Download.java`) |
| Switch | libcurl, in a thread, with [our own list of roots](PLATFORMS.md#the-switch) |
| Browser | `fetch`. It does not know how much comes. What is sent goes on when the page is closed (`keepalive`), up to 64 KB |

*Measured*: GNU `wget` leaves out by itself what comes before the byte that was asked for. The `wget` of BusyBox cannot begin in the middle, so everything comes again and is left out here. Many versions take any certificate, and not all of them say so (1.30 in Debian 11 does not). Those that look at it do not tell one that is not valid from a server that is silent. So this loader never asks for a certificate, `Download::proven()` is always false with it, and only a known checksum makes sure that the bytes are right. It never sends anything. The same version crashes if it is told how long to wait, so our side ends it after 30 seconds without a byte.

## Tests

`tools/check.py` runs the recorded cases against the program, see [TESTS.md](TESTS.md). Parts that work on plain data (numbers, boxes and shapes, the mixer, PNG, zlib, ini) also have small tests in `tests/` without the game.
