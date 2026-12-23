# What lies over the picture

Messages, hearts and counters, names of places, prices, prompts and "Game Over" over the HD-2D picture are drawn by scripts of ours in `game/scripts/`, in pixels of the screen and after everything else. The pages (menus, pause, map) are made of the same parts, see [MENUS.md](MENUS.md).

| Script | What it draws |
| --- | --- |
| `NovaUI`, `NovaUIText` | What all of it is made of: glass, light, hearts, letters, headings, buttons. Its first lines list the functions |
| `NovaMessage`, `NovaMessageText` | Messages: who speaks, key words, questions, long texts page by page |
| `NovaFind` | The picture of what a message is about, and what a shop offers: name, price, what it does |
| `NovaPrompt` | What a button would do, at the thing before the player |
| `NovaPrices` | The small tags in shops |
| `NovaStatus`, `NovaSides` | Magic, the item in hand, counters, hearts. The panels at the sides, and the light that the picture throws on black bars |
| `NovaPlace`, `NovaAlert`, `NovaOver` | The name of a floor. "Inventory full" and "A secret door is near". "Game Over" |
| `NovaArcade` | The window of the claw machine, the frame around the slot machine, their prompts |

## Rules

- **The game decides, this only shows.** `oDialogueBox` says which lines stand in a message, when the next one comes and which answer is chosen, `oHUD` when a name comes and goes, `oLinkDeath` when "Game Over" does. The scripts read that. No step gets longer or shorter, and no random number is asked for.
- **The flat picture keeps its own.** Every new part asks `NovaHD_On()` first, and what the author draws in its place asks the same in his file.
- **Units.** `NovaUI_Begin(x, y, scale)` makes a unit `scale` pixels large. Over the picture that is 2 at 640 x 480 and 6.4 at 2880 x 1920 (`NovaStatus_Scale`), messages, names of places and "Game Over" have scales of their own. Edges and letters are computed for the real pixels, so a line stays thin and a letter sharp at any scale.
- **Small screens first.** 640 x 480 on nine centimetres is the smallest. No letter is smaller there than size 0.65 of `NovaUI_Text`, whose capitals are 14 pixels high.
- **A colour is never alone.** A price that a curse has raised is red and has an arrow up, a lowered one is green with an arrow down. A counter that is full is orange and underlined. The chosen answer has the cursor around it.
- **Nothing hides who it is about.** A message goes to the top when it would cover Link or who speaks, a prompt goes below Link where hearts, the name of the place or a shopkeeper are in its way, a tag makes room for his head, "Game Over" and its answers leave out the place where he lies.
- **Calm.** Things come within 5 to 10 steps and stay. What moves for longer means something: low hearts beat, an arrow says that there is more.

## Messages

`NovaMessage_Read` looks at the box in every picture and only takes apart what is new. A page has three lines, because the texts are broken for that, 186 pixels of the game's letters wide. In ours that is 160 units at most.

- **Who speaks** is whoever had the box made. `MsgBox` knows nobody, so where a person says something with it, the line behind says `NovaMessage_Speaks(id)`. Names stand in `NovaMessage_NameOf`. "(Zelda) …" at the start of a page changes the name.
- **Key words** (`NovaMessage_KeyWords`) are things that one can find or look for, amounts of rupees, and "action button", whose word becomes the button itself. A name may go on in the next line.
- **Finds.** The game takes a thing out of the room before it speaks of it. So `Item_GetDialogue` notes in `NovaFind_Note` which item a text is about, and the message asks for it with its text. The picture is the one of the inventory, twice as large, and comes with a light that sinks into it.
- **Offers.** "Carrot: 20 rupees" becomes a name, a price at the end of its line, and below it what the thing does, read from the answer to "Info". That answer still works.
- **The main menu** has a message as well, when the file of the players cannot be read: `NovaMessage_DrawMenu`.

## In the room

`NovaHD_Point(x, y)` says where a point of the floor is in the tilted picture. Tags, prompts and alerts are placed with it, and follow when the picture shakes.

- A tag stands on the counter's edge before a thing. It goes away while Link stands before it, because the prompt then says name, price and button.
- The window of the claw machine hangs five times as large beside Link while he plays, because his head is before the real one in this picture.
- Numbers on things that lie on the floor are the game's: they fly, turn dark and drown with their thing.

## Shaders

`shd_NovaPanel` is one rectangle with cut corners, line, weave and shade, computed from the distance to its edges. `shd_NovaLight` draws cursor, lines and arrows the same way, `shd_NovaShade` a soft place without an edge. `shd_NovaLetters` and `shd_NovaSprite` enlarge the game's small pictures in clean steps, with an edge as wide as one pixel of the screen. `shd_NovaSerif` and `shd_NovaHeart` read distances from pictures that `engine/tools/interface.py` makes.

The panels at the sides stand beside the picture where 64 units are free there, as on 16:9. On 3:2 and 4:3 the status button lets them come in over it. Both are surfaces that are drawn again only when something on them changes. Black bars get their light from a tiny surface that follows the edges of the picture slowly. Screens without bars don't pay for it.

## Looking at it

`engine/tools/stage.py` puts Link anywhere. For what one seldom meets there are commands of our own (`engine/tools/stage/scripts/`):

```
page NovaUI_Sample          all parts on one page
call NovaUI_Say WHO         heart, magic, hungry, dead, curse, queen or resign: messages that hardly ever come
call Item_GetDialogue 15 0  "You got …" for an item, by its class and number
call HealthAdd -20 0        Game Over
call NovaUI_Texts           what the people and signs of this floor say, into the log
call NovaUI_Widths          the widest lines of all texts in our letters
call NovaUI_Check           the rules that need no eyes. Ends with "0 wrong"
```

`NovaUI_Check` asks which words stand out, that lines never get wider than they may and lose no word, that the name of every place has room on the narrowest screen, that everyone in the village has a name, that every item has a picture that fits and a text that can be read, what an offer is made of, and quarters of hearts. Run it on floor 1 and on floor 6, where the people are.
