# Two heroes on one couch

Whoever picks up a second controller while somebody plays, or takes the keyboard beside a controller, and presses something steps out of Link beside him and plays along. The dungeon stays the one that it is, and somebody who plays alone notices nothing: then none of this runs.

The scripts know one hero. `oLink`, `oCamera`, `global.Inventory`, `global.CurrentRoom` stand in thousands of places, and all of them stay as they are. With two heroes every event runs *in the moment* of one of them, and these names mean him and what is his.

| Part | What it does |
| --- | --- |
| `world/party.h` | Whose moment it is. The variables that each of them has for himself |
| `system/seats.h` | Who plays with which controller, or with the keys |
| `system/input.h` | The buttons of heroes who are played on another device |
| `app/split.h`, `library/sight.h` | One picture for both, or half of the window for each |
| `library/party.cpp` | `beyond_party_*`, the functions for the scripts |
| `NovaParty*.gml` | All rules. The list of these files stands at the top of [NovaParty.gml](../../game/scripts/NovaParty.gml) |

## Whose moment it is

1. An event of the hero himself, of his camera, of a page that he has open, or of one of his tools (a sword, an arrow): his.
2. An event that another one has caused: that of the one that caused it.
3. While a picture is drawn: the moment of the hero whose picture it is. In a picture for both, whatever lies in the room has the hero that 4 and 5 give it.
4. A thing that is busy with one of them, because it talks with him, holds him or lies in his hands: his, until it has let him go.
5. Anything else: that of the nearest one in the same room who does not stand still. If a question about what somebody touches finds the other one, the event goes on in his moment. An enemy goes for whoever has struck it three times in a row instead of the nearest. Where nobody is yet everything waits for the one who is just going there, as it does for somebody who plays alone.

`oGame`, `oRender` and `oHUD` run their steps once for each of them.

- **What is his.** `beyond_party_own` names the global variables that exist once for each, `beyond_party_own_in` those of an instance or a struct. `Party::turn_to` exchanges their values, some sixty of them. A new variable that says something about "the" hero belongs into the list in `NovaParty_Begin`, or both write into the same one.
- **What somebody makes** is his only if it is one of his tools. What falls out of a bush or runs around in a room is everybody's.
- **`with`, `instance_exists`, `oObject.variable`** pass over what belongs to the other one, what he has in his hands, and what lies in a room where only he is. `with (oLink)` is the hero of the moment. By its number everybody reaches every instance: `global.NovaParty.heroes`, `NovaParty_Other()`. A `with` block over things of both turns to the owner of each.
- **While a picture is drawn** both of them are seen, but `oLink` is the one whose picture it is, or in a picture for both the one whose moment the thing has. `Party::each_shown` runs something in the moment of each of them to whom a picture belongs.
- **`beyond_party_turn(hero)`** begins the moment of another one and gives back whose it was. Whoever turns, turns back.

Who begins to talk with one of them calls `NovaPartyScene_IsFree(thing)`: false if it is busy with the other one, otherwise it is his from there on. `UpdateState` does that by itself for everything that makes him stand still. It ends six steps after nothing holds him any more. The scenes that tell something (`NovaPartyTales`) wait for both and hold both.

## Controllers and keys

The first one plays with anything: keys, mouse, fingers and every controller that is nobody else's. The second one has one thing, a controller or the keys. What is pressed there reaches only scripts that run in his moment, `gamepad_*` and `keyboard_*` tell all others that nobody touches it.

`beyond_party_open()` says in every step that somebody may come in, already on the way into an adventure. Whatever the first one does not have in his hands lies still then, and `beyond_party_newcomer()` gives its slot as soon as somebody presses something there, `NovaPartyKeys` for the keys. Whoever is too early comes in as soon as his friend stands there (`NovaParty_Listen`). It counts only if nothing begins on the first one's controller for three steps before and after, because some systems show one controller twice. For a key no stick may move either, because some systems make keys of it.

