# Playing a pre-release

Version 3.0 comes step by step, as `v3.0.0-beta.1` and so on. Each step is a whole game with a file for every system, but things are missing and mistakes are to be expected. Version 2.2.4 stays the one for everybody and does not tell you about these.

## First start

The first start gets the original game from PortMaster by itself (46 MB, in the browser up to 77 MB) and then begins. After that the game needs no network. All files are below the text of the [release](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases).

| | File | The first time |
| --- | --- | --- |
| Browser | [beta/](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/beta/) | **Start game**. It can be installed beside the other one, as **Beyond Beta** |
| Android 7 or newer | `Dungeons-of-Infinity-and-Beyond-Android.apk` | Open it on the phone and allow your browser or file manager to install it. If Play Protect does not know it: **More details > Install anyway** |
| Handheld with PortMaster | `Dungeons-of-Infinity-and-Beyond-vVERSION-Patch-Installer.zip` | Unpack it into the folder `ports`, start **Install Zelda Dungeons of Infinity and Beyond** once from Ports, afterwards **Zelda Dungeons of Infinity and Beyond** |
| Windows | `Dungeons-of-Infinity-and-Beyond-Windows.zip` | Unpack it and open **Dungeons of Infinity and Beyond**. Windows does not know it yet: **More info > Run anyway** |
| Linux, Steam Deck | `Dungeons-of-Infinity-and-Beyond-Linux.zip` | Unpack it and open **Dungeons of Infinity and Beyond** |
| macOS 10.15 or newer | `Dungeons-of-Infinity-and-Beyond-macOS.zip` | Open the game and press **Done**. Then **System Settings > Privacy & Security > Open Anyway** |

The Nintendo Switch stays with version 2.2.4 for now.

## Your saves

- **Android and handhelds:** the pre-release takes the place of version 2.2.4 and goes on with your saves. Version 2.2.4 cannot go on with an adventure that a pre-release has saved. On a handheld the installer leaves a copy of your saves from before in `zeldadoi-beyond/save-backups/`. On Android there is no way back without losing them.
- **Windows, Linux, macOS and browser:** the pre-release begins with a copy of your saves. Version 2.2.4 keeps its own.

Each pre-release goes on with the saves of the one before, and so does version 3.0.

## The next one

**Updates** in the first menu finds it and says what is new. Windows, Linux and handhelds install it from there, Android and macOS open its page, and the browser has it with the next visit.

## If something is wrong

Tell us in an [issue](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues). A picture or a short film says more than a sentence. If the game was slow, stood still or ended by itself, send what it has written down, too. Before that, leave it through its menu if you can, because only then it says how fast each place was.

- **Android and browser:** **Options > About**, then **Copy**.
- **Everywhere else** the files `log.txt` and `log-before.txt`. The second one is from the start before.

| | Where they lie |
| --- | --- |
| Handheld | `ports/zeldadoi-beyond/` |
| Windows | `%APPDATA%\beyond\` |
| Linux | `~/.local/share/beyond/` |
| macOS | `~/Library/Application Support/beyond/` |
