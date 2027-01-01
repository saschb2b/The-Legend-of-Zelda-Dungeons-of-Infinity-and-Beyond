# Streaming

## Privacy and sound

These two choices work on any device, with or without OBS. Both start off. Each stays on this device for every player.

- **Options > Game > Stream privacy** replaces names with player numbers, including on the profile list, save cards and co-op questions. It hides device details, custom outfit filenames and the four pictures of a private invitation, even on Pause. Friends still receive your chosen name. Your profiles stay as they were.
- **Options > Audio > Mute music** silences the soundtrack, custom songs and musical fanfares, including the one for finding an item. You still hear ordinary pickups, combat and menu sounds. Turning it off brings back the volumes you chose. This setting makes no promise about rights to a broadcast.

**Sharing a private invitation.** On the invitation page, use **Copy code** to put the four picture names on the clipboard. Paste them into a private message. Keep that message and your clipboard history out of the stream. When joining, or on a device without a clipboard, take the game off stream before holding the button shown to reveal the pictures. Release it to hide them again.

## Set up the OBS overlay

On a desktop computer, open **Options > Game**, turn on **OBS overlay** and choose **Open OBS folder**. You can do this from Pause too. The game makes the files in `Custom/OBS` beside your saves. The switch starts off.

### Add the whole panel

1. In OBS, add a [Browser source](https://obsproject.com/kb/browser-source). Tick **Local file** and choose `overlay.html` in the folder you opened. Leave `run.js` beside it.
2. Set **Width** to **480** and **Height** to **810**. Start or continue an adventure to see the panel. It is clear at the title.
3. On a 1920 × 1080 canvas, a 4∶3 game picture takes up 1440 × 1080. Put the panel on either side. The 480 × 270 space below it fits a camera. Without a camera, set the source height to **1080**.

The game picture stays the same. To show the clock below the hearts, turn on **Options > Display > Run timer** separately.

### Choose just a few lines

For each line, add a [Text source](https://obsproject.com/kb/text-sources) in OBS, tick **Read from file** and choose the matching file. OBS controls its letters, colour and position.

| File | What viewers see |
| --- | --- |
| `floor.txt` | Current floor number, once in the dungeon |
| `location.txt` | Name of the current area |
| `path.txt` | Chosen path, or Custom |
| `challenges.txt` | Active challenges, one per line |
| `attempt.txt` | Adventure number this session |
| `deepest.txt` | Deepest floor reached this session |
| `bosses.txt` | Bosses defeated in this adventure |
| `best.txt` | Best clear time, if the player has one. Hidden on Explorer’s Path and for guests |

A new adventure counts once. Continuing or retrying a room keeps the count. If you start with Continue or turn the overlay on partway through, that adventure counts as the first. Returning to the title clears the panel and lines. Switching off also resets the counts. They start over when you launch the game again.

Only these eight fields go to the overlay. It leaves out names, invites and unexplored rooms. It works locally, without an account or a server. It does not hide anything in your game capture. If you use desktop capture, set up the folder before going live. Keep your own files elsewhere as the game replaces these files.
