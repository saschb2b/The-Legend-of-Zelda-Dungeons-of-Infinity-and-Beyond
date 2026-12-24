# What lies over the picture

Messages, hearts and counters, names of places, prices, prompts and "Game Over" over the HD-2D picture are drawn by scripts of ours in `game/scripts/`, in pixels of the screen and after everything else. The pages (menus, pause, map) are made of the same parts, see [MENUS.md](MENUS.md).

| Script | What it draws |
| --- | --- |
| `NovaUI`, `NovaUIText` | What all of it is made of: glass, light, hearts, letters, headings, buttons. Its first lines list the functions |
| `NovaMessage`, `NovaMessageText` | Messages: who speaks, key words, questions, long texts page by page |
| `NovaWritten` | Wood and stone, for what somebody has written. Its parchment is the one of the whole game (`NovaParchment`, see [MENUS.md](MENUS.md)) |
| `NovaFind` | The picture of what a message is about, and what a shop offers: name, price, what it does |
| `NovaPrompt` | What a button would do, at the thing before the player |
| `NovaPassing` | What people in the village and in the mining town say to whoever comes by |
| `NovaPrices` | The small tags in shops |
| `NovaStatus`, `NovaSides` | Magic, the item in hand, counters, hearts. The panels at the sides, and the light that the picture throws on black bars |
| `NovaPlace`, `NovaAlert`, `NovaOver` | The name of a floor. "Inventory full" and "A secret door is near". "Game Over" |
| `NovaArcade` | The window of the claw machine, the frame around the screens of the other machines, what the buttons do there |
| `NovaArcadeFront` | In the HD-2D view the front of that machine instead of the frame: its painted boards, the glass with its name, the screen behind a curved pane, and a panel whose stick, buttons and lever move with what the player presses. A machine gets one with a line in `NovaArcadeFront_Looks` |
| `NovaTouch` | Where the buttons of a touch screen lie, and which of them go away for a while |

## Rules

- **The game decides, this only shows.** `oDialogueBox` says which lines stand in a message, when the next one comes and which answer is chosen, `oHUD` when a name comes and goes, `oLinkDeath` when "Game Over" does. The scripts read that. No step gets longer or shorter, and no random number is asked for.
- **The flat picture keeps its own.** Every new part asks `NovaHD_On()` first, and what the author draws in its place asks the same in his file.
- **Units.** `NovaUI_Begin(x, y, scale)` makes a unit `scale` pixels large. Over the picture that is 2 at 640 x 480 and 6.4 at 2880 x 1920 (`NovaStatus_Scale`), messages, names of places and "Game Over" have scales of their own. Edges and letters are computed for the real pixels, so a line stays thin and a letter sharp at any scale.
- **Small screens first.** 640 x 480 on nine centimetres is the smallest. No letter is smaller there than size 0.65 of `NovaUI_Text`, whose capitals are 14 pixels high.
- **Pixels are not millimetres.** `NovaStatus_Scale` counts pixels, and a phone has as many as a large screen on much less glass. What has to be as large for the eye there asks `NovaWindow_Density()`, the pixels on a 160th of an inch. So far only the hearts do (`NovaStatus_Share`): from one to the next they are as far apart as at 640 x 480 on nine centimetres, but never more than 13 pixels of the game, or they would be louder than Link. A handheld with Linux does not say how dense its display is and counts as 1, which changes nothing.
- **A colour is never alone.** A price that a curse has raised is red and has an arrow up, a lowered one is green with an arrow down (`NovaPrices_Of` compares both prices, because the game gives a raised one its green too). A counter that is full is orange and underlined. The chosen answer has the cursor around it.
- **Nothing hides who it is about.** A message goes to the top when it would cover Link (`NovaMessage_IsAbove`). If he is free in both places, it is decided by who speaks or what is for sale. Where it would hide who speaks above, it stays below if it frees Link down to his shoes by going a little deeper (`lower`), as with the dead king over his grave. That is decided once, for the highest glass that the script of this box can ask for. A box with more lines than usual grows towards the edge of the picture (`NovaMessage_Top`), and an offer never has more than three: a longer text makes the glass wider, or the letters smaller where the buttons of a tablet leave no room. So there is a place that hides nothing of Link wherever he stands. A prompt goes below Link where hearts, the name of the place, a shopkeeper or a prisoner are in its way, a tag makes room for his head. "Game Over" and its answers leave out the place where he lies. Hearts, magic with the counters, and the word in the lower right corner each turn clear while Link or an enemy stands behind them, and come back two thirds of a second after he has left (`NovaStatus_LookBehind`).
- **Calm.** Things come within 5 to 10 steps and stay. What moves for longer means something: low hearts beat, also between two warnings of the game, an arrow says that there is more.

