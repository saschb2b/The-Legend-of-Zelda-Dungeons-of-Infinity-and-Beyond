# Displays with HDR

Such a display can show light that is brighter than the white of a page. There the game's flames, lamps, lava, lightning, magic, windows and glints are brighter than white. **Everything else has the colour and the brightness that it has on any other display**, and without HDR no picture differs by a single bit.

It works where Steam's Game Mode shows the game on Linux, on a PC at a television for example, and on [Windows](#windows). Nothing has to be installed, and nothing is asked. The program sees that HDR is switched on, also in the middle of a game. [Phones and tablets](#phones-and-tablets) with Android 14 or newer have it, too. There it is off as delivered, because nobody has seen it on a real one yet.

## How bright

Brightness is counted in candelas for a square metre, which players call nits. White is as bright as the system shows ordinary programs, 203 if it does not say.

| What | Candelas, with white at 203 |
| --- | --- |
| Words, pages, paper, skin, stone in the light of a lamp, clouds, foam, a white dress | 203 at most, as without HDR |
| The core of a flame, a spark | about 600 |
| Beds of coals | about 160, with as much red as there is without HDR, and more only where the heat in them wanders |
| Lamps, neon, the screens of the arcade, the plates of its dance floor | 300 to 600 |
| Cracks and bubbles of lava, not its crust | 300 to 600 |
| Glass with the sky behind it, coloured glass | 300 to 400, and 650 at most while a far lightning is behind it |
| Magic, beams, blasts | about 500 |
| The sparks of fireworks, and the heart of an opening | 600 and 500 at most, however many lie over each other |
| What glints on metal, wet stone and water, only where the sun or a lamp hits it | up to 1000, a few pixels |
| Lightning | all of the picture for two or three pictures, twice as bright as without HDR |

- **Large things stay moderate.** Nobody should have to look away in a dark room. The mean of a picture is never more than a fifth above that without HDR, but for lightning. `tools/candelas.py` measures it.
- **Nothing is brighter than 1000 at a white of 203**, and nothing is brighter than the display can do. From seven tenths of that on light is bent softly, all three colours by as much, so that a flame does not turn white.
- That number, the brightest mean and the display's own colours are what the program announces to the display. Displays that cannot do all of it fit it in by themselves.

`view/brighter.h` has the numbers. The canvas of a scene holds four fifths of a colour: 0.8 is white, and 1 is all that any other canvas holds. For HDR it is a canvas that goes on above that, and the lens lays what is above 1 on the finished picture, with a soft halo. Then 1.155 becomes 300 candelas, 1.29 400, 1.405 500, 1.51 600, 1.69 800 and 1.85 1000.

**Shaders.** A text that has `HDR` in it is translated a second time for such a display, with that word defined. Two functions are for all of them:

- `brighter(light, times, much)`: light that is so many times as strong where `much` is 1. What is dim stays as it is, or a weak light would be as bright as a strong one.
- `with_glints(lit, colour, gloss, metal)` after `finished()`: what is smooth shows a lamp nearly as bright as that is.

Without HDR both are nothing, so the text of the shader is the one from before. A new thing that gives light asks `brighter` for its core. Whoever adds light onto the picture from a script (`bm_add`) gets it above white by himself, because the window is a canvas with room above white, too.

**What a canvas keeps.** A window shows what is no number as black, cuts off what is below 0 or above 1, and has forgotten it with the next picture. A canvas for HDR keeps it: whatever covers such a pixel only in part becomes no number either, a blur spreads it, and an alpha below 0 or above 1 turns around what lies behind. On the first television the panels at the sides were black beyond a slanted line. So as soon as such a display may come, `draw/shader.cpp` puts a `main()` around the one of every shader, and nobody has to think of it:

- Nothing leaves a shader but what a window takes. What is no number becomes 0, and light ends at white.
- One that has the word `HDR` in its text ends at 4 instead. That is for what shines, and for what only hands on a picture that is finished, like `shd_mosaic` over hot rooms. For the second a comment is enough. GameMaker's own filters (`_filter_…`) count as such without it. Whoever forgets the word gets white where it should shine, and nothing worse.
- The shader on the way to the display makes 0 of what is no number once more.
- Two lights that are both above white must not be laid over each other with `bm_one` and `bm_inv_src_colour`: more than 1 of the first takes away from the second. `Glows::draw` adds that part by itself.

## The way to the display

