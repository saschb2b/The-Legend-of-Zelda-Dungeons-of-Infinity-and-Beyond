# Trials for your own devices

Version 0.2.0 of the new engine: its state 32e2a1ba, with one line of a522628f in `engine/view/hd_view.cpp`. It is there to see how fast and how right it is on real devices. A trial has its own name, its own folder and its own saves. The game that you have installed stays as it is, and both can be there at once.

Every trial loads the original game from PortMaster by itself at its first start (46 MB, in the browser 77 MB). After that it needs no network.

A newer trial goes over the old one in the same way, and its saves stay. The page `Updates` shows the published versions, which do not fit into a trial.

**Always leave the game through its menus**: SELECT or Escape, then `Quit to desktop`, or `Quit game` in the main menu. Only then the log says what took how long.

`Quit to desktop` ends the adventure, too. One that shall go on later is left at a Save Tent, before floor 4, 6, 8, 10 or 12: *Save*, *Yes*, `Quit to desktop`.

## New since 0.1.0, the trials of this morning

- Rooms have windows, and their light lies on the floor.
- Furniture, doors, chests and statues are solid and cast shadows. Dungeons have walls of real stones.
- Spikes and blades in the floor are easy to see.
- The village on floor 6 has a large arcade, in the house with the green roof beside the pub.
- A phone can be held upright and turned in the middle of a game. Two crashes are gone: in rooms with sunlight, and on Android after a new wallpaper.

## Straight into the village

`Village.zip` has an adventure that stands right before the village. Close the trial and unpack the file into its folder, `beyond-trial` or `Beyond Trial`: `savedata/Users` takes the place of the adventures that this trial has. Then `Continue`, through the arch at the top and always on: a dark cave with pits, a waterfall, and out on the right. In the village through the gate, over the bridge, at the crossing to the right and past the pub: there is the arcade, after a walk of one or two minutes. For the next visit unpack the file again.

On an Android phone at a USB cable, after `unzip Village.zip`:

```sh
adb push savedata/Users /data/local/tmp/
adb shell "run-as io.github.saschb2b.beyond.trial sh -c 'mkdir -p files/Saves/NovaAdventureStep; cp /data/local/tmp/Users files/Saves/NovaAdventureStep/'"
```

The browser has no such way.

## Android phone or tablet

1. Bring `Beyond-Trial.apk` to the phone and open it there, or `adb install -r Beyond-Trial.apk`. Android asks whether this app may install others. Play Protect does not know the trial: *More details > Install anyway*.
2. Open **Beyond Trial**, the red sign. It loads, then the title begins.
3. Play, across and upright. The picture goes along with your hand, also if the phone is set to keep its rotation. Leave the game through its menu.
4. Open **Beyond Trial log**, the second new sign, and send the text to yourself with an app of your choice.

## Handheld with PortMaster: Retroid Nova, Retroid Pocket Flip 2

1. Unpack `Beyond-Trial-Handheld.zip` into the folder `ports`, on ROCKNIX `/storage/roms/ports/`. There are then `Beyond Trial.sh` and `beyond-trial/`. With SSH:
   `scp Beyond-Trial-Handheld.zip root@DEVICE:/storage/roms/ports/`, then `ssh root@DEVICE "cd /storage/roms/ports && unzip -o Beyond-Trial-Handheld.zip && rm Beyond-Trial-Handheld.zip"`
2. Refresh the game list and start **Beyond Trial** from Ports.
3. Play, and leave the game through its menu.
4. Fetch `log.txt` and `log-before.txt` from `ports/beyond-trial/`. If the trial does not start, it says why there.

To go on with an adventure of the installed game, copy what is in `zeldadoi-beyond/savedata/` into `beyond-trial/savedata/` before you start. The trial only changes this copy.

## Windows

1. Unpack `Beyond-Trial-Windows.zip` anywhere and open `Beyond Trial\Beyond Trial.exe`. Windows does not know the trial: *More info > Run anyway*.
2. Play. Everything stays in this folder, `log.txt` and `log-before.txt` too.
3. For the times of each part, start it from a command prompt in this folder: `"Beyond Trial.exe" --time`

## Linux and Steam Deck

1. Unpack `Beyond-Trial-Linux.zip` anywhere and open `Beyond Trial/Beyond Trial`.
2. Play. Everything stays in this folder, `log.txt` and `log-before.txt` too.
3. For the times of each part, start it from a terminal in this folder: `./"Beyond Trial" --time`

## Browser

1. On the PC with this repository: `python3 platforms/serve.py`. It says two addresses, one for this PC and one for phones in the same network.
2. Open the second one on the phone. The browser does not know the certificate and warns once: *Advanced > Proceed*. If nothing answers, the firewall of the PC has to let port 8001 through.
3. **Start game**, play, and leave the game through its menu.
4. The page then shows how fast it was. Take a picture of it.

Without a network between the two, an Android phone at a USB cable works too: `adb reverse tcp:8000 tcp:8000`, then open `http://localhost:8000` on the phone.

## What to look at

| | |
| --- | --- |
| The start | How long from the tap to the title, the first time without the download and every later time? The picture may stand still when the first adventure begins, because the device prepares the view: for how long, and is it gone the next time? |
| Doors | Does the picture stand still when you go into the next room or into a house? For how long, and only the first time? |
| Speed | Is it smooth in the rain right at the beginning, in a fight with several enemies, with bombs and fire, in the village after the fifth floor? Does it get slower when the device is warm? |
| Picture | Does something flicker, is something black, missing or too dark? Is the text large enough, does a notch or a round corner cover something? |
| Sound | Is it there, does it crackle, is it late? Does it come back after a call or after the home button? |
| Buttons | Is each one where it should be, A and B above all? Does the device shake? On a phone, across and upright: do the buttons lie well, does a controller take their place? |
| Coming back | Home button, screen off, turning the phone, closing and opening the lid: does it go on where it was? |

`Options > Display` has the qualities of the view. Left alone, the trial chooses one by itself, and its log says which. A slow place is worth a try with a lower one.

## What to send back

`log.txt`, and `log-before.txt`, which is the log of the start before. On a phone **Beyond Trial log** hands over what is needed of both, and `Copy` in `Options > About` does so everywhere but on handhelds. They have the version, the device with its graphics chip and display, how fast each place was, which quality the view had and when it changed. If there is no log, take a photo of `Options > About`.

A sentence for each point above that is not as it should be, best with a picture or a short film. If the trial ended in the middle of the game, say whether it did so by itself or you ended it from outside, with two buttons of the handheld for example. The logs do not tell one from the other.