## Messages

`NovaMessage_Read` looks at the box in every picture and only takes apart what is new. A page has three lines, because the texts are broken for that, 186 pixels of the game's letters wide. In ours that is 160 units at most.

- **Who speaks** is whoever had the box made. `MsgBox` knows nobody, so where a person says something with it, the line behind says `NovaMessage_Speaks(id)`. Names stand in `NovaMessage_NameOf`. "(Zelda) …" at the start of a page changes the name, and what the old lady reads out stands under "Pezo's letter".
- **What is written** is read from what it is written on (`NovaWritten_On`): a sign from wood, a gravestone from stone, a book, a letter or a note from parchment. Glass is for what is said. Place, size and rhythm stay those of a message, and when the old lady begins to read, the glass turns into the letter. The parchment is that of the map, with the same ink (`NovaParchment_DrawKept`): every new message gets another sheet, and only a letter is folded. The letters are dark ink then (`global.NovaUI.ink`). A name becomes a heading in ink over a fine line, and the sheet is as much higher as the tag of the glass stands out. What stands below the last line is of the same material: ink on parchment, cut into stone, brass on wood.
- **A written page lies in the light of the place.** When a message opens, `shd_NovaWrittenLight` looks at the picture of the room once and keeps one pixel, by which its pages are multiplied: down to three quarters of their brightness in the dark, with a little of the tone of the room, and stone in the tone of the very stone that is read (`light` in `NovaWritten_Looks`). So a gravestone and its plate stay one stone, whatever happens to the village. Parchment is darker by itself and loses nearly nothing. Ink has a contrast of more than 7 : 1 to what is behind it in the darkest room, 11 : 1 in the sun, and red words 5 : 1. On glass it is 15.5 : 1.
- **Key words** (`NovaMessage_KeyWords`) are things that one can find or look for, amounts of rupees, and "action button", whose word becomes the button itself. A name may go on in the next line.
- **Finds.** The game takes a thing out of the room before it speaks of it. So `Item_GetDialogue` notes in `NovaFind_Note` which item a text is about, and the message asks for it with its text. The picture is the one of the inventory, twice as large, and comes with a light that sinks into it.
- **Offers.** "Carrot: 20 rupees" becomes a name, a price at the end of its line, and below it what the thing does, read from the answer to "Info". That answer still works.
- **The main menu** has a message as well, when the file of the players cannot be read: `NovaMessage_DrawMenu`.

## In the room

`NovaHD_Point(x, y)` says where a point of the floor is in the tilted picture. Tags, prompts and alerts are placed with it, and follow when the picture shakes.

- A tag stands on the counter's edge before a thing. It goes away while the prompt says name, price and button of this thing. All others stay: where one would lie on Link's figure it moves aside, and over his head while he passes (`NovaPrices_Aside`).
- In the village and in the mining town people say something when Link comes within 80 pixels: the beginning of what they would tell him anyway. That is the first sentence, or what stands before its first comma if it says something by itself, in one line or in two (`NovaPassing_Begin`). Nobody breaks off in the middle of a thought, and whoever has only long sentences says nothing. Each does so once in a visit, for two seconds, with two lines for three, without a button and one after the other. Nobody does in a fight or while the name of the place is there. The words go before they would lie over Link, a prompt, hearts, counters or a button of a phone (`NovaPassing_FindPlace`), and when a message opens they are gone at once. Some always stay silent, because their beginning gives something away or has no sense alone (`NovaPassing_WordsOf`). While words stand above a head, the prompt for talking stays below Link.
- The window of the claw machine hangs five times as large beside Link while he plays, because his head is before the real one in this picture.
- The machines of the arcade halls keep their own small screens and letters. What a button does there stands in the lower right corner of the machine's panel, on a phone beside STATUS, because their screens reach down to SELECT and START (`NovaPrompt_DrawRow`). The flat picture has these words only at the claw and the slot machine.
- The amount of a thing in a shop, of one that comes out of a chest and of one that Link holds up is ours (`NovaPrices_Counts`). On what lies on the floor it is the game's: it flies, turns dark and drowns with its thing.
- At the beginning of an adventure the status display is hearts and nothing else. The magic bar, the slot and each of the four counters come with the first thing for them (`NovaStatus_LookForNew`): the slot with the first thing that can lie in it, the bar with the first magic or the first thing that uses it up, a counter with the first rupee, bomb, arrow or key. They come once, in a quarter of a second: the others move aside and the new one appears in the gap. They stay until the adventure ends, also when they are empty again. When the game saves, `NovaStatus_Keep` notes them in `nova-menu.ini`, so an adventure that goes on has them from the first picture on. One without a note, from before there were any, has all of them.

