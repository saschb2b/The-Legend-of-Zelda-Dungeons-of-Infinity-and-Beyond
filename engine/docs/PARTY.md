# Several heroes in one adventure

Whoever picks up another controller while somebody plays, or takes the keyboard beside a controller, and presses something steps out of Link beside him and plays along. The dungeon stays the one that it is, and somebody who plays alone notices nothing: then none of this runs.

**There is a place for four.** How many may play on one screen is `Party::most`, and over the internet `Party::most_apart`. Both allow four. Scripts and pages ask with `beyond_party_most()`, which means the way they play now, and the pages of an invitation with `beyond_party_most_apart()`. No player can change it, only the stage does ([Trying it](#trying-it)).

**A slow device has fewer places in HD-2D.** Four who are in four rooms need four pictures at once. So on one screen only as many may play as there can be thirty times a second (`NovaParty_Places`, `beyond_party_fits`, `QualityChoice::pictures`). It is told from what the first page has measured, two always can, and in the flat view all of them. Whoever presses a button and finds no place for that reason reads that the flat view has one. The friends of a saved adventure all come, or their things would be lost.

The scripts know one hero. `oLink`, `oCamera`, `global.Inventory`, `global.CurrentRoom` stand in thousands of places, and all of them stay as they are. With several heroes every event runs *in the moment* of one of them, and these names mean him and what is his.

| Part | What it does |
| --- | --- |
| `world/party.h` | Whose moment it is. The variables that each of them has for himself |
| `system/seats.h` | Who plays with which controller, or with the keys |
| `system/input.h` | The buttons of heroes who are played on another device |
| `app/split.h`, `library/sight.h` | One picture for all who are together, and a part of the window for each of these pictures |
| `library/window_parts.h` | How large these parts are and where, and how they open and close |
| `library/party.cpp` | `beyond_party_*`, the functions for the scripts |
| `NovaParty*.gml` | All rules. The list of these files stands at the top of [NovaParty.gml](../../game/scripts/NovaParty.gml) |

## Places

Everybody has a place from 0 to 3, and it says all about him: his colour, his sign, his corner of the picture, his controller, his buttons over the net, his view. In place 0 is the one whose adventure it is, and he is always there. Whoever comes takes the lowest place that is empty, and keeps it until he goes, whoever else comes and goes. So there can be an empty one between two others, and nobody may count from 0 to how many there are:

```gml
for (var i = 0; i >= 0; i = beyond_party_next(i))
```

In C++ that is `party.next(hero)`. A set of them is a number with a bit for each place, for example who shares a picture.

The colours are green, red, blue and violet, made in the same way: his cap, the line of his card, the lamp of his controller, his crystal. **A colour is never alone.** One to four small stones say the same, for people who cannot tell two of the colours apart: on his card, over his head after he has come in, and on the map. In HD-2D the stones also stand over his own hearts with more than two players or on **Always split**.

## Whose moment it is

1. An event of the hero himself, of his camera, of a page that he has open, or of one of his tools (a sword, an arrow): his.
2. An event that another one has caused: that of the one that caused it.
3. While a picture is drawn: the moment of the hero whose picture it is. In a picture for several, whatever lies in the room has the hero that 4 and 5 give it.
4. A thing that is busy with one of them, because it talks with him, holds him or lies in his hands: his, until it has let him go.
5. Anything else: that of the nearest one in the same room who does not stand still. If a question about what somebody touches finds another one, the event goes on in his moment. An enemy goes for whoever has struck it three times in a row instead of the nearest. Where nobody is yet everything waits for the one who is just going there, as it does for somebody who plays alone.

`oGame`, `oRender` and `oHUD` run their steps once for each of them.

- **What is his.** `beyond_party_own` names the global variables that exist once for each, `beyond_party_own_in` those of an instance or a struct. `Party::turn_to` exchanges their values, some sixty of them. A new variable that says something about "the" hero belongs into the list in `NovaParty_Begin`, or all of them write into the same one.
- **What somebody makes** is his only if it is one of his tools. What falls out of a bush or runs around in a room is everybody's.
- **`with`, `instance_exists`, `oObject.variable`** pass over what belongs to another one, what he has in his hands, and what lies in a room where the hero of the moment is not. `with (oLink)` is the hero of the moment. By its number everybody reaches every instance: `global.NovaParty.heroes` by their places, `NovaParty_Others()`. A `with` block over things of several turns to the owner of each.
- **While a picture is drawn** all of them are seen, but `oLink` is the one whose picture it is, or in a picture for several the one whose moment the thing has. `Party::each_shown` runs something in the moment of each of them to whom a picture belongs.
- **`beyond_party_turn(hero)`** begins the moment of another one and gives back whose it was. Whoever turns, turns back.

Who begins to talk with one of them calls `NovaPartyScene_IsFree(thing)`: false if it is busy with somebody else, otherwise it is his from there on. `UpdateState` does that by itself for everything that makes him stand still. It ends six steps after nothing holds him any more. The scenes that tell something (`NovaPartyTales`) wait for all of them and hold all.

## Controllers and keys

The first one plays with anything: keys, mouse, fingers and every controller that is nobody else's. Each of the others has one thing, a controller or the keys. What is pressed there reaches only scripts that run in his moment, `gamepad_*` and `keyboard_*` tell all others that nobody touches it.

`beyond_party_open()` says in every step that somebody may come in, already on the way into an adventure. Whatever the first one does not have in his hands lies still then, and `beyond_party_newcomer()` gives its slot as soon as somebody presses something there, `NovaPartyKeys` for the keys. Whoever is too early comes in as soon as his friend stands there (`NovaParty_Listen`). It counts only if nothing begins on the first one's controller for three steps before and after, because some systems show one controller twice. For a key no stick may move either, because some systems make keys of it.

Whoever presses something when all places are taken gets none, and `beyond_party_knocks()` says so for one step. A line in the middle answers, where two pictures meet, or at the lower edge of a picture for all (`NovaPartySight_DrawFull`).

Another controller is always somebody else as long as there is room for one more. But somebody alone changes from the keys to a controller, too, and back. So keys and a controller are two people only while both are in use, and so are a finger and a controller except on Android.

| What the first one has was used | A button or key that does something | A stick, the cross, or a key for walking |
| --- | --- | --- |
| in the last second | somebody else | somebody else, but a stick is nobody |
| before that, or only in a menu | he goes on with it | he goes on with it |

On an Android touch screen, the first player's controller keeps its place while the game reads the touch buttons. Neither can invite the other or take a guest's place. A second controller still joins as usual.

A friend who presses while the first one rests has his hero for a moment. The first one soon touches what he had. If that is within four seconds, and hers is a controller that nobody had touched in this adventure, she steps out of him, and he has his hero back. In every other case she presses again while he plays. If it is in doubt nobody comes, because somebody alone with a keyboard and a controller must never get a second hero. While he has the pause page open somebody alone may take up anything. On every other page his own goes on, and whoever has pressed something else comes in if it closes within thirty seconds. A short pulse answers the press straight away.

When there is a controller that nobody has touched in this adventure, a light invites its player for twelve seconds, and Start there is the answer. Two presses while the other controller lay still distinguish two devices from one that the system shows twice. The keyboard never calls up a light, and neither does a change from one thing to another.

The scripts ask for the invitation only in a quiet room, away from pages, films and the network. In either view the light and *Join* take one place beside the hero, clear of the figures, the action prompt and the full prices of the wares. The number of adventures in which it was seen stays on this device. After three, or once a friend has joined, it stays away.

Once several play, the first one keeps what he has in his hands. If he touches the keys, the controller that he had stays his. As soon as there is no room for one more, nobody feels a further controller: it may be somebody's in another slot, or a child's. If the first one's own goes, or he plays with keys, he takes up another one with a button that nobody else presses at the same time. So does any other one who plays with keys, as long as nobody could come in with it (`NovaPartyPads_FindEmpty`). Only a key takes the first one's controller out of his hands, not a click: Steam makes a mouse of the pads that some controllers have, and such a one may be somebody else's.

The Input library of the game knows one player. What its verbs are doing right now is exchanged with the hero like everything that is his, and `NovaPartyPads_Step` feeds those of all but the first one with the library's own functions.

Whoever's controller goes is a small light at the side of the nearest friend until it is back, and the others play on. The first one is there again with a key, too, unless the keys are somebody else's. Whoever presses a button on a controller that is nobody's goes on as the one who has none. Those that slept go back to whoever held them, whichever wakes up first, also those that come through Steam ([SYSTEM.md](SYSTEM.md#controllers)). Somebody who steps back in his pause page is such a light, too, and that one flies into the first one while his picture closes (`NovaParty_GoHome`, `NovaParty_TakeBack`). Whoever becomes one in another room does not jump: a circle closes around him there and opens at his friend's side (`NovaLeaves`).

## A look on arrival

`NovaGuest.gml` listens once when a guest takes a place, including a friend from a save. Each card reads only its own page buttons. Guests in one view share a row of cards. When the view splits, each card follows its guest. A preview stays on the card until Confirm. Back, walking away and a timeout keep the previous choice. A conversation, a fade or a pause gives the guest the full time again. The adventure continues throughout. Taking another controller does not change an active guest's look. Leaving frees the card, choice and extra palette.

`NovaGuestLooks` holds one index per place for this visit. Minus one keeps the ordinary party colours or the existing online outfit. Only the built-in heroes travel as choices over a wire. The same page turns reach every device through `NovaPartyWire`. A later arrival gets the choices with the game. A selected sheet goes through `Outfits::prepare` in a drawing bank of its own. Only the marker in this bank takes the guest’s dye. The map in the game copy keeps its ordinary marker. A missing sheet falls back to the usual poses. The character of the adventure, its collision masks and the settings for sharing files stay as they were.

`tour guest-look guest-keys guest-keep` checks the preview, confirmation on a controller or the keyboard, pause, map and cancellation. The two programs of `engine/tests/online.py --pictures` check the choice at the start, on the next floor and through a door.

## Each on a device of his own

Then every device calculates the whole game, and what both press comes to it step by step. So nothing that a hero does may depend on something that is only there: a key, the size of the window, an option of that device. What is different on both is the picture.

| Function | What it does |
| --- | --- |
| `Input::held_here()` | What whoever sits here has held in the last step, whatever with: a bit for each thing that a player can mean (`NovaPartyWire_Verbs`), and where his thumb is. That goes out |
| `Input::play(hero, held)` | Before `Input::begin_step`, in every step and for every hero, also for one's own: what comes back. From then on no script of a hero feels this device |
| `Input::play_here(hero)` | The wire has gone. As soon as nobody is played any more the first one feels his device again, and the others go home as they do from the pause page |
| `Split::show_only(hero)` | This device draws only his picture, in all of its window. It may be said before he is there |
| `NovaPartyWire_Arrive()` | A script, for the device that has just unpacked the other one's game, every time. That game brings the options of its own player along. This reads those of whoever sits here again: how it looks and sounds, and what his keys and buttons do |

- **Outfits** follow the device. `NovaOutfit.gml` reads the local choice at the menu. `library/outfits.cpp` keeps the offer outside the game copy and borrows `LinkSprites_Construct` for a separate set of poses per place. Only the final draw uses them. Always build the normal sprites and map markers first, even on a device with [online outfits](ONLINE.md#who-sees-what) on. The numbers, masks and contents of the game's sprites must agree across devices.
- **He comes in** as soon as `play()` has buttons for him and his friend stands there, like somebody who has taken up a second controller: `beyond_party_newcomer()` says `NovaPartyWire`. One who is a light since a saved adventure has somebody again. Before reading the new guest's buttons, `NovaPartyPads_Take` clears the previous guest's held buttons and automatic Back presses for that place. This matters when another friend stays and the party never ends.
- **He goes** as soon as nobody is played any more, as he does from the pause page. If the line broke while he had a page open or listened to somebody, he gets out of that first, like people who press B again and again (`NovaPartyWire_Backs`). The picture here stays whole meanwhile.
- **The adventure ends** for both. After *New Game* the next one begins for both, and he comes into it as soon as he can. In the menu the line ends: it is that of whoever has invited.
- **What is pressed here** is still found by the game's input library, with the keys and buttons that the player has chosen. `NovaPartyWire.gml` gives it a sheet of its own for that (`beyond_party_listen`), sends what stands on it (`beyond_party_hold`), and writes on those of all heroes what came (`beyond_party_held`). That is done in the step of `input_controller_object`, the first of all objects, so nobody can ask for a button before. Mouse and fingers only reach the buttons on the touch screen. A page has buttons that only it knows and that lie elsewhere on every controller. They go out as what they do there (`NovaPartyWire_PageVerbs`).
- **Sticks over the wire** keep the same dead zones as on one device (`NovaHands_WireLeft`, `NovaHands_WireRight`, `NovaPartyWire_Press`). Resting values below 0.3 on the left or 0.5 on the right go out as zero, digital directions override stick drift, and received directions keep the library's analogue thresholds so `PageWay` returns to rest cleanly and idle steps compress away.
- **A tap** on a cell of the bag, an action, a reply or a choice after Game Over travels as its number in bits 23 to 30. Only the device where the finger lies knows its place on the glass. Both games take the choice in the same step, after checking that the page still offers it.
- **The [companion screen](PLATFORMS.md#a-second-android-display)** uses the upper 16 numbers of each page’s 32 tap numbers. The six pages have at most ten cells each. These 96 free choices carry a physical slot number and Equip, Use or Drop, or a press of Map. The device chooses the tab, then every device checks the same hero, slot and bag rules in the same step. Camera is only available alone. The local page, surfaces and pending touch are discarded when receiving a copy.
- **What a page depends on** is not the same on both: one of them may have the flat view, a narrow window or a phone. Whether left and right lead to the next answer, how many answers there are and where the bag begins decides what a button does, so both devices have to say the same of it. Such a rule asks for the view of whoever plays the hero (`NovaPartyWire_SeesHD()`, not `NovaHD_On()`) and for the way out of the program with `NovaPartyWire_CanQuit()`. The friend may come or go while the page is open, so whatever is chosen has to be among the answers in every step. What waits for a sound that fades counts steps (`oFairy_Health`), because each device's sound has its own time. What is only drawn asks this device, as always.
- **His picture** has his own camera, wherever his friend is (`NovaPartySight_LookAlone`). It fills the device's main view, also for the guest. Between pictures that view still answers where a word stands and what a finger touches (`tests/online_words.py`). His card is on the left, and those of his friends are on the right. A page that the friend has open is not seen here, and prompts, words and pages are as in a half. Two pages are for all of them, and everybody sees them. At the end of the adventure either of them answers. In the tent it is the first one, whose adventure is saved, and the other device says that it waits.
- **Room animation time** travels as the elapsed time since the room's first picture, never as the host's process clock. On the first picture after unpacking (joining a host or coming home), `Picture::draw` anchors that elapsed time onto the local clock so animated tiles and layer effects continue seamlessly and never see negative timestamps (`test_net_state`).
- **Letters, icons, panels and room shaders** use uniform and sampler handles that match across graphics drivers. `Shader::list_uniforms` numbers active uniforms and samplers in alphabetical order of their names so cached handles from any shader stay valid on another GPU (`test_draw_shader_order`). When a guest joins, receives another copy or comes home, `NovaPartyWire_Restore` also refreshes the menu handles through `NovaUI_Uniforms`, while item lighting and the parchment under the map get fresh numbers on their next draw (`guest-interface`). The fonts stay in place.
- **What the friend does in another room**, or on his pages, is not heard here. It plays all the same, so that `audio_is_playing` says the same on both devices (`NovaPartyWire_Hears`). Music is that of the room where the first one is.
- **What sounds without an end** has begun long before the friend came, in an event of that time, and the copy of the game brings no sound along. So it begins once more on his device: music, rain and the echo of the catacombs in `NovaPartyWire_Restore`, and a waterfall as soon as it is awake (`NovaPartyWire_Falls`). A variable that holds the number of a sound means nothing there. No sound of his own gets such a number (`Mixer::begin_voices_at`).
- **What sounds in a room and changes its loudness itself**, as a waterfall does with every step, would be heard here again by that. So it says itself whether anybody here hears it: `beyond_party_hears(voice, heard, milliseconds)`. `audio_sound_get_gain` does not tell, because it must say the same on both devices.
- **`beyond_party_only()`** is for what is drawn, heard or felt. A rule that asks it, or `NovaPad_Expected`, `NovaTouch_There` or `input_profile_get`, plays another game on each device. `beyond_party_apart()` is the same on both.
- **A question is already a deed.** Which wall is hit first hangs on who has asked about whom, and when (WORLD.md). So `place_meeting` and its kin, asked on one device only, can send an enemy another way a minute later. Only a picture may ask whatever it likes: while it is drawn on one of two devices, `Bodies::look` keeps how everything was and puts it back. The sums only see it when somebody goes another way. In a test both logs tell the order every 60 steps (`[order]`), and `friends.py` finds the first line that differs. The word of the action button asks in every step what lies before a hero (`NovaContextUpdate`), so both devices work it out for both heroes, also where nobody sees it: below panels that are open over the picture, behind another window, or in the flat view, which names no price. And whatever has another picture in each view needs one body for both, a `mask_index` (`oNovaFairTower`). `tests/other_window.py` plays all of that.
- `NovaBot_Send` lets whoever plays by himself press his buttons in the same way, so two programs can play an adventure together without anybody. Both of them think for both heroes, because whoever plays by himself looks around with such questions, and each sends only what its own hero presses.

## Their picture

On one device, **Options > Display > Split screen** starts on **Dynamic**. Players in one room share a picture unless they are far apart or have a page open. **Always split** gives each player a picture even when they are close. Both views read `[Display] AlwaysSplit` in `options.ini`. Only 1 keeps the views apart. Restoring Display defaults sets it to 0.

A shared scene, the tent, players at the same table and a fallen friend following a hero still use their usual picture. The delay before rejoining and the shortcut into a neighbour’s picture at a door apply to Dynamic. On separate devices `NovaPartySight_LookAlone` chooses the picture before any local grouping.

`NovaPartySight.gml` says before each picture (`NovaPartySight_Look`) who is together, where the eye of each is, and how far the pictures have come on their way from one division of the window to the next. `WindowParts` works out where each of them lies, and `Split` draws them one after the other. Each hero has an `HdView` of his own that goes on from picture to picture.

| Pictures | 4:3 to 16:9 | 21:9 | 32:9 | Upright, as a phone |
| --- | --- | --- | --- | --- |
| 2 | beside each other | beside each other | beside each other | below each other |
| 3 | two by two, and the map in the part that is left over | beside each other | beside each other | below each other |
| 4 | two by two | two by two | beside each other | below each other |

This is no list of windows: of all ways to lay them out `WindowParts::cells` takes the one with the largest rooms.

- **On the way** each picture goes on from where it was, along a seam of light and without a cut. Those who part begin as pieces of one picture, and whoever walks into what another picture shows is in that one from then on (`library/window_parts.h`).
- **Three and four at a door** walk through it one after the other. For each of them the window would open and close again. So with more than two the first picture opens at once, and whatever else would open or close within a second and a half is gathered into one change (`NovaPartyCalm`). Two pictures become one only when their heroes have been together for a second (`NovaPartyTogether`). With two they do so after twelve steps.
- **The open map** shows friends at their current positions, or at the door when they are inside a house. Both views draw their heads and stones under the opener’s marker. In Classic only the opener blinks. Keep friends off the cached floor plan so they can move or leave while the map is open.
- **The map in the part that is left over** (`NovaPartyMap.gml`) is the sheet of the map's page with everybody's head on it. It lies below all pictures and is painted anew only when something on it changes.
- **A part is a window of its own.** Everything that asks how large the window is gets the size of the part. `NovaHUDLayout` puts hearts, map and prompts there as in any window of that shape, hearts and rupees above and below the room if there is no land beside it. That is so while it is drawn. Within a step the window is whole, so what a page draws there would lie squeezed in his part (`NovaPause_KeepPicture`).
- **In a picture for several** the eye is in the middle between all of them. `Split::move_eyes` puts their cameras there while it is drawn, and back afterwards, so everything that counts from the camera is right and no rule ever sees it.
- **A corner for each** (`NovaPartyStatus.gml`) says there who he is, his hearts and what he carries, in the land beside the room. The first two are above to the left and to the right, the third and the fourth below them at the lower edge. Alone in his picture he has the usual display. Draw the portrait after the cached card. An online outfit can arrive or disappear without changing anything else on the card. Only the device drawing it knows which pose is available.
- **A sign over a head** goes while a door hides the hero (`NovaPartySight_IsUnderDoor`).
- **Never from behind Link.** One eye cannot be behind several, and where the thumb leads would depend on what each device shows. So with a friend the eye is above the room at once (`NovaThird_IsForTwo`), the options do not offer the other one meanwhile, and when he goes it flies back behind whoever has chosen that.
- **At the table of ice** everybody can push at once. Each block belongs to a place, and the disc belongs to the table. Both devices use the same delayed directions and pulls. Only the near end of your pole in the picture can react to a movement before it reaches the other device (`NovaPartyWire`, `IceGame`).
- **At Cucco Hop** each dancer moves independently. Both see the same hall clock, and a direction received seven steps late still gets there before step 18 of the beat. A finger picks a plate in the local picture and sends its direction. Friends in the queue share the close picture and can clap. When a dancer goes, the girl takes the free pad on the next beat.
- **At the pool table** (`NovaPool.gml`) those who play share one picture, however large the room is, and there are no hearts over it. The buttons are those of whoever has the cue. Somebody who stands at the table without one is in it as well, so nothing parts while the second one takes his (`NovaPlay_Sees`). Whoever is elsewhere in the pub has his own, in which they play at the table in the back.
- **What lies over a picture** is drawn by `NovaPartySight_OverPart`, in the pixels of its part: cards, prompts, and the words of each on his side. What lies over the whole window, as the seams and the cards on their way, comes last (`NovaPartySight_Over`).
- **One word at one thing.** All who share a picture and stand at the same thing have one word there, with the button of everybody who needs another one (`NovaPartyWords.gml`). The first of them draws it, and it stays until the last one has gone. The words at other things keep away from it.
- **What the view draws around a hero** goes with each of them. Every figure, everything in somebody's hands and every effect is taken in its hero's moment, and `Stand::hero` says whose it is. Grass, prints of feet, mist, animals and the sharp part of the picture ask `Heroes` (`view/heroes.h`), the list of all who walk there. Whoever writes "the player" in the view means one of that list.
- **What one of them finds, reads or suffers** is shown in his moment (`Staging::of_one`). While the other one plays on, the room they share only gets a little darker, and the camera keeps its place.
- **In the dark** there is one lamp, and it hangs at the belt of whoever has it. The other one is seen in its light as long as he is with him (`NovaPartyLight_Share`), throws a shadow in it, and is seen a little by himself everywhere (`NovaPartyLight_Least`).
- **Two pages at once**: what a page keeps from picture to picture (`global.NovaMenuPage` and its light, a question, the blurred room behind it) each of them has for himself, and so where his thumb leads (`Engine::ways`) and which presses his page has taken (`input_clear_momentary`).
- **Lights** that the scripts want in the rooms: `beyond_party_shine`. They fall on floors and walls and have a small light in the air. In the flat picture `NovaPartyLight_Draw` paints them.
- **Whoever has fallen** floats in a crystal of his colour with his stones over it (`NovaPartyCrystal.gml`). It lies over the finished picture, so it is as bright in the dark and from across the room as anywhere. In a picture for several it waits at the edge while the light itself is beyond it. "Help up" shows the price in hearts. One press within 26 pixels turns the helper to the crystal and holds it there for a second while the light grows. Walking out of reach, taking a hit, falling or picking something up breaks it off and the light sinks back. One heart goes across, or half of what is left in whole quarters if the helper has at most one. A helper with only a quarter keeps it and the friend gets one heart. That comes before everything that lies there and could be lifted or used. Then the friend's heart flies over in a bow (`NovaHeart`), the crystal opens, two rings of its shape go out from him, and his light falls on the room in his colour. The first tones of the fairies' song are there for four seconds over the quiet music of the room (`NovaPartyLight_Sing`). Nothing stops for it.
- **Rupees** are counted for each of them. As soon as one has some both see how many they have, so nobody takes it for a purse that they share.
- **Nobody waits for the parts.** They open and close in a third of a second, often several times in a minute. So the scripts say in every step how his own picture would lie in the window (`beyond_party_way`), and every room is built for the land that either shape shows (`HdView::reserve`). Whoever is only seen in somebody else's picture has a view that gets his rooms ready, a portion after each finished picture (`Split::get_ready`, `HdView::get_ready`). The one who is seen comes first there: the others take what is left of the time (`Workshop::go_with`). When the window opens only canvases have to be made, and `tests/halves.py` counts that.
- **All views draw with the same shaders**, or the driver would have to translate all of them once more just when somebody comes in. Each view may be in another quality all the same: whoever goes on after the other one takes up what he had chosen (`HdView::take_up_shaders`).
- **A room looks the same to all of them**, also while only one of them is in it. So what the view builds of doors, chests and lamps it takes from `Lists::each_awake`, which passes over nothing.
- **What lies on a floor lies there for all of them** ([what a room remembers](VIEW.md)). Each view looks after the room where its hero is, and after each picture it tells the others what is new there (`Split::tell_each_other`, `Remembered::hear`). Whoever comes in later gets a view that learns all of it (`Remembered::learn`).
- **Trodden grass and footprints** are remembered from picture to picture only. A view that is seen again begins with those of the last picture, and one picture that comes out of several has those of all (`Split::go_on_from`). Where a friend has gone on into another room his get old without him.
- **Between two steps** ([VIEW.md](VIEW.md#between-two-steps)) all parts glide, or none does. Each view remembers how far its own room has come, and what the scripts drew over it. The seams over them are remembered by themselves (`Graphics::keep_rest`). While parts open or close there are no such pictures, because the scripts move them and those run once for a step.
- **The quality**: those who play together have a verdict of their own (`Split::choice_`). It begins with what was found for one picture, counts what a part takes as often as there are parts, and only goes down.

*Measured* on a PC, 1920x1080 in full quality: the program with two views takes 372 MB of memory and 848 of the graphics chip. For handhelds with 1 GB they have to share their models first.

## Rules

They stand in the scripts, each at the top of its file. In short: every thing exists once, keys and maps belong to all. Whatever one of them carries or wears he can give to the friend beside him, a bag or a quiver with all that is in it. Friends push, lift and throw each other, and none of that hurts. Stairs, doors of bosses and the tent wait for all who stand. On the stairs and through the door of a boss whoever has waited longest goes first, the others follow right behind him, and beyond it they come out in the same order. Through any other door each goes when he wants, and two who go together go one behind the other: a door is as wide as one of them. Before the hole in the castle's wall one waits at its mouth, because nobody can be seen inside. Who has fallen is a small light at the side of the nearest friend until any of them gives him a heart or touches a small fairy: she gets up the nearest one who has fallen, and only if all stand she heals. The great fairy and the tent get up all of them. Whoever stands where a chest comes out of the floor or blocks rise steps out of it. Nobody is ever locked in: whoever is alone again in a place out of which only his friend could have thrown him stands where he came into the room. A room where several are has one or two enemies more for each beyond the first, never tougher ones and never more than six (`NovaPartyFoes.gml`), and the generator knows nothing of it: a seed is the same dungeon for one and for four.

**A tower of friends.** With three or four, lift somebody who stands still with a friend on his hands. The one at the bottom walks and throws. The others land together and can throw again. Whoever gets off takes those above along. Each throw goes the usual four tiles. A pair with a pot cannot join a tower.

`NovaPartyFriends` follows the hands from the bottom up. Each rider names the friend below in `NovaHeldBy`, and that friend holds him in `ItemHolding`. Only the lowest one in the air follows the arc and checks the ground. If he lands in a pit, he falls without losing a heart and the others land where he last had ground. The group `towers` in `tests/rules.py` tries both seat orders.

**Give rupees** appears beside the next page button as soon as the inventory opens. Press it to turn to Bags with the purse already chosen. If a friend needs to come closer, the purse says so. Confirm opens the amount when a friend on the same floor stands within 34 pixels. The nearest one with room in their purse comes first. The page buttons change friends, left and right choose a digit, up and down add or subtract that much. Both see their own money as before. On a shared phone both the inventory and the purse fit the part of the screen that belongs to the giver, even when the phone turns. Only the giver sees this page, with the two balances before and after the gift. Back cancels. Confirm gives once.

`NovaPurse` keeps the choice on the open inventory. Each step checks the same hero, even when another comes closer or takes their place. If the friend goes or the gift no longer fits, it stops. An infinite purse can neither give nor receive. Both amounts include what the counter still has to add or subtract. Confirm finishes both counts at once so the friend can spend the money at once. A gift counts as no pickup.

Of swords, clothes, shields, gloves, lamps and bows each wears his best one, and the others lie under it: `NovaUnder` in his `ItemData`, from the first time that somebody comes in. So whoever gives a sword away has the one before it again, whoever is given a better one keeps his own, and when somebody steps back all of his lie with the first one's. Whoever has always been alone has no such pile, and for him a lesser one is gone as it was. Of a pile of arrows, bombs or food each takes what he has room for, and the rest stays there for his friend. Whoever has a thing already walks over the second one, and it stays there too, also while the first one plays on alone (`NovaPartyBags_KeepsAll`). Nothing is ever lost between them and nothing is there twice: `rules hands N` lets them play thousands of hands with full bags and counts after each of them (`tools/stage/scripts/NovaRulesHands.gml`, the group `hands` of `tests/rules.py`). It says which thing is gone, where it was before and what both are doing.

An adventure that several have saved has the second one's bag in `NovaFriend`, and those of the third and the fourth in the list `NovaFriends`, each with its place. Whoever goes on alone keeps his things. Older versions pass over it. What the game writes down [at the stairs](MENUS.md#saved-at-the-stairs) has it as well: after an empty battery all have again what they came down with, and all but the first one are small lights until somebody plays them.

Whoever stands still beside a wall feels for himself whether air comes through it (`NovaDraught.gml`), so each may have an `oNovaDraught`. What one hears of the next room is what either of them would hear (`NovaListen.gml`).

## Trying it

```sh
python3 tools/beyond.py tour split-screen split-screen-again --pictures
python3 tools/beyond.py run python3 engine/tests/classic_map.py --keep build/party-map
python3 tools/beyond.py shot two --at 1:start --input 240:12:244 --shots 296,310,420 -- --second 300:1:306
```

`--input` is the controller in the first slot, `--second` behind `--` that in the second one, a PlayStation's. `--third` and `--fourth` are two more. The first one has to press something before, otherwise the second one's button makes that controller his. Commands of the stage run in the moment of the first one, `as 1 COMMAND …` in that of the second one, up to `as 3`: `--do "400 as 1 give Bow"`. `auto party` lets two bots play the adventure from here on, and `as 1 auto …` gives orders to the second one. `tests/whole_game.py … --heroes 2` lets them win the whole of it, and 3 or 4 as well.

To test a smaller party, use `--do "2 most 2"` before anybody comes. It limits both the number on one screen and the number over the internet.

`tests/system_seats.cpp` and `tests/world_party.cpp` hold the rules of places, moments and controllers, `tests/library_window_parts.cpp` those of the parts of a window, `tests/rules/together.txt` what the two do with each other in steps, pixels and hearts ([TESTS.md](TESTS.md)). What a script did wrong stands in the log with the hero in whose moment it ran.
