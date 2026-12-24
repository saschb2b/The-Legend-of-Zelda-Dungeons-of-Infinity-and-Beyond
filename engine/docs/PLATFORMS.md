# The app on every platform

The player gets one file and opens it. The app loads the original game from PortMaster by itself, shows how far it is, and begins. There is nothing to choose, no file to pick and no second program. Every later start is immediate and needs no network.

The program is a single file with our additions inside. It has no part of the game in it and does nothing without the original.

## Where things lie

The app has one folder of its own, called DATA here:

| In it | What |
| --- | --- |
| `zeldadoi.port` | The original as PortMaster publishes it, 104,829,399 bytes, the same file on every device. The program reads the game's files out of it and never changes it |
| `savedata/` | Saves, settings and everything else the game writes |
| `data_r.cache`, `data_d.cache` | What the last start made of the level data, 1.4 MB, so that the next one is there sooner ([how](SYSTEM.md#files)). They can be deleted at any time and come again |
| `log.txt` | What the program had to say since its last start, first of all its version, the system and DATA. What it writes to the standard error output stands here too |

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

The program starts in the full screen, or in a window if the player has chosen that (`savedata/options.ini`, `[Display] FullScreen`). Two programs with the same DATA do not disturb each other: one loads the original, the other waits for it.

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
- As soon as the game shows its pictures the program calls `Module.onOpened`, if the page has it. Until then the page shows that the game is opening. The title begins black, so a page that becomes dark at that moment goes over into it without a seam.
- At the end `Module.onExit` gets the exit code. With 0 the page goes back to its beginning, otherwise it shows the last line that the program wrote.

## Updates

`Options > About > Updates` asks GitHub for the newest release, shows what has changed and installs it. The scripts (`game/scripts/NovaUpdates.gml`) draw the page and call three functions of the program:

| Function | |
| --- | --- |
| `beyond_version()` | `"2.3.0"`, or `"dev"` for a build that has no number |
| `beyond_update(action)` | `"check"`, `"install"`, `"restart"`, `"cancel"`. Returns at once |
| `beyond_update_state()` | A struct: `state`, `message` a sentence for the player or `""`, `percent`, `installed`, `available` a version or `""`, `notes` what has changed since the installed version, newest first |

| State | Meaning | What the player can do |
| --- | --- | --- |
| `idle` | Nobody has asked yet, or the player has left the page | `"check"` |
| `checking` | The list is loading | `"cancel"` |
| `current` | There is nothing newer. On the website the message says if reloading the page brings a newer version | `"check"` |
| `available` | There is a newer version. With a message the program cannot install it by itself: then `"install"` opens the page of the release in the browser | `"install"` |
| `downloading` | `percent` of the package have come | `"cancel"` |
| `ready` | The new version is there and starts on this device | `"restart"`, then the game has to end |
| `error` | The message says why, and whether trying again helps | `"check"` |

- The list of releases: `https://api.github.com/repositories/1377115680/releases?per_page=100`. Drafts, previews and tags that are not `vX.Y.Z` do not count, and neither does a release without the file for this device: one that came out for other devices only is no news here. A program without a number is older than all of them.
- `notes` is text with characters from space to `~`, at most 60,000 of them. Of Markdown it keeps two signs, so that the page can show what they mean: a heading begins with `## `, a point of a list with `- `. Links are their text, pictures are gone. Each release begins with its number, `# 2.4.0`. One that says nothing is left out.
- Handhelds, Windows and Linux: the package of this platform is loaded, its length and SHA-256 are compared with what GitHub's list says (`digest`), and the program inside is written beside the running one as `PROGRAM.update`. Then it has to prove that it starts here at all: it is run once, unseen, with `--version`. After `"restart"` and the end of the game it takes the place of the old one in one step, and starts with the same command line. If anything fails before that, nothing has changed. The original does not have to be loaded again. On Windows the old one is called `PROGRAM.old` until the next start.
- A connection that breaks is taken up again three times where it stopped, like that of the original.
- The checksum is only worth something if the list comes from GitHub. So a device that cannot check certificates gets no new versions this way. That is also the answer if the program lies where it must not write. Its message then has the name of the folder.
- Android and macOS: the state `available` has a message, and `"install"` opens the page of the release in the browser.
- The website brings its own updates. There `"check"` only compares, and says that reloading the page brings the new version.
- With `beyond FOLDER` the program does not look for new versions, except in the browser. `BEYOND_RELEASES=ADDRESS` in the environment lets it look at another list, for tests.

## Packages

The names of the files, and those of the programs inside, are part of the program that is already on the devices of the players. They must not change.

| Platform | File of a release | Inside |
| --- | --- | --- |
| Handhelds with PortMaster | `Dungeons-of-Infinity-and-Beyond-vX.Y.Z-Patch-Installer.zip` | `zeldadoi-beyond-installer/beyond.aarch64`, start script, what versions up to 2.2.4 need to update to it |
| Windows | `Dungeons-of-Infinity-and-Beyond-Windows.zip` | `Dungeons of Infinity and Beyond.exe` |
| Linux and Steam Deck | `Dungeons-of-Infinity-and-Beyond-Linux.zip` | `Dungeons of Infinity and Beyond` |
| macOS | `Dungeons-of-Infinity-and-Beyond-macOS.zip` | One app |
| Android | `doi-beyond-installer.apk` | The app. The name is known to Obtainium and Recompa |
| Browser | The website | `beyond.js`, `beyond.wasm`, `beyond.pack` |

What differs in the build:

- Handhelds: 64-bit ARM, made in Debian 11 (GCC 10, SDL2 2.0.14) with the SDL2 of the system. The program may ask for glibc 2.30 at most, which ArkOS has, and for no library that some system lacks, so the C++ library is inside. It has to start there with KMSDRM, Wayland or X11, Mali and Adreno.
- Windows, Linux, macOS: SDL2 2.32.10 inside the program, so that nothing has to be installed. The Linux program is made against glibc 2.31 and finds X11, Wayland and the sound system at run time.
- Windows: the program has no console. If it is started from one, what it has to say goes there, otherwise only into `log.txt`.
- Android: 64-bit ARM and x86-64, Android 7 or newer, pages of 16 KiB. CMake makes `libmain.so` with the NDK's toolchain file and an SDL2 that was built the same way, but with `-DCMAKE_SHARED_LINKER_FLAGS="-Wl,-z,max-page-size=16384 -Wl,--exclude-libs,ALL"`, because SDL asks for no such pages itself, and because it would offer its copy of the C++ library to ours. Both are stripped for the app (118 MB with everything for a debugger, 13 MB without). It has these two libraries, SDL's Java classes, those of `engine/android/`, whose `GameActivity` is the only activity, the permissions `INTERNET` and `VIBRATE`, and the file `beyond.pack` in its assets.
- `-DBEYOND_PACK=FILE` puts the packed additions into the program, `-DBEYOND_VERSION=X.Y.Z` its number. Without them it looks for `beyond.pack` and calls itself `dev`. The pack is made before (`tools/additions.py`), and the scripts in the program and the additions in the pack have to come from the same `game/`.
