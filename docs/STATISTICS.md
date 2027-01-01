# Statistics: what we count, and what for

A number is counted because it answers a question on which somebody acts. Everything goes to the owner's own [Umami](https://umami.is), `umami.saschb2b.com`.

| Website in Umami | ID | Host in the reports |
| --- | --- | --- |
| The page on GitHub | `a6d39055-3396-4ebc-8686-1779db6378f3` | `saschb2b.github.io` |
| The game | `dc9e84a7-e431-499d-b892-8a64882aa8dd` | `dungeons-of-infinity-and-beyond.saschb2b.com`, a name that leads nowhere |

## What Umami knows of a visitor

- **From the address (IP):** country, region and city. Then it forgets the address, and the server in front of it keeps no log with addresses either.
- **From what every browser says:** its name, the system, whether that is a computer or a phone, the size of the screen, the language, and which page led to ours.
- **What holds the events of one visitor together** is a number that it makes of address, system and month. The next month brings another one. There are no cookies and no ID of ours.

## The website

*Where do visitors come from, which button do they take, which download, and does whoever takes "Play in browser" get into the game?*

The language menu remembers a manual choice in this browser under `beyond.pageLanguage`. The page uses it before loading the film. Nothing is sent to count a choice.

Every page has a script for this, [statistics.js](../web/statistics.js). It comes before those of the page and only listens, so nothing waits for Umami. It sends nothing from any other address than `saschb2b.github.io`, nothing from a browser that asks for it (*Do Not Track* or *Global Privacy Control*), and nothing from one in which the owner has once called `localStorage.setItem('umami.disabled', 1)`. The tag is the version of the game that this website was made for.

Umami has a script of its own for websites. We do not take it, nor any other from elsewhere: what the game has saved in a browser belongs to every page of `saschb2b.github.io`, and a script on one of them could read and delete it.

| Event | When | What it says |
| --- | --- | --- |
| a view | A page is opened | |
| `go-play` | A link to the game in the browser | `from`, and `platform` if it is the button for one |
| `download` | A click on a download link, including a direct CIA or VPK link. The site cannot see a QR scan or whether the download finished | `platform`, `file`, `version`, `from` |
| `outbound` | A link that leads elsewhere | `to`: `github`, `releases`, `issues`, `changelog`, `guide`, `sidestore`, `altstore` or the name of the host. `from`, `platform` |
| `navigate` | A link to a part of the same page | `to`, `from` |
| `screenshot` | A picture is opened | `file`, `from` |
| `play-start` | A visitor starts the game, or an installed app starts it by itself | `kept`: whether the original is in this browser already. `app`: whether it was opened from the home screen |
| `play-loaded` | The original has arrived. Not told if it was there | `seconds` since the start |
| `play-open` | The first pictures of the game | `seconds` since the start |
| `play-failed` | No game came of it | `what`: `network`, `server` (PortMaster does not answer), `original` (it is not the file we know), `program` (one of our files is missing), `webgl`, `storage`, `stopped` (the program ended) or `other` |

- `from` is `nav`, `hero`, `footer` or the `id` of the section in which the link stands. `platform` is what the visitor has chosen beside it. Both are found by what a link points to and by where it stands, so a new page needs no marks for them.
- The trailer counts as `outbound` to `youtu.be`, `from` `hero` or `trailer`, though it plays on the page: a link to it is what stands there without JavaScript. Nothing is asked of YouTube before that click.
- Umami lists every value that it has got. So times are one of 1, 2, 3, 5, 10, 20, 30, 60, 120, 300 and 600 seconds, rounded up.
- A page tells something of its own with `window.tellUmami?.('play-open', {seconds: 4})`. The question mark matters: whoever blocks the script plays all the same.
- No link waits for Umami's answer before it leads anywhere. The browser brings the message there after the page has gone, too.

**In Umami:** *Funnel* with `go-play`, the path of `/play/`, `play-start` and `play-open` shows where people get lost. *Events*, tab *Properties*, shows `platform` of `download`, `to` of `outbound` and `what` of `play-failed`. *Overview* has where they come from. The filter `tag` compares two versions.

**To try it:** `python3 -m unittest tests.host.test_website` clicks through the home page in Chrome, with a stand-in for Umami. Nothing is sent from `localhost`.

## The game

It answers these questions. An event that belongs to none of them is not sent.

1. Where does it run well, and where not?
2. Where does it end badly?
3. Does everybody get in, and do updates arrive?
4. How far do people get, and what stops them?
5. Do they come back?
6. What do they play with?
7. What do they see besides the floors?
8. Which languages do they speak?

