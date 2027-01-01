# The game

What makes the game apart from its engine: the author's scripts, our changes to them, and what we add in pictures, sounds and rooms. Everything else comes from the original game, which the player's device downloads from PortMaster.

| Path | What it is |
| --- | --- |
| [base/](base/README.md) | The original rooms, objects and measurements in order. The compiled game uses these tables. See [where its pictures and sounds come from](../engine/docs/ADDITIONS.md#where-the-pictures-and-sounds-come-from) |
| `scripts/NAME.gml` | Functions, enums and macros |
| `objects/OBJECT/EVENT.gml` | What an object does in an event. The names of events are GameMaker's: `Create_0`, `Step_0` (step), `Step_1` (begin step), `Step_2` (end step), `Alarm_N`, `Draw_0`, `Draw_64` (GUI), `Other_N`, `Collision_OBJECT`, `Destroy_0`, `CleanUp_0` |
| `rooms/ROOM/Create.gml` | What happens when the room opens |
| `libraries/input/` | [Input 7.0.1 and the game’s settings](libraries/input/README.md) |
| `text/` | [Every word that a player reads](../engine/docs/TEXT.md): English in `en/`, each other language in one file, with a page about how it sounds |
| `additions.txt`, `pictures/`, `sounds/`, `shaders/` | What the original lacks, see [the format](../engine/docs/ADDITIONS.md) |
| `setup/` | The first page, while the original is loading: `scene.png` lies behind it, the place of the title without its rain, `title.png` is our logo, whose letters are those of the font [Cinzel](setup/LICENSE.txt). `engine/tools/title_pictures.py` makes both. `letters.png` has the characters from space to ~ of the font [Silkscreen](setup/LICENSE.txt), 16 in a row, 8 x 9 pixels each |
| `models/` | [Chests, presents, tables, a stool and shop signs to edit in Blender](../docs/MODELS.md). Beasts, masks and statues, carved by `engine/tools/models/` with Blender after the game's drawings, see "Carved" in [VIEW.md](../engine/docs/VIEW.md) |
| `buttons/` | Kenney's button glyphs, with their checksums in `manifest.json` |
| `touch/controls.png`, `touch/letters.txt` | The buttons for touch screens, drawn by `tools/touch_picture.py` with these glyphs, and the letters for the words on them |
| `pictures/sNovaLogo.png`, `sNovaPlace_Far.png` | Our logo, and what the castle far behind the title is built of, painted by `engine/tools/place_far.py` in the colours of the game's tiles. All else that one sees there is the game's first floor |
| `pictures/sNovaWritten.png`, `sNovaMark.png` | The board of wood and the slab of stone from which signs and gravestones are read, and what stands below the last line on them and on parchment, painted by `engine/tools/written_pictures.py` |
| `pictures/sNovaRain*.png`, `sounds/Sound_NovaRain*.ogg` | [The forest storm](../engine/tools/forest_rain.py). The classic view uses the drops and splashes. Both views play four six-second stereo loops together. In HD-2D their levels follow the weather and the listener. Run `python3 tools/beyond.py run python3 engine/tools/forest_rain.py` to remake them with Pillow and FFmpeg. Add `--solos build/rain` to hear the trees, leaves, grass and ground separately without changing the game files. |
| Other `pictures/sNova….png` | The hearts and other small things of the interface over the HD-2D view, made by `engine/tools/interface.py` |
| `pictures/sFont_….png`, `sNovaLetters.png`, `sNovaSerif.png`, `sNovaSans.png`, `letters.txt` | [The letters](../engine/docs/TEXT.md#letters): those of the original with what other languages need, the font [Cinzel](setup/LICENSE.txt) of our headings, and [Alegreya Sans](setup/LICENSE.txt) for what stands over the world. `engine/tools/letters.py` makes them |

## Where it comes from

Justin Bohemier wrote Dungeons of Infinity. He released its source, version 1.2.1, and allowed this project to use it. The first commit of `scripts/` and `objects/` is his text without changes other than line ends and spaces at the end of lines. The history shows every change since then.

The two rooms’ creation scripts come from the same project. Input comes from its own release. `StructCopy` in `scripts/__Struct.gml` is by Juju Adams, `explode` in `scripts/__Chess.gml` from gmlscripts.com.

`shaders/shd_NovaCRT.fsh` is Timothy Lottes' CRT shader, which is in the public domain, from [libretro's collection](https://github.com/libretro/glsl-shaders/blob/e808ca09c699db7a843154cf7dc4dfd766d18a8a/crt/shaders/crt-lottes.glsl) (SHA-256 `699a947fc2744eb7e2dc4adb2c08a8b74e31685baa77cbc1face9593106b57ef`). Its filters and its halo are as he wrote them. Ours are how it gets the 256 x 224 pixels of the game, the flat glass, and the numbers: stripes of 0.8 and 1.4, sharpness -3 across, a halo of 0.08, and a beam of -6 that gets wider, but not darker, where a pixel of the game is less than three high.

Link walks and turns as in *A Link to the Past* (`objects/oLink/Step_0.gml`, `Facing_Check` in `scripts/__Link.gml`). The numbers and the order of directions are those of its code, as [snesrev/zelda3](https://github.com/snesrev/zelda3/tree/fbbb3f967a51fafe642e6140d0753979e73b4090) has reconstructed it: [his steps](https://github.com/snesrev/zelda3/blob/fbbb3f967a51fafe642e6140d0753979e73b4090/src/player.c#L5656-L5745) and [where he looks](https://github.com/snesrev/zelda3/blob/fbbb3f967a51fafe642e6140d0753979e73b4090/src/player.c#L5932-L5967). How long his sword charges is the author's own number, and the same 48 steps.

The [community project](https://github.com/zdoi-devs/dungeons-of-infinity) continues the game in GameMaker. It keeps the author's names for scripts, objects and events, and so do we, so that corrections can be compared and shared.
