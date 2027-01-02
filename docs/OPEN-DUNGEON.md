# An open dungeon for up to 32 players

**Find a game without an invitation.** Join an open dungeon automatically or start one when there’s no game to join. Keep going with a new host when the first one leaves. The last departure ends the run.

After enabling online play, choose [Online co-op > Find a game](PLATFORMS.md#with-friends). The [four friends’ adventure](DIRECTION.md#together-up-to-four-in-one-adventure) keeps its own invitations and saves. The 32 places include the host. The [local pair](../engine/docs/ONLINE.md#open-dungeon-trial) uses two game processes and up to 30 simulated guests. A full live session has yet to be demonstrated.

## What runs today

- The [public play page](../game/scripts/NovaOpenMenu.gml) has one **Play now** button. It lets this device join, start a game or take over while playing. Boss fights start on **Solo**. Players can opt into a group of up to four before connecting. One player runs the adventure. Epic handles discovery, membership, change of owner and relaying. No project game server is required.
- The [host](../engine/net/open_dungeon.cpp) decides routes, key use, damage and personal claims. Each device [builds a floor](../game/scripts/NovaOpenFloor.gml) from the run and floor number, so nothing that one player owns or has seen before may move the shared dice. Only the wares in the shops differ. The device handles its own camera and controls, and shows the other heroes in its room. They cannot push each other. [The game](../game/scripts/NovaOpenDungeon.gml) sends requests from actual pickups, chests, shop offers and doors.
- The [packet handler](../engine/net/open_peer.cpp) rejects stale visits, owners and revisions. It sends a checkpoint to up to two guests every two seconds and on a transaction. Whoever has confirmed the last one only gets what is new since then. A whole copy goes out at first, after every change of the roster, and again half a second later if one is not confirmed. On Epic, a receipt waits for both copies when two guests are designated. What somebody asks for while a copy is on its way waits with the host and goes into the next one, so nobody is passed over in a busy fight. A guest who has not confirmed for two seconds, for example because the phone sleeps, holds nobody up: the run goes on without them, and for at least a minute they get no copy and cannot take over. A new owner needs a service notice and a loaded copy. A disconnected player cannot appoint themselves by waiting. The service remembers the latest confirmed transaction even when the guest who loaded it leaves. If the host then disappears and only a stale copy remains, the run stops instead of reversing a purchase. A [broken or full line](../engine/net/epic_relay.cpp) concerns one player: everybody else plays on, and a second later it is opened again. Whoever comes or goes holds nobody up either. The run goes on with the last agreed roster until the owner has written down the new one. Only a change of owner pauses it.
- The [loopback service](../engine/tests/net_open_lobby.cpp) and [offline SDK tests](../engine/tests/net_epic_open.h) need no account. A separate [live test](../engine/tests/epic_open.py) requires permission and uses a different bucket.

**Picking things up together.** A room has one route key at the most, in a chest or a pot, with an enemy or on the floor. Its place may differ from game to game, for example where the enemy fell, but it counts once for the whole party. As soon as somebody has it, it is gone for everybody else: the chest is open, and nothing falls out of the pot or the enemy. Only the one who opens the chest holds up the key. If a room is cleared and nobody has the key yet, it lies there for whoever comes later. A shop still sells to each player separately. The buyer pays and the shared ring gains a key. A locked door or key block takes one key for everyone. Hearts and rupees belong to whoever picks them up. Several touched together leave the floor together, and everything that the hero touches while an answer is on its way goes in the next request. Health and money change only when the host confirms it. What counts is where the hero stood when he touched something. Until the host hears of it he may have run on or gone through a door, and it is his all the same. What the host does not confirm lies there again. A chest waits for its turn while something else is on its way, as long as the hero stands before it. If he leaves the room before an answer, what the host has given him waits there for him, and nobody is asked a second time.

**Watching another player move.** Each game draws the steps between the last two positions it received over at most three game steps. It stops at the last known position. A teleport, a different room or a new visit starts fresh. This affects only the picture. The host can keep sending positions while it waits for a backup to confirm changes to items and doors.

**Walking through a door.** As soon as the hero steps into a doorway the host sees him in the next room and says how the others have left it. So it is like that while it comes into view: whoever has fallen is gone, doors are open, a key that somebody has is not there, and enemies that are back after a minute stand there. What a switch or a torch sets off waits until he is in. Friends whom he leaves stand still until their room is out of sight.

**Boundaries.** Combat shares damage and clears. What an enemy loses, by a sword, fire, ice or magic, waits with the room until the host has it, also when the enemy has fallen by then. All that waits there goes in one request, so a sword that swings round among five is known as soon as a single blow. It also follows the hero through a door: blows, rupees, hearts and a key that still wait for the line are sent from the next room, and if he had beaten everybody, the last one counts as cleared. Enemy movement, collision and random draws still run on each device. The host trusts players to report their offers, what they can pay and their attacks. A price, a shelf and a purse hang on what somebody owns, so it compares none of them. A checkpoint keeps the host’s records, not a complete running copy of every floor or a crashed client’s renderer and script state. The local harness can reconnect an old host in-process. Whoever leaves and comes back to the same run begins again with nothing on their own device, so the host forgets them as soon as they are gone. The record does not grow with the number of visitors. Cold restoration, landing visits, lending gear and moderation remain future work. The scenes and rules below describe the goal.

## One descent we want to support

**The first minute.** Ada opts into public play. She’s first, so her device starts the game. She steps into the storm. Bea chooses Find a game and joins Ada. Ada blasts a hole in the castle wall. Bea slips through first. They fight the same guard. Each opens the chest. Bea takes the stairs while Ada explores.

**A late arrival.** Bea has reached floor 7. Kit starts in the rain. He finds the breach open, the chest still closed for him and the shop’s bow still for sale. At a safe landing he can answer Bea’s call. He sees her stone mark and floor number. His map gives away nothing else.

Kit visits the landing on 7 with borrowed gear. He gives a heart to raise Bea, then helps her beat the worms in the sand. She earns her crystal. Kit returns to his landing with his own bag and progress. When he reaches 7 himself, Bea can help him earn his. Friends can meet at any landing both have reached.

**A crowd in the Catacombs.** On his own descent, Kit joins 31 others in a large room on 4. He lights the first of several [torches](../game/objects/oTorch/Step_0.gml). Others light the rest, hold off enemies or rescue fallen heroes. The last flame reveals a chest for everyone. Each flame stays lit until the chest appears, so one explorer can do it alone. If people linger, let them relight the group after a minute for supplies. The chest stays for late arrivals.

**The end.** Win on 3, 7 and 11 to bring your three crystals to the gate. Face the final fight on 13 and see your ending. Someone on 2 keeps playing. Stay to help or leave. Rain rolls a new dungeon only after everyone has gone. Warn idle players before releasing their seats.

## What stays, what comes back

| Thing | Rule to try |
| --- | --- |
| Route | Keep breaches, solved puzzles and unlocked exits open. Leave lowered paths down so nobody can flip a block under someone. Always allow retreat to the last safe doorway. Keep exploration, map and compass personal. |
| Keys | Each route key joins the floor’s common ring once, even from a defeated enemy. Unlock both sides at once. If two players turn the key together, charge only once. Reserve enough keys for the way down before allowing side locks. A personal master key opens ordinary locks for all. The village treasure key and its reward are personal. |
| Chests, pots and shops | Same finds and base prices, personal contents and stock. One claim per run, player and source. Charge your purse only on delivery. Full bags leave the offer intact. Gear, upgrades, rupees and sold stock never refill. |
| Foes and supplies | Keep enemy strength and [at most six extra foes](../game/scripts/NovaPartyFoes.gml). Skip unsafe spawns. Everybody’s blows count together. A foe that hides feels them when it comes out, and the last one at once. After a minute empty, restore ordinary packs. They stand elsewhere in each game, so a foe of a later pack is known by its kind and number. Whoever had left some of the last pack standing keeps these and gets the missing ones, so everybody meets as many. Doors stay open. Reward hits, torches and rescues with one personal drop per encounter, regardless of who lands the last blow. Repeat clears give only hearts, arrows or bombs up to capacity. Everyone starts with a lamp. Replace spent entrance bombs if the wall still stands. |
| Bosses | Copy only the arena. Start alone or with up to three willing companions. Every game has [a boss of its own who goes his own ways](../game/scripts/NovaOpenBosses.gml), and each blow of a group counts for all of them. So he falls for everybody within a moment, and nobody vanishes before the last one has won. Whoever fights alone shares nothing. Others can start immediately, even after a victory. Fighting or rescuing earns one personal clear and reward on victory. Visitors and repeat helpers get no extra payout. A wipe resets only that attempt. |
| Rest and rescue | Keep the crystal and visible heart cost of [Help up](../engine/docs/PARTY.md#their-picture). Only the first successful helper pays. If you fall, you can also return to your last landing with starting health. Tents set personal return points. Take stairs alone. Dialogue and menus never pause the room. |

Pass through one another. Prevent friendly damage, pushing, lifting and throwing other players. Allow nearby gifts of ordinary supplies only by mutual consent. Visitors cannot trade or keep borrowed gear.

Keep the existing camera. Fade overlapping bystanders and trim their lights and trails. Always show yourself, hazards, enemy attacks and the nearest rescue clearly. Show your hearts and selected friends’ stones, using shape as well as colour. Leave the other names off the playfield.

## Why this needs its own simulation

- Today’s [internet invitation](../engine/net/epic_lobby.cpp) advertises a four-picture code publicly. The host approves each guest. The game disables migration. [Place zero](../engine/world/party.h) owns the adventure. Even the [stage](../engine/tools/stage/Create_0.gml) clamps [party size](../engine/library/party.cpp) to four.
- [Every device runs the game](../engine/app/online.cpp). Joining or repairing a mismatch transfers a whole copy. [Packets](../engine/net/packets.cpp) wait for inputs and pack present and away into four bits each. [Guests cannot write saves](../engine/system/files.h). [Friends’ bags](../game/scripts/NovaPartyBags.gml) belong to the host’s save.
- [Occupied rooms stay awake](../game/scripts/NovaParty.gml) on one floor. [Stairs and boss doors](../game/scripts/NovaPartyDoors.gml) wait for everyone standing. [Building the next floor](../game/scripts/__Dungeon.gml) clears the old one. The route has a prologue, floors 1–12 and a finale.

**One host runs all floors.** Generate each once. Isolate its objects, clock and random draws. Step occupied rooms and transitions. Put empty rooms to sleep, retaining changes. Eight independent parties would lose the shared torch room.

Clients send actions to the host over a separate protocol for public play. The host checks membership, reach, cost and ownership. On joining, send that player’s landing, bag, progress and room at a numbered step, then changes since that step. Send movement only within the room and across active doorways. Confirm purchases, claims and travel reliably, ignoring duplicates. A slow player gets a fresh room copy while others move.

## Finding a game

Epic Online Services (EOS) [allows 64 lobby members][lobby]. The creator joins automatically. **32 includes the host and 31 guests.** EOS handles search, membership, ownership notices and [peer connections][p2p]. The game chooses a listing and a player runs the dungeon. No always-on game server is needed for this trial.

1. **Look.** [Search automatically](../engine/net/epic_open.cpp) for the fullest compatible public game with an open place. Use a stable tie break. The three reserved names are internal. No player has to pick one. The [live test](https://github.com/saschb2b/Dungeons-of-Infinity-and-Beyond/actions/runs/53065373438) saw Epic report that a public listing [allowed joining by ID](https://dev.epicgames.com/docs/api-ref/structs/eos-lobby-details-info) even when creation requested it off. The game uses a search result and checks membership with Epic. It never uses an ID to join.
2. **Two arrive first.** Both players can request the same [lobby ID override][create]. Only the winner starts a new run. On a collision, wait for the service to index the lobby and search again.
3. **Fill.** One seat per authenticated EOS product user ID, in join order. Recheck capacity on entry. Refuse a 33rd member. On disconnect remove the hero and release interactions. Once membership ends, reuse the seat with a new visit number. Returning players need a free seat. Restore their bag, claims and safe landing by identity for this run only.
4. **Leave.** One capable survivor can continue alone and welcome new arrivals. The last owner closes admission and checks for arrivals. Hand off if anyone joined, otherwise destroy the lobby and discard the run. After an abrupt last exit show *Checking* until EOS releases the ID. A local timeout cannot free a stale listing.

### Passing the adventure

[Promotion][lobby] changes the owner. It transfers neither game state nor connections. Keep up to two ready backups, ranked by capacity, delay and join order. Refresh the choice and the copies after membership changes. Skip lagging peers. Send in-memory checkpoints every two seconds plus ordered changes. Mark a copy agreed only after a backup confirms loading it. Include floors, fights, random state, timers, bags, claims and the last accepted action per player.

- **Clean exit.** Stop between ticks and send remaining changes. Have the successor load them and confirm the same tick and state digest. Try the backup on failure. Promote only a ready peer. After EOS confirms ownership, the successor publishes a new term number. Reconnect peers to it and release the old host once the new one is serving.
- **Crash.** Wait for EOS. An ineligible new owner must pass ownership to a ready backup. Resume from the latest agreed checkpoint plus confirmed changes. Roll back bags and receipts together and show any lost time. Accept updates only from the current EOS owner for this run, term and visit.
- **Network split.** Freeze on loss of owner or service contact. Require a fresh owner-only lobby update acknowledged by EOS before resuming. Never elect by silence, even with two players. On any handoff, return to the list with a reason if ownership, a usable copy or an eligible host is still missing after 15 seconds.

**Public means strangers.** Show the public player limit and temporary progress under **Find a game**. Put the service name, automatic hosting, [device login](../engine/docs/ONLINE.md#who-sees-what), [visible identifiers][privacy], what peers receive, backup copies and data use under **Privacy** on the first online choice and in **Options > Game > Online play**. Allow hosting only for the public game the player starts with **Play now**. Private invitations share the device’s internet permission but never start public matchmaking. Require [relays][relay] to hide peer addresses. If unavailable, decline the connection. Use generated aliases and built-in outfits only, regardless of private outfit consent. No uploads, chat or voice. Limit calls and let players ignore or block them. Keep public state in memory, separate from saves, statistics, unlocks and friend codes. A dishonest host could still cheat or occupy a name.

### When to pay for hosting

If hosts cannot sustain the crowd or trusted admission matters, run one headless process per active dungeon. [Dedicated servers require Sessions][intro]. [Advertise the endpoint and allow joining in progress][modify]. Register and unregister all 32 humans. The server takes no player slot. [Sessions][sessions] allow 1,000 players each and 30 filters per user per minute. They lack host migration. We would operate transport, supervision, recovery and moderation. Three always-on rows need 2,160 process-hours per 30 days plus traffic. Sleeping at zero needs a reachable service to start them.

## Two games on one PC

Two copies of the game used separate temporary profiles, distinct starting seeds and a private loopback network. The [staged trial](../engine/docs/ONLINE.md#open-dungeon-trial) presented the same 60-rupee drop twice at one spot. Each player received it once. A second game that started after the first player bought a potion could still collect its own 60 rupees and buy the same potion for 50. Cutting the host during payment, including killing its process, left the guest with one potion and 10 rupees on the next floor. The test checked every save file against its original bytes. Backing out left exactly the same profile as opening the ordinary menu. So did starting a public game with either boss setting.

Only the left-facing guest was within reach of the target. Both games saw its energy fall from 1,000 to 999 and the floor key count rise from zero to one. The guest took over in a doorway. The former host could come back as a guest on floor 3 while the new host was on floor 4. After the last departure the next player got a fresh dungeon.

A second run added 30 native peers to the two rendered games. All 32 entered the same hall. The next socket was turned away. The player and the struck enemy stayed visible among the faded figures. All 30 peers received the new owner before leaving. Only the two games drew pictures or ran enemy scripts.

### How long the crowded room took

Two Linux games drew every frame at 640 × 480 with Mesa llvmpipe and one software rendering thread each. The [pair commands](../engine/docs/ONLINE.md#open-dungeon-trial) use `--fight --measure`, then add `--crowd 772 128 118`. The timer reads the wall clock at the same point in each game step. These 342 intervals per game cover the shop, movement and sword swing in the same hall, including the cost of saving three pictures. They exclude startup, floor generation and the handoff.

| Games in the hall | Median interval | 95th percentile | Within 33 ms |
| --- | ---: | ---: | ---: |
| Two games, host | 21.70 ms | 23.50 ms | 342 of 342 |
| Two games, guest | 21.58 ms | 23.24 ms | 342 of 342 |
| Two games and 30 native peers, host | 23.56 ms | 25.57 ms | 342 of 342 |
| Two games and 30 native peers, guest | 23.24 ms | 25.01 ms | 341 of 342 |

Both trials met the goal of 95% within 33 ms on this run. An earlier run on a shared machine missed it, with 95th percentiles between 42.60 and 44.00 ms. The two rendered games share a computer and the extra peers use loopback. A live test would also need to measure the relay and players on different machines.

## Measured native traffic

The [native load test](../engine/tests/net_open_load.cpp) steps the same host and guest protocol as the games. Each layout runs for 36,000 simulated steps with an average 120 ms round trip and about 5% packet loss. One player picks up a rupee every ten seconds. All 60 receipts arrived once in each layout. The second layout gives every player a separate room, distributed over twelve floors.

| Players | Host bytes/s, crowd | Host bytes/s, separate rooms | Host step p99 in ms, crowd / separate |
| ---: | ---: | ---: | ---: |
| 4 | 7,422 | 4,597 | 0.008 / 0.007 |
| 8 | 26,073 | 10,528 | 0.016 / 0.012 |
| 16 | 94,097 | 22,357 | 0.051 / 0.025 |
| 32 | 352,955 | 46,158 | 0.498 / 0.055 |

An hour into a run the records are long. In the second part of the test everybody finds something every second and enters another room every ten seconds. In the sixth minute, without packet loss, the host sends:

| Players | A whole copy in bytes | Host bytes/s | If every copy were a whole one |
| ---: | ---: | ---: | ---: |
| 3 | 15,604 | 4,414 | 82,164 |
| 4 | 20,704 | 6,728 | 145,805 |
| 8 | 40,552 | 17,520 | 515,369 |
| 16 | 71,744 | 34,584 | 1,001,599 |

These numbers include the game protocol, checkpoint copies and retries. At 32 the copies alone account for 800 and 1,468 bytes/s in the first table. That run has few items and no enemies. Both exclude transport headers, relay overhead, graphics and the work of stepping the game scripts. Host step time here measures receipt, simulation of the shared records and packet generation on one Linux PC. The public cap is still open.

## Original offline estimate

Run [the model](open-dungeon.py) with `python3 docs/open-dungeon.py`. Put everyone together or distribute them round-robin across 12 floors, one room each. Assume 20 updates per second, each 48 bytes per guest plus 24 per other hero in that room. The host plays too.

| Players | Other heroes sent per update, together / spread | Host bytes/s, together / spread |
| ---: | ---: | ---: |
| 4 | 9 / 0 | 7,200 / 2,880 |
| 8 | 49 / 0 | 30,240 / 6,720 |
| 16 | 225 / 7 | 122,400 / 17,760 |
| 32 | 961 / 54 | 491,040 / 55,680 |

Extending today’s broadcast would send `(n−1)²` input histories before compression even across floors. When everyone gathers, each of 31 guests receives 792 bytes per update before enemies and effects. Today’s [packet reader](../engine/net/packets.cpp) rejects over 1,100 bytes. Budget and split larger updates. Serving all 32 together from a dedicated process would take 506,880 bytes/s, about 1.82 GB/hour. Neither estimate includes foes, transport, retries, joins or backups. Two 256 KiB checkpoints every two seconds alone add 262,144 bytes/s.

The model checks refusal at 33, an emptied room, replacement, reconnect, claim replay and last exit. It assumes EOS has picked a successor and compares a clean transfer of chest claims with rollback after a crash. It predates the native trial. We have no live capacity measurements.

## Trials before choosing a cap

1. **Locally.** Simulate EOS with four then eight bots, one torch room and two floors. Race first joins, doors and purchases. Cut the host during a sale and during travel. Require one writer, no duplicate rewards, no trapped solo player and untouched saves over 100 repetitions.
2. **Under load.** Try 4, 8, 16 and 32 for ten minutes per layout. Include one room per player and a crowd in one room. Simulate 120 ms round trips and 5% loss. Require 99% of host steps within 16.7 ms and 95% of frames within 33 ms at 640×480. Check danger and rescues by eye. Stop at the last passing size.
3. **Only with approval.** Verify lobby races, expiry, promotion and relay traffic on [the internet builds](PLATFORMS.md#with-friends) for Windows, macOS and Linux. [SDK support][platforms] also covers mobile and consoles. Target joins within five seconds, lossless clean transfers, at most two seconds lost with a healthy backup and no divergent runs. Measure total upload including backup traffic. Verify all 31 relay connections under load. A lobby limit says nothing about that throughput.

**Owner decisions.** Set an acceptable recovery window, a public cap and any hosting budget after the trials.

[lobby]: https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/lobby-interface/lobby-interface-reference
[create]: https://dev.epicgames.com/docs/api-ref/structs/eos-lobby-create-lobby-options
[p2p]: https://dev.epicgames.com/docs/epic-online-services/multiplayer/nat-p2p-interface/p2p-guide/p2p-intro
[relay]: https://dev.epicgames.com/docs/api-ref/enums/eos-e-relay-control
[intro]: https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/lobbies-and-sessions-introduction
[sessions]: https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/sessions-interface/sessions-intro
[modify]: https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/sessions-interface/modify-a-session
[privacy]: https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/security-considerations
[limits]: https://dev.epicgames.com/docs/epic-online-services/working-with-the-eos-sdk/conventions-and-limitations
[platforms]: https://dev.epicgames.com/docs/epic-online-services/platform-support