What Steam's Game Mode, Windows and phones have in common are the canvas and `system/hdr_way.h`: OpenGL draws the finished picture into memory that the display can read. This is the one for Game Mode.

| | |
| --- | --- |
| `system/hdr_display` | Asks Steam's compositor once a second, in a tenth of a millisecond: whether HDR is on, how bright ordinary white is, how far ordinary colours are spread. The brightest that the display can do comes from its own words (EDID), otherwise it counts as 800 |
| `app/hdr_picture` | The canvas that takes the window's place, with 16 bits for a colour. A shader makes candelas of it, the wide colours of ITU-R BT.2020 and the curve PQ (ITU-R BT.2100) |
| `system/hdr_screen` | Brings that to the display with Vulkan, in the same window. OpenGL draws into memory that both share, Vulkan copies it |
| `system/shared_opengl`, `system/vulkan` | The functions for that, looked for while the program runs. `libvulkan.so.1` belongs to every system with Steam |

- OpenGL cannot say to a display here that a picture is made for HDR. Steam's own Vulkan layer can, for programs under X11 as well.
- Ordinary colours are what the compositor makes of them itself: a power of 2.2, and the display's own red, green and blue. So nothing jumps when HDR is switched on.
- **If anything is missing or fails, the game goes on in the window as without HDR**, in the same picture, and `log.txt` says why: "The display has HDR, but the picture goes there without it: …". It tries again when HDR has been switched off and on.
- Never more than one picture waits for the display. A display that is faster than the game gets the same one again without drawing it.
- A picture that is read back is an ordinary one: postcards, `--shots`, `--film`.

```
The display shows HDR: AMD Radeon RX 9060 XT (RADV GFX1200) copies 3840 x 2160 pixels, HDR10 with red first, 3 places, ready after 72 ms
HDR: white has 203 candelas, the brightest light 1000. The display can do 2577, and 2577 all over
```

## Windows

The player switches HDR on for the display in the settings of Windows, and the game starts with it. White is as bright there as the same page has it for ordinary programs ("SDR content brightness"), so nothing jumps when our HDR is switched on.

**OpenGL draws, Direct3D 11 shows.** OpenGL cannot tell a display of Windows that a colour is brighter than white, and SDL 2 has nothing for it. Windows' own way is a [flip model swapchain](https://learn.microsoft.com/en-us/windows/win32/direct3darticles/high-dynamic-range) with 16 bits for a colour (scRGB), where 1 stands for 80 candelas and the numbers go on far above it. `WGL_NV_DX_interop2` lets OpenGL draw into a texture of Direct3D, and [the drivers of all three makers have it](https://opengl.gpuinfo.org/listreports.php?extension=WGL_NV_DX_interop2). Vulkan as on Linux would have been possible as well, but it needs more of a driver.

