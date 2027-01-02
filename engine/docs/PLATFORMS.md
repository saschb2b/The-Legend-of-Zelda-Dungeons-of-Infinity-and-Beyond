# The app on every platform

The player gets one file and opens it. On systems with a downloader the app loads the original game from PortMaster by itself, shows how far it is, and begins. There is nothing to choose, no file to pick and no second program. Every later start is immediate and needs no network.

The program is a single file with the game's scripts and our additions inside. Of the author's pictures and sounds it only has the few that came after version 1.1.6, the one that PortMaster offers, and it does nothing without that original.

## Where things lie

The app has one folder of its own, called DATA here:

| In it | What |
| --- | --- |
| `zeldadoi.port` | The installed media. The older package leaves 104,829,399 bytes, the newer one 19,333,274 bytes. Both stay as installed |
| `savedata/` | Saves, settings and everything else the game writes. Beside the settings `statistics.txt`, if something of the [statistics](#statistics) waits for an answer or, after a Yes, for a network |
| `savedata/texts/` | Only a translator has this one: files of languages, which go before those of the game ([TRANSLATING.md](../../docs/TRANSLATING.md)) |
| `data_r.cache`, `data_d.cache` | Older versions kept rooms and plans here. The [pack](SYSTEM.md#files) now supplies both. Old caches can be deleted. |
| `log.txt` | What the program had to say since its last start, first of all its version, the system, the device and DATA, later [how fast it was](#what-a-device-says). What it writes to the standard error output stands here too. Players send us this file, so [no line says who they are](#what-a-device-says) |
| `log-before.txt` | The `log.txt` of the start before. There is only this one, each start replaces it |
| `hdr.txt` | Only on Windows, on a display with HDR: whether that is [on trial](HDR.md#windows), and on which graphics chips it was good |

DATA is the first of these that fits:

1. `--data DIR`. The start script of a handheld gives the folder that the program lies in.
2. `RECOMPLAUNCHER_DATA`, even when the player has turned off the launcher's command line. In a launcher start the program keeps shader and picture caches in `DATA/cache`, outside the backups.
3. The folder of the program, if `savedata/` or `zeldadoi.port` lies beside it. So a USB stick keeps everything together. An AppImage counts as the program, so it is the folder with that file (`app_image()`, `system/own_program.h`). On the Switch this does not count, because all homebrew lies in one folder there.
4. The place that the system has for apps: `~/.local/share/dungeons-of-infinity-and-beyond`, `%APPDATA%\Dungeons of Infinity and Beyond`, `~/Library/Application Support/Dungeons of Infinity and Beyond`. On Android the app's private folder, on an iPhone or iPad its folder *Documents*, on the Switch `sdmc:/switch/dungeons-of-infinity-and-beyond`, wherever the program lies.

3.0.0-beta.1 had other names for these places: `beyond` for the last one on a PC, `Saves/NovaAdventureStep/` for the saves on Android, and `zeldadoi-beyond` for the folder on a handheld. When a player opens a later version for the first time, it gives what is there the new names, as long as nothing else has them (`rename_places_of_beta`). That goes away with 3.0.0.

The program starts in the full screen, or in a window if the player has chosen that (`savedata/options.ini`, `[Display] FullScreen`). What they want of a [display with HDR](HDR.md) stands there too, and counts from the first picture on. Two programs with the same DATA do not disturb each other: one loads the original, the other waits for it.

One program at a time plays with the same saves, or each would put its own over those of the other. It holds the folder `savedata/` until its last file is on the disk (`FolderLock`, `Home::open`). A second one waits two seconds, because the first may only just be ending. Then it says "Dungeons of Infinity and Beyond is already open." in a box of the system and ends, and nothing has changed, not even the log. Three things never keep anybody from playing: a disk that knows no locks, a system that has no such boxes, which are the handhelds (there the first one most likely hangs, so the second goes on, and its log says so), and one that has crashed, because the system lets its lock go. `--version`, with which a new version shows that it runs, `--hidden`, `--benchmark` and `beyond FOLDER` ask for nothing. The browser has [a lock of its own](#the-first-start).

With `beyond FOLDER`, as in the tests, FOLDER holds the game, nothing is loaded from the network, and the saves go where `--saves` says.

## The first start

Platforms built with `-DBEYOND_OFFLINE=ON` only look in DATA. Copy an installed `zeldadoi.port` there or put the original `zeldadoi.zip` from PortMaster there for the first start. The page names the folder if the file is absent or damaged. A button makes it look again. There is no downloader, update page or statistics prompt in these builds.

Without `zeldadoi.port` the program shows a page of its own: the title, one line that says what happens, a bar. It begins at once, the player has to press nothing.

- The program first asks for [the December 2024 ZIP](https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip), 45,939,526 bytes. If it is missing, damaged or unreachable, the program tries [the December 2026 ZIP](https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2026-12-12_2010/zeldadoi.zip), 44,244,370 bytes. It starts again at byte zero. The same offset means different things in the two files.
- Setup checks the installed file before giving it its name. For the newer package, it reads `gamedata.gz` in pieces and keeps the two sound groups, two controller lists and `game.droid`. [The base tables](../../game/base/README.md) say which parts to use.
- If `zeldadoi.zip` lies in DATA or beside the program, this file is taken instead, for devices without a network. Afterwards it is deleted if it was in DATA.
- A connection that breaks is taken up again where it stopped, three times by itself. Then the page says what is wrong in words that help, and any button, key or tap goes on from the same place: no network, the server does not answer, no space left, the file is not the one we know.
- Many handhelds do not know the date, and then no certificate is valid. The length and SHA-256 of the original are part of the program, so if exactly the certificate is refused, it loads the file again from the same server without asking for one. The page says nothing about it, only `log.txt` does, with the date that the device has. What comes and is not the original is refused as always. This is for the original alone: the list of releases and new versions have to come from a server that proves who it is.
- Quitting in the middle leaves only a file with another name, which the next start deletes.
- Then the game begins without another question.

While the game file is read after that and the driver makes the first shaders, which takes a few seconds on a handheld, the same page shows the title without the bar. After a second it says what goes on: *Preparing the game for this device*. **Then the game's title goes on where the page ends**, because whoever has looked at the finished title for a minute does not want to see it come once more. Behind the name it gets dark, the name stays where it is, and the title has its own at the same place. In the dark one hears the rain, and if the place is not there after a second, *Loading* comes below. Then the main theme begins, the light comes up over the place, and a second later stands there what to press. The title learns that from `beyond_title_stood()`, and has its whole beginning from the second start on (`NovaTitle_First` and `NovaTitle_Film` in `NovaTitle.gml`).

**Every later start has nothing to fetch and nothing to say**, so it has no page either: from the first picture on it is dark, with the small light in the middle with which the title begins, and after a second *Loading* comes below it. The title goes on with the same light at the same step of its breath (`WaitingLight`, `beyond_waited()`). A picture of the finished title would give its beginning away. The page only comes back if the original is damaged and has to come once more, or if the game cannot begin.

The browser is different: the page there has to have a button, because only a tap allows sound and the full screen. The page first asks for the two halves of the older file. If that fails, it reads the newer gzip through a DecompressionStream. It checks each of the five files by SHA-256 before keeping them in the database. The program's own page never appears there. While it loads, its picture and its name glide to where the title has them (`goOver` in `page.js`), so the first start goes on there without a seam as well: the page gives the program `--title-stood` then. What the page and the program have to do with each other:

- The page puts the game into `/game`, the packed additions into `/beyond.pack`, and starts the program with `--saves /NAME /game`. The name is that of the database with the saves (`IDBFS`), and the program looks after it by itself. Of the options in its address (`?option=--time`) the page only hands on `--time` and `--mute`.
- **Sound** starts in the tap or key itself. `sound.js` opens an AudioContext at the device rate, loads the [mixer](SYSTEM.md#sound) from the same version as the page while the game loads. Only once the game is ready does the two-second wait for a running worklet begin. Without it, including on an insecure origin or a controller start without user activation, SDL takes over. Its timer moves the voices forward in silence until a key or a tap enables sound. A page that goes out of sight suspends the context. Coming back, a key or a tap can resume it. A normal exit closes the port and context. If the processor fails during play SDL continues from the latest voice reports. After a run with `--time` the last line names the device, its rate and the browser’s base and output delays when available.
- One tab plays at a time, or each would put its saves over those of the other. Before the program starts, the page asks the browser for a lock with the name of the database (`navigator.locks`). While another tab has it, **Play here** takes it from there. The tab that has lost it stores nothing any more and loads itself again, which ends the program. A browser without such locks plays in every tab.
- The picture is `<canvas id="canvas">`, which the page lays over the whole window. The program gives it as many pixels as the display has.
- In the first visit the original takes its time. So the page starts the program beside that, with `Module.isLoading` and without the original, and the program [gets ready for the game](SYSTEM.md#while-the-original-comes). The canvas lies behind the page then, with the size that it will have. The program looks at `isLoading` before every picture. As soon as the page has put the original into its place and takes that word back, the program reads the saves and opens the game. Until then the page keeps its keys: it listens for longer than the program does, and lets none through.
- As soon as the game shows its pictures the program calls `Module.onOpened`, if the page has it. Until then the page shows that the game is opening. The title begins black, or at the first start with nothing but its name, so a page that becomes dark at that moment goes over into it without a seam.
- At the end `Module.onExit` gets the exit code. With 0 the page goes back to its beginning, otherwise it shows the last line that the program wrote.
- `Module.onUnsaved` hears whether the player would lose a part of the adventure by closing the page, and the name of the file with the floor that they would give up (`beyond_unsaved` in `NovaSaves.gml`, [Saved at the stairs](MENUS.md#saved-at-the-stairs)). Only then the browser asks. Whoever says yes gives up that file: the page has no time for the database any more, so it only notes the name (`localStorage`), and the next start deletes it before the program reads the saves. A page that goes without the question, as on every phone, keeps it. SDL would end the program with the same event, so the page never lets it through.
- **Keys** all belong to the game. It asks for no text, so SDL keeps each of them from the browser (`Keyboard::start`): ALT with an arrow would go back, CTRL with S save the page and TAB choose its next button. Only CTRL with W, N, T or TAB cannot be kept, and CTRL is the sword and W a step. Therefore the question before the page goes, and no sign names CTRL there to who walks with W (`NovaKey_ControlLeaves`). In a full screen that the page has asked for, Chrome and Edge give the game these too, and ESC with `navigator.keyboard.lock`. The full screen of the browser itself is another one, so the page takes F11 for its own.

## Updates

The first menu offers **Options > Game > Check for updates** only when `can_replace` is true. It starts off. The first visit each local day with it on requests the usual release list. Only an unread version gets a mark. Errors stay quiet. The device keeps the day, installed version, unread version and last version read in `options.ini` under `[Updates]`. Only the player's confirmation on the notes page can start a download.

**Updates** on the first menu or under **Options > About** asks GitHub for the newest release, shows what has changed and installs it. The scripts (`game/scripts/NovaUpdates.gml`) draw the page and call three functions of the program:

| Function | |
| --- | --- |
| `beyond_version()` | `"3.0.0"`, `"3.0.0-beta.2"` or `"3.0.0-rc.1"`, or `"dev"` for a build that has no number |
| `beyond_update(action)` | `"check"`, `"install"`, `"restart"`, `"cancel"`. Returns at once |
| `beyond_update_state()` | A struct: `state`, `message` a sentence for the player or `""`, `percent`, `installed`, `available` a version or `""`, `preview` whether that one is a pre-release, `can_replace` whether this copy is configured for in-place updates and is not a guest, `notes` what has changed since the installed version, newest first |

| State | Meaning | What the player can do |
| --- | --- | --- |
| `idle` | Nobody has asked yet, or the player has left the page | `"check"` |
| `checking` | The list is loading | `"cancel"` |
| `current` | There is nothing newer | `"check"` |
| `available` | There is a newer version. With a message the program cannot install it by itself: then `"install"` opens the page of the release in the browser | `"install"` |
| `downloading` | `percent` of the package have come | `"cancel"` |
| `ready` | The new version is there and starts on this device | `"restart"`, then the game has to end |
| `error` | The message says why, and whether trying again helps | `"check"` |
| `elsewhere` | The message says who brings new versions instead | Nothing |

- A version is `X.Y.Z`. On the way to it there may be stages, `X.Y.Z-beta.N` and then `X.Y.Z-rc.N`, and nothing else. They are older than the version itself: 3.0.0-beta.2 < 3.0.0-beta.10 < 3.0.0-rc.1 < 3.0.0 < 3.0.1-beta.1. The tag of a release is its version with a `v` before it.
- A release is a pre-release if its version has a stage or if GitHub calls it one (`prerelease`). Only a program whose own version has a stage hears of them. It gets every newer version, so from beta to beta, and in the end the release itself. All others, also a program without a number, hear only of the rest, and read nothing of the others in the notes. That is the same on every system. A player comes to the pre-releases by installing one by hand, and leaves them with the release that follows.
- The list of releases: `https://api.github.com/repositories/1377115680/releases?per_page=100`. Drafts and other tags do not count, and neither does a release without the file for this device: one that came out for other devices only is no news here. A program without a number is older than all of them.
- `notes` is text with characters from space to `~`, at most 60,000 of them. Of Markdown it keeps three signs, so that the page can show what they mean: a heading begins with `## `, or with `### ` from its third size on, and a point of a list with `- `. A folded block has its line as a small heading. Links are their text, pictures are gone. Each release begins with its number, `# 3.0.0`. One that says nothing is left out.
- Handhelds, Windows and Linux: the file of this platform is loaded, its length and SHA-256 are compared with what GitHub's list says (`digest`), and the program is written beside the running one as `PROGRAM.update`, out of the ZIP or, where the file is the program itself, as it is. Then it has to prove that it starts here at all: it is run once, unseen, with `--version`. After `"restart"` and the end of the game it takes the place of the old one in one step, and starts with the same command line. If anything fails before that, nothing has changed. The original does not have to be loaded again. On Windows the old one is called `PROGRAM.old` until the next start.
- On Linux the program is the AppImage that the player has opened, under the name that the player has given it. The runtime at its beginning says which file that is (`APPIMAGE`) and where it shows its contents (`APPDIR`), and the running program has to lie there: whoever starts something from another AppImage hands both on. If this one had to be unpacked, because nothing can be mounted here, the new one is told to do so, too. A program that lies in the open, because somebody has unpacked the AppImage or built it, installs nothing. Then `"install"` opens the page of the release.
- On Windows both copies, the installed one and the one out of the ZIP, load the ZIP. After an update the old program starts the new one. Before opening the window the new one checks its parent against its own full path and that path with `.old` appended. It gives the old process up to three seconds to release the graphics driver’s cache. The list of installed programs says the version that Setup has brought (`DisplayVersion` in `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\Dungeons of Infinity and Beyond`), so every start corrects it if `InstallLocation` is the folder of this program (`tell_windows`). Setup and the uninstaller know by the mutex `DungeonsOfInfinityAndBeyond` whether the game runs.
- A connection that breaks is taken up again three times where it stopped, like that of the original.
- Two windows, each with saves of its own, can be open from the same file. Only one of them loads a new version (`FolderLock::take_file`), the other one says so.
- The checksum is only worth something if the list comes from GitHub. So a device that cannot check certificates gets no new versions this way. That is also the answer if the program lies where it must not write. Its message then has the name of the folder.
- RecompLauncher brings new versions by itself. With either `RECOMPLAUNCHER` or `RECOMPLAUNCHER_DATA` set, this page says who does it and the game never asks for a version.
- The Switch runs one program at a time, so nobody can try a new version there before it takes the place of the old one. [How it goes back](#the-switch) if it does not work.
- Android and macOS: the state `available` has a message, and `"install"` opens the page of the release in the browser. An iPhone or iPad does the same and says who brings the new version there: SideStore or AltStore, whichever has installed the app. They tell the player by themselves, so the game does so only on this page.
- The website has the new version as soon as its page is loaded again. So `"install"` is `ready` at once there, and when the game has ended and its saves are stored, the program loads the page again instead of calling `Module.onExit`.
- With `beyond FOLDER` the program does not look for new versions, except in the browser. `BEYOND_RELEASES=ADDRESS` in the environment lets it look at another list, for tests.

## What a device says

Nobody has all the handhelds, phones and computers on which this runs. So the program says by itself what it runs on and how fast. `Options > About` shows it in two quiet lines at its foot, for somebody who takes a photo and sends it to us:

```
3.0.0   Android 14   Retroid Pocket Flip 2   Adreno 650   Retroid Pocket Controller 2020:3001
1920x1080   High, automatic   60 a second, slowest 18 ms   60 Hz display
```

- The first line says what it is: version, system, device, what draws, and the controller in use with the numbers of its maker and its product, or that there is none. A long name may bring a third line.
- The second says how it runs. The size is that of the game's picture, `1080x810 of 1080x2400` if a phone needs the rest for buttons. The quality of the HD-2D view has the word of the options, also if the program has chosen it. Then come the pictures per second in the last ten seconds and the longest time between two of them, and the rate of the display, as the system reports it. A browser does not, there it is the highest rate at which it has called the program.
- The speed is that of the game before the page was opened. The scripts say while they draw which place a picture shows, and one that shows none is a page and does not count. As long as nobody has played it is the speed of the title.
- "Copy" puts these lines, the speed of every place and the last 50,000 letters of `log.txt` into the clipboard. If the start before did not end by itself, one line says so and as much of `log-before.txt` follows. Handhelds have no clipboard, but there both files lie beside the game.

`log.txt` has the same without being asked. Each line is written at once, because many handhelds and phones end a program without telling it: what draws, with the maker of its driver, the version, the language of the shaders, the window and the display, how long it took until the first page, the original, the game and its first picture were there, how many translated shaders were still there from the last start or [made while the original came](SYSTEM.md#while-the-original-comes), and how long one had to wait for the others, every choice of a quality with the step and the time that a picture took, and when the rooms are drawn in it, because its shaders may take a while, each place when the player comes there, with the memory that is taken then, and again when it is left, and all of it after a minute of play and at the end:

```
Graphics: Qualcomm, Adreno (TM) 650, OpenGL ES 3.2 V@0502.0, shaders in GLSL ES 1.00, window of 1920 x 1080 pixels, density 2.63, display with 60 Hz
The window is linear.
The start: first page after 0.4 s, original there after 0.5 s, game read after 2.9 s, its first picture after 3.2 s
Shaders: 0 of 69 were kept from the last start, 4.3 seconds of waiting
Step 260, the HD-2D view: Low quality, chosen by itself, 1024 x 896 pixels shown as 1440 x 1080, measured 3.4 milliseconds for a picture. Chosen: Medium, automatic, at most 4 pixels for one of the game
Now at Title: Medium, automatic, 1920 x 1080, 431 of 7300 MB of memory taken, 88 MB of pictures, 24 MB of corners
Step 1408, now drawn in quality Medium
After a minute of play:
  3.0.0, ROCKNIX 20250517, Retroid Pocket Flip 2, Adreno 650
  1920x1080, Medium, automatic, 58 a second, slowest 34 ms, 60 Hz display
  the HD-2D view: Medium quality, chosen by itself, 1024 x 896 pixels shown as 1440 x 1080, measured 9.1 milliseconds for a picture
  The start: first page after 0.4 s, original there after 0.5 s, game read after 2.9 s, its first picture after 3.2 s
  The window is linear.
  Title: 60 pictures a second in its slowest 10 seconds, the slowest took 35 ms, the first 212 ms (steps 160: Create of oMenu 122; drawing 45), seen for 14 seconds
  Floor 1, Hyrule Castle: 51 pictures a second in its slowest 10 seconds, the slowest took 58 ms (drawing 52: late shader window 49), the first 410 ms (steps 376: End Step of oLink 375), seen for 66 seconds
```

The window is linear if it keeps the numbers of the shaders. Otherwise it is sRGB, and the line says whether [the bending of all colours](SYSTEM.md#platforms) could be switched off. On Windows it also has what became of a grey: `The window is sRGB, and that is switched off. A grey of 105 was 172 in it and is 105 now.` If it says that a grey of 105 is 172 in it, the player sees everything too bright.

Each controller that comes or goes has a line of its own: its name, maker and product, its type for SDL, where the order of its buttons comes from (SDL's list, the system, one of SDL's own drivers, the list of a handheld or a guess), and [what stands on it](SYSTEM.md#controllers). So has what the system lists with them though it is none. Numbers of a single device are left out:

```
Controller: "Xbox Wireless Controller", 045e:0b13, type 2 for SDL, order of buttons from SDL's list, Xbox
Gone: "Xbox Wireless Controller"
No controller, though the system lists it with them: "Framework Laptop 16 Keyboard Module - ISO System Control", 32ac:0018, 3 buttons, 1 axes, 0 hats
```

The log also keeps the three longest intervals between pictures from the opening of the title through the first door in the castle. A separate line gives the three longest in the castle after the black stairs. Each lists the shaders used with a new target format, colour mask or blend operation in that interval, even when the driver delayed the work until it showed the picture. Closing the game earlier gives the report up to that point.

Behind the time of a picture that came more than 50 ms after the one before stands what the program did until then, in milliseconds and what took most first. The longest standstills after the start and those of `--time` have it too. `steps`, `drawing` and `showing it`, which is the wait for the display, are the whole of our time, and `elsewhere` is the rest of it, which the system or another program took. Behind a part stand the works in it, one can be inside of another, and nothing is named that took less than a tenth:

| Work | What that was |
| --- | --- |
| `Step of oLink` | The longest event of the game's scripts |
| `shader relief` | The system translated shaders that nobody waited for yet, for this one it took longest |
| `late shader window` | The picture needed one that was not there |
| `rooms` | Rooms got ready, before the player came to them or in front of them |
| `measuring` | Another picture was drawn to see how long that takes |
| `driver` | The graphics driver took what was drawn, or somebody waited for pixels |
| `settings`, `files`, `memory`, `statistics` | What was found out was written to `options.ini`, files were read ahead, things that nobody uses any more were collected, the [statistics](#statistics) were sent or written |

`TimeSpent` (`library/time_spent.h`) collects it. Whoever writes something that can hold up a picture gives it a name there.

The log says how it ended. "The program ends." stands before the last report if the player left the game, closed the window, wiped the app away or let a new version begin. "The app is in the background." is the last line if a phone ended an app that was not on the display. Without them it crashed, or a mistake kept it from beginning, or a handheld ended it from outside, as many do with two buttons. After most crashes the last line is "The program has crashed" (`kCrashes` in `core/log.h`): the program can still write that when the system stops it. Then the second line of the next `log.txt` says "The start before did not end by itself" and repeats where it was, and what one wants to read is in `log-before.txt`. On the Switch the memory has the pictures in it, on Android and Linux the graphics driver keeps them, and some of them also here.

Android notes down by itself how an app has ended, since version 11, and the next `log.txt` has that in its numbers: "The system says of its end: reason 3, status 0, importance 100, 812 MB, ...". The reasons that matter: 2 a signal, whose number is the status, 3 there was too little memory, 4 and 5 a crash, 6 the app did not answer any more, 10 and 11 the player ended it. Importance 100 is an app on the display, from 300 on nobody has seen it. `known_end()` (`system/device.h`) asks for it. A crash that the program could not write down itself counts as one from then on.

The names come from the system:

| System | Its name and version | The device |
| --- | --- | --- |
| Handhelds | `CFW_NAME` and `CFW_VERSION` in the environment. PortMaster's `control.txt` knows them, so the start script has to hand them on. Otherwise `/etc/os-release` | `DEVICE_NAME` in the environment, otherwise `/proc/device-tree/model` |
| Linux | `PRETTY_NAME` in `/etc/os-release`, that of the computer and not of the box if it runs in Steam's or Flatpak's | Maker and product in `/sys/class/dmi/id` |
| Windows | "Windows 11 build 26100": the number tells it, because Windows 11 calls itself 10 | Maker and product of the BIOS in the registry |
| Android | `Build.VERSION.RELEASE` | `Build.MANUFACTURER` and `MODEL` |
| macOS | `kern.osproductversion` | `hw.model` |
| Switch | "Horizon 19.0.1", and "with Atmosphere" if that is there | "Nintendo Switch", "Nintendo Switch Lite" or "Nintendo Switch OLED" |
| Browser | Its name and version, and the kind of system | |

Nothing of it says who the player is. There are no numbers of a single device, no name of an account and none that somebody gave to a computer or a phone. Where a path would tell the name, in every line of the log and in everything that is copied, `~` stands for the home folder, and for its name in other paths, like that of a USB stick (`without_home`).

| Function | |
| --- | --- |
| `beyond_device()` | A struct: `lines`, the two lines as arrays of the parts that belong together, `copies`, whether there is a clipboard, `log_before`, whether the start before did not end by itself, so that its log is copied too, and `seconds`, how long it took until the first picture |
| `beyond_copy_device()` | Copies all that is said above, and the last 25,000 letters of each log, so that it fits into an issue on GitHub. False if the system does not allow it: a browser only does right after a tap or a key |
| `beyond_place(name, played)` | While a picture is drawn: what it shows. `played` is false for the title |

`game/scripts/NovaDevice.gml` calls them. In the program `Pace` (`library/pace.h`) counts, `DeviceReport` (`library/device_report.h`) finds the words, `this_device()` (`system/device.h`) asks the system.

## Statistics

[STATISTICS.md](../../docs/STATISTICS.md) says what is sent, when and why, and how the player is asked. The scripts say what has happened, and the program sends it.

| Function | |
| --- | --- |
| `beyond_statistics()` | Whether this program would send any, so that the player has to be asked |
| `beyond_letter_keys()` | Whether this is a phone with letters on real keys. It never gets buttons on its glass |
| `beyond_statistics_answer(yes)` | What the player has answered, now or at an earlier start. Until then nothing is sent, only kept, and a No deletes it |
| `beyond_tell(place, name, data)` | The player has come to a place, `"/title"`, or something with a name has happened there. `data` is a struct of numbers and short words |

`Statistics` (`app/statistics.h`) takes that, adds what only the program knows and does what `StatisticsQueue` decides. The words are in `app/statistics_words.h`. Android, iOS and a browser may end a program that is not on the display without a word (`kMayEndAway`), so there all that waits goes on its way whenever the player leaves it. `Statistics::address_of` says who is counted: nobody with a folder in the command, an option for tests or the version `dev`. In the environment `BEYOND_STATISTICS=ADDRESS` names another server, for any start, and with `DO_NOT_TRACK=1` the game neither asks nor sends.

## The frame rate

`Options > Display > Frame rate` puts it into the upper left corner of the picture. It belongs to the device: `FrameRate` under `[Display]` in `options.ini`, 0 off, 1 on, 2 with details.

- **On** is one number, the pictures that came to the display in the last second. Only new ones count. The game makes 60 a second, and that is all there is on most displays. With [a limit](SYSTEM.md#no-more-pictures-than-wanted) there are fewer. A faster one shows each of them several times, or with *Smooth motion* also those [between two steps](SYSTEM.md#pictures-between-two-steps). That can be 120 at 120 Hz or 240 at 240 Hz in the HD-2D rooms, on the title and behind the main menu.
- **Details** adds the longest time between two of them in that second, the last two seconds as a line, and what is drawn now: the quality and the pixels of its scene. The line has a stroke for each picture. One that came late, more than half a refresh later than this display wants it (`Clock::late_after`), is orange and higher the longer it took. It leaves the room of the pictures that are missing.
- Numbers change twice a second. That second is an exact one: the part of a picture at its beginning counts as a part, so an even game says 60 and not 59 and 61 in turns.

`FrameRate` (`library/frame_rate.h`) counts when a picture has been shown. The script `NovaPace.gml` draws. The program calls it after everything else, the game, its pages, the film between two rooms and the black in between, right onto the window (`world/overlay.h`). So no surface has it, and no postcard. `--shots` and `--film` show the window: there it is only if the `options.ini` of that run says so. While it is off nothing of it runs. On this PC (640x480, Low) one number takes 0.01 milliseconds of a picture and all details 0.02.

| Function | |
| --- | --- |
| `beyond_over(function)` | This function is called after every picture and draws in pixels of the window. `undefined` for none |
| `beyond_frame_rate()` | Pictures in the last second. -1 as long as nobody knows |
| `beyond_longest_frame()` | The longest time between two in it, in milliseconds |
| `beyond_draw_frames(x, y, width, height, colour, late_colour)` | The last two seconds in this rectangle, 120 places for as many steps of the game |
| `beyond_looks()` | "High 1280x960": how the place in the picture is drawn now. Empty while there is none |

## The benchmark

`Options > Display > Benchmark` is a journey of about a minute through the game, and then a page that says how fast it ran. It is there on the title only, because it leaves the game. The game itself plays: eight places from the valley of the title to the fortress, seven seconds each, and the hero walks and fights as `NovaBenchScenes.gml` tells him. B ends it. Any other button shows that, and does it when it is pressed again.

- **It is the same everywhere.** Every place is a new floor with a seed of its own, the lists that the game carries from floor to floor are new for it, and the day is always the first of June. So everything stands in the same place in the same step, in every quality, with few pictures and with many, and after any adventure. A program of its own can be compared with an older one that way.
- **It is drawn as the player has set it.** *Automatic* stays with the quality and the pixels that it has when the journey begins (`QualityChoice::hold`).
- **Nothing gets ready in front of the player.** Behind the first page the shaders are translated and the place of the title goes its whole way once. A room is made in the dark between two places, under the name of the next one, and is shown when the view has everything for it. While the hero is there no other room gets ready (`Workshop::stay`), because he goes through no door.
- **What counts** is the time from one picture to the next while a place is shown (`Benchmark`, `library/benchmark.h`). *In the slowest hundredth* is how many pictures a second there would be if all took as long as the slowest hundredth of them. A display with 165 Hz cannot show 60 pictures evenly, so all that came in time count as equally long there. *Longest* is the longest wait of a place.
- **To draw one:** there is one picture for each step and none [in between](SYSTEM.md#pictures-between-two-steps), also on a fast display, so they do not say what a device has left. For that the last picture of every place is drawn again and again in the dark, as when the program chooses a quality (`SteadyTime`). The page has the mean of all places.
- **The sentence** (`judge`) says whether that was smooth, and what would be better for this device. The place that takes the longest decides. A quality is only recommended if `QualityChoice` would find time for it, and a button sets it. If neither the graphics chip nor the program had too much to do, it says that something else kept the device busy.
- **Nothing of the player's is touched.** The save folder takes no changes until the end (`Files::seal`). Who travels is a player of his own behind those of the file, so records, counts and hints that have been seen are his. `NovaBench_Keep` has everything else that a journey changes, and puts it back. The game's dice lie as before, nothing vibrates, and no statistics are sent. If a mistake in a script ends the journey, the program ends, because nobody may go on playing where nothing is written.

The same goes into `log.txt`. `beyond --benchmark FOLDER` does all of it without a hand, writes the result to the standard output, and ends:

```
The benchmark: 60.0 pictures a second, 42.4 in the slowest hundredth
3.0.0, Ubuntu 26.04.1 LTS, Framework Laptop 13 Pro (Intel Core Ultra Series 3), Intel Arc B390
1280x960, High
                          a second longest wait   drawing   at work
The valley                    60.1      17.8 ms   9.33 ms   2.05 ms
Hyrule Castle                 60.2      25.6 ms   3.59 ms   1.46 ms
Catacombs                     60.0      22.2 ms   5.52 ms   2.00 ms
Arcade                        59.3      98.5 ms   5.32 ms   4.52 ms   elsewhere 95
…
All of it                     60.0      98.5 ms   6.32 ms   2.29 ms
High runs smoothly here.
```

`drawing` is the time that the graphics chip needs for a picture, and `at work` that of the program for one: its steps and its orders to the driver, without the wait for the display. Behind a wait of 50 ms and more stands [what the program did](#what-a-device-says) then, or `elsewhere` if that was somebody else. With `--steps` or `--fast` nothing is measured, so that a test always has the same page. On a display with [HDR](HDR.md) the quality is called `High in HDR`, because the same pictures take longer there.

| Function | |
| --- | --- |
| `beyond_bench_asked()` | Whether the program was started with `--benchmark` |
| `beyond_bench_begin()` | From now on nothing is written, and the quality stays. Gives it, 1 to 4 as in the options |
| `beyond_bench_place(name)` | The pictures from now on show this place, a text of `Say` or any other. `""` for one that does not count |
| `beyond_bench_ready()` | Whether everything is there that the next pictures need |
| `beyond_bench_measure()` | A part of finding out how long the last picture takes to draw. Gives whether that goes on. The game has to stand still |
| `beyond_bench_end(whole)` | Everything may be written again. There is a result if the journey was whole |
| `beyond_bench_result()` | The numbers for the page, `undefined` without a result |
| `beyond_bench_copy()` | Copies what stands in the log. False if the system does not allow it |

A place in `NovaBench_Scenes` is a floor, a seed, a room, where he stands, what he has, who else is there, and what he does. `call NovaBench_Try`, a [command for tests](INTERFACE.md#looking-at-it), reads others from `bench.json` in the folder of the saves, so one looks for them without a new build. `call NovaBench_Watch 20` writes down every 20 steps where everything in the room is, for whoever compares two journeys, and `call NovaBench_Rooms` lists the rooms of a floor (`engine/tools/stage/scripts/NovaBenchTry.gml`).

## Packages

The names of the files, and those of the programs inside, are part of the program that is already on the devices of the players. They must not change.

| Platform | File of a release | What it is |
| --- | --- | --- |
| Windows | `Dungeons-of-Infinity-and-Beyond-Windows-Setup.exe` | [Setup](#setup-for-windows) |
| Windows, to take along | `Dungeons-of-Infinity-and-Beyond-Windows.zip` | `Dungeons of Infinity and Beyond.exe`. An installed one also gets its updates from here, and RecompLauncher takes it, because it runs no Setup |
| macOS | `Dungeons-of-Infinity-and-Beyond-macOS.dmg` | The picture of a disk with the app, the folder for apps to drag it onto, and how to open it. `platforms/macos/window` says where each of them stands in the window |
| macOS | `Dungeons-of-Infinity-and-Beyond-macOS.zip` | The same signed app beside `recomplauncher.json` and the licence, with the links inside the app intact |
| Linux and Steam Deck | `Dungeons-of-Infinity-and-Beyond-Linux.AppImage` | [The program itself](#the-appimage) |
| Android | `Dungeons-of-Infinity-and-Beyond-Android.apk` | The app |
| New Nintendo 3DS | `Dungeons-of-Infinity-and-Beyond-3DS.zip` and `Dungeons-of-Infinity-and-Beyond-3DS.cia` | [Homebrew Launcher or HOME Menu](#new-nintendo-3ds) |
| Switch | `Dungeons-of-Infinity-and-Beyond-Switch.nro` | [The program itself](#the-switch) |
| Handhelds with PortMaster | `Dungeons-of-Infinity-and-Beyond-PortMaster.zip` | The start script `Dungeons of Infinity and Beyond.sh` and beside it `dungeonsofinfinityandbeyond/beyond.aarch64`, with what PortMaster wants to know about it. An update replaces the program alone |
| Browser | The website | `beyond.js`, `beyond.wasm`, `beyond.pack` |

`python3 platforms/build.py` makes them. Apart from the disk the same source always gives the same file.

What differs in the build:

- Handhelds: 64-bit ARM, made in Debian 11 (GCC 10, SDL2 2.0.14) with the SDL2 of the system. The program may ask for glibc 2.30 at most, which ArkOS has, and for no library that some system lacks, so the C++ library is inside. It has to start there with KMSDRM, Wayland or X11, Mali and Adreno. Where a system has no `libudev`, an SDL before 2.26 finds no controller and crashes at the end, so there the program tells it to look for them by itself (`Controllers::start`).
- Windows, Linux, macOS: SDL2 2.32.10 inside the program, so that nothing has to be installed. The Linux program is made against glibc 2.31 and finds X11, Wayland and the sound system at run time.
- macOS has no OpenGL ES. The program takes the normal OpenGL 2.1 that every Mac has, not the newer one, whose language is a third one, and gives it the shaders in GLSL 1.20. `log.txt` says which language it is, in the line that begins with `Graphics:`. To see the same on a PC: `BEYOND_OPENGL=old` in the environment. With Mesa there is an OpenGL that really has no more than a Mac's: `MESA_GL_VERSION_OVERRIDE=2.1 MESA_GLSL_VERSION_OVERRIDE=120 MESA_EXTENSION_OVERRIDE=-GL_ARB_ES2_compatibility BEYOND_OPENGL=normal`.
- On a Mac without a graphics chip, Apple's software renderer can spend minutes inside `glpPPShaderLinearize` at the first drawing, again on every start. The three AMD drivers (X4000, X5000 and X6000) also refer to this function. That includes iMacs, iMac Pros, Mac Pros and large MacBook Pros with Radeon graphics. We have measured the delay on GitHub's Macs without graphics chips. We have yet to measure it on a Radeon Mac. The drivers for Apple's own chips and Intel KBL and ICL do not refer to that function. The game [times the first drawings](VIEW.md#quality) on Apple's systems and makes its choice by time alone. The Simulator starts with empty settings. On GitHub the Mac installs the original with empty settings, then starts with HD-2D on and the chip measurement of 3.0.0. It has a minute for the first flat picture and two in all to reach the forest. Only the optional Mac check on a release tag turns HD-2D back on in Low (`--force-hd`).
- The apps for macOS, iOS and Android tell their system which languages they have (`languages()` in `platforms/build.py`, out of the files in `game/text`). It then lets the player choose one of them for this app alone, and Apple's own dialogs speak it, too.
- Windows: the program has no console. If it is started from one, what it has to say goes there, otherwise only into `log.txt`.
- Android: 64-bit ARM and x86-64, Android 7 or newer, pages of 16 KiB. CMake makes `libmain.so` with the NDK's toolchain file and an SDL2 that was built the same way, but with `-DCMAKE_SHARED_LINKER_FLAGS="-Wl,-z,max-page-size=16384 -Wl,--exclude-libs,ALL"`, because SDL asks for no such pages itself, and because it would offer its copy of the C++ library to ours. Both are stripped for the app (118 MB with everything for a debugger, 13 MB without). It has these two libraries, SDL's Java classes, those of `engine/android/`, whose `GameActivity` is the only activity, the permissions `INTERNET`, `VIBRATE` and `DETECT_SCREEN_RECORDING` (for [HDR](HDR.md#phones-and-tablets)), for none of which Android asks the player, and the file `beyond.pack` in its assets. An app for Android 16 or newer (target 36) only hears the key for going back with `android:enableOnBackInvokedCallback="false"`. A trial can start the program with options: it gets the words of `<meta-data android:name="arguments" android:value="--time"/>` in the manifest's `<application>`.
- By default the app on Android goes along with the hand, also when the player has locked the rotation: `android:screenOrientation="fullSensor"`. Many keep that lock on, and with it a phone that is held across would show the small picture of an upright one. SDL asks for `fullUser` when it opens the window, so `GameActivity` answers for it (`setOrientationBis`).
- **Options > Display > Rotation** on Android asks `GameActivity.setRotation` to keep the current direction (`SCREEN_ORIENTATION_LOCKED`). `NovaWindow_SetRotation()` returns the direction to save under `[Display] Rotation` in `options.ini`. From 1 to 4 these are portrait, landscape, reverse portrait and reverse landscape. The display's natural orientation may itself be landscape. On launch and resume the game asks for that specific direction if the display has turned. SDL sees a lock, so it accepts the surface even if the direction differs. Zero and Display defaults restore the sensor. Android can override the request, for example in split screen or on a large display. The menu stays available whatever the window's shape.
- `android:configChanges` has to name all that can change while the game runs, `assetsPaths|colorMode|density|fontScale|fontWeightAdjustment|grammaticalGender|keyboard|keyboardHidden|layoutDirection|locale|mcc|mnc|navigation|orientation|screenLayout|screenSize|smallestScreenSize|touchscreen|uiMode`: what is missing there ends the app. `density` changes when a phone is unfolded, `assetsPaths` when a new wallpaper brings other colours.
- The edges of the screen belong to the game there (`setSystemGestureExclusionRects` in `GameActivity`): a thumb that comes down at one of them and slides inwards is a gesture of the system otherwise, which lays its bars over L, R and PAUSE for some seconds, and the next one means "back". A swipe from the lower edge still belongs to the system.
- `-DBEYOND_PACK=FILE` puts the packed additions into the program, `-DBEYOND_VERSION=X.Y.Z` its number, with its stage if it has one. CMake stops at a number that the program could not read. Without them it looks for `beyond.pack` and calls itself `dev`. The pack is made before (`tools/additions.py`), and the scripts in the program and the additions in the pack have to come from the same `game/`.

### A second Android display

`Companion.java` follows [Android presentation displays](https://developer.android.com/reference/android/app/Presentation) while the activity is resumed. Skip the display with the game. A non-focusable presentation keeps the controller with SDL. A finger on its surface belongs only to it. A drag, a second finger, cancellation or a change of surface cancels the tap. Leave room for any system bars that stay visible.

`[Display] Companion` in `options.ini` is 0 by default. During an adventure `NovaCompanionPicture` asks for the size and last released tap in pixels. A tap while Link cannot act waits up to a second on this device and travels once he can. It paints one surface. Before the main swap, `Screen` shows that texture upside down in OpenGL coordinates in the same context on the other window, then restores SDL's surfaces. No readback. The lower display gets no extra pictures between game steps.

For a second screen on the test PC, `BEYOND_TEST_COMPANION=1 python3 tools/beyond.py shot lower --at 6:0 --do "215 call NovaOption_Set companion 1" --size 640x480` photographs it in place of the first one. Choose `BEYOND_TEST_COMPANION=upper` for the upper display. Both take `--fingers` coordinates on the lower one alone. Only hidden tests have this switch. On Android try a second display in Developer options, touch each screen, turn the switch off and on, disconnect, reconnect and go Home and back. Check a physical gamepad and the touch routing on the handheld too.

### Setup for Windows

`platforms/windows/setup.nsi`, made with NSIS. It installs for the one who opens it, without an administrator and without a question, and shows a single page with a bar. `/S` leaves that out, too, and does not start the game in the end.

- The program goes into `%LOCALAPPDATA%\Programs\Dungeons of Infinity and Beyond`, or into another folder with `/D=FOLDER` as the last word. A link stands in the start menu, and one on the desktop unless the player has deleted it before.
- Another Setup over it replaces the program and leaves everything else. As long as the game is open it says so and waits, and goes on as soon as that has ended. Unseen it gives up after a minute, with the code 2.
- The uninstaller asks once whether the saves and the original go as well. "No" is chosen, and with `/S` they always stay.

### The AppImage

AppImage's own program and behind it a compressed picture of a folder, put together by `app_image` in `platforms/build.py`. In the folder are the program, its `.desktop` and icon for a desktop, the licences, and `recomplauncher.json`, because RecompLauncher unpacks the file and starts what lies in it. The window takes its picture from there, too (`app_image_icon`): a desktop knows those of installed programs only.

The AppStream page in `usr/share/metainfo/io.github.saschb2b.beyond.metainfo.xml` gives catalogues the desktop entry, the first download and the terms in the languages of the home page. The build reads the paragraphs from `game/text/site.*.json` and the extra sentences from `platforms/linux/catalogue.json`. With the EULA in the package the licence links to its terms, otherwise it is GPL-3.0-only. The four whole frames in `web/media/linux/` keep their addresses so that catalogues can still show them for earlier releases.

- The player's system mounts the picture with FUSE. That needs nothing but `/dev/fuse` and `fusermount3` or `fusermount`, which desktops have. The first process becomes the game itself.
- **The folder can be gone before the game.** A second process of the runtime shows it (`squashfuse`), and the system reads a page of the program from there when somebody needs it for the first time. Steam's "Exit game" sends SIGTERM to all processes at once, and so does a computer that shuts down. The next new page then was a crash (SIGBUS), often before everything was saved. So the program takes all of its pages into memory of its own while it starts, in a thread beside everything else (`system/own_pages.h`): 29 MB, in about 70 milliseconds here, and the start takes no longer for it, because the pages are read ahead. When the game begins they are there. Before that there is nothing to lose, and a page that is missing just ends the program, with a line in the log. Where the system forbids such memory (SELinux can, and `PR_SET_MDWE`) the log says so. Then the pages are only read ahead, and could be lost when memory gets short. `tests/platforms/start.py` ends both processes at once, and takes a walk without the folder.
- Without FUSE it says so and ends. `--appimage-extract-and-run` as a word or `APPIMAGE_EXTRACT_AND_RUN=1` in the environment let it unpack itself into `/tmp/appimage_extracted_` with the MD5 of the file behind that. The folder stays there, by a mistake of the version from 20251108.

### The list of apps

Setup for Windows puts a link into the start menu. Nobody does that for an AppImage, so on a Linux desktop the program does it itself (`app/app_list.h`): GNOME, KDE and the desktop mode of a Steam Deck then have the game with its picture among their apps. Nothing asks and nothing tells. `Options > Game > App list` takes it out again and keeps it out (`AppList` below `[Preferences]` in `options.ini`).

It writes two files in `$XDG_DATA_HOME`, or `~/.local/share` without that, and calls no other program:

- `applications/io.github.saschb2b.beyond.desktop`, with the words of the `.desktop` that lies in the AppImage. `Exec` starts the file that the player has opened. `TryExec` names it too, so the desktop leaves the entry out as soon as that file is gone. `X-DungeonsOfInfinityAndBeyond-Version` says that the entry is ours and which version has written it.
- `icons/hicolor/256x256/apps/io.github.saschb2b.beyond.png`. `Icon` has its whole path, because a desktop with a list of its pictures (`icon-theme.cache`) may not find a new one by its name.

**For whom.** For somebody who opens the AppImage of a release without any option, with the saves in the place that the system has for them. Not for a copy with `savedata/` beside it, a build called `dev`, a program that RecompLauncher has unpacked, inside Flatpak or Snap, or with AppImage's own portable home. Everywhere else the row is not in the options.

**When.** When the title is there, so whoever gives up during the download has nothing left behind. All of it happens in a thread beside the game. With 500 other entries the first start needs 7 ms for that, 50 ms if they have to come from the disk, and every later one 0.01 ms. If something is wrong, `log.txt` has one line about it.

**Whose entry it is:**

| What is there | What the program does |
| --- | --- |
| Nothing | It writes its entry |
| Ours, for this file and by this version | Nothing |
| Ours, for this file and by another version | It writes the entry anew. What the player has put around the file in `Exec` stays |
| Ours, for a file that is gone | The entry starts this file now. So it goes along when the player moves the file and opens it there |
| Ours, for another file that is still there | Nothing, unless this program is newer |
| Ours, hidden by the player (`NoDisplay`, `Hidden`) | Nothing |
| Another one that starts this file, by AppImageLauncher, Gear Lever or the player | Nothing. If ours leads nowhere, it goes. Otherwise there is no row in the options |
| A file with our name but without our mark, or a link | Nothing, and there is no row in the options |
| Off | What has our mark goes, and our picture with it |

**Paths.** The specification can write every path, but the desktops do not read them all. GNOME (GLib 2.88) and KDE (KF 6) start files with spaces, quotes, `$`, backticks, backslashes, umlauts and emoji in their paths, as `system/desktop_entry.h` writes them, but none with a `%`. `=` is forbidden, and a name that is no UTF-8 has no place in the file. With such a path there is no entry. Without FUSE the entry also says `--appimage-extract-and-run`.

**The window** belongs to the entry, so its picture stands in the bar, and once instead of twice if the player has pinned it. A desktop finds the entry by what the window calls itself: its class on X11, its app id on Wayland. SDL takes the name of the program for both, and `StartupWMClass` in the entry says the same. That is enough for GNOME, and it is what the entries of others know. KDE on Wayland only finds the picture if the app id is the name of the entry's file, so the window calls itself `io.github.saschb2b.beyond` there if our entry is there when the program starts, from the second start on.

| Function | |
| --- | --- |
| `beyond_app_list()` | Whether the choice does something here. Only then the options have the row |
| `beyond_app_list_choose(on)` | The player has chosen. It happens at once |

`BEYOND_APP_LIST=FOLDER` in the environment stands for `~/.local/share`, also in a start with options, so no test needs the real home. The walk `app-list` of `tools/tour.py` plays with the row, and `tests/platforms/start.py` opens a real AppImage in a home of its own, moves it, and lets GNOME's reader look at the entry.

## iPhone and iPad

The app is an `.ipa` without a signature, for iOS 14 or newer. SideStore or AltStore signs it for its player and brings every new version. What only this system needs stands in `system/ios.mm` and `system/download_ios.mm`, the only files of ours in Objective-C++.

- **Files.** DATA is the folder *Documents*, the one that the app *Files* shows. A player can take the saves out of it, put in those of another device, and send us `log.txt`. The saves are part of the player's backup in iCloud. The original is not, because it can be loaded again (`leave_out_of_backups`). No file is locked: iOS ends an app that holds one while it rests, and there is never a second one of us.
- **The picture** has all of the screen, and what has to be read stays in the part that iOS calls safe, beside the notch, the round corners and the bar at the lower edge (`look_at_screen`). A finger that comes from an edge belongs to the game, and only a second one leads out of it. Otherwise the D-pad would.
- **Another app, a call, the home gesture.** The game pauses, and everything is stored by then. iOS ends an app that uses OpenGL while nobody sees it, so nothing is drawn or loaded until the player is back (`Window::may_load`). Only the download goes on for as long as iOS lets it, and is taken up again where it stopped. What the statistics send at that moment asks iOS for the time that it takes (`BeyondExtraTime`).
- **Sound** obeys the switch that mutes the phone, and the music of another app goes on beside it. SDL would do the opposite without its hint `SDL_AUDIO_CATEGORY`.
- **Vibration** is a single knock. What takes longer on a controller is a stronger one here. An iPad has nothing that could knock.
- **The network** is iOS's own (`NSURLSession`), with its proxies and certificates.
- **Nobody ends an app there** but with a gesture, and one that ends by itself seems to have crashed. So the rows *Quit game* are gone from the main menu, the pause menu, the tent and the page after a defeat (`beyond_can_quit()`). `BEYOND_CAN_QUIT=0` in the environment does the same on every other system, for the walk `no-quit` of `tools/tour.py`.

## New Nintendo 3DS

`python3 platforms/build.py 3ds` builds the scripts and the engine with devkitARM and the same pinned SDL 2 as the other packages. `platforms/3ds/` contains the entry point, display, package builder and release checks. The optional job has its own artifact `3ds` with the ZIP, CIA and rules of the compiled game. The attachment job checks the release commit, rules, file list, hashes and launcher metadata before including the downloads in the checksums. A missing artifact leaves the rest of the release alone.

**HOME Menu.** The ZIP carries the pack beside the 3DSX. For the CIA the build relinks the same program with that pack inside. Both check the model, heap and original game. The SD application has title ID `000400000D01B700`. Keep it across updates. The ticket and title metadata carry the three version numbers in 6, 6 and 4 bits. The icon includes the full version with any pre-release suffix. The package check compares the embedded pack and icon against the ZIP, including when a finished download is attached later. The home page makes the QR code locally for a CIA and ZIP published together.

**First start.** Both launchers use `sdmc:/3ds/beyond` for the game and `savedata` in it for saves. The launcher finishes interrupted renames and accepts either installed game size, then tries an unopened `zeldadoi.zip` in 128 KiB chunks. A bad ZIP stays in place. Pressing A there chooses Wi-Fi. Without either file, setup tries both PortMaster addresses in order. Only setup opens sockets. The CIA grants `soc:U` and `ssl:C`. The SDK's curl and Mbed TLS use HTTPS, including redirects, and the same roots as the Switch. Setup checks the transfer length and the installed file's SHA-256 before renaming it. Canceling, losing the connection or running out of space discards the partial file. The socket buffer goes back to the heap before the game starts. Online play, updates and reporting stay off.

**Start and exit.** The build host draws the first upper LCD with the game's forest and title, and packs two sizes of the Clear letters for the lower LCD. SDL owns both framebuffers throughout. During the synchronous read a short-lived thread moves a diamond on the lower LCD. It joins before play. The display keeps the forest through the initial black frames until the title lights up or the player moves on. The lower LCD then explains the stylus controls or the simple map symbols. The SDL event pump handles exit. An APT hook sends the window and sound device their background and foreground events for HOME and sleep. The normal stop path drains pending saves. All of these transitions still need a console test.

**Display.** New 3DS rooms always use HD-2D. Display omits the view switch, including when restoring defaults. The game leaves saved choices for other systems alone. The [fixed-camera view](VIEW.md#new-nintendo-3ds) uses the SDK's Citro3D library to submit the engine's textured quads to the PICA200. The ARM build alone links this library and the vertex program. The GPU draws the room, lights and top-screen HUD, then turns the picture for the 400×240 LCD. SDL keeps the original pages and draws menus, sprites and the lower screen. It can also finish a surface that a script needs back or that will not fit the GPU. If Citro3D cannot start, SDL draws the same HD-2D view in software.

**Lower LCD.** The 320×240 companion uses the same scripts as Android. A submitted surface goes straight into the lower LCD buffer. A steady view refreshes every sixth picture. A tap, map motion or a change in what the map may show takes effect immediately. Sample the stylus once after SDL handles input. The first release arms it. A press and release within seven pixels sends one local tap. Hiding the screen or going to sleep cancels the gesture. Suppress SDL's mouse and touch events so that taps never reach the upper screen.

Turning off Companion screen keeps the simple map. Read `Map_Sprite_Explored`, the position shown by the HUD and its three counters. Losing the HUD or map, changing floors and `MapHidden` clear the picture immediately. Every sixth picture, check for a replacement sprite. With the same map and counters, restore only the square under the marker and draw it at its new position. Waking the system refreshes it.

SDL reports the printed face buttons, which have the same order as the other handhelds with Nintendo's letters. `beyond_couch_can()` says whether a second local controller is possible, independently of the network and how many pads are attached.

**CPU.** The game thread keeps input, drawing, particles and simulation. The [SDL 3DS thread driver](https://github.com/libsdl-org/SDL/blob/release-2.32.10/src/thread/n3ds/SDL_systhread.c) creates one playback thread. The two link wrappers identify that thread by name and try processor 2, falling back to processor 0 if the launcher declined it. The same sound callback consumes the same bounded order queue in either case. Failure of both attempts or an unavailable DSP leaves the ordinary silent clock in charge. The linked symbols are checked when packaging. Recheck the SDL thread entry and playback name on an SDL change.

**Memory.** The [libctru heap allocator](https://github.com/devkitPro/libctru/blob/master/libctru/source/system/allocateHeaps.c) gives the application the remaining space after code, data and the requested 10 MiB linear heap. The LCD buffers, sound driver and GPU share this linear memory. The main stack request is 1 MiB. A launch with less than 80 MiB of application heap stops before opening a save. These are admission limits. They do not prove that the busiest floor fits.

- Two top and bottom LCD buffers plus a second eye would take 2,150,400 bytes in linear memory. Stereo is off. The software output, status panel and map readback take 953,344 bytes together. The companion adds a 307,200-byte drawing surface and a cached map sheet.
- With the compact pack, a host test read 49 parts of the player's archive (1,409,796 bytes), added the project sheets and decoded each page twice. Keeping patches consumed 30,384,080 bytes of pixel data. Reloading the sheets left only 164,160 bytes of tile patches. Peak resident memory of this data-only test on 64-bit Linux went from 72,688 to 44,176 KiB.
- To check the change in page count from 2,140 to 281, a second host test compared the two layouts frame by frame. All 5,820 frames of 1,010 sprites matched in order, bounds, margins and RGBA pixels. The sheets contain 28,876 extra bytes in spare cells outside the rectangles of those frames.
- Three surfaces for the room change size. The scripts still see 1600×900 for the room and side panels and 1024×896 for both the room alone and its heat or warp copy. SDL stores 400×225 and twice 256×224, using 818,752 bytes in place of 13,100,032. The first blur pass in `NovaUI_MakeBackdrop` keeps a logical 512×384 but uses 256×192 in SDL, saving 589,824 bytes. The finished 160×120 backdrop, text, map pages and lower LCD keep their dimensions. SDL draws the unshaded crop during heat and warp effects.
- The 21 original texture pages expand to 18,053,056 bytes. The largest needs 9,000,000 bytes. Decoded static pages have a 12 MiB cache, with a temporary copy while a page is read. Added sprite pages can be dropped and read again from the compressed pack. The 3DS pack keeps the room models and omits unused setup and touch overlays.
- Keep one set of compressed coverage masks per alphabet and unpack the pages as labels need them. Queued drawing commands can still reference the previous alphabet. Open the map after Status in Japanese, Korean and both Chinese translations. Change languages with the map open as well as at startup.
- Keep the lettering in the same 12 MiB cache when changing rooms. Reloading it between sprite sheets can fragment the heap and make the HUD decode several large pictures every frame. Before opening the map, reclaim cold sprites first. Ordinary cache pressure can still evict letters. Test both a direct map tap and **ZL** followed by the map. In Azahar these took different allocation paths even before the first press. Capture the LCDs externally to keep PNG encoding out of the memory measurement.
- In the village, opening Status can use five 512×512 sheets at once. Even with over 5 MiB free, the heap can lack a single spare MiB for PNG decoding. Decode unpatched original pages of at least 512×512 pixels and the small `sNovaLetters` sheet in rows straight into the SDL texture. Letters take coverage from red. Patched pages and palette changes keep their existing decoders.
- ZL opens Status before the full map. It samples just the first 223 rows of one 512×512 sheet. Upload those sprites in bands of 128 rows, starting at 256. The two large fonts start at 320 rows and grow by 64. Include a spare row for filtering. Grow on demand and keep the extra rows until eviction. Direct reads and palette changes use the whole sheet.
- In Azahar the opening forest originally needed a second 9 MB allocation for its RGBA sheet. The PNG reader now removes filter bytes in place. After patching, the renderer keeps only the 8×8 tile interiors. The page shrinks from 1500×1500 to 1000×1000. Loading its 4 MB SDL texture during startup avoids a fragmented heap by the time the first room opens. It counts against the 12 MiB cache and leaves last. The top screen uses RGBA byte order until the final copy to the LCD.
- HD-2D keeps a 64×56 light field with 16-column side wings (96×56 total), a 384×16 read strip and 256×16 output strip in memory, a 256×16 strip in SDL, one row of 256 colours, a 16×16 spot and at most three 256×224 layer surfaces. Together these pixels take at most 769,024 bytes, outside the page cache. Interpolating a row needs 98 more colours on the stack. The current room outline, tile corners, renderer and rest of the game need their own memory. The renderer uses neither a GPU depth buffer nor a stereoscopic target.
- Reserve VRAM for render targets. The 240×400 output and four textures for the room (512×256), lens (512×256), crop (256×256) and HUD (512×64) use 1,825,792 bytes. Read them back through a 32 KiB linear buffer. Together with 8,192 vertices, the indices, a 128×64 light texture, a 256×256 window texture and the 256 KiB command list, that takes 843,776 bytes of linear memory.
- Keep every CPU-written texture in linear memory. Uploading sampled pages into VRAM can stall a real console as the first room opens. The 1,000×1,000 tile sheet uses a 16-bit `GPU_RGBA5551` page on demand. Leave at least 384 KiB free when adding a page. Reclaim discarded pages before the least recently used page. If the current batch uses all the pages, wait for that batch to finish before reusing its memory.
- An embedded pack reduces the general heap by its full size. Check the available heap after linking the final pack. To avoid multi-megabyte contiguous allocations failing against fragmented holes across room transitions, `SdlFlat` streams half-resolution letter alpha directly row-by-row, reuses matching evicted `SDL_Texture` handles and immediately reclaims unreferenced removed textures and idle spare surfaces in `before_room()`, and `Miniature::begin()` drops flat-mode `TileMap` vertex blocks before rebuilding a room. The 3DS room pipeline paints floors before building scenery, releases model caches after scenery, stores large per-room buffers in 33–96 KiB chunks or row bands (`GroundPlan::DrawnChunks`, `RowField`, `BandedPixels`, `Relief::CornerChunks`, `Props::CornerChunks`, `ColourBands`, `ByteBands`, `OwnTones::OwnerBands`, and banded `Land` buffers), uses streaming ring buffers in `Outlines` and `GroundFields::soften()`, releases `PropBuilder` chunks incrementally during `finish()`, defers `Land` buffer allocation until the first `RoomPicture` finishes outlines and tones, and releases relief and ground bakes incrementally as `Land::advance()` finishes each stage before allocating the static room texture.
- A nearby door can have one spare room page. At most 640 × 512 RGBA pixels (1.25 MiB) stay in the SDL texture alongside the small rectangles for passages and the live model. The same 10 MiB linear pool serves both rooms. The New 3DS only starts the extra build with at least 10 MiB plus 2 KiB per destination tile free on the general heap. The allowance leaves room for geometry and sprite decoding, but cannot ensure a contiguous allocation. Fields over 64 tiles on either axis, outdoor areas and houses keep the single-room path.
- While building the dungeon map, submit batches at 16,384 vertices. That keeps the original 320 KiB allocation for the tiny quads. Each room starts with fifteen grids of zeros. The engine's existing packed arrays share one set of zeros per width, from 32 to 256 tiles. Each row still has its own identity and opens on first access. No change to the scripts, generator or save format.
- Short decoded Vorbis samples get at most 2 MiB. Other voices use the regular stream decoders. The player archive, decoder workspaces, generated code, script heap, rooms, script-created surfaces, particle peaks and allocator fragmentation still need a peak measurement on the device. Native reads use the little-endian 32-bit target with `-mno-unaligned-access`.

**Reproduce on Linux.** With Clang, Ninja and SDL 2 installed, run `bash platforms/3ds/host-test.sh build/3ds-host`. This checks the room and panel crops at 400×240, the original one-pixel offset during heat and warp, full-size readback, sprite margins, the mixer with its 3DS sample limit, the welcome screens and setup with a local stand-in for the network. It does not start the ARM program.

Run `bash tests/platforms/3ds_view.sh build/3ds-view` with the game data available to check the companion and simple map alongside the room views. For an individual host run, set `BEYOND_TEST_LCD` to an empty file under `build/` to append each new 320×240 RGBA companion picture.

**Check the chip.** Configure an SDK build as for the 3DSX with `tests/platforms` beside `engine` and `platforms`. Add `-DCMAKE_PROJECT_INCLUDE=/source/tests/platforms/3ds_gpu.cmake` with the path in that build. Build `test_3ds_gpu_3dsx` and run `test_3ds_gpu.3dsx`. It needs no game data. It checks the unrotated room pixels, the lens, a partial texture update, the rotated LCD readback and the return to native presentation. The lower display gives the verdict.

## PlayStation Vita

The [player instructions](../../docs/PLATFORMS.md#playstation-vita) apply when a release has the optional VPK. A fresh runner fetches the VitaSDK image pinned in `platforms/vita/image.txt`. With that image already present, run `JOBS=1 python3 platforms/build.py vita --version 3.0.0`. The container runs offline, with only `engine/`, `game/` and `platforms/vita/` mounted for reading and its own build directory for writing. The VPK has the fixed ID `DOIB00001`. The program and manifest keep the full version even though the Vita's menu only has room for the first two numbers.

- `build.sh` checks the linked ARM program and the symbols of the game scripts, pack, GXM drawing, sound and controller input. The port leaves SDL's optional VitaGL callbacks empty and checks the link for unwanted shader compiler imports. VitaSDK makes a safe SELF and the parameters for the menu. `pictures.sh` converts the project's sign and first page for LiveArea when the pictures change. The player supplies the original separately.
- The program reserves 192 MiB for newlib and a 2 MiB main stack. The [SDL flat view](SYSTEM.md#platforms) uses 960 × 544 and a 32 MiB cache for decoded sprite sheets. The cache is separate from the surfaces, audio, driver and the game's own memory. `-fstack-usage` records each compiled function's stack frame beside its object file.
- The standard controller mapping feeds the game's usual actions and PlayStation hints. Vita power notifications go to the same event watches that stop sound and settle pending writes on phones. Replacing the VPK leaves `ux0:data/dungeons-of-infinity-and-beyond/` alone. The Vita uses the two renames and recovery of `system/real_files.cpp` for files whose names are taken.
- On a tag the job uploads the VPK and `rules.txt`. The shared attachment workflow checks the tag and game rules. `platforms/vita/release.py` checks the manifest, title, version, executable and LiveArea files before the VPK goes into the release and its checksum list. Earlier releases can have no Vita file.

## The Switch

A console with Atmosphère opens the program from its Homebrew Menu, one `.nro` that the player has copied into `switch` on the SD card. That file is all that a player needs, and it may have any name and lie in any folder. What only this system needs stands in `system/switch.h`, and in the files that end in `_switch.cpp`.

Files of its own, beside those that every platform has:

| File | What |
| --- | --- |
| `NAME-before.nro` beside the program | The version before, for as long as the new one has not shown that it works |
| `NAME.nro.tried` beside it | Empty. The new version has been started, and nobody knows yet how that ends |
| `NAME.before` | The older contents of a file, for the moment in which new ones take its place |
| `arguments.txt` | The words of a command line, for tests, because the menu gives a program none. Words like `NAME=VALUE` before the first option go into the environment |

- **Memory.** In place of a game (R held while a game is opened) a program gets more than 3 GB. The album leaves it about 280 MB, because Atmosphère keeps 134 of the 442 MB there for the console's own windows. The game takes more than 400, so its first page then only says how to open it (`has_little_memory`). The second line of `log.txt` says which of the two it was and how much there is, and every report how much is taken. All of it is one heap: the pictures of the graphics chip lie there too.
- **Names.** The system renames nothing onto a name that is taken. So `rename_file` calls the older file `NAME.before` for a moment, and the next start finishes or takes back what the end of the battery has cut (`end_renames`). SDL's and the C library's own `rename` know nothing of that.
- **Buttons** go by what is written on them, unlike everywhere else: the game's A is the button with the A on it, also on a single half that is held on its side, where SDL counts by the place (`kSwitchButtons`, `holds_right_half`). SDL always has eight controllers there, one for each player of the console, says of them only `SDL_CONTROLLERDEVICEADDED`, and does not know which player holds them. The number of the joystick is that of the player.
- **Vibration** goes to the system directly (`shake_switch`). SDL would always shake one of the two halves with full strength, whatever the game says, and nothing at all if only the weak motor is meant.
- **The picture** has 1280x720 pixels, in the dock 1920x1080. The window always has the larger size, and in the hands the system shows a part of it (`fit_switch`). SDL would open a new window whenever the console goes into its dock or comes out of it, but each of them keeps the memory of the one before, 40 MB for both ways, and sometimes Mesa does not live through it.
- **HOME and sleep** stop the program before it hears of them. SDL says nothing about the focus, so `hold_switch` asks the system for its messages, and the game pauses when it is back. When the player closes the program from the menu, the system waits up to 15 seconds until everything is stored.
- **The network** is libcurl with the console's own library for encryption. That one only knows the roots that Nintendo has given it, so the program brings those that vouch for GitHub and its servers (`system/certificates.cpp`). If these servers change to another one: `openssl s_client -showcerts -connect HOST:443` names it, and its text comes from the list that every Linux has (`/etc/ssl/certs/ca-certificates.crt`). Every server is asked to end the connection after its answer. Otherwise the last bytes can lie decrypted with the console's library while curl waits for more on the line, and it only gives up after half a minute.
- **New versions.** Nobody can try one while the old one runs. Its size, its checksum and its header have to be right, and when the game ends the old one becomes `NAME-before.nro`. The first start of the new one makes `NAME.nro.tried`, and both go when the game has shown its first pictures. If the next start still finds them, the new one came to a bad end: the old one takes its place back and begins. If the new one does not even start, the player finds the old one in the menu, and it puts itself back into its place.
- **The processor** runs at 1785 instead of 1020 MHz while the game is opened, and the graphics chip as slowly as it can. It is as usual again with the first pictures of the title (`hurry`).
- **A crash** writes its own two lines at the end of `log.txt`: the kind of the error, its place in the program and those that led there. They are counted from the first byte of the program, so `aarch64-none-elf-addr2line -Cfpe beyond.elf 0x…` names the functions and lines. `python3 platforms/build.py switch --version X.Y.Z` at the tag makes the `beyond.elf` of a release again, in `.build/packages/switch/`.
- **Shaders.** The console's driver is Mesa's nouveau, version 20.1. It gives out no translated programs, so every start translates them anew. Three things are done for the console's emulators, which need them and which it does not need itself (`OpenGL::is_nouveau`): `main()` of a shader only calls what was in it, because it runs on there after a `return`, a whole picture is read in two parts, and a surface is drawn once more into a texture with room for its smaller copies, because it would be lost if the driver moved it there.

An emulator (Ryubing 1.3.3 was tried, with drivers that draw on the processor) shows whether the game goes from the title into a room, takes buttons and stores its files. It does not show how fast the console is, whether it knows our roots, or how much memory the album leaves, and a crash ends the emulator before the program can write anything about it. And it draws some things wrong: with its OpenGL, pictures that have smaller copies of themselves are invisible (trees, plants, the far castle of the title), with its Vulkan, hearts, items and digits show the wrong part of their picture. What one of the two draws right is right.

## Wii U

[Installation and saves](../../docs/WIIU.md). Run `python3 platforms/build.py wiiu --version X.Y.Z` to build the game and check the SD ZIP. The pinned devkitPPC image supplies [wut](https://github.com/devkitPro/wut), [Wii U SDL2](https://github.com/devkitPro/wut-packages/tree/master/SDL2) and [wut-tools](https://github.com/devkitPro/wut-tools). CMake builds the usual game scripts and additions into the executable. The `beyond_wuhb` target turns it into an RPX and gives it the project's icon and version for the Wii U Menu.

wut makes the card available at `fs:/vol/external01` before main. The program opens only its app directory there. A save is written to a new file first. The same two renames and interrupted-write recovery as on Switch avoid replacing an existing name on the card. The installer uses the ordinary package and checksum checks.

The RPX starts with a 64 KiB stack. `platforms/wiiu/main.cpp` uses a 2 MiB stack on the same thread for nested script calls. The flat renderer keeps 32 MiB of decoded sprite pages plus space for a single larger page. It can read them again from their compressed originals. One 854 × 480 RGBA buffer takes about 1.6 MiB. GPU surfaces, the game state, audio, scripts and the original game need additional memory. On the first local 0.0.0 build, `readrpl -f beyond.rpx` reported about 17 MiB for text, 18 MiB for data, 4.5 MiB for loading and 10 MiB of temporary space. Measuring the peak during play needs a console.

SDL owns ProcUI and the foreground transition. It presents one GX2 window on both displays, reads VPAD and connected controllers, and supplies normalized touches. On background events the window callback settles saves and the audio callback rests. SDL sends a quit event when the system exits. AX takes signed 16-bit stereo in the processor's byte order. Texture uploads are RGBA bytes, with separate channels for vertex colours.

`test_core_bytes` builds with devkitPPC too. Use the same CMake configuration as the game and build that target to check how the compiler reads unaligned words and reals. The native tests also run on 32-bit big-endian PowerPC Linux under QEMU. That tests the file formats, while GX2, AX and ProcUI still need a console.

The optional `wiiu` job makes the archive and `rules.txt` at the tag commit. The [release workflow](../../docs/TESTING.md#the-steps) verifies those rules against the published game's build. The same `platforms/wiiu/release.py` runs after packaging and before attachment. It checks every archive entry, the WUHB directories, title and icon, the PowerPC entry point and RPX flags, the section checksums and the presence of the game and Wii U interfaces.
