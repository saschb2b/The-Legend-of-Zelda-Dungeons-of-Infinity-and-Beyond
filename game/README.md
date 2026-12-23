# The game

What makes the game apart from its engine: the author's scripts, our changes to them, and what we add in pictures, sounds and rooms. Everything else comes from the original game, which the player's device downloads from PortMaster.

| Path | What it is |
| --- | --- |
| `scripts/NAME.gml` | Functions, enums and macros |
| `objects/OBJECT/EVENT.gml` | What an object does in an event. The names of events are GameMaker's: `Create_0`, `Step_0` (step), `Step_1` (begin step), `Step_2` (end step), `Alarm_N`, `Draw_0`, `Draw_64` (GUI), `Other_N`, `Collision_OBJECT`, `Destroy_0`, `CleanUp_0` |
| `additions.txt`, `pictures/`, `sounds/`, `shaders/`, `touch/` | What the original lacks, see [the format](../engine/docs/ADDITIONS.md) |
| `setup/` | The first page, while the original is loading: `scene.png` lies behind it, `title.png` is the name in letters of the font [Cinzel](setup/LICENSE.txt), `letters.png` has the characters from space to ~ of the font [Silkscreen](setup/LICENSE.txt), 16 in a row, 8 x 9 pixels each |
| `buttons/` | Kenney's button glyphs |

## Where it comes from

Justin Bohemier wrote Dungeons of Infinity. He released its source, version 1.2.1, and allowed this project to use it. The first commit of `scripts/` and `objects/` is his text without changes other than line ends and spaces at the end of lines. The history shows every change since then.

His project also contains the libraries Input by Juju Adams and Alynne Keith and XZip. They are not copied here. `StructCopy` in `scripts/__Struct.gml` is by Juju Adams, `explode` in `scripts/__Chess.gml` from gmlscripts.com.

The [community project](https://github.com/zdoi-devs/dungeons-of-infinity) continues the game in GameMaker. It keeps the author's names for scripts, objects and events, and so do we, so that corrections can be compared and shared.