## On a phone

Held across, a phone has its buttons over the picture and beside it. `NovaHUDLayout` says whether there are any (`touch`) and how much they cover at the upper and the lower edge of the picture (`covered_top`, `covered_bottom`, in pixels). "Game Over" and prompts keep out of that. STATUS lies on the middle of the upper edge: the counters move together before it, and the hearts have what is left behind it, eight in a row or fewer (`NovaStatus_FreeRoom`).

Held upright, it has the picture above, with 4:3, and the buttons below. Then everything stands as on any other screen of that form, and no thumb has to be left out.

While a message is open, the game only reads A, B, left and right. So SELECT, START and STATUS fade away until it closes (`NovaTouch_Need`, in the flat picture too), and the box stands where it stands on every other screen. If a player has put the sword or the action on START, that button stays and the box makes room for it. While the title waits, A alone is there (`NovaTouch_Only`): the others would do nothing and lie over the logo and over "Begin". A tap anywhere else does the same as A there (`NovaTouch_Tapped`), because people tap the picture. The version number stands in the left corner then, where A never lies.

The panels at the sides have a short form that fits between L and the D-pad: what Link wears, the crystals, the map and the floors around him. STATUS lets the whole ones come in over the picture, between the buttons. On a tablet the buttons lie outside of the picture, only its lower right corner has to make room. To look at it: `beyond --touch 3 --screen 2340x1080 …`, without `--input`, whose controller makes the buttons go away. `--turn 300` turns the phone at that step.

## Shaders

`shd_NovaPanel` is one rectangle with cut corners, line, weave and shade, computed from the distance to its edges. `shd_NovaLight` draws cursor, lines and arrows the same way, `shd_NovaShade` a soft place without an edge. `shd_NovaLetters` and `shd_NovaSprite` enlarge the game's small pictures in clean steps, with an edge as wide as one pixel of the screen. `shd_NovaSerif` and `shd_NovaHeart` read distances from pictures that `engine/tools/interface.py` makes. `shd_NovaWritten` takes the upper part of a board or a stone from above and the lower one from below, so nails, cracks and corners keep their size in a box of any height. `engine/tools/written_pictures.py` paints both, and what stands below the last line on them and on parchment.

The panels at the sides stand beside the picture where 64 units are free there, as on 16:9. On 3:2 and 4:3 the status button lets them come in over it. Black bars get their light from a tiny surface that follows the edges of the picture slowly. Screens without bars don't pay for it.

## What it costs

What is always there comes from surfaces that are drawn again only when something on them changes (`NovaUI_BeginSurface`): both panels, and the two halves of the status display. While a heart breaks or rupees are counted, that half is drawn itself, so that a small device doesn't change its target in every picture. A status display with 20 hearts takes 5 microseconds of the processor that way instead of 50, tags in a shop take 45, a message 22, a prompt 15. The panels ask ten times a second whether something has changed. Together that stays far below the 0.3 milliseconds that one topic may take. A new part that is there while one plays should do the same, one that comes with a pause need not.

## Looking at it

`engine/tools/stage.py` puts Link anywhere. For what one seldom meets there are commands of our own (`engine/tools/stage/scripts/`):

```
page NovaUI_Sample          all parts on one page
call NovaUI_Say WHO         heart, magic, hungry, dead, curse, queen, resign, letter or notice: messages that hardly ever come
call Item_GetDialogue 15 0  "You got …" for an item, by its class and number
call HealthAdd -20 0        Game Over
call NovaUI_Texts           what the people and signs of this floor say, into the log
call NovaUI_Passing         the first words of everybody on this floor, as one hears them in passing, into the log
call NovaUI_Widths          the widest lines of all texts in our letters
call NovaUI_Check           the rules that need no eyes. Ends with "0 wrong"
```

`NovaUI_Check` asks which words stand out, that lines never get wider than they may and lose no word, that the name of every place has room on the narrowest screen, that everyone in the village has a name and first words that fit above a head and end with a sentence or a thought, that every item has a picture that fits and a text that can be read, what an offer is made of, that every kind of message has a place that hides nothing of Link, wherever he stands and on four shapes of screen, quarters of hearts and how many of them stand in a row, and that they and the word in the corner turn clear for Link and for an enemy. Run it on floor 1 and on floor 6, where the people are.