| | |
| --- | --- |
| `system/hdr_display_windows` | Asks Windows once a second: whether the display that the window is on shows HDR, how bright ordinary white is there and how bright it gets. That is what the player has measured with [Windows' own program](https://support.microsoft.com/en-us/windows/calibrate-your-hdr-display-using-the-windows-hdr-calibration-app-f30f4809-3369-43e4-9b02-9eabebd23f19), or what the display says of itself |
| `app/hdr_picture` | Another last shader: the light itself, with the red, green and blue of ordinary displays. Up to white it follows the curve of sRGB like every other window, above it the colours of the game go on as everywhere |
| `system/hdr_windows` | A window of Direct3D inside the game's, over all of it, and the texture that both share. Mouse and keys go to the game's window as before |
| `system/windows_parts.h` | Windows' libraries, looked for while the program runs. Nothing is linked and nothing has to be installed |

What was measured on a Radeon RX 7900 XTX (driver 26.11.2, Windows 11) decides the rest:

- **Only an ordinary OpenGL can do it.** In an OpenGL ES the driver has the functions, but nothing can be drawn into such a texture. So the game asks for OpenGL ES as before and has an ordinary one only while the player wants HDR *and* the display has it (`Window::make_context`). Nothing changes for all others. A start on such a display has the ordinary one from the beginning. If HDR comes later, because the player switches it on or the window moves to a display that has it, one sees "Preparing HDR" while everything is [made again](PICTURE.md#a-context-for-hdr). That needs copies of all pictures, so the game keeps them if a display with HDR is there at its start and the game does not use it. Everything but the display can be [tried on Linux](PICTURE.md#a-lost-context). If no display had HDR at the start and the player switches it on in Windows, the game has it from the next start on.
- **A window takes its pictures from one of the two only.** Direct3D is refused in a window that OpenGL has shown pictures in, therefore the one inside. When it goes, one sees the game's window again.
- **One shared texture for the whole run, as large as the display.** The driver never gives back the memory of one ([a known fault](https://github.com/GPUOpen-Drivers/AMD-Gfx-Drivers/issues/114)): twelve sizes of a window had taken 272 MB for good. Now a new size, HDR switched off and on, and another display cost nothing: 274 MB after the first time that the way was open, 274 MB after the twelfth.
- **One context more for the whole run.** The driver keeps 60 to 95 MB for each context that has shared something. The game needs a new one the first time that HDR is switched on, and stays in it from then on, whatever the player or the display does.
- **Only DXGI's colour space says that a display shows HDR.** An older function of Windows says it of one with "wide colours" and 8 bits, too, and that has no light above white.

**It comes by itself, and there is a net below it.** Nobody can try every graphics chip and every driver, and on a picture that stays black nobody finds the way to the option. So the game takes nothing for granted there (`app/hdr_trial`):

1. Before it makes anything for HDR, a file `hdr.txt` beside `log.txt` says `on trial, moved 0`.
2. **Only the player can say that HDR is good here.** When Link has walked for half a minute with HDR on, which nobody makes him do without seeing anything, or with the answer "Keep it", the file says `good on` and the name of the chip. From then on this chip is never on trial again, another one is. A key or a click says nothing: on a black picture one presses something as well.
3. Whoever leaves by the menu or switches HDR off has seen something as well. That ends the trial, and the next start has another one.
4. **Whoever only looks at the title has two more starts.** The program looks for itself whether its pictures get to Windows: every 30 pictures it reads a strip across the middle back from Direct3D (`HdrWay::look_back`). If there is light in it, and another light half a second later, the number behind `moved` says in how many starts in a row that has been so. It is no proof that somebody sees them, so it is worth no more than that.
5. A start looks what the one before has left. It is no matter how that one ended: whoever sees nothing closes the window, too.

| `hdr.txt` still says | This start |
| --- | --- |
| `moved 0`: its pictures were never seen to move | goes without HDR |
| `moved 1` or `moved 2` | has HDR, on trial again |
| `moved 3` | goes without HDR |
| `on trial` alone, as 3.0.0 wrote it | has HDR, on trial again, and the count begins |

"Without HDR" means that it writes `HDR=0` into `options.ini` and says in `log.txt` why. The row in the options says *Off*, and whoever chooses it again is asked.

The price: whoever looks at the title three times in a row and never plays has no HDR after that, on a good display, too. That is one row in the options. And on a chip that hands the pictures to Windows rightly and still shows none of them, three starts are black before the fourth is right.

What else can happen:

- The window comes to another display: the next pictures go to the ordinary window, half a second later the game looks what the new one can do, and closes the way or opens it there.
- HDR is switched off in Windows: the same, within a second. Never more than one picture waits for the display.
- The chip begins anew, a cable is pulled: a way that has worked is tried again after three seconds, three times.
- A laptop with two chips: Direct3D takes the one that OpenGL draws with, or nothing can be shared.
- **If anything is missing or fails, the game goes on in the window as without HDR**, and `log.txt` says why. Its first line about HDR stands there on every PC: whether a display has it switched on, and whether the driver can do this.

**The whole game on that PC**, hidden and at 2560 x 1440. The memory stays level, and handing over the pictures costs nothing that one could measure:

| | |
| --- | --- |
| New pictures a second in a room full of lava | 52.0 with HDR, 52.2 without |
| Memory of the game | 865 MB before, 1177 with HDR, and 1221 to 1269 after switching it off and on five more times |
| HDR switched off and on again | 2 to 3 ms, in the same context |
| The first time that it is switched on | 14.0 seconds, or 2.9 when the driver knows the shaders. For 4.5 seconds of that the window did not answer. That piece goes [in portions](PICTURE.md#a-context-for-hdr) now, which is not measured there yet |

At 1920 x 1044 OpenGL waits 0.7 ms for the shared texture and gives it back in 0.9, and Windows takes it in 0.3.

**Trying it without looking.** `test_system_hdr_windows` does all of it in a window that nobody sees, on a PC with a real driver: other sizes, 700 pictures one after the other, each compared with what was drawn, the way opened twelve times, HDR switched off and on, every display asked. On the Radeon its 325 checks are right, and the pictures come at the display's own 165 a second. Built with `-mwindows` it writes `hdr-test.txt` beside itself. Machines for tests have no such driver, and Wine has none either. There it only says so.

## Phones and tablets

Such a phone shows HDR beside everything else. White is as bright as its brightness bar says, and what is brighter gets the light that the display has left at that moment: a lot in a room, little in the sun, none while it saves its battery.

- **White is the white of every other app.** Paper, words, skin and stone keep the numbers that they have without HDR. So nothing but what shines changes when it is switched on, and the brightness bar moves all of it.
- What shines is as far above white as on a television, a flame three times, as long as the phone has that much. From seven tenths of what it has on light is bent softly. If it has nothing left the picture is the ordinary one.
- **Nothing jumps.** The game asks before every picture how much there is. Less counts at once, more comes within half a second (`app/headroom.h`).

**Four ways were possible.** How many devices have what is from [reports](https://opengles.gpuinfo.org/listeglextensions.php) and from [Google's numbers](https://capgo.app/android-distribution-chart/) of October 2026.

| | Devices | |
| --- | --- | --- |
| A surface of our own that says with each picture how many times white it goes up to ([`setExtendedRangeBrightness`](https://developer.android.com/reference/android/view/SurfaceControl.Transaction)) | Android 14 and newer, 56 %. Of these all that have HDR and [tell how much of it](https://source.android.com/docs/core/display/mixed-sdr-hdr) | **This is the one.** It is how Android itself shows bright photos, and the only one that knows the white of other apps |
| `EGL_EXT_gl_colorspace_bt2020_pq` | 15 %, and from Android 16 on [all with HDR](https://source.android.com/docs/compatibility/16/android-16-cdd) | It counts in candelas, and each phone makes something else of them. Our white would be brighter or darker than that of other apps |
| `EGL_EXT_gl_colorspace_scrgb`, `…_scrgb_linear` | 16 % | 1 is white there, but the window cannot say how far it goes above it. 8 bytes for a pixel instead of 4 |
| `Window.setColorMode(COLOR_MODE_HDR)` | Android 8 and newer | Goes for what Android draws itself, not for the surface that OpenGL has |

**If anything is missing or fails there is one way back, the window as without HDR**, and `log.txt` says why. A second one through EGL would look different on every phone, and nobody could say whether it is right.

| | |
| --- | --- |
| `system/hdr_phone` | The surface over SDL's window, three pictures in memory that OpenGL and the display share, and what the system says about them. All functions are looked for while the program runs, because it also starts on Android 7 |
| `android/Light.java` | How many times white the display shows at this moment, how a picture for it is best turned, and whether somebody else shows it as well. A picture cannot wait for the answers, so a thread of its own gets them, four times a second and when the display says that it has more or less light |

- The picture has 10 bits for a colour. Its numbers are lights of Display P3 on the curve of ordinary pictures (sRGB), and the largest stands for the brightest that the phone has just now. Android's own programs do it the same way, so the display keeps the colours that the player has chosen for the phone.
- It asks for four times white. A phone spends no more light than its apps ask for, and the few glints above that are not worth the battery.
- Phones are built upright, so the picture is turned while it is drawn. Otherwise the phone would need its graphics chip once more for that.
- The surface lies beside that of SDL's window (`Light.surfaceAbove`). Android's own function would put it inside. There it is cut to the picture that the window got last, and that can be one from before the phone was turned.
- When the phone is turned or its window changes the next pictures go to SDL's window, and half a second later the way begins anew. When another app comes it is closed, and opened with the first picture after that. If it fails in the middle of a game it is opened again after three seconds, three times until the player has been to another app. All that time the game is drawn as for HDR, because it would stand still for its other shaders.
- **When nothing is left above white it goes on as it is.** So it is in the sun, where the phone needs all its light for white: HDR shows nothing more there and still costs one more pass over all pixels. Going back to the window by itself would be worse. The view has other shaders without HDR, so the game would stand still until they are translated (3 to 28 seconds on the emulated phone, whose PC had more or less to do), and at that moment flames, lamps and windows would become darker, because those for HDR lift them to white even then. Whoever plays outside for long switches it off.
- **On a second screen and in a film nothing is brighter than white**: a television at the phone, a projector, a recording. They have no such light, and Android makes the whole picture darker for them, so that the flames keep their distance. So the game does without until it is on the phone's display alone. That the screen is filmed Android tells from 15 on, whoever has `DETECT_SCREEN_RECORDING` in the manifest.
- A picture that the phone keeps (a screenshot) has the bright parts from Android 16 on, before that they end at white.
- Everything that is drawn has to [expect it](#how-bright). So whoever switches it on in the middle of a game sees "Preparing HDR" for a moment, while all of it is [made again](PICTURE.md#a-context-for-hdr).
- **Nobody can try every phone, and on a black picture nobody finds the switch again.** So the game [asks whether HDR can stay](#options), and without an answer it goes off by itself.

**What it costs.** While it is off a question to the phone once a second. While it is on, for a phone with 2400 x 1080:

| | |
| --- | --- |
| The pictures for the display | 4 bytes for a pixel like those of the window, 10.4 MB each. Three of them are 31 MB more |
| The canvas | 8 bytes for a pixel, 20.7 MB |
| What the display reads | as much as without HDR, 0.62 GB a second at 60 Hz |
| What the graphics chip does | one more pass over all pixels, and canvases of the view with twice the memory |

The larger part of the warmth is the light itself. On an OLED only the pixels that shine take more.

**What the log says.** The first line stands there on every phone, also if the choice is not in the options. The third comes when the way is open, the fourth as often as the light has changed and rests again. The second and the last are for [the next start](#options). Heat is [Android's own measure](https://developer.android.com/reference/android/os/PowerManager), from 0 for a phone that is cool to 6 for one that switches itself off.

```
HDR: the phone's own display with HDR, up to 500 candelas, brightness 52 of 255, heat 0 of 6, battery saver off
HDR begins
The display shows HDR: 1 times white now, 4 wished, 8 at most, 720 x 1600 pixels turned by 90, 10 bits for a colour, 4 bytes for a pixel, …, ready after 129 ms
HDR: 4.02 times white now, 4 wished, 8 at most, 720 x 1600 pixels turned by 90, 10 bits for a colour, 4 bytes for a pixel, …
HDR has held for 600 pictures
```

**Trying it without a phone.** `tests/platforms/android_hdr.sh` gives the display of an emulator what a maker writes down for an OLED, and changes its light: another brightness, the battery saver, a film, a second screen, another app, the phone turned, no HDR any more. After each the log has to say so. That tells whether the picture finds its way to the display, not how it looks there. On a phone in the hand: a flame is clearly brighter than the words of the menu, and these stay as they are when HDR is switched off and on.

## Options

`game/scripts/NovaHDR.gml` has two rows of `Options > Display`. They come and go with the display. A phone has only the first, *On* or *Off*, because its brightness bar decides on white.

| Row | There | In `options.ini`, `[Display]` |
| --- | --- | --- |
| HDR: *Automatic*, *Off* | while the display has HDR and it is switched on | `HDR`, 1 or 0. Without it `HdrChoice::kAtFirst`, 0 on phones |
| HDR brightness | while the picture is made for it. It opens a page with two numbers | |
| … White: *Automatic*, 100 to 500 nits | | `HDRWhite`, the candelas of white, 0 for those of other programs |
| … Brightest light: *Automatic*, 200 to 2500 nits | only what makes sense for that white | `HDRLight`, 0 for what the display says of itself |

What shines keeps its distance to white. With 100 nits, for a dark room, a flame has 300. A display that can do little more than its white has little room for light: with a white of 260 on one that ends at 410 a flame is 1.6 times as bright as a page, with one of 125 nearly three times.

**The page shows both numbers in a picture** (`NovaHDRPage.gml`): a dark wall, a flame, a page to read, and beside them a window full of light with a small sun in it. *Automatic* says which number it stands for. X takes both back to it.

- White is right when one likes to read the page. Everything white in the game is as bright as that.
- The window is the brightest light that the game has, whatever the display says it can do (`NovaWindow_HdrWhole`), and the sun in it is exactly as bright as the number. A display that cannot do more shows both the same. So the player goes up until the sun has just disappeared, as the [HDR Gaming Interest Group](https://www.hgig.org/doc/ForBetterHDRGaming.pdf) advises and as consoles ask it. From then on light is bent into what the display really has, instead of being cut off there.
- The window is dark until that row is chosen. Nobody has to read beside it.

On Windows an *Off* without `HDRLight` beside it does not count, and the next start takes it out: up to beta.7 there was no such row, but "Defaults" wrote one all the same (`app/home.cpp`).

The program reads all three before it opens the window. Later the scripts tell it (`HdrChoice` in `system/hdr_display.h`), and it does that before the next picture.

**There is a way back that needs no eyes.**

- *On a phone and on Windows whoever switches it on has to say yes.* As soon as the picture is there the game asks "Keep HDR?" (`NovaHDR_Asks`). After twelve seconds without an answer it goes off, also when the player leaves the options or no such picture comes within ten seconds. Only a yes is kept in `options.ini`, so a phone on which the game ends or stays black has none at the next start.
- *Where it comes by itself on Windows it is on trial* until somebody plays on with it ([above](#windows)).
- *Everywhere a start remembers the one before.* `log.txt` has the line `HDR begins` before the first picture for such a display, and `HDR has held for 600 pictures` when nothing can be wrong any more. If the program ended between the two without a word, or crashed, the next start writes `HDR=0` into `options.ini` and says so (`app/home.cpp`). Whoever chooses it again gets it again.

| Function | |
| --- | --- |
| `NovaWindow_Hdr()` | 0 there is no such display, 1 there is one, 2 the picture is made for it, 3 the same on a phone |
| `NovaWindow_HdrAtFirst()` | Whether a player who has not chosen gets it |
| `NovaWindow_HdrAsks()` | Whether whoever switches it on is asked if it can stay |
| `NovaWindow_HdrStays()` | They have said yes |
| `NovaWindow_HdrWalks()` | Link walks in this step (`NovaHDR_Step`) |
| `NovaWindow_HdrOnPhone()` | Whether it is a phone, also before the picture is there |
| `NovaWindow_HdrWhite()`, `NovaWindow_HdrLight()` | The white of other programs and the brightest light, as the system has them. 0 if nobody knows |
| `NovaWindow_SetHdr(wanted, white, light)` | What the player has chosen, 0 for a number of the system |
| `NovaWindow_HdrWhole()` | The next pictures end where the game ends and not where the display does. Whoever wants that says it in each one |

## Looking at it

`--hdr WHITE:BRIGHTEST` draws as for a display with these candelas, whatever is there, and works everywhere. Beside each `shot_N.png` of `--shots` lies `hdr_N.png` then: what the display would get, with 16 bits for a colour.

```
engine/tools/scene.py NAME --at 10:4 --shots 260 -- --hdr 203:1000
engine/tools/candelas.py build/scenes/NAME/hdr_260.png --sheet sheet.png
```

`candelas.py` says how bright the picture is in the mean, how many times that of an ordinary one this is, how bright its brightest pixel, and how much of it is above white. Its sheet has the ordinary picture on the left and false colours on the right: grey is white at most, then green to 300, yellow to 450, orange to 700, red to 1000. A red or a blue light has little brightness for the eye even if it is far above white. `--strongest` shows those.

For a new light look at a room without any other, at `--quality 1` to `4`, and at one that is dark. A step below a flame no floor may be above white.

`engine/tools/bright.py` plays 50 places with HDR and without, from the title to the last fight, in about two minutes. It says how bright each is, and it is wrong if one is more than a fifth brighter than without HDR where there is no lightning (below 5 candelas in the mean a single lamp is most of the light, and may be), if a single pixel is no colour, or if a place no longer has what it is there for. After a change to a shader run it with `--software` too, for a few places: that counts with [16 bits](PICTURE.md#shaders) like the chips of AMD, which are in Steam's own machines.

## Tests

- `test_draw_bright`: no shader gives such a canvas what a window would not take, whatever it works out: endless numbers, roots of less than nothing, places that are too large for 16 bits. And an ordinary canvas gets the same to the last bit as without that, also with 16 bits.
- `test_app_hdr_picture`: white has its candelas, dark red its place among the wide colours, what shines goes on with the same curve, what glares ends where it was announced, and what the player chooses is done with the next picture. A picture that is read back is the same as without HDR.
- The same test takes the place of Windows. Every grey has the light that it has in an ordinary window, for displays of 200 to 5000 candelas. The window comes to another display and back, the chip begins anew, the OpenGL context goes: each time the way is closed, and opened again or not, as it should be.
- And that of a phone. All greys come back as they were with 10 bits, however much light there is, but for one or two of the darkest. What shines goes on above them and ends at what the display has. The picture lies turned. Less light counts at once, more comes softly. A phone that is turned, another app, a way that fails, a player who changes their mind: each time the picture is in the window, and the way is opened again or not, as it should be.
- `test_system_hdr_display`: the words of displays, whole, cut off and wrong, and the change of colours.
- `test_view_shaders`: every shader that is another one for HDR, in every quality. More than half are not.
- `test_system_hdr_windows`: [Windows](#windows), on a PC with a real driver.
- `test_library_system`, `test_app_home`: the functions, and what `options.ini` and `hdr.txt` say before the window opens.
- `test_app_hdr_trial`: when a trial begins and what ends it.
- `tests/hdr_by_itself.py DIR/beyond zeldadoi.port PACK`: the [net](#windows) in the whole game, the way of Windows on Linux. Somebody sees nothing, looks at the title three times, or twice and then plays, comes from 3.0.0, plays on, leaves by the menu, switches it on and keeps it. A minute.

Three variables are for hidden runs. `BEYOND_TEST_HDR_TRIAL=1` has a trial like a start by a player, which a test leaves alone otherwise. With `BEYOND_TEST_HDR_AWAY=FIRST:LAST` the display has no HDR between these steps, as if the window stood on another one or HDR was switched off in Windows. From `0` on the game starts without it. With `BEYOND_TEST_HDR_BLACK=1` nothing of the pictures gets to the display. A hidden run on a PC with Windows whose display has HDR switched on has it, too. For pictures without it write `HDR="0"` into its `options.ini`.

The way to the display needs one. Without one a gamescope that has no window tries it (`--backend headless --hdr-enabled --hdr-debug-force-support --hdr-debug-force-output`), with the validation of Vulkan on: what that says is about the layer of gamescope, not about us.

## What it costs

Without HDR nothing: no canvas, no shader, no call. The program looks at the environment once and never again. In Steam's Game Mode, where the player may switch HDR on at any moment, every shader keeps [within bounds](#how-bright) from the beginning, which is a few steps for each pixel and changes none of them.

With it the finished picture takes 0.17 milliseconds for the colours and 0.08 for the copy at 3840 x 2160 (Radeon RX 9060 XT), and at 120 Hz with a variable rate 2 or 3 of 2,900 pictures came late.

The view draws on canvases that need twice the memory, and blurs one small canvas more for the halo. `test_view_frame … hdr` draws the same pictures with and without it. A notebook (Intel Arc B390) needs for one in *High* 2.4 instead of 2.2 milliseconds at 1280 x 800, and 11.8 instead of 9.2 at 3840 x 2160. The [quality that suits a computer](VIEW.md#quality) is measured at the start with whatever light is on then.

## Known and left

- Seen by a person on one display so far, a television at a Radeon RX 9060 XT. On a Steam Deck OLED nobody has tried it yet. Its chip should need less than half a millisecond for the way to the display at 1280 x 800, which is an estimate.
- **The first time that HDR is switched on, a driver has to make all shaders for that light.** By the clock that took 14 seconds on a Radeon RX 7900 XTX with Windows and 5 to 13 on a notebook (Intel Arc B390). A slower card needs longer, and Windows calls a window that does not answer for five seconds "not responding". A single shader is one piece, and so are the pages of the title's landscape. Making them beforehand would need a second OpenGL beside that of the game, because it plays in one of the other kind.
- **On Windows it was measured with one Radeon only.** For the chips of NVIDIA and Intel the log of a player has to say whether it works: `HDR is good on …`, or why it is off.
- Other systems: SDL2 has no way for HDR, and each system has one of its own. A Mac needs one that does not disturb what the desktop shows.
- **No phone has shown it yet**, only an emulated one with Android 16. When one does it well `HdrChoice::kAtFirst` can be true there, too.
- On Android 14 nobody says that the screen is filmed, so such a film is dark while HDR is on. `adb shell screenrecord` does not say it on any.
- iPhones and iPads have such a display as well. Apple's way to it is Metal.
- In a window on a desktop without gamescope there is nothing yet, although some of them can do it with Wayland.
- The gold of the title glints up to 800 candelas for a moment. That is meant.
- In *Low* and *Medium* floors and water do not glint above white. Their light is worked out at corners and on a coarse canvas, not at every pixel.