A second controller is always somebody else. But somebody alone changes from the keys to a controller, too, and back. So keys and a controller are two people only while both are in use:

| What the first one has was used | A button or key that does something | A stick, the cross, or a key for walking |
| --- | --- | --- |
| in the last second | somebody else | somebody else, but a stick is nobody |
| in the last ten seconds | somebody else | he goes on with it |
| before that, or only in a menu | he goes on with it | he goes on with it |

If it was somebody else who went on, the first one soon touches what he had. If that is within four seconds the other one steps out of him, and he has his hero back. While he has the pause page open somebody alone may take up anything. On every other page his own goes on, and whoever has pressed something else comes in if it closes within thirty seconds. A short pulse answers the press straight away.

When there is a spare controller, a light invites its player for twelve seconds. Two presses while the other controller lay still distinguish two devices from one that the system shows twice. The keyboard alone never calls up a light. After a change between a controller and the keys or the touch screen the invitation is for eight seconds on what was just taken up. Start there, or Enter on the keys, gives the first hero back and steps the second one out. Otherwise one player simply goes on.

The scripts ask for the invitation only in a quiet room, away from pages, films and the network. The number of adventures in which it was seen stays on this device. After three, or once a friend has joined, it stays away.

Once two play, the first one keeps what he has in his hands and nobody feels a further controller. It may be the second one's in another slot, or a child's. If his own goes, or he plays with keys, he takes up another one with a button that nobody else presses at the same time. So does the second one if he plays with keys (`NovaPartyPads_FindEmpty`). Only a key takes the first one's controller out of his hands, not a click: Steam makes a mouse of the pads that some controllers have, and such a one may be the second one's.

The Input library of the game knows one player. What its verbs are doing right now is exchanged with the hero like everything that is his, and `NovaPartyPads_Step` feeds those of the second one with the library's own functions.

