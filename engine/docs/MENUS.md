# The pages

Every page from the first menu to the pause menu is drawn by our own scripts in `game/scripts/`, with the glass, light and letters of `NovaUI.gml`. The game's rules, its saves and the meaning of the buttons are not touched. Each script says in its head whose functions it has.

| Script | What it has |
| --- | --- |
| `NovaMenuUI` | What all pages share: places, headings, help, hints, questions, the light around what is chosen, one page fading into the next |
| `NovaMainMenu`, `NovaPlayers`, `NovaSetup` | Home, players, new adventure |
| `NovaOptions`, `NovaOptionPictures`, `NovaRemap`, `NovaPad` | The options, the pictures beside them, changing buttons, the drawing of the pad and the keyboard |
| `NovaPause`, `NovaUpdates`, `NovaCredits`, `NovaMap` | As their names say. The flat view keeps its own map (`oMap/Draw_0`) and inventory |
| `NovaStage`, `NovaFigures` | The round stage with soft light and shade, and the nine heroes as small bodies |
| `NovaSaves`, `NovaPostcard` | What the menus know about a player, and the small picture of the place where they saved |

## Rules

- **Units:** a page has 400 x 300, x from 0 to 400 and y from -38 to 262, whatever the window. `global.NovaScreen` says what can be seen beside it, there may only be the place behind. Nothing is written smaller than size 0.8 of `NovaUI_Text`: its capitals are 14 pixels high at 640 x 480.
- **Order:** the heading at the upper left, panels between y 12 and 218, the help in the lowest panel, the hints at the lower right. A confirms and B goes back on every page, L and R turn pages.
- **Speed:** a page takes buttons from its first step on. The old picture fades over it for 7 steps (`NovaMenu_KeepLast`), so nothing has to wait for a movement.
- **What is behind:** the picture of the place, or of the game, is blurred once when a page opens (`NovaUI_MakeBackdrop`). While an option is chosen that changes the picture, the game itself can be seen.
- **Pictures:** heroes, things, rooms and floors are the game's own sprites, colours and layouts, drawn with shaders of ours. Only `place-PLAYER-FLOOR.png` is kept beside the saves, 320 x 240, made when somebody saves and removed together with the run. Without it a small room in the colours of the floor stands there.

`surface_set_target` keeps the matrix of the page. Whoever draws into a surface in the middle of a page sets the identity matrix first.

## Going through all of them

```
engine/tools/tour.py                      every walk with a gamepad through the pages. It ends with "0 mistakes"
engine/tools/tour.py players --pictures   one of them, with pictures and a sheet in BUILD/tour/players
engine/tools/tour.py --quality 0          in the flat view, --size 1920x1080 in another window
```

A walk presses buttons and says after each part where it has to be, in the words of `State` in `engine/tools/stage/Create_0.gml`. A new page gets a word there and a line in a walk.