### The question before all of it

The game asks once, before the main menu is seen for the first time: *May the game send anonymous statistics?* "No" is chosen, B and Escape mean No, and before a Yes nothing is sent. The page shows everything that is sent, in words. `Options > Game > Statistics` opens it again and changes the answer, which lies in `options.ini`, `Send` under `[Statistics]`: 1 for yes, 0 for no. Anything else means that nobody has answered.

**At the very first start the question comes after the adventure.** There the first touch on the title leads straight into the forest, without any menu ([MENUS.md](../engine/docs/MENUS.md#the-very-first-start)), and nobody can say yet what they think of the game. The question and the main menu come when this adventure is over or left. Whoever starts over at once is asked when they come to the menu, and whoever ends the program in the middle of it at the next start.

**Until somebody has answered, what there is to tell waits on the device:** in `statistics.txt` beside the options, in a browser only in the memory of the page. After a Yes it goes, after a No it is deleted at once. So a program that crashes in the very first adventure can be known at all, but only if its player says so.

The page and its words are in `game/scripts/NovaStatistics.gml`. Whoever changes the table below changes them, too.

### What is never sent

Names, accounts, an ID of the player, of the installation or of the device, anything that somebody has typed, files and their paths, saves, the log, the model of the device, serial numbers and the versions of system and driver. No number holds the starts of one player together. Whoever plays again is only known by what the game itself says: "last played 2 to 7 days ago".

### Every event

An event comes from a place. Umami shows it as the path of a page, and coming there is a view:

| Path | Where |
| --- | --- |
| `/title` | The title and the menu |
| `/floor/00-forest` to `/floor/13-agahnim` | The floors, in their order: `forest`, `castle`, `basement`, `prison`, `catacombs`, `sewers`, `village`, `lanmola`, `ruins`, `temple`, `mines`, `moldorm`, `fortress`, `agahnim` |
| `/tent` | A Save Tent |
| `/village/arcade`, `store`, `pub`, `library`, `elder`, `old-lady`, `house`; `/mines/store`, `house` | The houses. `house` is every one without a name |

In split-screen play the page and its `pace` follow the first hero. A friend on the same device can use a shop or a machine in another room. Its event names that room, even if the first hero never went there. An online guest does not send a second copy of the host's events.

Behind it stands how the game is shown: `?view=flat`, `low`, `medium`, `high` or `best`. With everything goes:

| Field in Umami | What it is here | For example |
| --- | --- | --- |
| Browser | The graphics chip | `Mali-G31` |
| OS | The system, without its version | `ROCKNIX`, `Windows`, `Chrome on Android` |
| Device | `handheld`, `computer`, `phone`, `console` or `browser` | |
| Screen, language, tag | The size of the picture, the language of the system, the version of the game | `640x480`, `en`, `3.0.0-beta.2` |
| Title | Chip and system once more, together | `Mali-G31, ROCKNIX` |

What happens there has a name:

| Event | When | What it says | Question |
| --- | --- | --- | --- |
| `start` | The title has led on, into the menu or at the very first start into the forest, once in a start of the program | `days` since the last adventure on this device: `never`, `today`, `1`, `2-7`, `8-30`, `31+`. `adventures` that were begun on it: `0`, `1`, `2-5`, `6-20`, `21+`. `before`, how the last start ended: `ended` by itself, `closed` in the background, `cut` while the game was open, `early`, before its first picture, `crash`, `none` if there was none, on Android also `memory`, because there was too little of it, and `hung`, because the game did not answer any more ([Android notes that down](#how-it-is-sent)), or `unknown` in a browser. `seconds` until the first picture. `shaders`, for how many seconds shaders were translated, also while the original came. `drawn`, how many milliseconds a picture of the rooms takes the graphics chip, as it was measured last, or 0 without the HD-2D view. `control`: `keys`, `mouse` (somebody has clicked to get there), `touch-stick` or `touch-pad` (with what one walks on the glass), `nintendo`, `xbox`, `playstation` or `steam`. `picture`, what is chosen for it: `auto`, `low`, `medium`, `high`, `best`, `flat`. `blur` and `vibration`, 0 to 10. `speaks`, the language of the game: `de`, `en`, `es`, `fr`, `he`, `it`, `ja`, `ko`, `nl`, `pl`, `pt-BR`, `ru`, `tr`, `zh-Hans`, `zh-Hant`, or `own` for one that somebody has put into the folder `texts` beside the saves, because the name of their file is not sent. `instead`, the language of the device if the game speaks another one, or `none` | 1, 5, 6, 8 |
| `pace` | A place is left after 5 seconds or more, and the player has not limited the game to fewer than 60 pictures a second | `fps`, how many pictures a second there were, `lowest`, how many in its slowest stretch. `longest`, how long one picture stood still, `loading`, how long the first one took, both in milliseconds. `minutes`. `by`, what took longest if it was 100 ms or more, [as in the log](../engine/docs/PLATFORMS.md#what-a-device-says) | 1 |
| `cut` | The start before has not ended by itself: somebody ended it from outside, or the battery did | `minutes` since it began. The place, the quality and the version are those of that start, and its `pace` comes before it | 2 |
| `crash` | The same, and its log says that the program has crashed, or Android does | `minutes` | 2 |
| `install` | The original has arrived at the first start, or the player has given up | `from`: `network` or `file`. `seconds`. `arrived`. `problem`: `none`, `network`, `server`, `missing`, `certificate`, `broken-off`, `no-way` (nothing on this device can load), `space`, `writing`, `wrong-file`, `busy` | 3 |
| `update` | A new version was loaded, or not | `to`, the version. `problem`: `none`, one of those above, `start` (it does not start on this device) or `other` | 3 |
| `adventure` | A new one begins in the menu, or with the very first touch. Who begins again at once does it with the same choice, so that only `leave` tells it | `hero`. `bonus`: `none`, `rupees`, `slot`, `heart`, `shield`, `rod`, `orbs`, `antidote`. `challenges`: `explorer`, `hero`, `second`, `master` or `own`. `level`, the sum of them. `control` as above: what the hands are on when it begins, which can be something else than at the start | 4, 6 |
| `death` | An adventure is over | `by`, who or what took the last heart: a word for an enemy, or `spikes`, `spike-block`, `bomb`, `fall`, `curse`. `minutes` that the adventure had. `hearts` that there was room for. `bosses` that were beaten | 4 |
| `boss` | A fight is over | `name`: `armos`, `lanmola`, `moldorm`, `agahnim`. `won`. `seconds`. `hearts` that were left | 4 |
| `victory` | The game is won | `hero`, `challenges`, `level`, `minutes`. `helped`, whether the infinite hearts or rupees of Options > Accessibility were on | 4 |
| `leave` | An adventure is left in the pause menu | `to`: `again`, `title`, `desktop`. `minutes` | 4 |
| `tent` | A Save Tent is left | `to`: `on`, `title`, `desktop` | 5 |
| `continue` | The saved adventure goes on | `days` as above. `floor`, the last one before the tent, or the one that begins again. `from`: `room` for a pause or room entrance, `tent`, or `stairs` if the game was ended from outside in the middle of a floor ([how that is saved](../engine/docs/MENUS.md#saved-at-the-stairs)) | 2, 5 |
| `shop` | The last local hero leaves a room with a shop, including by quitting from the pause menu | `bought`, how many things were bought at all its tables during this visit. Browsing costs nothing and a return visit starts at zero | 7 |
| `game` | A machine that somebody has played is left | `game`: `claw`, `poker`, `mothula`, `pitfall`, `zerberk`. `result`: `won`, `lost`, `even`, or `played` where there is nothing to win | 7 |

Umami lists every value that it has got, so numbers come in steps: seconds as 1, 2, 3, 5, 10, 20, 30, 60, 120, 300, 600, minutes as 1, 2, 3, 5, 10, 20, 30, 60, 120, 300, pictures a second as 5, 10, 15, 20, 25, 30, 40, 50, 60, milliseconds as 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, and those of `drawn` as 1, 2, 3, 5, 7, 10, 15, 20, 30, 50, 100.

The scripts tell what only they know (`game/scripts/NovaTell.gml`), the program the five rows after `start` (`engine/app/statistics.cpp`). A host test compares both with this table.

### How it is sent

- **Nobody waits for it.** Most systems have to start a program for a message (`curl` or `wget` on handhelds). That happens while a page lies over the game or the title is open, with everything at once that has collected, at most every 20 seconds. The last message goes when the game is closed. On Android and in the browser one goes each time the player leaves the game for something else, because it may be ended there without a word.
- **Without a network** the last 60 events wait in `statistics.txt` beside the options, with their time, and go at a later start. After three tries that fail, this start leaves it at that. A No deletes the file. A browser keeps nothing.
- **Many handhelds end a game without telling it.** So the file always holds how the place ran until now and that the program came to its end there. If it ends by itself, both are taken out again. If not, the next start sends them, and `cut` becomes `crash` if the log of the start before has the line for it.
- **Android notes down itself why an app ended.** The game asks for that at its next start and makes one of its own words of it: `memory`, `hung` or `crash`. Nothing that Android has written there is sent. It only stands in the log on the device.
- **Before anybody has answered** everything waits in the same file, and [a No deletes it](#the-question-before-all-of-it).
- **The times keep events in order.** As the game adds events to its queue, it gives them timestamps at least one second apart, even when they happen in the same step. They can arrive together in one message.
- **One start is one visit:** Umami gives a word back that all further messages carry.
- **Who is not counted:** every start with a folder of the game in the command, every one with an option for tests, builds of our own (version `dev`), and in the browser every page that is not on `saschb2b.github.io`. They do not even ask. `DO_NOT_TRACK=1` in the environment does the same for a player.
- **The benchmark** (`Options > Display`) is not told either: not that somebody has started it, not its places and not how fast they ran. While it goes on no message leaves the device.

### What to look at in Umami

*Browser*, *OS*, *Device*, *Pages* and *Languages* count views alone. As filters all but *Languages* reach the events, too, and a filter is how one compares two chips or two versions (*Tag*).

| Question | Where |
| --- | --- |
| 1 Does it run well? | *Events > Properties*, `pace`, `fps` and `longest`. Filter: Browser is `Mali-G31`, Path begins with `/floor/06`. `by` says what to repair. Whether a chip got the quality that it can do: `start`, `drawn` beside `?view=` in the path. A picture has 10 |
| 2 Does it end badly? | *Events*: `crash` and `cut` against `start`, filtered by Tag. *Properties* `minutes`. The path says where. *Properties*, `start`, `before`: `early` is a start in which nobody came as far as the title. `continue`, `from`, filtered by OS: how often an adventure was cut off and goes on |
| 3 Does everybody get in? | *Properties*, `install`, `problem`, filtered by OS. `update`, `problem` |
| 4 How far do they get? | *Funnel* over the paths `/floor/00-forest`, `/floor/01-castle`, `/floor/03-prison`, `/floor/06-village`, `/floor/07-lanmola`, `/floor/11-moldorm`, `/floor/13-agahnim` and the event `victory`, with a window of a day. *Properties*, `death`, `by`, filtered by the path of a floor. `boss`, `won`, filtered by the same |
| 5 Do they come back? | *Properties*, `start`, `days` and `adventures`. `tent`, `to` against `continue` |
| 6 What do they play with? | *Properties*, `start`, `control`, `picture`, `blur`, `vibration`. Up to 3.0.0-beta.3 `control` says `touch` for the D-pad on the glass, the only way to walk there was. From beta.4 on whoever has not chosen has the stick. Up to beta.4 `keys` also stands for the mouse. From beta.5 on `control` of `adventure` says what people play with, that of `start` only what brought them to the menu |
| 7 What do they see? | *Pages*, `/village/`. *Properties*, `game` and `shop` |
| 8 Which languages? | *Languages* has those of the devices. The game takes that one by itself if it has it, so what stands high there and is not in the game is the next one to translate. *Properties*, `start`, `speaks`: in which ones it is played. `instead`: who has a French device and plays in English all the same, or has to |

An adventure can take more than one evening, and each of them is a visit. A funnel sees only what lies in one visit, so it shows where people stop for the day. `death` and `leave` show where an adventure ends.

### To try it

- `engine/tools/tour.py statistics --pictures` goes through the page that asks. `statistics-told` and `statistics-rest` play an adventure with a death, a tent and the way back, machines, a shop and two bosses, `statistics-hands` changes from keys to a gamepad. They compare all that a stand-in for Umami gets with a list.
- `python3 tools/beyond.py tour statistics-shop statistics-shop-together statistics-shop-apart statistics-shop-privacy` checks offers, a purchase, return visits, leaving for the desktop, two heroes on the same floor and in different houses, and changing the answer in a shop.
- `BEYOND_STATISTICS=http://127.0.0.1:PORT/answer` lets any start ask, and send to that address, also one with a folder and options for tests. `engine/tests/bad_server.py` is such a server.
- `build/test_app_statistics` asks what decides, without a network and a clock.
- **Never try it with the real Umami.** What has to be tried there has the name `check` and the path `/check`. Umami takes a program for a robot when words like `check` or `server` stand in its `User-Agent`, answers without `cache` then, and forgets the event.
