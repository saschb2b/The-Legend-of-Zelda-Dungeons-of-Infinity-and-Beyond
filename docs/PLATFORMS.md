# Playing on your system

There is one file for each system, below the text of each [release](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases). On most systems the first start gets the original game from PortMaster by itself (46 MB, in the browser up to 77 MB) and then begins. After that the game needs no network.

| System | File | It needs |
| --- | --- | --- |
| [Handheld with PortMaster](#handhelds) | `Dungeons-of-Infinity-and-Beyond-PortMaster.zip` | 64-bit ARM, 1 GB of memory, 150 MB on the card |
| [Windows](#windows) | `Dungeons-of-Infinity-and-Beyond-Windows-Setup.exe` | 64-bit Windows 10 or newer |
| [macOS](#macos) | `Dungeons-of-Infinity-and-Beyond-macOS.dmg` | macOS 10.15 or newer, Apple's processor or Intel's |
| [Linux and Steam Deck](#linux-and-steam-deck) | `Dungeons-of-Infinity-and-Beyond-Linux.AppImage` | x86-64, a system from 2020 or newer |
| [Android](#android) | `Dungeons-of-Infinity-and-Beyond-Android.apk` | 64-bit Android 7 or newer |
| [New Nintendo 3DS](#new-nintendo-3ds) | `Dungeons-of-Infinity-and-Beyond-3DS.cia` or `Dungeons-of-Infinity-and-Beyond-3DS.zip` when available | New 3DS, New 3DS XL or New 2DS XL, FBI or Homebrew Launcher, Wi-Fi or the PortMaster ZIP |
| [Nintendo Switch](#nintendo-switch) | `Dungeons-of-Infinity-and-Beyond-Switch.nro` | A console with Atmosphère, 150 MB on the SD card |
| [PlayStation Vita](#playstation-vita) | `Dungeons-of-Infinity-and-Beyond-Vita.vpk` when listed | Homebrew, a copy of the original game and a memory card |
| [Wii U](WIIU.md) | `Dungeons-of-Infinity-and-Beyond-WiiU.zip` when available | Aroma, SD card and your copy of the original game. Experimental |
| [Xbox Series X and S](#xbox-series-x-and-s) | `Dungeons-of-Infinity-and-Beyond-Xbox-UWP.zip` | Developer Mode and a computer on the same network |
| [iPhone and iPad](#iphone-and-ipad) | `Dungeons-of-Infinity-and-Beyond-iOS.ipa` | iOS 14 or newer, and SideStore or AltStore Classic |
| [Browser](#browser) | None, it is a page | WebGL and site storage |

## Handhelds

Unpack the ZIP into the folder `ports` of your card, for example `/roms/ports/`, or let PortMaster do it: put the whole ZIP into its folder `autoinstall` and open PortMaster. Refresh the list of games and start **Dungeons of Infinity and Beyond** from Ports.

## Windows

Open the installer. It installs the game for your Windows account and starts it. From then on the game is on your desktop, in the start menu and under **Settings > Apps**. If you uninstall it there, your saves stay, unless you want them to go too.

`Dungeons-of-Infinity-and-Beyond-Windows.zip` is the same game to take along, on a USB stick for example. Unpack it anywhere and open **Dungeons of Infinity and Beyond**.

## macOS

Open the file, drag the game onto **Applications** beside it, and open it there. Your Mac stops it the first time. Press **Done**, then choose **System Settings > Privacy & Security > Open Anyway**. After that it opens like any other app.

## Linux and Steam Deck

The file is the game itself and can lie anywhere. Make it executable, which is in its **Properties** or done with `chmod +x`, and open it. On a Steam Deck do that in Desktop Mode, and add the game to Steam as a non-Steam game for Gaming Mode. After its first start the game is also among your apps, unless you turn that off under **Options > Game > App list**.

If nothing happens when you open it, your system has no FUSE. Start the file in a terminal, with `--appimage-extract-and-run` behind its name.

## Android

Open the app's file on the phone, and allow your browser or file manager to install it. If Play Protect does not know it, choose **More details > Install anyway**. [Obtainium](https://obtainium.imranr.dev/) can follow this repository for you.

You can play upright or across. Connecting a controller hides the [touch buttons](#with-friends). **Options > Controls** makes them larger, smaller or clearer, and has a D-pad instead of the stick.

On handhelds with two screens, turn on **Options > Display > Companion screen**. The switch appears when Android offers a second display. It starts off. Turning it off, leaving the adventure or putting the app in the background frees the other screen.

- Tap the map to bring it up to the main screen. Friends appear on the same floor plan.
- The four buttons match the layout on your controller. Each shows its current action and lights up while held.
- Tap an item to equip it. Open a bag to see what’s inside. **Use** and **Drop** work as in the inventory. Play continues while you choose.
- On a shared handheld the first player controls the bags. In an online game each player sees their own. When playing alone in HD-2D, tap **Camera** to switch between Above and Behind.

To keep the screen as it is, choose **Options > Display > Rotation > Locked**. Choose **Automatic** to let it turn again. Android may still turn the picture in split screen or on a large display.

A phone with a built-in letter keyboard never shows them. **Options > Controls > Keyboard** puts every button on the key you like, also on SYM and FN.

## iPhone and iPad

An app that is not from Apple's own store needs a helper, which installs it with your own Apple Account: [SideStore](https://sidestore.io/), which you [set up once](https://docs.sidestore.io/docs/installation/install) with a computer, or [AltStore Classic](https://altstore.io/). AltStore PAL cannot install it.

1. Open the [downloads](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/#downloads) on your iPhone or iPad, choose **iPhone and iPad** and tap **Add to SideStore**, or **AltStore Classic** below it. By hand it is **Sources > +** in that app, with this address:

   `https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/altstore.json`
2. Install **Dungeons of Infinity and Beyond** from there.

With a free Apple Account an app runs for seven days. SideStore and AltStore renew it before that, and offer each new version. If you miss it, renew it there: your saves are still in it.

You can play upright or across. Connecting a controller hides the [touch buttons](#with-friends). So far it has only been tried in the Simulator of a Mac, so tell us how it goes.

**Without a helper** open [the page for the browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) in Safari and choose **Share > Add to Home Screen**. Always start the game from its icon, because Safari and the icon do not share their saves.

## New Nintendo 3DS

**Experimental.** Back up your SD card before installing. The original 3DS, 3DS XL and 2DS have too little memory.

**First start.** Leave 100 MiB free on the card. With Wi-Fi on, the game downloads about 44 MiB from PortMaster once and checks the files. Watch the lower screen for progress. **B** cancels setup. If the download fails, check the connection and system date, then press **A** to retry. You can play offline after setup.

**Without Wi-Fi.** Copy the unopened [PortMaster download](#without-a-network) to **`/3ds/beyond/zeldadoi.zip`**. Create the folder if needed. Keep 100 MiB free after copying. The launcher tries this ZIP before Wi-Fi. Once setup finishes you can move the ZIP back to your computer. If you already have `zeldadoi.port`, keep it and skip setup.

**For version 3.4.0 and earlier**, open the [December 2024 ZIP](#without-a-network) and copy `zeldadoi/zeldadoi.port` into `/3ds/beyond/`. Leave the .port file packed. If you see `gamedata.gz` instead, you have the newer ZIP. Renaming that file will not work.

For **3.3.1**, use the CIA if available. The original ZIP can run out of memory when the forest opens. You can switch to the CIA without moving your saves.

- **HOME Menu.** On another device, open [Downloads](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/#downloads) and select **New Nintendo 3DS**. If the release has a CIA, choose **Remote Install → Scan QR Code** in FBI on your console and scan the code. You can also download the CIA and install it from the SD card. The CIA includes Beyond's additions. If you see only a ZIP, use the Homebrew Launcher.
- **Homebrew Launcher.** Extract only `Dungeons-of-Infinity-and-Beyond-3DS.zip` at the root of the SD card so `beyond.3dsx` and `beyond.pack` sit in `/3ds/beyond/`. Choose **Dungeons of Infinity and Beyond** in the launcher.

**Touch screen.** Play with the built-in buttons. Tap the map with the stylus to open it on the upper screen. The same parchment follows you there in HD-2D and flat view. Tap **Close** below to bring it back. The lower screen shows your button assignments, items and gear. You can equip, use and drop items while play continues. For a simple map without touch controls, turn off **Companion screen** in **Options > Display**.

This version is for one player. To update, install the new CIA or replace the two Beyond files together. Both versions use the same saves. Keep `zeldadoi.port` and `3ds/beyond/savedata/`. [Installation and limitations](../platforms/3ds/README.txt)

## Nintendo Switch

Copy the file into the folder `switch` of the SD card. Hold **R** while you open any game, so that the Homebrew Menu has the memory of a whole game, and choose **Dungeons of Infinity and Beyond** there.

## PlayStation Vita

This is an experimental offline version. It uses the flat view, the Vita buttons and the sticks. The package and pictures can be checked on a computer. Starting the game, reading the text on the display, sound, sleep and returning to LiveArea still need a test on a Vita.

1. If this release lists the Vita file, check it against the release's checksums. Install the VPK with your usual homebrew installer.
2. Copy your installed `zeldadoi.port` or the original `zeldadoi.zip` from PortMaster into `ux0:data/dungeons-of-infinity-and-beyond/`. Leave the ZIP closed. The VPK contains neither file.
3. Start the game from LiveArea. If the file is missing, the first page names the folder. After copying the file, try again.

For an update, close the game, back up `savedata` and install the new VPK over the old one. Keep the folder under `ux0:data`. No download or update runs on the Vita.

## Xbox Series X and S

This is an experimental UWP build for [Xbox Developer Mode](https://learn.microsoft.com/en-us/windows/uwp/xbox-apps/devkit-activation). You can play on one screen. The game runs on the console. A computer with a browser is enough for installation.

1. Unzip the Xbox download on your computer. Sign in on the console, open **Dev Home > Remote Access Settings** and enable **Xbox Device Portal**. Set a username and password. Open the address shown on the console in your computer's browser and sign in.
2. In **My games & apps > Add**, choose `Beyond.msix`. Choose **Next**, add `Microsoft.VCLibs.x64.14.00.appx` from the ZIP as a dependency and start the installation.
3. Start the game. It gets the original from PortMaster once and checks the files. After that you can play offline. The first visit to a room can pause briefly while the console prepares its shaders.

**No internet on the Xbox?** On your computer, get the [PortMaster ZIP](#without-a-network). In Xbox Device Portal, open **File explorer > LocalAppData**, the folder starting with `DungeonsOfInfinityAndBeyond` and then **LocalState**. Upload `zeldadoi.zip` there and leave it zipped. If you already have `zeldadoi.port`, you can upload that file instead. Keep it outside `savedata`. Restart the game. Your copy takes priority over a download.

For updates, close the game and repeat step 2 with the new files. Keep the installed app in place to keep your saves. The [community port by Recompilaciones](https://github.com/jajdp/zelda-dungeons-of-infinity-xbox) has separate storage. Please report the console model and any trouble with the controller when you try this build.

## Browser

Open the page and press **Start game**. The browser's menu can install it as an app of its own. Your saves belong to this browser on this device. A private window or clearing the site's data loses them. The game plays in one tab at a time: if it is still open in another one, **Play here** goes on with what was saved there.

**F11**, or the button in the corner, fills the screen. In Chrome and Edge every key belongs to the game there. Without it Ctrl and W closes the page, as in every browser, but in the middle of an adventure it asks first.

## Controllers

Every controller works as soon as it is connected, and the hints show what stands on yours. **Options > Controls** draws it and puts actions on other buttons. If it is switched off or empty while you play, the game pauses. It goes on with that controller, another one, a key or a finger. The Switch does not tell the game yet when one goes.

**The Steam Controller of 2026** needs no Steam on Linux: its buttons, its cross, its sticks and its rumble work. The two pads and the buttons on its back have no use in the game yet. We have tried that by Bluetooth. With its cable, with its receiver, and on Windows and macOS the game reads it in the same way, but only a test has done so yet, so tell us how it goes. If the game may not read it on your system, only its cross works. Then add the game to Steam and start it there. The first menu and **Options > Controls** say so, too. It may also help to hold its menu button for a second, but we have not seen that yet.

## With friends

New Nintendo 3DS supports one player only.

**On one device**, choose **Split-screen co-op** in the main menu. The page shows how many people can play in your current view. Start a new adventure or continue your save. During play, press the button shown on another controller. Your friend’s hero joins you with a colour and a sign of their own. The flat view can fit up to four players.

**Pick your look when you join.** Find the card with your coloured stones. Use the buttons beside the hero to browse, then choose **Play**. To keep your usual look, press Back, start walking or let the card close. Each guest chooses just for this visit. The host keeps their hero. See [custom outfits](CUSTOM-FILES.md#playing-together) for your own pictures.

**Options > Display > Split screen** starts on **Dynamic**. You share a view when you are close and get separate views when you go your own ways. Choose **Always split** to keep a view each, even when you fight side by side. With three views the fourth space shows the floor map. You still share the pool table and story scenes.

**Touch buttons with a controller.** Tap during play to bring back the buttons. Tapping a menu still chooses what you touch. On Android the screen and your controller play the same hero. Press a button or push a stick on your controller to hide the touch buttons again. A friend can join with another controller. On other touch screens a friend can also join by using the touch buttons while you play with the controller.

**Play online?** After your first adventure, choose **Enable online play** or **Stay offline**. Your device remembers one choice for public games and private invitations. You can still play on the same screen or home network offline. Change your choice or read **Privacy** in **Options > Game > Online play** on the main menu.

**Looking for a group?** Choose **Online co-op > Find a game**. Up to 32 people can play together, including the host. You don’t need a code. Choose **Play now** to join a public game. If none is open, your device can start one for others. **Boss fights** starts on **Solo**. Change it before playing to fight alongside up to three others.

While you play, your device can keep a temporary copy and take over if the host leaves. Hosting uses more data. Without a current copy the run ends and progress is lost. Your regular saves, name, music and custom outfit stay on your device.

**With a private invitation**, up to four of you can play on separate devices. Everyone needs the same version. Open **Online co-op** in the main menu to play on your home network or over the internet. If the menu says **LAN co-op**, everyone must be on the same home network.

**Only Split-screen co-op?** This edition has no network play. In the browser and on Xbox you can play together on one device. For separate devices, [download the game](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest) on each one. For internet play, use the Windows, macOS or Linux download.

1. **Host.** Choose **Invite a friend**. Your adventure starts or continues. Already playing alone? Pause and choose **Invite a friend**.
2. **Share the code.** Tell your friends the four picture names from left to right. Keep the invitation open while you wait. If you invite from Pause before reaching the main menu for the first time, choose **Over the internet too** to enable online play.
3. **Join a friend.** Each friend opens the network co-op menu and chooses **Join a friend**. Move left or right to pick a picture and up or down to change it. Match all four in order and choose **Join**. The game searches at home first.
4. **Let your friends in.** When the game says a friend wants to join, the host checks the name and chooses **Yes** for each friend. **No** is selected first.

**No game with this code.** If you’re in different homes, check **Options > Game > Online play** on both devices. To fix a wrong picture, choose **Try again**, correct the code and choose **Join**.

**No connection.** If the host sees this on the invitation, **Try again** keeps the same code and everyone already playing at home.

**Over the internet**, nobody has to sign in. The **Privacy** page explains what Epic Online Services and other players receive. On Windows this needs the *Microsoft Visual C++ Redistributable*, which most PCs have. The game says so if it is missing.

**At home**, guest Wi-Fi often keeps devices apart, even when both show the same network name. Try the main home network. On an iPhone or iPad, allow access to the local network. If asked, choose **Settings**, turn on **Local Network** and come back to search again.

A guest looks on each local network, even when a virtual adapter comes before Wi-Fi. Friends using a VPN that carries local broadcasts may also find each other. We have not tried playing over a VPN.

If the host has a firewall, the game listens on **UDP port 43877**. Check the game's permission on the private network, including on Linux. On Windows, choose **Allow** when Windows Security asks about the game on your home network. If you cannot see the question in full screen, use Alt+Tab to look behind the game. To change a previous answer, open [Windows Security > Firewall & network protection > Allow an app through firewall](https://support.microsoft.com/en-us/windows/security/windows-security/firewall-and-network-protection-in-the-windows-security-app), choose **Change settings** and allow the game on private networks. Keep your firewall on. No port forwarding on the router is needed.

If a friend loses the connection, the others play on. The same four things let that friend knock again.

The adventure belongs to whoever invites. The friend's own saves, options and records stay as they are. See [Stream privacy](STREAMING.md#privacy-and-sound) to keep names and the four pictures off a stream.

## Updates

**From version 2.2.4 or earlier**, finish your adventure in that version and install the new game separately. Version 3.0 starts fresh. **From the betas of 3.0**, your adventures come with you. Only [beta.1 needs a manual download](releases/pre-releases.md#the-next-one).

**Updates** in the first menu says what is new. Handhelds, Windows, Linux and the Switch install it from there, the browser loads the page again, and Android and macOS open the page with the file. On an iPhone or iPad SideStore and AltStore bring it. Your saves stay.

On a copy that can install its own updates, you can turn on **Options > Game > Check for updates** from the first menu. The game then asks GitHub once a day when you visit that menu. A gold dot and the new version appear beside **Updates** until you read the notes. You decide when to install. The switch starts off.

## Where your saves lie

In the folder `savedata` of the game's own folder:

| System | The game's folder |
| --- | --- |
| Handheld | `ports/dungeonsofinfinityandbeyond/` |
| Windows | `%APPDATA%\Dungeons of Infinity and Beyond\` |
| macOS | `~/Library/Application Support/Dungeons of Infinity and Beyond/` |
| Linux | `~/.local/share/dungeons-of-infinity-and-beyond/` |
| New Nintendo 3DS | `3ds/beyond/` on the SD card |
| Nintendo Switch | `switch/dungeons-of-infinity-and-beyond/` on the SD card |
| PlayStation Vita | `ux0:data/dungeons-of-infinity-and-beyond/` |
| Wii U | `wiiu/apps/dungeons-of-infinity-and-beyond/` on the SD card |
| Xbox Series X and S | The app's `LocalState` folder in Xbox Device Portal. Back up `savedata` before uninstalling. Removing the app deletes it |
| iPhone and iPad | In the app *Files* under **On My iPhone > Dungeons**. Removing the app deletes them |
| Android, browser | Inside of the app. Removing it deletes them |

On Windows, macOS and Linux a folder `savedata` beside the program keeps everything together there, for example on a USB stick.

The game opens once at a time, so that none saves over what you have played in another.

## Without a network

Download `zeldadoi.zip` from PortMaster. Both the [3 December 2024 package](https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip) and the [12 December 2026 package](https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2026-12-12_2010/zeldadoi.zip) work. Leave the ZIP closed. On Xbox [upload it to LocalState](#xbox-series-x-and-s). On other systems put it beside the program or in [the game's folder](#where-your-saves-lie). Start the game.

## If something is wrong

[Report a bug](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues/new?template=bug.yml) with a picture or a short film if you can. If the game slows down or stops, leave through its menu if possible so it can write down what happened.

- On Android and in the browser, choose **Options > About > Copy**.
- On other systems, include `log.txt` and `log-before.txt` from [the game's folder](#where-your-saves-lie). If a handheld cannot start the game, include `start.txt`.
