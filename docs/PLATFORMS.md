# Playing Beyond on more systems

[PortMaster on ROCKNIX](../README.md#install) remains the released handheld edition. [Play in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) or [choose a download](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/#downloads) for your device. Each installer applies the patch on your device. Keep exports private and back up your saves before updating.

| System | What works so far |
| --- | --- |
| [Linux](#desktop) | Tested the opening dungeon, movement and inventory with SDL2. |
| [Windows](#desktop) | Cross-built for x64. Tested startup and character drawing under Wine. |
| [macOS](#desktop) | Native build instructions, pending a Mac test. |
| [Steam Deck](#steam-deck-and-flatpak) | Local Flatpak build for Linux. A Deck test is still needed. |
| [Browser](#browser) | WebAssembly player with automatic installation, touch controls and browser saves. A local player is also available. |
| [Android](#android) | On-device installer and separate gmRunner app. Tested in an Android 14 emulator. |
| [iPhone and iPad](#iphone-and-ipad) | Game folder and optional unsigned runner IPA, pending device tests. |
| [Switch](#switch) | SD card layout and optional runner NRO, pending a hardware test. |
| [Vita](#playstation-development) | Experimental YoYo Loader package. Requires an external ARMv7 runner. |
| [PS4 and PS5](#playstation-development) | Developer inputs only. No installable PlayStation build. |

## Getting started

The browser and Android installer work without Python. For command-line setup use Python 3.11 or newer from the project root. On Windows, substitute `python` for `python3`. The scripts use the checked-in patch, verify the [original PortMaster 1.1.6 VM ZIP](https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip) and build your game on your own machine. To reuse that ZIP offline, pass `--upstream-zip path/to/zeldadoi.zip` to the installer. Leave it intact.

Keep exports private. They contain game files. Each export needs a **new folder**. On a device, keep the old folder until the new one runs and back up your saves before changing versions. Save progress at a Save Tent. The Wi-Fi updater in the game needs the PortMaster launcher. On other platforms, rerun the installer with the updated patch.

## Desktop

Extract the [desktop launcher ZIP](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest/download/Beyond-Desktop-Launcher.zip) and open a terminal in the extracted folder. The launcher downloads the original game on first use.

1. Install CMake, a C++17 compiler and SDL2 development files.
   - Debian or Ubuntu users can run `sudo apt install build-essential cmake libsdl2-dev python3`.
   - On macOS, install the Xcode command line tools and run `brew install python cmake sdl2`.
   - On Windows, use the MSYS2 UCRT64 shell and run `pacman -S --needed mingw-w64-ucrt-x86_64-{python,gcc,cmake,ninja,SDL2}`. Launch from the same shell so the SDL2 and compiler DLLs are available.
2. Run these commands. The first builds [gmRunner 0.3.1](https://github.com/KliffDesaix/gmrunner/tree/v0.3.1) from verified source. Skip it if you already have this version on PATH.

   ```sh
   python3 -m platforms.build_runner
   python3 portable.py play
   ```

Later, run just the second command. You can also use `--runner path/to/gmrunner`. The default data folder is `Dungeons of Infinity and Beyond` in your home directory. New versions use a fresh game folder and keep the same `savedata`. Pass `--data-dir` to keep a separate profile.

**RecompLauncher** reads [the launcher manifest](../recomplauncher.json) from the root of the desktop ZIP. Make Python and gmRunner available on PATH. Skip the optional ZIP to download from PortMaster on first launch, or select your original ZIP to install offline. The launcher passes its own data folder and offers **Open Saves Folder**. To make a local archive, run `python3 -m platforms.desktop .build/Beyond.zip`. You can also extract it yourself and run `Beyond.cmd` or `Beyond.sh`.

## Steam Deck and Flatpak

On an x86-64 Linux PC or in Desktop Mode, install Flatpak 1.16 or newer and the Freedesktop SDK and runtime. With Flathub configured, use these commands.

```sh
flatpak install --user flathub org.freedesktop.Sdk//25.08 org.freedesktop.Platform//25.08
python3 -m platforms.flatpak
flatpak install --user .build/Beyond.flatpak
flatpak run io.github.saschb2b.Beyond
```

The first launch needs internet access to get the original ZIP. The built Flatpak contains the local runner and must stay private. Add the installed app to Steam as a non-Steam game and use a gamepad layout. Saves are under `~/.var/app/io.github.saschb2b.Beyond/data/beyond/savedata`.

## Browser

[Open the browser player](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) and choose **Start game**. Allow about 100 MiB for the original PortMaster files plus the patch and player. Your browser verifies the download and applies the patch locally. Leave **Remember the game in this browser** checked to reuse the original files. If the download fails, expand **Already have the original ZIP?** and choose the unopened 1.1.6 VM ZIP.

Use a browser with WebGL and site storage enabled. On touchscreens, **Start game** requests fullscreen. Use the corners button at the right edge (below the picture in portrait) to enter or exit fullscreen if your browser supports it. On a phone, hold it upright for controls below the picture or turn it sideways for a larger picture with translucent controls. Buttons light up while pressed. Slide your thumb around the D-pad to move, including diagonally. **A** confirms or interacts, **B** goes back or swings the sword, **Select** pauses and **Start** opens inventory.

Use Enter to confirm, the arrow keys to move and Ctrl for the sword. Pressing a key hides the touch controls. Tap the picture to bring them back. A connected controller keeps the controls hidden while the browser detects it.

Save at a Save Tent and return on the same device and browser. **Forget download** keeps saves. Clearing site storage or playing in a private window can lose them.

### Local browser build

With CMake and an activated Emscripten SDK, build the local player and export the game separately.

```sh
python3 -m platforms.web.build .build/browser
python3 portable.py web --output .build/web-game
```

Open `.build/browser/index.html` in a browser with WebGL, IndexedDB and folder selection. Choose `.build/web-game/Beyond`. The page loads the files locally. You can reuse the same folder from a desktop export. This player stores saves separately from the hosted one.

## Android

On ARM64 Android you can [prepare Beyond.zip in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?download=android) and start at step 2. For the native route use the [signed Beyond Installer](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest/download/doi-beyond-installer.apk) and [gmRunner 0.3.1](https://github.com/KliffDesaix/gmrunner/releases/tag/v0.3.1). To build the installer locally, see [Testing](TESTING.md#portable-checks).

1. In **Beyond Installer**, tap **Download and patch** to fetch and verify the 44 MiB original from PortMaster. For offline installation, tap **Choose PortMaster ZIP** and pick the intact original. Save the resulting `Beyond.zip` to Downloads.
2. Extract it into `Internal storage/gmrunner`. Check that you have `gmrunner/Beyond/data.win`.
3. Open gmRunner, enable its shared storage option and select **Beyond**. The installer uses the system file picker to save the ZIP. gmRunner handles access to the game folder separately.

When updating, run the new installer and extract the new ZIP again. Keep the separate `gmrunner/Saves` folder. Updating the APK alone leaves the old game in place.

Alternatively, run `python3 portable.py android --output .build/android-game --with-runner` on a computer. Install the downloaded runner APK and copy the exported `gmrunner/Beyond` folder into place.

**Recompa and Obtainium** — The signed installer embeds [Recompa metadata](../recompa.json) for a port builder and offers **Track installer updates in Obtainium**. Catalog listings are separate. You can also add [this repository](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond) in [Obtainium](https://obtainium.imranr.dev/) and select `doi-beyond-installer.apk`. These update the installer. Run it again for new game data. Debug builds have a different signing key.

## iPhone and iPad

[Prepare the game in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?download=ios) and download gmRunner separately, or run `python3 portable.py ios --output .build/ios-game --with-runner`. Sign and install the gmRunner IPA with SideStore or AltStore Classic on iOS or iPadOS 17 or newer. Open it once. In Files, copy the exported `Beyond` folder to **On My iPhone** or **On My iPad → gmRunner**. Select the game in the app. See [gmRunner's mobile guide](https://github.com/KliffDesaix/gmrunner/blob/v0.3.1/docs/MOBILE.md).

On both mobile platforms, keep `Saves/NovaAdventureStep` beside the game folders. On the touch pad, the **right** face button confirms and interacts and the **bottom** button swings the sword and backs out. The letters on the runner overlay follow Xbox positions. Open the runner menu to adjust on-screen controls.

## Switch

[Prepare the SD card files in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?download=switch) and download gmrunner.nro separately, or run `python3 portable.py switch --output .build/switch-game --with-runner`. Copy the contents of the new folder to the SD card, preserving existing profiles. Launch `switch/gmrunner/gmrunner.nro` with full application memory and select Beyond. The game goes in `switch/gmrunner/games/Beyond`. A confirms and B backs out. Keep `switch/gmrunner/profiles/<account>/NovaAdventureStep`. See [gmRunner's Switch guide](https://github.com/KliffDesaix/gmrunner/blob/v0.3.1/docs/SWITCH.md).

For Android, iOS or Switch, omit `--with-runner` if you already have the matching runner. The optional downloads are verified against pinned SHA-256 checksums.

## PlayStation development

**Vita** requires [YoYo Loader](https://github.com/Rinnegatamante/yoyoloader_vita#setup) and a compatible ARMv7 GameMaker VM runner from your own blank Android export. The PortMaster package only supplies ARM64. Run `python3 portable.py vita --vita-template blank.apk --output .build/vita-game`. The experimental archive goes at `ux0:data/gms/Beyond/game.apk`. Its library architecture is checked, but loader compatibility, memory limits and controls need a real device test.

**PS4 and PS5** require access to a compatible licensed GameMaker VM console project and the corresponding platform SDK. Run `python3 portable.py ps4 --output .build/ps4-game` or use `ps5` and a new folder. Import `games/beyond` as Included Files and use the generated `boot.gml` in the first room's Create event. This uses [GameMaker's game_change](https://manual.gamemaker.io/monthly/en/GameMaker_Language/GML_Reference/General_Game_Control/game_change.htm). The exports contain the original patched VM data without gmRunner changes. Console compilation, deployment and runtime compatibility are unverified.
