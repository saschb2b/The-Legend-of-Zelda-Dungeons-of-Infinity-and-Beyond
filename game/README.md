# The game

What makes the game apart from its engine: the author's scripts, our changes to them, and what we add in pictures, sounds and rooms. Everything else comes from the original game, which the player's device downloads from PortMaster.

| Path | What it is |
| --- | --- |
| `scripts/NAME.gml` | Functions, enums and macros |
| `objects/OBJECT/EVENT.gml` | What an object does in an event. The names of events are GameMaker's: `Create_0`, `Step_0` (step), `Step_1` (begin step), `Step_2` (end step), `Alarm_N`, `Draw_0`, `Draw_64` (GUI), `Other_N`, `Collision_OBJECT`, `Destroy_0`, `CleanUp_0` |
| `additions.txt`, `pictures/`, `sounds/`, `shaders/`, `touch/` | What the original lacks, see [the format](../engine/docs/ADDITIONS.md) |
| `setup/` | The first page, while the original is loading: `scene.png` lies behind it, the place of the title with the middle of the gate at 77 % of its width, `title.png` is our logo, whose letters are those of the font [Cinzel](setup/LICENSE.txt). `engine/tools/title_pictures.py` makes both. `letters.png` has the characters from space to ~ of the font [Silkscreen](setup/LICENSE.txt), 16 in a row, 8 x 9 pixels each |
| `buttons/` | Kenney's button glyphs |
| `pictures/sNovaLogo.png`, `sNovaPlace.png`, `sNovaPlace_Sky.png`, `sNovaLantern.png` | Our logo, and what the title's place is built of, painted by `engine/tools/place_pictures.py` in the colours of the game's tiles, but with three pixels for one of the game's. The lantern is carried by the hero, so it has pixels as large as his |
| `pictures/sNovaWritten.png`, `sNovaMark.png` | The board of wood, the slab of stone and the parchment from which signs, gravestones and letters are read, and what stands below their last line, painted by `engine/tools/written_pictures.py` |
| Other `pictures/sNova….png` | The letters and hearts of the interface over the HD-2D view, made by `engine/tools/interface.py`. The headings are in the font [Cinzel](setup/LICENSE.txt) |

## Where it comes from

Justin Bohemier wrote Dungeons of Infinity. He released its source, version 1.2.1, and allowed this project to use it. The first commit of `scripts/` and `objects/` is his text without changes other than line ends and spaces at the end of lines. The history shows every change since then.

His project also contains the libraries Input by Juju Adams and Alynne Keith and XZip. They are not copied here. `StructCopy` in `scripts/__Struct.gml` is by Juju Adams, `explode` in `scripts/__Chess.gml` from gmlscripts.com.

The [community project](https://github.com/zdoi-devs/dungeons-of-infinity) continues the game in GameMaker. It keeps the author's names for scripts, objects and events, and so do we, so that corrections can be compared and shared.
