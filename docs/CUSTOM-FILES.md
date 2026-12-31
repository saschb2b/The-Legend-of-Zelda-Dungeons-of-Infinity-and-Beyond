# Your music and outfits

On a computer, start the game and choose **Options > Game > Custom files > Open folder**. On a handheld, start the game once, then look for `Custom` beside [the folder called `savedata`](PLATFORMS.md#where-your-saves-lie). Leave the game files and your saves where they are.

```text
Custom/
  Music/
    Castle/
      Lanterns.ogg
    Everywhere/
      Through the woods.wav
  Characters/
    Juniper.png
    Monkey/
      Coat.png
```

Choose **Reload files** on the same page or start the game again. The page shows how many songs and outfits it found. You can turn either collection off, or take files out and reload. The folders have the same names in every language. Phones and the browser do not read them yet.

## Give a place its own song

Drop a song into the folder for that place. Its name is up to you. One song loops. With several, each visit takes the next one in filename order. Two places that usually play the same tune can now sound different.

| Under `Custom/Music` | Where it plays |
| --- | --- |
| `Forest`, `Castle`, `Basement`, `Prison`, `Catacombs`, `Sewers` | Outside the castle and on the way down |
| `Cave`, `Village`, `Shop`, `Pub`, `Arcade` | In and around the village |
| `SandLair`, `Ruins`, `WaterTemple`, `Mines`, `MountainLair`, `Fortress` | Further along the way |
| `Fairy`, `GemPond`, `WishRoom` | Special rooms |
| `Everywhere` | Any of the places above that has no playable song of its own |
| `Boss`, `LastHall`, `LastBoss` | Only these folders can change the music here |

When no song plays, the game uses its own music. Fanfares, short cues and the credits keep theirs. You can change **My music** under **Audio** too when the game finds songs. It takes effect the next time a song starts.

Use Ogg Vorbis or 16-bit PCM WAV, mono or stereo, up to 16 MiB per file. Ogg is the smaller choice for long tracks. To play an introduction just once, set the Vorbis tags `LOOPSTART` and `LOOPLENGTH` in samples per channel. Otherwise the song repeats from the beginning.

## Give a hero a new look

Use a **128 × 448 pixel** PNG in the game's character sheet layout with a transparent background. A single portrait won't have the poses needed for walking, swimming and fighting.

- **Add a choice** by putting `Juniper.png` in `Custom/Characters`. Look for Juniper after the usual heroes when starting a new adventure. You can add up to 32 outfits. They use the first hero's moves and save number. Removing a picture leaves the adventure playable.
- **Dress a particular hero** by putting a sheet inside the folder with that hero's name. In the example above, Monkey wears the coat. When several sheets fit, the first usable one in filename order wins.
- **Add an optional palette** with a 4 × 15 pixel PNG. For Juniper use `Characters/Pal/Juniper.png`. For Monkey use `Characters/Monkey/Pal/Coat.png`. Each PNG can be up to 1 MiB.

| Hero folder | Old number | Hero folder | Old number | Hero folder | Old number |
| --- | --- | --- | --- | --- | --- |
| `Link` | 1 | `Girl` | 2 | `Monkey` | 3 |
| `Frog` | 4 | `Fox` | 5 | `Penguin` | 6 |
| `Rabbit` | 7 | `Wolf` | 8 | `Mouse` | 9 |

Already have a numbered pack? You can put its numbered folders in `Custom/Characters`. The game also reads old packs in `data/Characters` beside or inside `savedata`. Named folders take priority. There is no need to change the installed game.

## Playing together

Everyone hears their own music. On one screen each guest can pick from the heroes and outfits available in New adventure.

On separate devices the first choice on the [guest card](PLATFORMS.md#with-friends) keeps your usual look. Picking a built-in hero changes what you wear for this visit. It leaves the sharing choice below in effect.

When playing on separate devices, everyone can see built-in heroes. **Online outfits** starts off. To see custom pictures your friends share, turn it on in **Options > Game > Custom files** before inviting or joining. The host needs to turn it on too.

Leave **My online look** on **None** to send nothing. To show an outfit, choose it here and check the preview. The host passes the chosen picture and its optional palette to friends who opted in, including anyone joining later. Only share pictures you are happy for them to keep. The game holds received outfits in memory for the visit. Your filenames, music and other looks stay on your device.

While an outfit is on its way, or if it cannot be shown, you see the usual hero. Turning off Online outfits clears your choice.

## If something is missing

Check the folder, the file type and the size, then choose **Reload files**. Use regular files, not shortcuts or links. Reload checks the pictures and the beginning of each song. A song that fails to play is skipped when the game reaches it. Look for `Skipped Custom/` in the local game log.
