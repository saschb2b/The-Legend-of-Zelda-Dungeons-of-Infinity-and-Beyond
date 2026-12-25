# The app on every platform

The player gets one file and opens it. The app loads the original game from PortMaster by itself, shows how far it is, and begins. There is nothing to choose, no file to pick and no second program. Every later start is immediate and needs no network.

The program is a single file with our additions inside. It has no part of the game in it and does nothing without the original.

## Where things lie

The app has one folder of its own, called DATA here:

| In it | What |
| --- | --- |
| `zeldadoi.port` | The original as PortMaster publishes it, 104,829,399 bytes, the same file on every device. The program reads the game's files out of it and never changes it |
| `savedata/` | Saves, settings and everything else the game writes |
| `data_r.cache`, `data_d.cache` | What the first start made of the level data, 1.5 MB, so that the next ones are there sooner ([how](SYSTEM.md#files)). They can be deleted at any time and come again |
| `log.txt` | What the program had to say since its last start, first of all its version, the system, the device and DATA, later [how fast it was](#what-a-device-says). What it writes to the standard error output stands here too |
| `log-before.txt` | The `log.txt` of the start before. There is only this one, each start replaces it |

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
- A connection that breaks is taken up again where it stopped, three times by itself. Then the page says what is wrong in words that help, and any button, key or tap goes on from the same place: no network, the server does not answer, no space left, the file is not the one we know.
- Many handhelds do not know the date, and then no certificate is valid. The length and SHA-256 of the original are part of the program, so if exactly the certificate is refused, it loads the file again from the same server without asking for one. The page says nothing about it, only `log.txt` does, with the date that the device has. What comes and is not the original is refused as always. This is for the original alone: the list of releases and new versions have to come from a server that proves who it is.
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
| `beyond_version()` | `"3.0.0"`, `"3.0.0-beta.2"` or `"3.0.0-rc.1"`, or `"dev"` for a build that has no number |
| `beyond_update(action)` | `"check"`, `"install"`, `"restart"`, `"cancel"`. Returns at once |
| `beyond_update_state()` | A struct: `state`, `message` a sentence for the player or `""`, `percent`, `installed`, `available` a version or `""`, `preview` whether that one is a pre-release, `notes` what has changed since the installed version, newest first |

| State | Meaning | What the player can do |
| --- | --- | --- |
| `idle` | Nobody has asked yet, or the player has left the page | `"check"` |
| `checking` | The list is loading | `"cancel"` |
| `current` | There is nothing newer. On the website the message says if reloading the page brings a newer version | `"check"` |
| `available` | There is a newer version. With a message the program cannot install it by itself: then `"install"` opens the page of the release in the browser | `"install"` |
| `downloading` | `percent` of the package have come | `"cancel"` |
| `ready` | The new version is there and starts on this device | `"restart"`, then the game has to end |
| `error` | The message says why, and whether trying again helps | `"check"` |
| `elsewhere` | The message says who brings new versions instead | Nothing |

- A version is `X.Y.Z`. On the way to it there may be stages, `X.Y.Z-beta.N` and then `X.Y.Z-rc.N`, and nothing else. They are older than the version itself: 2.2.4 < 3.0.0-beta.2 < 3.0.0-beta.10 < 3.0.0-rc.1 < 3.0.0 < 3.0.1-beta.1. The tag of a release is its version with a `v` before it.
- A release is a pre-release if its version has a stage or if GitHub calls it one (`prerelease`). Only a program whose own version has a stage hears of them. It gets every newer version, so from beta to beta, and in the end the release itself. All others, also a program without a number, hear only of the rest, and read nothing of the others in the notes. That is the same on every system. A player comes to the pre-releases by installing one by hand, and leaves them with the release that follows.
- The list of releases: `https://api.github.com/repositories/1377115680/releases?per_page=100`. Drafts and other tags do not count, and neither does a release without the file for this device: one that came out for other devices only is no news here. A program without a number is older than all of them.
- `notes` is text with characters from space to `~`, at most 60,000 of them. Of Markdown it keeps two signs, so that the page can show what they mean: a heading begins with `## `, a point of a list with `- `. Links are their text, pictures are gone. Each release begins with its number, `# 2.4.0`. One that says nothing is left out.
- Handhelds, Windows and Linux: the package of this platform is loaded, its length and SHA-256 are compared with what GitHub's list says (`digest`), and the program inside is written beside the running one as `PROGRAM.update`. Then it has to prove that it starts here at all: it is run once, unseen, with `--version`. After `"restart"` and the end of the game it takes the place of the old one in one step, and starts with the same command line. If anything fails before that, nothing has changed. The original does not have to be loaded again. On Windows the old one is called `PROGRAM.old` until the next start.
- A connection that breaks is taken up again three times where it stopped, like that of the original.
- The checksum is only worth something if the list comes from GitHub. So a device that cannot check certificates gets no new versions this way. That is also the answer if the program lies where it must not write. Its message then has the name of the folder.
- RecompLauncher brings new versions by itself. It starts the program with `RECOMPLAUNCHER` in its environment. Then this page only says so, because otherwise two of them would replace the same file.
- Android and macOS: the state `available` has a message, and `"install"` opens the page of the release in the browser.
- The website brings its own updates. There `"check"` only compares, and says that reloading the page brings the new version.
- With `beyond FOLDER` the program does not look for new versions, except in the browser. `BEYOND_RELEASES=ADDRESS` in the environment lets it look at another list, for tests.

## What a device says

Nobody has all the handhelds, phones and computers on which this runs. So the program says by itself what it runs on and how fast. `Options > About` shows it in two quiet lines at its foot, for somebody who takes a photo and sends it to us:

```
2.4.0   Android 14   Retroid Pocket Flip 2   Adreno 650
1920x1080   High, automatic   60 a second, slowest 18 ms   60 Hz display
```

- The first line says what it is: version, system, device, what draws. A long name may bring a third line.
- The second says how it runs. The size is that of the game's picture, `1080x810 of 1080x2400` if a phone needs the rest for buttons. The quality of the HD-2D view has the word of the options, also if the program has chosen it. Then come the pictures per second in the last ten seconds and the longest time between two of them, and the rate of the display, as the system reports it. A browser does not, there it is the highest rate at which it has called the program.
- The speed is that of the game before the page was opened. The scripts say while they draw which place a picture shows, and one that shows none is a page and does not count. As long as nobody has played it is the speed of the title.
- "Copy" puts these lines, the speed of every place and the last 50,000 letters of `log.txt` into the clipboard. If the start before did not end by itself, one line says so and as much of `log-before.txt` follows. Handhelds have no clipboard, but there both files lie beside the game.

`log.txt` has the same without being asked. Each line is written at once, because many handhelds and phones end a program without telling it: what draws, with the maker of its driver, the version, the language of the shaders, the window and the display, how long it took until the first page, the original, the game and its first picture were there, how many translated shaders were still there from the last start and how long one had to wait for the others, every choice of a quality with the step and the time that a picture took, and when the rooms are drawn in it, because its shaders may take a while, each place when it is left, and all of it after a minute of play and at the end:

```
Graphics: Qualcomm, Adreno (TM) 650, OpenGL ES 3.2 V@0502.0, shaders in GLSL ES 1.00, window of 1920 x 1080 pixels, density 2.63, display with 60 Hz
The start: first page after 0.4 s, original there after 0.5 s, game read after 2.9 s, its first picture after 3.2 s
Shaders: 0 of 69 were kept from the last start, 4.3 seconds of waiting
Step 260, the HD-2D view: Low quality, chosen by itself, 1024 x 896 pixels shown as 1440 x 1080, measured 3.4 milliseconds for a picture. Chosen: Medium, automatic, at most 4 pixels for one of the game
Step 1408, now drawn in quality Medium
After a minute of play:
  2.4.0, ROCKNIX 20250517, Retroid Pocket Flip 2, Adreno 650
  1920x1080, Medium, automatic, 58 a second, slowest 34 ms, 60 Hz display
  the HD-2D view: Medium quality, chosen by itself, 1024 x 896 pixels shown as 1440 x 1080, measured 9.1 milliseconds for a picture
  The start: first page after 0.4 s, original there after 0.5 s, game read after 2.9 s, its first picture after 3.2 s
  Title: 60 pictures a second in its slowest 10 seconds, the slowest took 35 ms, the first 212 ms, seen for 14 seconds
  Floor 1, Hyrule Castle: 51 pictures a second in its slowest 10 seconds, the slowest took 48 ms, the first 410 ms, seen for 66 seconds
```

The log says how it ended. "The program ends." stands before the last report if the player left the game, closed the window, wiped the app away or let a new version begin. "The app is in the background." is the last line if a phone ended an app that was not on the display. Without them it crashed, or a mistake kept it from beginning, or a handheld ended it from outside, as many do with two buttons. Then the second line of the next `log.txt` says "The start before did not end by itself", and what one wants to read is in `log-before.txt`.

The names come from the system:

| System | Its name and version | The device |
| --- | --- | --- |
| Handhelds | `CFW_NAME` and `CFW_VERSION` in the environment. PortMaster's `control.txt` knows them, so the start script has to hand them on. Otherwise `/etc/os-release` | `DEVICE_NAME` in the environment, otherwise `/proc/device-tree/model` |
| Linux | `PRETTY_NAME` in `/etc/os-release`, that of the computer and not of the box if it runs in Steam's or Flatpak's | Maker and product in `/sys/class/dmi/id` |
| Windows | "Windows 11 build 26100": the number tells it, because Windows 11 calls itself 10 | Maker and product of the BIOS in the registry |
| Android | `Build.VERSION.RELEASE` | `Build.MANUFACTURER` and `MODEL` |
| macOS | `kern.osproductversion` | `hw.model` |
| Browser | Its name and version, and the kind of system | |

Nothing of it says who the player is. There are no numbers of a single device, no name of an account and none that somebody gave to a computer or a phone. Where a path would tell the name, in the first line of the log and in everything that is copied, `~` stands for the home folder.

| Function | |
| --- | --- |
| `beyond_device()` | A struct: `lines`, the two lines as arrays of the parts that belong together, `copies`, whether there is a clipboard, and `log_before`, whether the start before did not end by itself, so that its log is copied too |
| `beyond_copy_device()` | Copies all that is said above. False if the system does not allow it: a browser only does right after a tap or a key |
| `beyond_place(name, played)` | While a picture is drawn: what it shows. `played` is false for the title |

`game/scripts/NovaDevice.gml` calls them. In the program `Pace` (`library/pace.h`) counts, `DeviceReport` (`library/device_report.h`) finds the words, `this_device()` (`system/device.h`) asks the system.

## Packages

The names of the files, and those of the programs inside, are part of the program that is already on the devices of the players. They must not change.

| Platform | File of a release | Inside |
| --- | --- | --- |
| Handhelds with PortMaster | `Dungeons-of-Infinity-and-Beyond-vX.Y.Z-Patch-Installer.zip`, with the stage behind the number if there is one | `zeldadoi-beyond-installer/beyond.aarch64`, start script, what versions up to 2.2.4 need to update to it |
| Windows | `Dungeons-of-Infinity-and-Beyond-Windows.zip` | `Dungeons of Infinity and Beyond.exe` |
| Linux and Steam Deck | `Dungeons-of-Infinity-and-Beyond-Linux.zip` | `Dungeons of Infinity and Beyond` |
| macOS | `Dungeons-of-Infinity-and-Beyond-macOS.zip` | One app |
| Android | `Dungeons-of-Infinity-and-Beyond-Android.apk` | The app. Until 3.0.0-beta.1 it was called `doi-beyond-installer.apk`, and that pre-release looks for this name, so it hears of none after it |
| Browser | The website | `beyond.js`, `beyond.wasm`, `beyond.pack` |

What differs in the build:

- Handhelds: 64-bit ARM, made in Debian 11 (GCC 10, SDL2 2.0.14) with the SDL2 of the system. The program may ask for glibc 2.30 at most, which ArkOS has, and for no library that some system lacks, so the C++ library is inside. It has to start there with KMSDRM, Wayland or X11, Mali and Adreno. Where a system has no `libudev`, an SDL before 2.26 finds no controller and crashes at the end, so there the program tells it to look for them by itself (`Controllers::start`).
- Windows, Linux, macOS: SDL2 2.32.10 inside the program, so that nothing has to be installed. The Linux program is made against glibc 2.31 and finds X11, Wayland and the sound system at run time.
- macOS has no OpenGL ES. The program takes the normal OpenGL 2.1 that every Mac has, not the newer one, whose language is a third one, and gives it the shaders in GLSL 1.20. `log.txt` says which language it is, in the line that begins with `Graphics:`. To see the same on a PC: `BEYOND_OPENGL=old` in the environment. With Mesa there is an OpenGL that really has no more than a Mac's: `MESA_GL_VERSION_OVERRIDE=2.1 MESA_GLSL_VERSION_OVERRIDE=120 MESA_EXTENSION_OVERRIDE=-GL_ARB_ES2_compatibility BEYOND_OPENGL=normal`.
- Windows: the program has no console. If it is started from one, what it has to say goes there, otherwise only into `log.txt`.
- Android: 64-bit ARM and x86-64, Android 7 or newer, pages of 16 KiB. CMake makes `libmain.so` with the NDK's toolchain file and an SDL2 that was built the same way, but with `-DCMAKE_SHARED_LINKER_FLAGS="-Wl,-z,max-page-size=16384 -Wl,--exclude-libs,ALL"`, because SDL asks for no such pages itself, and because it would offer its copy of the C++ library to ours. Both are stripped for the app (118 MB with everything for a debugger, 13 MB without). It has these two libraries, SDL's Java classes, those of `engine/android/`, whose `GameActivity` is the only activity, the permissions `INTERNET` and `VIBRATE`, and the file `beyond.pack` in its assets. An app for Android 16 or newer (target 36) only hears the key for going back with `android:enableOnBackInvokedCallback="false"`. A trial can start the program with options: it gets the words of `<meta-data android:name="arguments" android:value="--time"/>` in the manifest's `<application>`.
- The app on Android goes along with the hand, also when the player has locked the rotation: `android:screenOrientation="fullSensor"`. Many keep that lock on, and with it a phone that is held across would show the small picture of an upright one. SDL asks for `fullUser` when it opens the window, so `GameActivity` answers for it (`setOrientationBis`). `android:configChanges` has to name all that can change while the game runs, `assetsPaths|colorMode|density|fontScale|fontWeightAdjustment|grammaticalGender|keyboard|keyboardHidden|layoutDirection|locale|mcc|mnc|navigation|orientation|screenLayout|screenSize|smallestScreenSize|touchscreen|uiMode`: what is missing there ends the app. `density` changes when a phone is unfolded, `assetsPaths` when a new wallpaper brings other colours.
- `-DBEYOND_PACK=FILE` puts the packed additions into the program, `-DBEYOND_VERSION=X.Y.Z` its number, with its stage if it has one. CMake stops at a number that the program could not read. Without them it looks for `beyond.pack` and calls itself `dev`. The pack is made before (`tools/additions.py`), and the scripts in the program and the additions in the pack have to come from the same `game/`.
