# The app on every platform

The player gets one file and opens it. The app loads the original game from PortMaster by itself, shows how far it is, and begins. There is nothing to choose, no file to pick and no second program. Every later start is immediate and needs no network.

The program is a single file with our additions inside. It has no part of the game in it and does nothing without the original.

## Where things lie

The app has one folder of its own, called DATA here:

| In it | What |
| --- | --- |
| `zeldadoi.port` | The original as PortMaster publishes it, 104,829,399 bytes, the same file on every device. The program reads the game's files out of it and never changes it |
| `savedata/` | Saves, settings and everything else the game writes |
| `log.txt` | What the program had to say since its last start |

DATA is the first of these that fits:

1. `--data DIR`.
2. The folder of the program, if `savedata/` or `zeldadoi.port` lies beside it. So handhelds and USB sticks keep everything together.
3. The place that the system has for apps: `~/.local/share/beyond`, `%APPDATA%\beyond`, `~/Library/Application Support/beyond`. On Android the app's private folder.

Saves of earlier versions stay where they are if the player cannot see the place, and are copied otherwise:

| Platform | Up to version 2.2.4 | Now |
| --- | --- | --- |
| Handhelds | `zeldadoi-beyond/savedata/` | The same folder |
| Android | `Saves/NovaAdventureStep/` in the app's private folder | The same folder, instead of `savedata/` |
| Browser | The database `/doi-beyond-saves` of `IDBFS`, files at its top | The same database |
| PC | `Dungeons of Infinity and Beyond/savedata/` in the player's home folder | Copied once if there are no saves in DATA |

With `beyond FOLDER`, as in the tests, FOLDER holds the game, nothing is loaded from the network, and the saves go where `--saves` says.

## The first start

Without `zeldadoi.port` the program shows a page of its own: the title, one line that says what happens, a bar. It begins at once, the player has to press nothing.

- The source is `https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip`, 45,939,526 bytes. While it arrives it is unpacked, checked and written, so that nothing is stored twice.
- If `zeldadoi.zip` lies in DATA or beside the program, this file is taken instead, for devices without a network. On Android earlier versions kept it as `port.zip`. Afterwards it is deleted if it was in DATA.
- A connection that breaks is taken up again where it stopped, three times by itself. Then the page says what is wrong in words that help, and any button, key or tap goes on from the same place: no network, the server does not answer, the date of the device is wrong (certificates are then not valid, common on handhelds), no space left, the file is not the one we know.
- Quitting in the middle leaves only a file with another name, which the next start deletes.
- Then the game begins without another question.

While the game file is read, which takes a few seconds on a handheld, the same page shows the title without the bar.

The browser is different: the page there has to have a button, because only a tap allows sound and the full screen. So the page loads the original (in two halves, from a server that allows it) and keeps the files that the game needs in its database. The program's own page never appears there. What the page and the program have to do with each other:

- The page puts the game into `/game`, the packed additions into `/beyond.pack`, and starts the program with `--saves /doi-beyond-saves /game`. The program looks after the database of the saves by itself.
- The picture is `<canvas id="canvas">`, which the page lays over the whole window. The program gives it as many pixels as the display has.
- After the first picture of the game the program calls `Module.onOpened`, if the page has it. Until then the page shows that the game is opening.
- At the end `Module.onExit` gets the exit code. With 0 the page goes back to its beginning, otherwise it shows the last line that the program wrote.

## Updates

`Options > About > Updates` asks GitHub for the newest release, shows what has changed and installs it. The scripts (`game/scripts/NovaUpdates.gml`) draw the page and call three functions of the program:

| Function | |
| --- | --- |
| `beyond_version()` | `"2.3.0"`, or `"dev"` for a build that has no number |
| `beyond_update(action)` | `"check"`, `"install"`, `"restart"`, `"cancel"`. Returns at once |
| `beyond_update_state()` | A struct: `state` is `idle`, `checking`, `current`, `available`, `downloading`, `ready` or `error`, `message` a sentence for the player, `percent`, `installed`, `available` a version or `""`, `notes` what has changed since the installed version, newest first |

- The list of releases: `https://api.github.com/repositories/1377115680/releases?per_page=100`. Drafts, previews and tags that are not `vX.Y.Z` do not count.
- Handhelds, Windows and Linux: the package of this platform is loaded, its length and SHA-256 are compared with what GitHub's list says (`digest`), and the program inside is written beside the running one. After `"restart"` and the end of the game it takes the place of the old one in one step, and starts. If anything fails before that, nothing has changed. The original does not have to be loaded again.
- Android and macOS: the state `available` has the message that a new version can be loaded, and `"install"` opens its page in the browser.
- The website brings its own updates. There `"check"` only compares, and says that reloading the page brings the new version.

## Packages

| Platform | File of a release | Inside |
| --- | --- | --- |
| Handhelds with PortMaster | `Dungeons-of-Infinity-and-Beyond-vX.Y.Z-Patch-Installer.zip` | `beyond.aarch64`, start script, what versions up to 2.2.4 need to update to it |
| Windows | `Dungeons-of-Infinity-and-Beyond-Windows.zip` | One `.exe` |
| Linux and Steam Deck | `Dungeons-of-Infinity-and-Beyond-Linux.zip` | One program |
| macOS | `Dungeons-of-Infinity-and-Beyond-macOS.zip` | One app |
| Android | `doi-beyond-installer.apk` | The app. The name is known to Obtainium and Recompa |
| Browser | The website | `beyond.js`, `beyond.wasm`, `beyond.pack` |

What differs in the build:

- Handhelds: 64-bit ARM, made in Debian 11 (GCC 10, SDL2 2.0.14) with the SDL2 of the system. The program may ask for glibc 2.30 at most, which ArkOS has, and for no library that some system lacks, so the C++ library is inside. It has to start there with KMSDRM, Wayland or X11, Mali and Adreno.
- Windows, Linux, macOS: SDL2 2.32.10 inside the program, so that nothing has to be installed. The Linux program is made against glibc 2.31 and finds X11, Wayland and the sound system at run time.
- Android: 64-bit ARM and x86-64, Android 7 or newer, pages of 16 KiB.
- `-DBEYOND_PACK=FILE` puts the packed additions into the program, `-DBEYOND_VERSION=X.Y.Z` its number. Without them it looks for `beyond.pack` and calls itself `dev`.
