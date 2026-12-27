# The pages

Every page from the first menu to the pause menu is drawn by our own scripts in `game/scripts/`, with the glass, light and letters of `NovaUI.gml`. The game's rules, its saves and the meaning of the buttons are not touched. Each script says in its head whose functions it has.

| Script | What it has |
| --- | --- |
| `NovaMenuUI` | What all pages share: places, headings, help, hints, questions, the light around what is chosen, one page fading into the next |
| `NovaMenuTouch` | Fits a page between the buttons of a touch screen |
| `NovaMenuHigh` | Lets a page be higher in a high window |
| `NovaPageButton` | Which buttons a page has besides Confirm and Back, whatever the player has changed |
| `NovaKeys` | The two keys of an action, which of them a sign names, what somebody types, and what becomes of saved keys |
| `NovaTap` | A finger on a page or on a message, or a click: it chooses and takes what lies there, and a hint does what its button does |
| `NovaPress` | An answer, a button or a hint under a finger: it looks pressed, and it counts when the finger leaves on it. How large it has to be for that |
| `NovaList` | A list that may be longer than its room: it glides, a finger or the mouse pulls it, the wheel turns it |
| `NovaMainMenu`, `NovaPlayers`, `NovaSetup` | Home, players, new adventure. Each player's last setup is kept as plain numbers under `[Setup]` in `nova-menu.ini`, the day of the last game under `[LastPlayed]` |
| `NovaHome` | Where the parts of the first page stand in a window of any shape |
| `NovaMenuLeave` | The way from the main menu into the game |
| `NovaFirst` | [The very first start](#the-very-first-start), which has no menu |
| `NovaOptions`, `NovaOptionPictures`, `NovaRemap` | The options, the pictures beside them, changing buttons |
| `NovaPad`, `NovaPadShapes`, `NovaPadGlass`, `NovaPen` | The drawing of the keyboard and of the controller in the player's hands, the shapes of all controllers, the touch screen with its buttons where they really lie, lines of a pen |
| `NovaGlyphs`, `NovaButtons` | The pictures of its buttons, and whether they go by their letters or by their places: [Controllers](SYSTEM.md#controllers) |
| `NovaPause`, `NovaUpdates`, `NovaCredits` | As their names say |
| `NovaLost` | Opens the pause menu when the controller in the player's hands [goes](SYSTEM.md#controllers) |
| `NovaDevice` | The quiet lines at the foot of `Options > About`: [what this runs on and how fast](PLATFORMS.md#what-a-device-says) |
| `NovaStatistics` | The question before the main menu is seen for the first time whether the game may send anonymous statistics, the same page behind `Options > Game > Statistics`, and the list of all that is sent. [What they say](../../docs/STATISTICS.md) |
| `NovaPace` | [The frame rate](PLATFORMS.md#the-frame-rate) in the corner of every picture, for who has switched it on in `Options > Display` |
| `NovaSmooth` | The row *Smooth motion* of `Options > Display`: more pictures [between two steps](SYSTEM.md#pictures-between-two-steps), which only shows where the display is faster than the game |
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

- **Units:** a page has 400 x 300, x from 0 to 400 and y from -38 to 262, whatever the window. `global.NovaScreen` says what can be seen beside it, there may only be the place behind. Only the first page goes further (`NovaHome_Layout`), because nothing holds it together but the place: in a window higher than 4:3 the name goes up and gets larger, the hints and the version go down to the lower edge, and the rows stand in the middle between. In a wider one all of it stays where it is in 16:9. On an upright phone the free height ends above the buttons, and a camera or a bar of the system covers nothing (`NovaWindow_Edges`). Where the buttons lie over the page it gets smaller between them, but the place behind it does not: the card stays below the hero, the hints go below the card, and the rows end where the D-pad begins. On an upright phone there is no room for the card below him. It lies above him there, and the place goes up until the light in the gate stands over the card. `tests/main_menu.py` asks for all of that in some fifty windows. Nothing is written smaller than size 0.8 of `NovaUI_Text`: its capitals are 14 pixels high at 640 x 480.
- **Order:** the heading at the upper left, on the left edge of what stands below it, panels between y 12 and 218 and as wide as the page (`left` and `width` of `NovaMenu_Layout`), so that no heading moves from one page to the next, the help in the lowest panel, the hints on their strip at the lower right, three at most and each with one word (`NovaHints`, [how they look](INTERFACE.md#rules)). A confirms and B goes back on every page, L and R turn pages.
- **In a high window**, a square one, 8:9 or a phone that is held upright, a page keeps its 400 units from left to right and its size. What gets better with more height asks for that with `NovaMenu_Grow(most)`, right after its `NovaMenu_Fit`: the pause menu, the options and the list of buttons get up to 60 units and show more of their rows, the map 150, so that its rooms have all of the sheet and its name and signs stand above and below them, the bag 150 where there are as many, with larger things, and chess 150 from 70 on, with a larger board and Link's opponent below it. Until the End of the page `global.NovaUI.more` says how many it got, and `NovaMenu_Layout` and `NovaMenu_Bottom` count them in. Whatever has room for all it says stays a card in the middle. Up to 4:3 there is no more, so nothing changes there.
- **The other buttons of a page**, the one for what is special there and the two that turn it, are those of the actions *Item*, *Previous bag* and *Next bag*. If the player has put one of these on a button that every page needs for something else, the first free one stands in for it: X, or L and R, or their keys. So a page asks `NovaPage_Pressed("item")` and never the action itself, and its hint is `NovaHint_Item` or `NovaPage_Binding`. Nothing of it is saved.
- **On a keyboard** W, A, S, D walk, and J, K, L, Q, E are what B, A, X, L, R are on a controller. Besides them every key of the original goes on working, so most actions have two (`__input_config_verbs`), and the player can change both. A sign names one: the key of the hand that walks, or the one that the player has pressed last for this action. Pages name ENTER and ESC, except that ENTER closes the items, where K or CTRL opens the actions. SPACE does what K does as long as nothing else lies on it, and no sign says so. K and J stop confirming and going back when the player puts them on a direction, *Item*, *Inventory* or a leaf, because a page needs those. No action can lose its last key.
- **A finger or the mouse** does everything that the buttons do. `NovaMenu_Hints`, `NovaMenu_Tabs` and `NovaMenu_Dialog` hear a tap by themselves. Whoever draws a row says so right behind it: `NovaTap_Row(i, x, y, width, height)` for one of a list that is taken at once, `NovaTap_Button` for a button that stands by itself, `NovaTap_Card` for one that is looked at first, `NovaTap_Setting` for a value between two arrows. They set `Focus` and press the button (`NovaTap_Press`), so the page itself knows nothing of fingers. **The first tap on a row with a value only chooses it**, wherever it comes, because whoever wants to read what it is touches it, too. In a chosen row the arrows go their way, the value itself goes on to the next one, a switch turns where it is drawn, and a bar goes to where it is touched and along with a finger (`NovaTap_Value`, `NovaTap_Option`, `NovaTap_Bar`). The rest of the row does nothing. A row that opens a page changes nothing, so its arrow opens it at once and its name with the second tap. A hero on the stage is the one who is touched. What lies below a question or a message cannot be reached, and a page or a question that has just come hears nothing for a quarter of a second, because nobody means it with the second half of a double click. A tap on a message lets it go on, one on an answer gives it (`NovaTap_GoOn`, `NovaTap_Reply`), and after "The End" one anywhere is enough. **Buttons, answers and hints count when the finger leaves on them**, like the rows of a list. `NovaTap_Button`, `NovaTap_Answer`, `NovaTap_Reply` and `NovaTap_Hint` say in every picture how it stands (`NovaPress`), and `NovaUI_Button` draws the pressed one. What the flat view draws into the room itself (its box for messages, items, map, chess, "Game Over") asks `NovaTap_InRoom` or `NovaTap_RoomPlace` in pixels of the room.
- **Where to:** a page asks `NovaWay()` once in each step and never the four directions themselves: `y` is another row, `x` changes what stands in it, and at most one of them is not 0. A thumb often touches two sides of a cross and a stick comes past one, so up and down win, a side waits for 4 steps or until it is let go, and after up or down the sides do nothing until everything has been let go. `NovaWay(true)` is for fields that lie beside and below each other: the direction pressed last wins there, after 3 steps. How it is told is in `library/page_way.h`, and `tests/library_page_way.cpp` has what thumbs do.
- **A list that is longer than its room** is a `NovaList`. The page says in every picture where its room is, how high all rows are together and where the chosen one lies, draws a row at `list.y + ITS PLACE - list.shown`, faded by `NovaList_Seen`, and asks for taps only in the picture in which `list.hears`. The list glides to what is chosen and shows its neighbours. A finger or the mouse pulls and throws it, the wheel turns it, and a small sign at its edge says that it goes on. What one touches stays where it is. **A tap counts when the finger leaves**, in every list, because a swipe begins like one: whoever wants to see more of a list pulls it, also one that does not go on, and must not change the value that lies below the finger. The page of a new adventure moves nothing, but has a list for that alone. If somebody presses a button for what is chosen and that was pulled out of sight, it comes back (`NovaList_Return`). At 640 x 480 a tab of the options has room for ten rows. `Display` can have twelve: on the title, with a display that can do everything. The last three rows of the buttons, which nobody can change, come with the one before them. While one plays on the glass of a touch screen that list leaves out what has no button there, like *Strafe* on ZR (`NovaRemap_Missing`).
- **On the glass of a phone all that takes a finger is at least 7 mm high.** `NovaMenu_Finger()` says how many units of the page that are, about 37 on a long phone, and 0 while nobody plays on the glass, so nothing changes elsewhere. Rows, answers and tabs take the larger one of that and their usual size (`NovaList_RowHeight`), and answers and hints are 9 mm wide besides (`NovaPress_Widen`). Rows of a list that goes on are up to an eighth higher, so that one sees a part of the next one. Where fewer rows have room then, a page gives its list all of the height and puts the help beside it (`NovaOptions_Layout`). Only the 66 letters of *Rename* have no room for that: they are 5 mm wide and 5.5 mm high on a long phone.
- **Who is playing** (`global.UserIndex`) changes when somebody is chosen in the list, or with *Play*. *Edit* shows another player (`Edited`), and whoever gives that one a new name or deletes one stays who he was.
- **Speed:** a page takes buttons from its first step on. The old picture fades over it for 7 steps (`NovaMenu_KeepLast`), so nothing has to wait for a movement. The window shows the menu's picture over black, so it is darker wherever something half transparent has taken some of its alpha. `NovaMenu_Settle` puts that into the colours before one picture fades over another, or the light would jump there. The bag listens while its window still opens, too: a thumb that goes on at once knows where the bombs lie, and without its first press it would drop what lies before them.
- **What is behind:** the picture of the place, or of the game, is blurred once when a page opens (`NovaUI_MakeBackdrop`). While an option is chosen that changes the picture, the game itself can be seen. While somebody moves the bar for the size or the opacity of the buttons on the glass, all of the page but that row goes away, and they lie there as in the game (`NovaTouchUse.Show`).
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

- `NovaMenu_Fit` needs the parts of the page that no touch button may lie on, unless these are the usual ones (`NovaMenuBoxes`). The page then becomes up to a sixth smaller and moves aside. A part with a fifth value, `true`, keeps its upper edge where it is. STATUS goes away, because no page reads it. Where PAUSE or BAG would lie on what a page shows, it says before `NovaMenu_Fit` which actions it reads (`NovaTouch_Need`, as the map and chess do). On long phones the hints stand at the upper right: `crowded` in `NovaMenu_Layout` says so, and `centred` whether there is room for something in the middle of the upper edge.
- The way out of the main menu ends in `NovaMenu_Leave(go)` for "Begin adventure" and "Continue". `NovaMenu_Dissolve(steps)` lets glass, letters and blur go away while the place goes on, `NovaMenu_Hero()` says who has been chosen.
- The notes of a new version come from the program as text with a few signs (see `NovaUpdate_ReadNotes`). A part of them has a fine line behind its heading, a thing in it has none. No page begins with an empty line or ends with a heading, and a point or a paragraph that has room on one page stays on one.

## The very first start

Whoever has never played here is asked nothing: **the first touch on the title leads into the forest**, as Link and on the Hero's Path. That is every start in which there are no players, nothing that comes with them (`Users`, `nova-menu.ini`) and no option that somebody has chosen, on every system (`NovaFirst_Load`, before the game writes anything). What the program or the original itself has written into `options.ini` does not count.

- The room of the menu lies in between all the same, because it makes the players and knows the way to the hero. Its page is called `first` and shows nothing but the place: the name fades, the windows of the castle that were dark behind it light up, and the camera of "Begin adventure" flies (`NovaFlight.gml`). The buttons on the glass, which the title does not have, come with the game's picture. If the place does not come within five seconds the game begins without it.
- The question about the statistics and the main menu come when this adventure is over or left. "Start over" goes on without them.
- A Steam Controller of which only the cross works here has to hear that first ("Your Steam Controller"), so it gets the menu. So does a start for the benchmark.

## Going through all of them

```
engine/tools/tour.py                      every walk with a gamepad through the pages. It ends with "0 mistakes"
engine/tools/tour.py players --pictures   one of them, with pictures and a sheet in BUILD/tour/players
engine/tools/tour.py evening --film       a film of it: from the items to a full bag, the map and the tent
engine/tools/tour.py way --film           another one: from the title into a new adventure, through its pages and back
engine/tools/tour.py first-touch --film   the very first start: from the title straight into the forest
engine/tools/tour.py --quality 0          in the flat view, --size 1920x1080 in another window, --size 1280x1440 in a high one
engine/tools/tour.py --touch 3            with fingers on the buttons of a long phone, --touch 2 --size 1280x720 is a short one
engine/tools/tour.py --touch 3 --glass pad:150     the same with the D-pad instead of the stick, and buttons of 150 %
engine/tools/tour.py taps-phone --touch 3 with fingers on the pages themselves, as they lie on that phone: high rows, and lists that are pulled and thrown
engine/tools/tour.py taps-phone-glass --touch 3    somebody makes the buttons larger over the game, takes the D-pad, and goes back with Defaults
engine/tools/tour.py taps-phone-sign --touch 3     a finger on "Lift" and "Throw", the signs at things in a room
engine/tools/tour.py taps-phone --touch 3 --more --every 2    with 30 pictures a second, as on a slow phone
```

A walk presses buttons and says after each part where it has to be, in the words of `State` in `engine/tools/stage/Create_0.gml`. A new page gets a word there and a line in a walk. Between `<` and `>` lies what a film shows, and `[…]` is a command for the stage: there an underscore stands for a space and `|` for a new line. `FLAT` names the walks that are another one in the flat view, because the items have no window there that shows everything at once.

A walk also finds what nobody would press on purpose: `hurry` opens and closes pages faster than they fade, and presses two buttons at once.
