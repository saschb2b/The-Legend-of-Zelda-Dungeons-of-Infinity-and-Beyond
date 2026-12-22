# Playing Beyond on more systems

[PortMaster on ROCKNIX](../README.md#install) remains the released handheld edition. [Play in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) or [choose a download](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/#downloads) for your device. Each installer applies the patch on your device. Keep exports private and back up your saves before updating.

The handhelds and every system here run the game in [our engine](../engine/BEYOND.md), a fork of gmRunner that also holds this game's own C code. The PlayStation exports are the exception and lack the HD-2D view.

| System | What works so far |
| --- | --- |
| [Linux](#desktop) | Tested the opening dungeon, movement and inventory with SDL2. |
| [Windows](#desktop) | Cross-built for x64. Tested startup and character drawing under Wine. |
| [macOS](#desktop) | Web app or local player, pending a Mac test. |
| [Steam Deck](#steam-deck-and-flatpak) | Web app or local Flatpak build for Linux. A Deck test is still needed. |
| [Browser](#browser) | WebAssembly player with automatic installation, touch controls and browser saves. A local player is also available. |
| [Android](#android) | One app for ARM64 and x86-64. Automatic setup, offline play and private saves. |
| [iPhone and iPad](#iphone-and-ipad) | Home Screen web app, pending device tests. |
| [Switch](#switch) | SD card download with a dedicated launcher, pending a hardware test. |
| [Vita](#playstation-development) | Experimental YoYo Loader package. Requires an external ARMv7 runner. |
| [PS4 and PS5](#playstation-development) | Developer inputs only. No installable PlayStation build. |

## Getting started

Open the app with internet access the first time. It checks the original PortMaster files and applies the patch locally. Save at a Save Tent before updating. Keep using the same app or browser profile for your saves.

## Desktop

On Windows, Linux or macOS, [open the game](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) and choose **Install** or **Add to Dock** in your browser when available. Start it from the new icon. The installed web app opens directly and saves the original download for offline play.

The [desktop launcher ZIP](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest/download/Beyond-Desktop-Launcher.zip) also works with RecompLauncher. Extract and open **Beyond.cmd** on Windows, **Beyond.command** on macOS or **Beyond.sh** on Linux. It uses the web player when there is no native installation. Browser saves belong to that browser. With Python 3.11+ and a built `gmrunner` on PATH, the launcher uses the native player and keeps the existing local saves.

### Building the native player

1. Install CMake, a C++17 compiler and SDL2 development files.
   - Debian or Ubuntu users can run `sudo apt install build-essential cmake libsdl2-dev python3`.
   - On macOS, install the Xcode command line tools and run `brew install python cmake sdl2`.
   - On Windows, use the MSYS2 UCRT64 shell and run `pacman -S --needed mingw-w64-ucrt-x86_64-{python,gcc,cmake,ninja,SDL2}`. Launch from the same shell so the SDL2 and compiler DLLs are available.
2. Run these commands. The first builds the player from [engine/](../engine/BEYOND.md). gmRunner 0.3.1 itself also plays the game, without the HD-2D view and with wrong sword hits.

   ```sh
   python3 -m platforms.build_runner
   python3 portable.py play
   ```

Later, run just the second command. You can also use `--runner path/to/gmrunner`. The default data folder is `Dungeons of Infinity and Beyond` in your home directory. New versions use a fresh game folder and keep the same `savedata`. Pass `--data-dir` to keep a separate profile.

RecompLauncher passes its own data folder to the native player. The [launcher manifest](../recomplauncher.json) asks for no input files. For command-line builds only, pass `--upstream-zip path/to/zeldadoi.zip` to reuse a verified PortMaster archive offline. Keep exports private.

## Steam Deck and Flatpak

In Desktop Mode, [open the game](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?play) and install it from the browser menu. Add it to Steam as a non-Steam game to use it in Gaming Mode.

On an x86-64 Linux PC or in Desktop Mode, install Flatpak 1.16 or newer and the Freedesktop SDK and runtime. With Flathub configured, use these commands.

```sh
flatpak install --user flathub org.freedesktop.Sdk//25.08 org.freedesktop.Platform//25.08
python3 -m platforms.flatpak
flatpak install --user .build/Beyond.flatpak
flatpak run io.github.saschb2b.Beyond
```

The first launch needs internet access to get the original ZIP. The built Flatpak contains the local runner and must stay private. Add the installed app to Steam as a non-Steam game and use a gamepad layout. Saves are under `~/.var/app/io.github.saschb2b.Beyond/data/beyond/savedata`.

## Browser

[Open the browser player](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) and choose **Start game**. Allow about 100 MiB for the original PortMaster files plus the patch and player. Keep your browser's site storage enabled. The installed app starts automatically. Let the first download and setup finish while online.

Use a browser with WebGL and site storage enabled. On touchscreens, **Start game** requests fullscreen. Use the corners button at the right edge (below the picture in portrait) to enter or exit fullscreen if your browser supports it. On a phone, hold it upright for controls below the picture or turn it sideways for a larger picture with translucent controls. Buttons light up while pressed. Slide your thumb around the D-pad to move, including diagonally. **A** confirms or interacts, **B** goes back or swings the sword, **Select** pauses and **Start** opens inventory.

Use Enter to confirm, the arrow keys to move and Ctrl for the sword. Pressing a key hides the touch controls. Tap the picture to bring them back. A connected controller keeps the controls hidden while the browser detects it.

Save at a Save Tent and return on the same device and browser. Clearing site storage or playing in a private window can lose them.

### Local browser build

With CMake and an activated Emscripten SDK, build the local player and export the game separately.

```sh
python3 -m platforms.web.build .build/browser
python3 portable.py web --output .build/web-game
```

Open `.build/browser/index.html` in a browser with WebGL, IndexedDB and folder selection. Choose `.build/web-game/Beyond`. The page loads the files locally. You can reuse the same folder from a desktop export. This player stores saves separately from the hosted one.

## Android

Install the [signed Dungeons of Infinity and Beyond APK](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest/download/doi-beyond-installer.apk) on ARM64 or x86-64 Android 7 or newer. Open the game while online and allow about 250 MiB of free space. It downloads 44 MiB from PortMaster, verifies the files, prepares the game and launches it. Later launches work offline. On-screen **A** confirms and **B** swings or backs out. A connected controller takes over automatically.

Install future APKs over this one. The game updates on launch and keeps your saves. Clearing app storage or uninstalling deletes them. The first upgrade from the older installer starts fresh in private app storage. Your separate gmRunner folders remain untouched.

[Obtainium](https://obtainium.imranr.dev/) can track [this repository](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond) with the existing filename `doi-beyond-installer.apk`. The app includes [Recompa metadata](../recompa.json). See [building the Android app](TESTING.md#android-app) for sources and notices.

## iPhone and iPad

Open the [game in Safari](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/), choose **Share → Add to Home Screen**, then open **Dungeons of Infinity and Beyond** from that icon. The web app downloads and patches the game on first launch. Keep launching from the icon so you use the same save storage. Removing the app or clearing its data can remove saves.

## Switch

[Prepare the Switch download](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?download=switch) on a computer. The browser combines the verified original, patch and game-specific launcher locally. Download the ZIP and extract it to the root of your SD card. In the Homebrew Menu, open **Dungeons of Infinity and Beyond** with full application memory. A confirms and B backs out. Preserve `switch/gmrunner/profiles/<account>/NovaAdventureStep` when updating. The [Switch launcher source](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/switch-source.zip) includes the build command. Hardware testing is pending.

## PlayStation development

**Vita** requires [YoYo Loader](https://github.com/Rinnegatamante/yoyoloader_vita#setup) and a compatible ARMv7 GameMaker VM runner from your own blank Android export. The PortMaster package only supplies ARM64. Run `python3 portable.py vita --vita-template blank.apk --output .build/vita-game`. The experimental archive goes at `ux0:data/gms/Beyond/game.apk`. Its library architecture is checked, but loader compatibility, memory limits and controls need a real device test.

**PS4 and PS5** require access to a compatible licensed GameMaker VM console project and the corresponding platform SDK. Run `python3 portable.py ps4 --output .build/ps4-game` or use `ps5` and a new folder. Import `games/beyond` as Included Files and use the generated `boot.gml` in the first room's Create event. This uses [GameMaker's game_change](https://manual.gamemaker.io/monthly/en/GameMaker_Language/GML_Reference/General_Game_Control/game_change.htm). The exports contain the original patched VM data without gmRunner changes. Console compilation, deployment and runtime compatibility are unverified.
