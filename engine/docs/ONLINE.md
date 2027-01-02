# Playing together

The same four pictures work at home and over the internet. The browser and Xbox UWP only offer play on one screen. The Xbox package can download the game, but the menu hides network play because the package lacks private network access. Network editions open a home invitation as soon as the host reaches the invitation page. [Stream privacy](MENUS.md#stream-privacy) hides the pictures and keeps the code out of the host log when opening the invitation. No socket is needed on the menu before that.

## At home

Guests send a short UDP knock to port 43877, on this computer and by broadcast. They ask again for the local networks every two seconds and try each network’s broadcast address. Windows chooses a temporary port for each guest. A knock includes the four numbers, a number for this visit and the player's chosen name. Other devices on the network can see it. Use a network you trust. Only the matching host answers. The host still has to accept a guest before the game sends any part of the adventure.

On iPhone and iPad the system publishes a Bonjour service called `_beyond._udp` with a fresh name. The phones also look for hosts through Bonjour. Other systems ask for the service on multicast DNS port 5353 from each local IPv4 address. They use only the address of the device that answered. A host tells a waiting phone where to knock on port 43878. On Android the multicast lock lasts until a host answers or the invitation closes.

Open **Online co-op** on each device, or **LAN co-op** on copies limited to the home network. Choose **Invite a friend** on the host. On the other devices choose **Join a friend**, turn the wheels to the same pictures and confirm. Each knock needs its own Yes on the host. A wrong code leaves the wheels where they were. After changing Local Network in Settings, return to the game to repeat the search.

If no knock arrives, check that the host allows the game to receive UDP on port 43877 on the home network. A guest network or a router with client isolation can keep neighbours apart. Use the main network where the devices can talk. Where both computers have internet play, they can also use **Over the internet too**. Discovery stays within the local network and needs no port forwarding.

Before a knock reaches the host’s screen, both games compare the wire version and a sum of the scripts, their generated tables and the game version. A different sum gives the same page as a different version. The numbers in a packed adventure only make sense with those tables. Each package build prints the sum before the game adds its version. The release checks those sums before signing the Android app.

## Over the internet

On builds with internet play, the first main menu after the opening adventure asks once. **Stay offline** is selected first and keeps LAN available. **Enable online play** permits internet invitations and public matchmaking. Neither choice contacts Epic. **Privacy** explains what is shared before a decision. **Options > Game > Online play** opens the same choice. The device keeps its existing `[Together] Internet` setting in `options.ini` (0 or 1). Statistics and outfit sharing have independent answers.

A guest looks at home for 2.5 seconds before trying the internet. An answer at home ends the search, even a refusal. A player can also invite from Pause before seeing the first menu. The same choice then applies. If opening an internet invitation fails, **Try again** keeps the four pictures and everyone already playing at home.

## Open dungeon trial

[Open dungeon](../../docs/OPEN-DUNGEON.md) uses Epic for discovery, membership and relayed traffic. One player runs the game. With online play enabled, **Find a game** works without a friend code. Only **Play now** starts public matchmaking. This lets the device start a game or keep a checkpoint and take over for this visit. The last departure ends the run. The staged trial uses an inherited loopback socket. It cannot reach a public lobby.

On Linux with the game data already available, run these from the project directory. Keep both game processes and the relay in the same private network namespace. The helper chooses temporary ports on loopback. The trial never uses a shared invitation code. Keep the two game windows and the service in one private network namespace.

```sh
DO_NOT_TRACK=1 python3 -B tools/beyond.py build --jobs 1
DO_NOT_TRACK=1 python3 -B tools/beyond.py build --jobs 1 test_net_open test_net_open_lobby test_net_open_guests test_net_open_load
bwrap --unshare-net --bind / / --dev-bind /dev /dev --proc /proc -- env DO_NOT_TRACK=1 python3 -B tools/beyond.py run python3 -B engine/tests/open_dungeon.py --cut sale
```

Change the last argument to reproduce these cases. Each run prints the folder with the separate game logs and whole frames.

| Arguments after `open_dungeon.py` | What happens |
| --- | --- |
| `--menu --size 1280x960` | Read Privacy at the first menu, allow or decline internet play, check the saved choice, then hold Confirm, change the boss setting and back out. Two separate launches start the first game automatically with each boss choice. Compare every profile with the ordinary menu. |
| `--cut door` | The host leaves as the guest enters a doorway. The survivor goes to another floor. |
| `--pickups` | Only the guest opens a key chest, runs through two rupees and a heart, buys a second key, then unlocks a block and a door. Both games must count 0, 1, 2, 1, 0 keys. Check that the repeat of a purple rupee pays once and the host keeps the same health and purse. |
| `--boss 3`, `--boss 7`, `--boss 11` or `--boss 13` | Both fight the boss of that floor as a group, and only the host strikes. The boss of the guest has to fall at about the same time. |
| `--cut sale` or `--cut hard` | The guest asks to buy a potion. The host agrees to leave or the parent kills the process before any goodbye. |
| `--cut return --fight` | Only the guest can hit the target. Both see its energy and the shared key. The former host comes back as a guest on a different floor. |
| `--late` | Start the second game only after the founder has paid. It can still claim its own drop and buy its own potion. |
| `--fight --measure` | Draw every step on two software renderers. Report the intervals from the shop to the sword swing separately from startup. |
| `--fight --measure --crowd 772 128 118` | Repeat with 30 native guests in room 4 on floor 3. Refuse a 33rd socket. All 30 must see the handoff before leaving. |

`engine/tests/open_alone.py NAME` is started in the same way. One public game plays alone against a relay of its own, and nothing that somebody else does needs a second program:

- `floors`: two games of the same run go through all floors, one of them with a full bag and backwards. Rooms, dice and everything on the floors except the wares have to be the same.
- `shop`: a potion is bought while every answer takes 90 steps longer (`NovaOpen_Late`). Link waits, speaks to the shop again or leaves. Each time he gets one potion for its price, and a chest opens afterwards.
- `foes`: five enemies fall within a moment, by a sword, fire and ice. The host has to know of all their energy.
- `mace`: one of five soldiers is hit a little, and they stay until all of them are beaten.
- `echo`: Link takes 8/7 hearts from an enemy, which the host cannot count exactly, and it flies back once for each blow.
- `hidden`: somebody else strikes enemies that lie in the ground or cannot be seen.
- `again`: two players beat a room and come back after a minute, which the host's clock skips (`NovaOpen_Minute`). Its enemies are there again, and both games know them by the same names.
- `shut`: somebody else clears a room with a single door while Link comes in, and he has to get out again.
- `puzzle`: Link steps on the switch of a room, and the host has to know it. Then somebody else has solved a room before Link comes: its door stays open, and the chest under its block is there.
- `key`: five enemies carry the key of the room. Once Link has one of them all others are gone.
- `loose`: a key lies openly on the floor, as the floor was made with it, and Link walks onto it.
- `bag`: more bombs and arrows lie at the feet of somebody who has as many as he can carry.
- `pile`: Link runs through rupees, hearts and magic over a slow line, and nothing may lie behind him again.
- `late`: a chest waits for its turn, and Link leaves a chest and bombs behind before the answer comes. They are his all the same.
- `leaves`: Link takes rupees, beats all five enemies of a room, takes more rupees and walks out before the first answer. All of it counts.
- `ahead`: Link goes through a door. While the next room comes into view it has to be as the others have left it: untouched, cleared, with one enemy less or full again.

**Players who play by themselves** find what nobody has thought of. Start `engine/tests/open_bots.py 41 42@10 --delay 100` in the same way: three of them in each of two runs, the second one from floor 10 on, and everything takes 100 ms from one to the other. They play five times as fast as people, so five minutes of play take one. Each game [compares what is around Link with what the host knows](../tools/stage/scripts/NovaOpenAudit.gml).

- A script that fails, a game that ends early, or a room with other things for another player is wrong, and the test fails.
- A doubt is something that has been different for some seconds. It can be a mistake or only the slow line, so read the log of that player around this step.
- The last lines say how long the answers took. Compare them with those of the program before a change.

[The native checks](../tests/net_open.cpp) cover arrival order, progression and takeover without a renderer. Run `build/test_net_open_load --ten-minutes` for ten simulated minutes per layout, including delayed and dropped packets. [The SDK adapter](../net/epic_open.cpp) has a second, independent offline test in `test_net_epic` with the SDK headers enabled and **no arguments**. The offline test cannot confirm that a particular live deployment permits the required operations.

**Only with explicit permission for live tests.** Start the Two homes workflow on the branch under test with only `open_dungeon` selected. It uses two disposable profiles, a random rules number and a dedicated two-seat test bucket. [The pair](../tests/epic_open.py) checks automatic discovery, relayed connections, two acknowledged route changes, the departure of the first host, the survivor serving the same routes and final exit. The runner logs fixed milestones and numeric stages and result codes. The [stage list](../net/epic_room.h) identifies a failed step without logging the players or the lobby. This exercises the service and protocol with two clients. Measure 32 real devices separately before claiming that capacity has been demonstrated.

## Build

A normal build needs no Epic files. To include internet play, unpack the Epic Online Services C SDK 1.19.2.1 outside the repository. Point CMake at the directory containing `Include` and `Bin`.

```sh
cmake -S engine -B build -G Ninja -DBEYOND_EOS="$SDK"
cmake --build build --target beyond
```

Set `-DBEYOND_EOS=` to turn it off again. Only the net library and its service test see the SDK headers. The executable starts even when the runtime library is missing. The menu uses `epic_compiled()` to show the internet choices in every SDK build. The first invitation or search checks the settings, loads the library and starts the service. Missing files are reported then.

| Platform | Runtime library |
| --- | --- |
| Linux x86-64 | `libEOSSDK-Linux-Shipping.so` beside the program or in its `lib/` folder |
| Windows x64 | `EOSSDK-Win64-Shipping.dll` beside the executable |
| macOS | `Contents/Frameworks/libEOSSDK-Mac-Shipping.dylib` |

In a mounted AppImage the game copies the library's pages into its own memory before starting Epic. Steam can then remove the mount while the game is still saving and leaving the lobby.

On Windows the program loads the DLL by its full UTF-16 path. It first loads `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll` and `MSVCP140.dll` by their full paths if they are beside it. Windows looks in its system directory for dependencies.

For a package, supply `EOS_PRODUCT_ID`, `EOS_SANDBOX_ID`, `EOS_DEPLOYMENT_ID`, `EOS_CLIENT_ID` and `EOS_CLIENT_SECRET` in the environment when configuring CMake. If any is missing or empty, none go into the program. CMake generates a private header in the build folder. No settings file ships with the game. A player can extract the values from the binary, so use a player client with only the permissions for lobbies. Keep the settings, SDK and device store out of git and logs.

Run `beyond --online` alone to check a package. It loads the library and looks up every function the game needs, then checks the built-in settings. It prints one line and exits with 0 for success or 1 for failure. It opens no window, does not initialize Epic and makes no network requests.

For a local test, `--online FILE` replaces the built-in settings. Give each key one line with an equals sign and its value without quotes. This also works when the build has SDK support but no settings.

## Who sees what

Epic sees the network address, the device login and the product user ID it assigns. The SDK keeps a random identity on the device. No account is needed. The game uses no overlay, social presence or voice chat.

The host opens a public lobby. The lobby takes its size from the game (`Party::most_apart`). There is room for the host and three friends. Since version 3 the copy of the game carries the key and values of each translated text. The same code works until the host leaves. A full lobby has room again as soon as a guest goes. Its ID reserves the code of four things. The code is a public search attribute and the bucket gives the wire version and the sum of the rules. Other players using this service can find the lobby. A guest searches for the code and version, then tries without the version to explain a mismatch. Anyone who finds the code can knock. The code and the name are no proof of identity.

Each guest opens a Beyond socket to the host. Guests do not open connections to each other. The host checks membership before accepting and replies to the guest’s greeting. They exchange short names there. The names are not public lobby attributes. A direct connection can reveal each player's network address to the other, even before the host answers. If a direct connection fails, Epic can relay the traffic. The SDK handles transport encryption.

The host can refuse each knock separately. Only after Yes and its receipt does the host send the adventure. The guest receives the running game, including the host's game settings. Only the host owns the save. Packed state travels in reliable ordered pieces. Button packets may arrive out of order or go missing. Each carries recent button history too. Fresh buttons flush right after each step before drawing waits for the display, and intermediate refreshes keep reading incoming packets. On Epic each end sends at most 64 such packets per second to each friend through a leaky bucket so display refresh jitter does not hold back steps. Lowering the input delay waits for an unchanged step so quick taps are not dropped, and a playing guest more than one step behind catches up by one extra step per frame. Each packet from the host carries the buttons of all the other players.

[Online outfits](../../docs/CUSTOM-FILES.md#playing-together) is off by default. With it on, each player can receive pictures and can choose one outfit to send. The host must take part too. The host can pass a picture to any consenting guest, including later arrivals. There is no way to take back a copy another person has kept.

Version 5 has a separate optional packet for outfits (`net/outfits.cpp`). The two ends must agree for this visit before any pixels go out. Each picture is the 128 × 448 sheet and optionally a 4 × 15 palette in RGBA, with the colours under fully transparent pixels cleared. The game sends no PNG file, path, other sheet or song. It keeps received pictures in memory. The host accepts a picture only for the sender's own place, checks its size, then packs it anew for each consenting friend. The transfer yields to the game copy and the buttons. If it does not finish, play continues with the usual hero.

## Lifetime

Use one meeting for the life of the program. Step it every picture with time in seconds, even after leaving. The meeting and all its wires share a single SDK tick for that time. A canceled operation may still finish. If it made a lobby or joined one, the meeting first destroys or leaves it. A new request waits for this cleanup. The guest cannot inherit the lobby when the host disappears.

The host keeps one wire per guest. Place 0 belongs to the host and places 1 to 3 can hold guests. A knock takes the lowest free place. Its visit number changes even when a new guest has the previous name. Each wire has its own queue, clock and relay status. When a guest leaves, the wire closes and the place stays marked as gone until the session calls `part`. The old wire cannot reach a new guest in that place. Everybody else keeps their place.

With several guests the others play on after one second of silence on one line. A guest who can still send but hears nothing asks whether the host is there. The host waits for buttons again before counting that guest as back and sending a fresh copy. After a copy the host says nothing until the first buttons come. So a guest who has just taken one sends them at once and does not ask, however long this device needed.

During play a line closes after ten seconds of silence. While a new copy of the game is arriving, and in its first two seconds of play, the wire allows up to thirty seconds of silence. A page that waits for shaders takes no steps, but it steps the meeting, so the line stays. Whoever waits for such a program reads the same as when the line is silent. After two minutes the other one counts as gone. The host can play on alone. The guest returns to the main menu. An earlier notice from the service that the other player has left can end the wait sooner.

## Try it

Build `test_net_epic` and put the runtime library in the same layout as for the game. With no arguments the test checks the offline path. In an SDK build it also runs a four-place lobby with a stand-in for the service, without loading the runtime. It delivers several knocks at once, replaces the middle guest and checks each wire separately. For a live check, run the following in separate terminals. On Linux use a separate writable `HOME` and `XDG_DATA_HOME` for each process so they have different device IDs. The second command takes the four numbers printed by the first, separated by hyphens.

```sh
build/test_net_epic --online "$SETTINGS" invite
build/test_net_epic --online "$SETTINGS" join "$CODE"
```

Set `BEYOND_TEST_ONLINE_RELAY=1` for both processes to test without a direct connection. Check that both report `Internet connection relayed`.

Ctrl-C leaves the meeting. Each end sends 1,000 small packets at 60 per second and echoes the other end's packets. The guest also checks every byte of 768 KiB of reliable data. Times are seconds since that process started. The report gives missing and repeated packets, round trip times and the path in use. On Mac the test pumps the native run loop that SDL normally services with window events.

Add `cut5` or `cut40` to both commands to withhold game packets for five or forty seconds after four seconds of play. The SDK keeps ticking. For a crash, give the survivor `gone` and kill the other process after the guest verifies the block. Use `refuse` on the host with `refused` on the guest to test No. A guest can also expect `no_game`, `other_version` or `full`. Either player can use `cancel` to go back during sign-in, or `no_connection` to test a machine without a network.

Test the lobby on Linux with separate device homes under the build directory. These tests contact the real service.

```sh
python3 engine/tests/epic_four.py build "$SETTINGS"
python3 engine/tests/epic_four.py build "$SETTINGS" --order 123 --relay
```

The first command tries all six arrival orders. Order 123 also tries two knocks at once, refusal and a second try, a fifth player, replacing the middle guest and eleven seconds without traffic on that line. The test host then closes that line explicitly. Each guest echoes its own stream of 80-byte reliable packets. Each end prints a sum every 60 packets. The test compares sums after arrivals and departures and checks that all remaining guests see the host go. These are packet sums. The game has its own checks for the state of the adventure.

To test a mounted AppImage offline, run the game with `--hidden` and `BEYOND_TEST_ONLINE_PAGES=1`. After the log says `Online pages ready.`, the test can end the mount process. On the way out the game touches every readable page of the library and logs `Online pages read.` on success.

For a poor line, run `python3 engine/tests/online_four.py --fault journey --delay 120 --loss 5 --seconds 600 --timeout 2400` with the staged game. Add `--hd` for HD-2D. Three friends join at 0, 40 and 120 seconds of play. One leaves and comes back, another falls silent for twelve seconds and comes back. The programs compare the adventure every second and check who needed a copy.
