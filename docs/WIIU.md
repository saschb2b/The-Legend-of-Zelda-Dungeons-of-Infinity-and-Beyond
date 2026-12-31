# Wii U with Aroma

The Wii U download is experimental. Look for `Dungeons-of-Infinity-and-Beyond-WiiU.zip` in the [release files](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases). If it is absent, that release has no verified Wii U download yet.

## Install on your SD card

1. Use a Wii U that already runs Aroma with [Homebrew on Menu](https://github.com/wiiu-env/homebrew_on_menu_plugin#usage). Extract the download to the root of your SD card. Its folders go inside the existing `wiiu` folder.
2. Open `SD:/wiiu/apps/dungeons-of-infinity-and-beyond/`. You should see `beyond.wuhb`, `README.txt` and `LICENSE.txt`.
3. Put your copy of the original game beside `beyond.wuhb`. Use the **unopened** `zeldadoi.zip` from PortMaster dated 3 December 2024 or 12 December 2026. A copy of `zeldadoi.port` from an existing installation works too. Leave at least 110 MB free after copying the ZIP.
4. Insert the card and choose **Dungeons of Infinity and Beyond** on the Wii U Menu. The first launch checks the ZIP, unpacks the game into `zeldadoi.port` and keeps your ZIP. Subsequent launches use the installed file.

The app never downloads the original. If the first page says a file is missing or damaged, check the exact name and folder on the card. Quit before removing the card. A button on that page looks for the file again.

## Play and keep your saves

Use the GamePad buttons. The flat view shares one picture between the GamePad and TV. The touch screen is for menus. This version works offline. To update it, quit from the game menu and extract the newer download onto the card. Keep `zeldadoi.port` and back up the entire `savedata` folder next to it.

## What has been checked

The package check reads the Wii U executable inside the WUHB, its menu name, icon, version and SD layout. Tests under PowerPC emulation cover little-endian files, archives, saved values, sprite sheets and the audio mixer. A computer test uses a small archive to check the first page and both retries after a missing or damaged file. Another uses SDL's virtual controller and silent audio driver to check all 16 buttons, both sticks, menu touches, audio pause and resume, and the quit event.

A console run is still needed to check launch from Aroma, memory use in play, reading the text on the GamePad, TV output, buttons, touch, sound, saving and reloading, HOME, resume and exit.
