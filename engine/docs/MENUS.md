# The pages

Every page from the first menu to the pause menu is drawn by our own scripts in `game/scripts/`, with the glass, light and letters of `NovaUI.gml`. The game's rules, its saves and the meaning of the buttons are not touched. Each script says in its head whose functions it has.

| Script | What it has |
| --- | --- |
| `NovaMenuUI` | What all pages share: places, headings, help, hints, questions, the light around what is chosen, one page fading into the next |
| `NovaMenuTouch` | Fits a page between the buttons of a touch screen |
| `NovaPageButton` | Which buttons a page has besides Confirm and Back, whatever the player has changed |
| `NovaTap` | A finger on a page or on a message, or a click: it chooses and takes what lies there, and a hint does what its button does |
| `NovaMainMenu`, `NovaPlayers`, `NovaSetup` | Home, players, new adventure |
| `NovaMenuLeave` | The way from the main menu into the game |
| `NovaOptions`, `NovaOptionPictures`, `NovaRemap` | The options, the pictures beside them, changing buttons |
| `NovaPad`, `NovaPadShapes`, `NovaPen` | The drawing of the keyboard and of the controller in the player's hands, the shapes of all controllers, lines of a pen |
| `NovaGlyphs`, `NovaButtons` | The pictures of its buttons, and whether they go by their letters or by their places: [Controllers](SYSTEM.md#controllers) |
| `NovaPause`, `NovaUpdates`, `NovaCredits` | As their names say |
| `NovaLost` | Opens the pause menu when the controller in the player's hands [goes](SYSTEM.md#controllers) |
| `NovaDevice` | The quiet lines at the foot of `Options > About`: [what this runs on and how fast](PLATFORMS.md#what-a-device-says) |
| `NovaStatistics` | The question before the first menu whether the game may send anonymous statistics, the same page behind `Options > Game > Statistics`, and the list of all that is sent. [What they say](../../docs/STATISTICS.md) |
| `NovaPace` | [The frame rate](PLATFORMS.md#the-frame-rate) in the corner of every picture, for who has switched it on in `Options > Display` |
| `NovaHDR` | Two rows of `Options > Display` for [displays with HDR](HDR.md#options), which only show where there is one |
| `NovaBench`, `NovaBenchScenes`, `NovaBenchPage` | [The benchmark](PLATFORMS.md#the-benchmark): a journey through the game that shows how fast it runs here, its places with what the hero does there, and the page with the result |
| `NovaMap`, `NovaMapSheet` | What the map knows, and the page: a sheet of parchment with the plan of the floor. The small map at the side is drawn by the same functions (`NovaSides`), and on a display so small that the pen is wider than a wall the page draws its rooms like that one (`NovaMapLeastPixels`) |
| `NovaParchment` | The one parchment of the game: a sheet of any size, worn, folded and each another one, and the ink for it. For all that is drawn or written on something |
| `NovaItems`, `NovaInventory` | The page of the items, and what it does: cells, bags, what can be done with a thing |
| `NovaSaved`, `NovaChess` | "Game saved" at the tent, or "Not saved" and why, the board of the game of chess, which `shd_NovaBoard` makes out of his picture |
| `NovaStage`, `NovaFigures` | The round stage with soft light and shade, and the nine heroes as small bodies |
| `NovaSaves`, `NovaPostcard` | What the menus know about a player, and the small picture of the place where they saved |

Both views show the same pages, except three that keep their classic drawing in the flat view: items (`NovaInventory_Draw`), map (`oMap/Draw_0`) and chess (`oChessBoard`).

## Rules

- **Units:** a page has 400 x 300, x from 0 to 400 and y from -38 to 262, whatever the window. `global.NovaScreen` says what can be seen beside it, there may only be the place behind. Nothing is written smaller than size 0.8 of `NovaUI_Text`: its capitals are 14 pixels high at 640 x 480.
- **Order:** the heading at the upper left, panels between y 12 and 218, the help in the lowest panel, the hints on their strip at the lower right, three at most and each with one word (`NovaHints`, [how they look](INTERFACE.md#rules)). A confirms and B goes back on every page, L and R turn pages.
- **The other buttons of a page**, the one for what is special there and the two that turn it, are those of the actions *Item*, *Previous bag* and *Next bag*. If the player has put one of these on a button that every page needs for something else, the first free one stands in for it: X, or L and R, or their keys. So a page asks `NovaPage_Pressed("item")` and never the action itself, and its hint is `NovaHint_Item` or `NovaPage_Binding`. Nothing of it is saved.
- **A finger or the mouse** does everything that the buttons do. `NovaMenu_Hints`, `NovaMenu_Tabs` and `NovaMenu_Dialog` hear a tap by themselves. Whoever draws a row says so right behind it: `NovaTap_Row(i, x, y, width, height)` for one that is taken at once, `NovaTap_Card` for one that is looked at first, `NovaTap_Setting` for a value between two arrows. They set `Focus` and press the button (`NovaTap_Press`), so the page itself knows nothing of fingers. What lies below a question or a message cannot be reached, and a page or a question that has just come hears nothing for a quarter of a second, because nobody means it with the second half of a double click. A tap on a message lets it go on, one on an answer gives it (`NovaTap_GoOn`, `NovaTap_Reply`), and after "The End" one anywhere is enough. What the flat view draws into the room itself (its box for messages, items, map, chess, "Game Over") asks `NovaTap_InRoom` in pixels of the room.
- **Where to:** a page asks `NovaWay()` once in each step and never the four directions themselves: `y` is another row, `x` changes what stands in it, and at most one of them is not 0. A thumb often touches two sides of a cross and a stick comes past one, so up and down win, a side waits for 4 steps or until it is let go, and after up or down the sides do nothing until everything has been let go. `NovaWay(true)` is for fields that lie beside and below each other: the direction pressed last wins there, after 3 steps. How it is told is in `library/page_way.h`, and `tests/library_page_way.cpp` has what thumbs do.
- **A tab of the options** shows ten rows at most (`NovaOptions_Most`), because more have no room at 640 x 480. A longer one moves along with what is chosen, and a small sign at its edge says that it goes on. The list of the buttons does the same, and its last three, which nobody can change, come with the row before them. `Display` can have eleven: on the title, with a display that can do everything.
- **Who is playing** (`global.UserIndex`) changes when somebody is chosen in the list, or with *Play*. *Edit* shows another player (`Edited`), and whoever gives that one a new name or deletes one stays who he was.
- **Speed:** a page takes buttons from its first step on. The old picture fades over it for 7 steps (`NovaMenu_KeepLast`), so nothing has to wait for a movement.
- **What is behind:** the picture of the place, or of the game, is blurred once when a page opens (`NovaUI_MakeBackdrop`). While an option is chosen that changes the picture, the game itself can be seen.
- **Pictures:** heroes, things, rooms and floors are the game's own sprites, colours and layouts, drawn with shaders of ours. Only `place-PLAYER-FLOOR.png` is kept beside the saves, 320 x 240, made when somebody saves and removed together with the run. Without it a small room in the colours of the floor stands there.
- **Every part fades by itself:** what a page draws is multiplied with `global.NovaUI.alpha`, which `NovaMenu_Appear` sets. Whoever draws with functions of GameMaker instead of `NovaUI` has to do that, too.
- **Parchment** is computed for every pixel by `shd_NovaParchment`, so a sheet is drawn once, into a surface: with all that lies on it, like the map, or alone, like a letter (`NovaParchment_DrawKept`). It takes on a little of the light of the area (`global.NovaParchmentLights`). Between `NovaParchment_BeginInk` and `_EndInk` everything is written in ink, and the buttons are dark discs.
- **The map** shows the game's own picture of a floor, 256 x 256: `shd_NovaPlan` sorts its colours into ground and walls of rooms where one has been and of rooms that one only knows, `shd_NovaInk` rounds these shapes, lets the lines tremble and washes the ground in the colour of the area (`global.NovaMapPaints`). It tells no more than the flat map: what one doesn't know is not on it. Signs lie on top and keep their pictures. Nothing stands beside the sheet: bosses, village, mines and tents are painted on the tabs of their floors.

`surface_set_target` keeps the matrix of the page. Whoever draws into a surface in the middle of a page sets the identity matrix first.

## A new page

```gml
NovaUI_BeginMenu();                  // over the first menu, NovaUI_BeginPage() over the game
NovaMenu_Fit();                      // makes room for touch buttons, always right after the Begin
NovaMenu_Appear("name");             // it comes softly, its light starts anew
NovaMenu_Heading(["Options", "Name"]);
var menu = NovaMenu_Layout();        // left, right, top, bottom, width, height of its panels
NovaUI_Panel(menu.left, menu.top, menu.width, 100);
NovaMenu_HelpPanel("What is chosen", "What it does, in up to two lines.");
NovaMenu_Hints([NovaHint_Select()]); // "Back" is always the last. A tap on one of them does the same as its button
NovaUI_End();
```

- `NovaMenu_Fit` needs the parts of the page that no touch button may lie on, unless these are the usual ones (`NovaMenuBoxes`). The page then becomes up to a sixth smaller and moves aside. STATUS goes away, because no page reads it. Where SELECT or START would lie on what a page shows, it says before `NovaMenu_Fit` which actions it reads (`NovaTouch_Need`, as the map and chess do). On long phones the hints stand at the upper right: `crowded` in `NovaMenu_Layout` says so, and `centred` whether there is room for something in the middle of the upper edge.
- The way out of the main menu ends in `NovaMenu_Leave(go)` for "Begin adventure" and "Continue". `NovaMenu_Dissolve(steps)` lets glass, letters and blur go away while the place goes on, `NovaMenu_Hero()` says who has been chosen.
- The notes of a new version come from the program as text with a few signs (see `NovaUpdate_ReadNotes`). A part of them has a fine line behind its heading, a thing in it has none. No page begins with an empty line or ends with a heading, and a point or a paragraph that has room on one page stays on one.

## Going through all of them

```
engine/tools/tour.py                      every walk with a gamepad through the pages. It ends with "0 mistakes"
engine/tools/tour.py players --pictures   one of them, with pictures and a sheet in BUILD/tour/players
engine/tools/tour.py evening --film       a film of it: from the items to a full bag, the map and the tent
engine/tools/tour.py way --film           another one: from the title into a new adventure, through its pages and back
engine/tools/tour.py --quality 0          in the flat view, --size 1920x1080 in another window
engine/tools/tour.py --touch 3            with fingers on the buttons of a long phone, --touch 2 --size 1280x720 is a short one
```

A walk presses buttons and says after each part where it has to be, in the words of `State` in `engine/tools/stage/Create_0.gml`. A new page gets a word there and a line in a walk. Between `<` and `>` lies what a film shows, and `[…]` is a command for the stage: there an underscore stands for a space and `|` for a new line. `FLAT` names the walks that are another one in the flat view, because the items have no window there that shows everything at once.

A walk also finds what nobody would press on purpose: `hurry` opens and closes pages faster than they fade, and presses two buttons at once.
