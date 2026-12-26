# Displays with HDR

Such a display can show light that is brighter than the white of a page. There the game's flames, lamps, lava, lightning, magic, windows and glints are brighter than white. **Everything else has the colour and the brightness that it has on any other display**, and without HDR no picture differs by a single bit.

So far it works where Steam's Game Mode shows the game on Linux, on a PC at a television for example. Nothing has to be installed, and nothing is asked. The program sees that HDR is switched on, also in the middle of a game.

## How bright

Brightness is counted in candelas for a square metre, which players call nits. White is as bright as the system shows ordinary programs, 203 if it does not say.

| What | Candelas, with white at 203 |
| --- | --- |
| Words, pages, paper, skin, stone in the light of a lamp, clouds, foam, a white dress | 203 at most, as without HDR |
| The core of a flame, a spark, a coal | about 600 |
| Lamps, neon, the screens of the arcade, the plates of its dance floor | 300 to 600 |
| Cracks and bubbles of lava, not its crust | 300 to 600 |
| Glass with the sky behind it, coloured glass | 300 to 400 |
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

## Options

`game/scripts/NovaHDR.gml` has two rows of `Options > Display`. They come and go with the display.

| Row | There | In `options.ini`, `[Display]` |
| --- | --- | --- |
| HDR: *Automatic*, *Off* | while the display has HDR and it is switched on | `HDR`, 1 or 0 |
| HDR brightness: *Automatic*, 100 to 400 nits | while the picture is made for it | `HDRWhite`, the candelas of white, 0 for those of other programs |

What shines keeps its distance to white. With 100 nits, for a dark room, a flame has 300.

The program reads both before it opens the window. Later the scripts tell it (`HdrChoice` in `system/hdr_display.h`), and it does that before the next picture.

| Function | |
| --- | --- |
| `NovaWindow_Hdr()` | 0 there is no such display, 1 there is one, 2 the picture is made for it |
| `NovaWindow_SetHdr(wanted, white)` | What the player has chosen |

## Looking at it

`--hdr WHITE:BRIGHTEST` draws as for a display with these candelas, whatever is there, and works everywhere. Beside each `shot_N.png` of `--shots` lies `hdr_N.png` then: what the display would get, with 16 bits for a colour.

```
engine/tools/scene.py NAME --at 10:4 --shots 260 -- --hdr 203:1000
engine/tools/candelas.py build/scenes/NAME/hdr_260.png --sheet sheet.png
```

`candelas.py` says how bright the picture is in the mean, how many times that of an ordinary one this is, how bright its brightest pixel, and how much of it is above white. Its sheet has the ordinary picture on the left and false colours on the right: grey is white at most, then green to 300, yellow to 450, orange to 700, red to 1000. A red or a blue light has little brightness for the eye even if it is far above white. `--strongest` shows those.

For a new light look at a room without any other, at `--quality 1` to `4`, and at one that is dark. A step below a flame no floor may be above white.

`engine/tools/bright.py` plays 49 places with HDR and without, from the title to the last fight, in about two minutes. It says how bright each is, and it is wrong if one is more than a fifth brighter than without HDR where there is no lightning, or if a single pixel is no colour. After a change to a shader run it with `--software` too, for a few places: that counts with [16 bits](PICTURE.md#shaders) like the chips of AMD, which are in Steam's own machines.

## Tests

- `test_draw_bright`: no shader gives such a canvas what a window would not take, whatever it works out: endless numbers, roots of less than nothing, places that are too large for 16 bits. And an ordinary canvas gets the same to the last bit as without that, also with 16 bits.
- `test_app_screen`: white has its candelas, dark red its place among the wide colours, what shines goes on with the same curve, what glares ends where it was announced, and what the player chooses is done with the next picture. A picture that is read back is the same as without HDR.
- `test_system_hdr_display`: the words of displays, whole, cut off and wrong, and the change of colours.
- `test_view_shaders`: every shader that is another one for HDR, in every quality. More than half are not.
- `test_library_system`, `test_app_home`: the two functions, and what `options.ini` says before the window opens.

The way to the display needs one. Without one a gamescope that has no window tries it (`--backend headless --hdr-enabled --hdr-debug-force-support --hdr-debug-force-output`), with the validation of Vulkan on: what that says is about the layer of gamescope, not about us.

## What it costs

Without HDR nothing: no canvas, no shader, no call. The program looks at the environment once and never again. In Steam's Game Mode, where the player may switch HDR on at any moment, every shader keeps [within bounds](#how-bright) from the beginning, which is a few steps for each pixel and changes none of them.

With it the finished picture takes 0.17 milliseconds for the colours and 0.08 for the copy at 3840 x 2160 (Radeon RX 9060 XT), and at 120 Hz with a variable rate 2 or 3 of 2,900 pictures came late.

The view draws on canvases that need twice the memory, and blurs one small canvas more for the halo. `test_view_frame … hdr` draws the same pictures with and without it. A notebook (Intel Arc B390) needs for one in *High* 2.4 instead of 2.2 milliseconds at 1280 x 800, and 11.8 instead of 9.2 at 3840 x 2160. The [quality that suits a computer](VIEW.md#quality) is measured at the start with whatever light is on then.

## Known and left

- Seen by a person on one display so far, a television at a Radeon RX 9060 XT. On a Steam Deck OLED nobody has tried it yet. Its chip should need less than half a millisecond for the way to the display at 1280 x 800, which is an estimate.
- Other systems: SDL2 has no way for HDR, and each system has one of its own. Windows and macOS need one that does not disturb what the desktop shows.
- Android is for later, when somebody can look at a phone with HDR: an emulator does not show whether it is right. With PQ through EGL (`EGL_EXT_gl_colorspace_bt2020_pq`) every phone decides for itself how bright our white is, and it would not be that of the other apps. From Android 14 on there is a better way: a canvas of 16-bit floats in which 1 is that white (`ADATASPACE_SCRGB`), and `ASurfaceTransaction_setExtendedRangeBrightness`, which says how far the light goes above it. It needs a surface of our own over SDL's window (`ASurfaceControl_createFromWindow`), with functions that are looked for while the program runs, as for Vulkan here.
- In a window on a desktop without gamescope there is nothing yet, although some of them can do it with Wayland.
- The gold of the title glints up to 800 candelas for a moment. That is meant.
- In *Low* and *Medium* floors and water do not glint above white. Their light is worked out at corners and on a coarse canvas, not at every pixel.
