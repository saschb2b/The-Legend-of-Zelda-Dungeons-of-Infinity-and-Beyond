# Dungeons of Infinity and Beyond

A Zelda roguelike with a new dungeon every run. This patch for Justin Bohemier's Dungeons of Infinity fits the game to
handheld screens and brings it to ROCKNIX handhelds, Android, the browser and desktop computers.

[![Patch checks](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/actions/workflows/ci.yml)
[![Latest release](https://img.shields.io/github/v/release/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond)](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest)
[![Play in browser](https://img.shields.io/badge/play-in%20browser-2f7d5b)](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/)

<p align="center">
  <img src="docs/screenshots/castle-fight.gif" width="49%" alt="Link fights three soldiers in Hyrule Castle, with equipment and map panels beside the playfield" />
  <img src="docs/screenshots/boss-armos.png" width="49%" alt="Link between six Armos Knights on the third floor" />
</p>

This repository contains the patch and our own player, but no game files. The installers download the original game from
PortMaster, verify it and patch it on your device. It is an unofficial fan project and not affiliated with Nintendo.

<p align="center"><sub>
Free, and it stays free. If you like it, a ★ on this repository helps other players find it.
</sub></p>

## Start playing

- **Browser:** [Play now](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/). The first
  launch downloads about 100 MiB. Phones get touch controls. Saves stay in that browser.
- **Android 7 or newer:** Install [doi-beyond-installer.apk](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest/download/doi-beyond-installer.apk)
  and open it once with internet access. After that it works offline.
- **ROCKNIX handhelds:** [Install it through PortMaster](#install).
- **Linux, Windows, macOS and Steam Deck:** Open the browser version and install it from the browser menu, or use
  [Beyond-Desktop-Launcher.zip](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest/download/Beyond-Desktop-Launcher.zip).
- **iPhone and iPad:** Open the browser version and choose **Add to Home Screen**.
- **Switch with homebrew:** [Prepare the SD card download](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?download=switch).

Windows has only been tested under Wine. macOS, Steam Deck, iPhone, iPad and Switch still need a test on real hardware.
The [platform guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/main/docs/PLATFORMS.md)
has the details.

## Install

For ROCKNIX handhelds with PortMaster, at least 4 GB of RAM, Wi-Fi and about 300 MiB of free space. Tested on the Retroid
Nova (4:3) and the Retroid Pocket Flip 2 (16:9).

1. Download the ZIP ending in **-Patch-Installer.zip** from the
   [latest release](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest).
2. Extract it and copy `Install Zelda Dungeons of Infinity and Beyond.sh` and `zeldadoi-beyond-installer/` into
   `/storage/roms/ports/`.
3. Refresh the game list and run **Install Zelda Dungeons of Infinity and Beyond** from Ports. The game opens when it is
   done.

**Updates:** Choose **Options > About > Updates** in the start menu. Your saves in `zeldadoi-beyond/savedata/` are kept. A
version from before 2.0.0 (`zeldadoi-43`) needs this installer once, which moves the game and its saves.

If an installation fails, the reason is in `zeldadoi-beyond-installer/install.log`.

## Controls

| Button | In the dungeon | In the inventory |
| --- | --- | --- |
| A | Talk, open, lift | Open an item's actions, confirm |
| B | Sword | Close |
| X | Use the equipped item | Equip the highlighted item |
| Y | Map | |
| ZR | Strafe | |
| L / R | | Change page |
| Start | Inventory | Close |
| Select | Pause | Close |
| Right-stick click | Show or hide Status | |
| Select + Start | Exit to Ports (ROCKNIX) | Exit to Ports (ROCKNIX) |

**Equip** puts an item on X, **Use** activates or consumes it at once, and **Actions** lists everything you can do with it.
Hold B after a swing to poke while you walk. With a level-three sword or better, hold it until the blade flashes and
release to spin. You can remap every action under **Options > Controls**, and the button hints follow.

**The game saves only at Save Tents.** Quitting anywhere else loses the progress since the last one.

## A look inside

<table>
<tr>
<td width="50%" valign="top"><img src="docs/screenshots/dungeon-map.png" alt="The map of a generated floor" /><br>
<b>A new dungeon every run.</b> Twelve floors lead from Hyrule Castle to Agahnim's Fortress, with bosses on floors 3, 7 and 11
and Agahnim at the end.</td>
<td width="50%" valign="top"><img src="docs/screenshots/village-pub.png" alt="Link among the slot machines in the village pub" /><br>
<b>A village halfway down.</b> Floor 6 has shops, a claw machine in the arcade and slot machines in the pub.</td>
</tr>
<tr>
<td width="50%" valign="top"><img src="docs/screenshots/adventure-setup.png" alt="New adventure with Link, the Wooden Shield bonus and the Second Quest preset" /><br>
<b>Nine heroes, three quests.</b> Pick a character and a bonus. Then play Hero's Path, Second Quest or Master Quest, or set all
twelve challenges yourself.</td>
<td width="50%" valign="top"><img src="docs/screenshots/inventory.png" alt="The Bags page of the inventory below the HUD" /><br>
<b>Bags for your loot.</b> Treasure, food and pendants have their own pages. Hearts and counters stay in view while you
browse.</td>
</tr>
</table>

## HD-2D view

<p align="center">
  <img src="docs/screenshots/hd2d-village.png" width="49%" alt="The village street with raised houses, trees and hedges that cast shadows, and a blurred far end" />
  <img src="docs/screenshots/hd2d-ruins.png" width="49%" alt="A room of the Ancient Ruins with raised walls, a sunken floor and Link standing upright" />
</p>

From version 2.3.0 on, the game can tilt the camera over raised rooms. Turn on **HD-2D view** under **Options > Display**. Houses, trees and furniture have height, Link, enemies and items stand upright, and all of them cast
shadows. Lights glow, and the near and far ends of a room blur. **HD-2D blur** sets how much, down to zero.

Only the picture changes, so you can switch at any time. The view needs a stronger device than the flat one and replaces the
CRT effect.

## What the patch changes

The original draws a 16:9 picture with panels on both sides, which leaves the dungeon less than half of a 4:3 screen. On
ROCKNIX, Beyond gives the dungeon that space and keeps its SNES shape. The panels sit beside it on 16:9 screens and open
with a click of the right stick on 4:3 screens. The browser and desktop versions always show the 16:9 layout.

<p align="center">
  <img src="docs/screenshots/village-original.png" width="49%" alt="The original 1.1.6 on a 4:3 screen, with black bars and side panels around a small playfield" />
  <img src="docs/screenshots/village-beyond.png" width="49%" alt="The same place in Beyond, with the playfield filling the 4:3 screen" />
</p>

| Screen | Playfield in the original | Playfield in Beyond |
| --- | --- | --- |
| 4:3, 1280×960 | 819×717 | 1280×960 |
| 16:9, 1920×1080 | 1229×1075 | 1440×1080 |

It also adds:

- **Content from the newer 1.2.x versions:** inventory bags, sword poke and spin, Topaz gems, adjustable challenges, the
  Wallmaster and both village minigames.
- **Menus for a controller:** one Options screen, a card with records for each player, and remapping that swaps buttons
  instead of losing one.
- **Assist:** infinite hearts and infinite rupees, saved per player.
- **Picture and feel:** the [HD-2D view](#hd-2d-view), a CRT effect, square pixels, integer scaling, and vibration for hits,
  blocks and big rewards.

Beyond builds on the 1.1.6 VM release and does not cover all of 1.2.1. The new prisoner, seasonal decorations and character
customization are missing. The [backport audit](docs/BACKPORTS.md) lists what is in, and the [changelog](CHANGELOG.md)
covers each release.

<sub>The Hyrule Castle, Armos, map, village and HD-2D pictures come from the Linux player with test saves, running v2.2.4, the
next version and the original 1.1.6. The New adventure and inventory pictures come from a Retroid Nova.</sub>

## Build from source

You need Linux x86-64 and Python 3.11 or newer. The build downloads the pinned PortMaster package and UndertaleModTool,
checks their hashes and compiles the patch. The handheld player needs Docker.

```sh
python3 -m unittest discover -v
python3 -m platforms.portmaster.build
python3 build.py --check-release --runtime-tests
```

[TESTING.md](docs/TESTING.md) covers device tests and releases. The [platform guide](docs/PLATFORMS.md) covers the other
systems. The player for all of them is in [engine/](engine/BEYOND.md), licensed under the GNU GPL, version 3 or later.

## Credits

[Justin Bohemier](https://justinbohemier.wixsite.com/portfolio/game-design) created Dungeons of Infinity. The
[PortMaster package](https://github.com/PortsMaster-MV/PortMaster-MV-New/tree/main/ports/zeldadoi) by t0b10, Shallow,
JanTrueno and Jeod supplies the game files. The game runs on our fork
of [gmRunner](https://github.com/KliffDesaix/gmrunner). Button glyphs are from Kenney's Input Prompts
([CC0](assets/buttons/LICENSE.txt)), and the CRT effect adapts Timothy Lottes' public-domain
[CRT-Lottes](src/shaders/README.md) shader.

The Legend of Zelda is a trademark of Nintendo.

<p align="center">
<a href="https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/">Play</a> &nbsp;·&nbsp;
<a href="https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest">Download</a> &nbsp;·&nbsp;
<a href="CHANGELOG.md">Changelog</a> &nbsp;·&nbsp;
<a href="https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues">Report a bug</a> &nbsp;·&nbsp;
<a href="docs/TESTING.md">For developers</a>
</p>