Whoever's controller goes is a small light at his friend's side until it is back, and that one plays on. The first one is there again with a key, too, unless the keys are his friend's. Whoever presses a button on a controller that is nobody's goes on as the one who has none. Two that slept go back to whoever held them, whichever wakes up first, also those that come through Steam ([SYSTEM.md](SYSTEM.md#controllers)). Somebody who steps back in his pause page is such a light, too, and that one flies into his friend while their picture closes (`NovaParty_GoHome`). Whoever becomes one in another room does not jump: a circle closes around him there and opens at his friend's side (`NovaLeaves`).

## Each on a device of his own

Then every device calculates the whole game, and what both press comes to it step by step. So nothing that a hero does may depend on something that is only there: a key, the size of the window, an option of that device. What is different on both is the picture.

| Function | What it does |
| --- | --- |
| `Input::held_here()` | What whoever sits here has held in the last step, whatever with: a bit for each thing that a player can mean (`NovaPartyWire_Verbs`), and where his thumb is. That goes out |
| `Input::play(hero, held)` | Before `Input::begin_step`, in every step and for both heroes, also for one's own: what comes back. From then on no script of a hero feels this device |
| `Input::play_here(hero)` | The wire has gone. As soon as nobody is played any more the first one feels his device again, and the second one goes home as he does from the pause page |
| `Split::show_only(hero)` | This device draws only his picture, in all of its window. It may be said before he is there |
| `NovaPartyWire_Arrive()` | A script, for the device that has just unpacked the other one's game, every time. That game brings the options of its own player along. This reads those of whoever sits here again: how it looks and sounds, and what his keys and buttons do |

- **He comes in** as soon as `play()` has buttons for him and his friend stands there, like somebody who has taken up a second controller: `beyond_party_newcomer()` says `NovaPartyWire`. One who is a light since a saved adventure has somebody again.
- **He goes** as soon as nobody is played any more, as he does from the pause page. If the line broke while he had a page open or listened to somebody, he gets out of that first, like people who press B again and again (`NovaPartyWire_Backs`). The picture here stays whole meanwhile.
- **The adventure ends** for both. After *New Game* the next one begins for both, and he comes into it as soon as he can. In the menu the line ends: it is that of whoever has invited.
- **What is pressed here** is still found by the game's input library, with the keys and buttons that the player has chosen. `NovaPartyWire.gml` gives it a sheet of its own for that (`beyond_party_listen`), sends what stands on it (`beyond_party_hold`), and writes on those of both heroes what came (`beyond_party_held`). That is done in the step of `input_controller_object`, the first of all objects, so nobody can ask for a button before. Mouse and fingers only reach the buttons on the touch screen. A page has buttons that only it knows and that lie elsewhere on every controller. They go out as what they do there (`NovaPartyWire_PageVerbs`).
- **What a page depends on** is not the same on both: one of them may have the flat view, a narrow window or a phone. Whether left and right lead to the next answer, how many answers there are and where the bag begins decides what a button does, so both devices have to say the same of it. Such a rule asks for the view of whoever plays the hero (`NovaPartyWire_SeesHD()`, not `NovaHD_On()`) and for the way out of the program with `NovaPartyWire_CanQuit()`. The friend may come or go while the page is open, so whatever is chosen has to be among the answers in every step. What waits for a sound that fades counts steps (`oFairy_Health`), because each device's sound has its own time. What is only drawn asks this device, as always.
- **His picture** has his own camera, wherever his friend is (`NovaPartySight_LookAlone`). His card is on the left and that of his friend on the right. A page that the friend has open is not seen here, and prompts, words and pages are as in a half. Two pages are for both, and everybody sees them. At the end of the adventure either of them answers. In the tent it is the first one, whose adventure is saved, and the other device says that it waits.
- **What the friend does in another room**, or on his pages, is not heard here. It plays all the same, so that `audio_is_playing` says the same on both devices (`NovaPartyWire_Hears`). Music is that of the room where the first one is.
- **What sounds without an end** has begun long before the friend came, in an event of that time, and the copy of the game brings no sound along. So it begins once more on his device: music, rain and the echo of the catacombs in `NovaPartyWire_Restore`, and a waterfall as soon as it is awake (`NovaPartyWire_Falls`). A variable that holds the number of a sound means nothing there. No sound of his own gets such a number (`Mixer::begin_voices_at`).
- **`beyond_party_only()`** is for what is drawn, heard or felt. A rule that asks it, or `NovaPad_Expected`, `NovaTouch_There` or `input_profile_get`, plays another game on each device. `beyond_party_apart()` is the same on both.
- **A question is already a deed.** Which wall is hit first hangs on who has asked about whom, and when (WORLD.md). So `place_meeting` and its kin, asked on one device only, can send an enemy another way a minute later. The sums only see that when it happens. In a test both logs tell the order every 60 steps (`[order]`), and `friends.py` finds the first line that differs. The word of the action button asks in every step what lies before a hero (`NovaContextUpdate`), so both devices work it out for both heroes, also where nobody sees it: below panels that are open over the picture, behind another window, or in the flat view, which names no price. And whatever has another picture in each view needs one body for both, a `mask_index` (`oNovaFairTower`). `tests/other_window.py` plays all of that.
- `NovaBot_Send` lets whoever plays by himself press his buttons in the same way, so two programs can play an adventure together without anybody. Both of them think for both heroes, because whoever plays by himself looks around with such questions, and each sends only what its own hero presses.

## Their picture

`NovaPartySight.gml` says before each picture (`NovaPartySight_Look`) whether it is one for both or a half for each, where the eye is, and how far the picture has moved on its way from one to the other. `Split` draws the parts one after the other. Each hero has an `HdView` of his own that goes on from picture to picture.

- **A half is a window of its own.** Everything that asks how large the window is gets the size of the half. `NovaHUDLayout` puts hearts, map and prompts there as in any window of that shape. That is so while it is drawn. Within a step the window is whole, so what a page draws there would lie squeezed in his half (`NovaPause_KeepPicture`).
- **In one picture** the eye is in the middle between both. `Split::move_eyes` puts both cameras there while it is drawn, and back afterwards, so everything that counts from the camera is right and no rule ever sees it.
- **Never from behind Link.** One eye cannot be behind both, and where the thumb leads would depend on what each device shows. So with a friend the eye is above the room at once (`NovaThird_IsForTwo`), the options do not offer the other one meanwhile, and when he goes it flies back behind whoever has chosen that.
- **What lies over both halves** is drawn by `NovaPartySight_Over`: the seam between them, the two cards beside the common picture, prompts and words of each on his side.
- **What the view draws around a hero** goes with each of them. Every figure, everything in somebody's hands and every effect is taken in its hero's moment, and `Stand::hero` says whose it is. Grass, prints of feet, mist, animals and the sharp part of the picture ask `Heroes` (`view/heroes.h`), the list of all who walk there. Whoever writes "the player" in the view means one of that list.
- **What one of them finds, reads or suffers** is shown in his moment (`Staging::of_one`). While the other one plays on, the room they share only gets a little darker, and the camera keeps its place.
- **In the dark** there is one lamp, and it hangs at the belt of whoever has it. The other one is seen in its light as long as he is with him (`NovaPartyLight_Share`), throws a shadow in it, and is seen a little by himself everywhere (`NovaPartyLight_Least`).
- **Two pages at once**: what a page keeps from picture to picture (`global.NovaMenuPage` and its light, a question, the blurred room behind it) each of them has for himself, and so where his thumb leads (`Engine::ways`) and which presses his page has taken (`input_clear_momentary`).
- **Lights** that the scripts want in the rooms: `beyond_party_shine`. They fall on floors and walls and have a small light in the air. In the flat picture `NovaPartyLight_Draw` paints them.
- **Whoever has fallen** floats in a crystal of his colour with his stones over it (`NovaPartyCrystal.gml`). It lies over the finished picture, so it is as bright in the dark and from across the room as anywhere. While his friend helps him a light grows in it from the middle, and "Help up" stands over it. That comes before everything that lies there and could be lifted or used. Then the friend's heart flies over in a bow (`NovaHeart`), the crystal opens, two rings of its shape go out from him, and his light falls on the room in his colour. The first tones of the fairies' song are there for four seconds over the quiet music of the room (`NovaPartyLight_Sing`). Nothing stops for it.
- **Rupees** are counted for each of them. As soon as one has some both see how many they have, so nobody takes it for a purse that they share.
- **Nobody waits for the halves.** They open and close in a third of a second, often several times in a minute. So the scripts say in every step how his own picture would lie in the window (`beyond_party_way`), and every room is built for the land that either shape shows (`HdView::reserve`). Whoever is only seen in his friend's picture has a view that gets his rooms ready, a portion after each finished picture (`Split::get_ready`, `HdView::get_ready`). The one who is seen comes first there: the others take what is left of the time (`Workshop::go_with`). When the window opens only canvases have to be made, and `tests/halves.py` counts that.
- **Both views draw with the same shaders**, or the driver would have to translate all of them once more just when somebody comes in. Each view may be in another quality all the same: whoever goes on after the other one takes up what he had chosen (`HdView::take_up_shaders`).
- **A room looks the same to both**, also while only one of them is in it. So what the view builds of doors, chests and lamps it takes from `Lists::each_awake`, which passes over nothing.
- **What lies on a floor lies there for both** ([what a room remembers](VIEW.md)). Each view looks after the room where its hero is, and after each picture it tells the other one what is new there (`Split::tell_each_other`, `Remembered::hear`). Whoever comes in later gets a view that learns all of it (`Remembered::learn`).
- **Trodden grass and footprints** are remembered from picture to picture only. A view that is seen again begins with those of the last picture, and one picture that comes out of two halves has those of both (`Split::go_on_from`). Where a friend has gone on into another room his get old without him.
- **Between two steps** ([VIEW.md](VIEW.md#between-two-steps)) both halves glide, or neither does. Each view remembers how far its own room has come, and what the scripts drew over it. The seam over both halves is remembered by itself (`Graphics::keep_rest`). While the halves open or close there are no such pictures, because the scripts move them and those run once for a step.
- **The quality**: those who play together have a verdict of their own (`Split::choice_`). It begins with what was found for one picture, counts what half of one takes twice, and only goes down.

*Measured* on a PC, 1920x1080 in full quality: the program with two views takes 372 MB of memory and 848 of the graphics chip. For handhelds with 1 GB they have to share their models first.

## Rules

They stand in the scripts, each at the top of its file. In short: every thing exists once, keys and maps belong to both. Whatever one of them carries or wears he can give to the friend beside him, a bag or a quiver with all that is in it. Friends push, lift and throw each other, and none of that hurts. Stairs, doors of bosses and the tent wait for both. On the stairs and through the door of a boss whoever has waited goes first, the other one follows right behind him, and beyond it they come out in the same order. Through any other door each goes when he wants, and two who go together go one behind the other: a door is as wide as one of them. Before the hole in the castle's wall one waits at its mouth, because nobody can be seen inside. Who has fallen is a small light until his friend gives him a heart or one of them touches a small fairy: she gets him up, and only if both stand she heals. Whoever stands where a chest comes out of the floor or blocks rise steps out of it. Nobody is ever locked in: whoever is alone again in a place out of which only his friend could have thrown him stands where he came into the room. A room where both are has one or two enemies more, never tougher ones, and the generator knows nothing of it: a seed is the same dungeon for one and for two.

Of swords, clothes, shields, gloves, lamps and bows each wears his best one, and the others lie under it: `NovaUnder` in his `ItemData`, from the first time that somebody comes in. So whoever gives a sword away has the one before it again, whoever is given a better one keeps his own, and when the second one steps back all of his lie with the first one's. Whoever has always been alone has no such pile, and for him a lesser one is gone as it was. Of a pile of arrows, bombs or food each takes what he has room for, and the rest stays there for his friend. Whoever has a thing already walks over the second one, and it stays there too, also while the first one plays on alone (`NovaPartyBags_KeepsAll`). Nothing is ever lost between the two and nothing is there twice: `rules hands N` lets them play thousands of hands with full bags and counts after each of them (`tools/stage/scripts/NovaRulesHands.gml`, the group `hands` of `tests/rules.py`). It says which thing is gone, where it was before and what both are doing.

An adventure that two have saved has the second one's bag in `NovaFriend`. Whoever goes on alone keeps his things. Older versions pass over it. What the game writes down [at the stairs](MENUS.md#saved-at-the-stairs) has it as well: after an empty battery both have again what they came down with, and the second one is a small light until somebody plays him.

Whoever stands still beside a wall feels for himself whether air comes through it (`NovaDraught.gml`), so each may have an `oNovaDraught`. What one hears of the next room is what either of them would hear (`NovaListen.gml`).

## Trying it

```sh
python3 tools/beyond.py shot two --at 1:start --input 240:12:244 --shots 296,310,420 -- --second 300:1:306
```

`--input` is the controller in the first slot, `--second` behind `--` that in the second one, a PlayStation's. The first one has to press something before, otherwise the second one's button makes that controller his. Commands of the stage run in the moment of the first one, `as 1 COMMAND …` in that of the second one: `--do "400 as 1 give Bow"`. `auto party` lets two bots play the adventure from here on, and `as 1 auto …` gives orders to the second one. `tests/whole_game.py … --two` lets them win the whole of it.

`tests/system_seats.cpp` and `tests/world_party.cpp` hold the rules of the first two sections, `tests/rules/together.txt` what the two do with each other in steps, pixels and hearts ([TESTS.md](TESTS.md)). What a script did wrong stands in the log with the hero in whose moment it ran.
