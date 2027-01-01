# Changelog

The versions of Dungeons of Infinity and Beyond, independent of those of the original game. Up to 2.2.4 it was a patch for the original, from 3.0 on it runs on an engine of our own. Versions before 2.0.0 were released as the 4:3 edition.

Each section says what is new since the version before. From 3.0.0-beta.1 on each version also has a page with pictures in [docs/releases/](docs/releases/overview.md). What the next one brings waits in [changelog.d/](changelog.d/README.md), one file for each change.

## Unreleased

## 3.4.0 (2027-01-01)

Keep the adventure on one screen and your map and bags on the other. In a public game, a friend can find a key and you can open the door. [Its page](docs/releases/v3.4.0.md) has pictures.

### Highlights

- **Android handhelds with two screens can keep the map and bags open while you play.** Turn on Companion screen under Options > Display. Tap an item to equip it, a bag to look inside or the map to bring it up to the main screen. When you play alone you can switch cameras there too.
- **In a public game, keys from chests and shops now count for everyone on the floor.** You can run through a cluster of hearts and rupees in one pass. Other players move more smoothly while the game confirms a pickup.
- **Smooth motion can run above 60 FPS even when the graphics driver returns immediately.** The title and main menu now show the extra frames too. The game keeps its usual speed.
- **Find New Nintendo 3DS, PlayStation Vita and Wii U on the download page.** When a New 3DS release includes a CIA, scan its QR code in FBI to install Beyond on the HOME Menu. Both launchers use the same saves. The New 3DS now needs less memory to draw the forest at the start of an adventure.

## 3.3.1 (2027-01-01)

Come on your own and meet other players in an open dungeon. There's no invitation code to pass around. You can also play in nine more languages, see your friends' outfits on their cards and keep private names off your stream. [Its page](docs/releases/v3.3.1.md) has pictures.

### Highlights

- **Find a game without an invitation.** Choose **Online co-op > Find a game** to join an open dungeon. Your usual adventures stay separate.
- **Choose online play once.** After your first adventure, one choice covers private invitations and public games. Change it or read **Privacy** in **Options > Game > Online play**. In **Find a game**, choose **Play now** to join or host automatically. Your device can take over if the host leaves.
- **You can play in Japanese, Dutch, Italian, Korean, Polish, Russian, Turkish, Simplified Chinese and Traditional Chinese.** Choose your language under Options > Game.
- **Online status cards show the outfits you share.** You can tell friends apart even when they chose the same character.
- **The Classic map now shows your friends.** Their markers follow them as they move. Your own marker still blinks.
- **Stream privacy hides names and private co-op codes on your screen.** Turn it on under Options > Game. Copy the invitation for a private message or hold to see the pictures off stream.
- **Show your adventure beside the game in OBS.** On a computer, turn on the OBS overlay in Options > Game to share the floor, challenges, attempts and records. Use the whole panel or pick the lines you want.
- **Mute music also silences musical fanfares.** Turn it on under Options > Audio to keep the other sound effects and your volume settings.
- **Hear the rain sweep through the trees from the title into the forest.** Drops brush the grass and settle into the soft ground. In the classic view each streak ends in a glint and the splashes scatter into tiny beads.
- **Hear the rain change as you walk from the trees through wet grass onto the path.** In HD-2D a gust shakes more water from the leaves. Step inside and the shower sounds farther away.

### Rebel Village and its arcade

- **The village elder's greeting and farewell now fit every hero.**

### Title, menus, map and status

- **The camera and lantern tips now address you directly, whichever hero you choose.**
- **The pub and the last boss speak to you directly. The ending thanks every hero who made it there.**

### Handhelds, PCs, phones and the browser

- **The handheld game list now describes the heroes, the dungeon and the village halfway down.**

### Fixes

- **Guests can swing their sword and open chests again after rejoining an online game while another friend stays.**

## 3.3.0 (2026-12-31)

Save anywhere on Explorer's Path and try a tough room again. Friends can pick their own looks, help each other pay at the shop and throw a whole tower of players. You can also play in Hebrew. [Its page](docs/releases/v3.3.0.md) has pictures.

### Highlights

- **Explore at your own pace on Explorer's Path.** Choose it one step left of Hero's Path or switch from Hero's Path in Pause. Save anywhere and retry a room with full hearts as often as you like, alone or with friends.
- **Take a break between tents on any path.** On a one-life adventure, choose Suspend and quit in Pause. Continue brings you back to that spot once. Death still ends the adventure.
- **Choose Split-screen co-op or Online co-op right from the main menu.** Start or continue on one device, or invite a friend and share a four-picture code. Editions that support only a home network call the second choice LAN co-op.
- **Each guest can pick a look when joining an adventure.** Use the two buttons beside your hero to browse, then choose Play. Start walking to keep your usual look. This works on one screen and on separate devices.
- **You can keep the screen split in local co-op.** Choose **Always split** under **Options > Display > Split screen** to keep your own view when you fight side by side. **Dynamic** still joins your views by default.
- **Give a nearby friend rupees from your own purse.** Open your inventory and follow **Give rupees** to the purse. Choose your friend and the amount, then confirm. They can keep playing or buy what they need at the shop.
- **Three or four friends can make a tower and throw it.** Lift a friend who is already carrying someone. Throw them together and the next friend can throw again.
- **You can play in Hebrew.** Choose עברית in Options under Game. Thank you to drorlazar for [the translation](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/pull/322).

### Title, menus, map and status

- **Small floors are easier to read on the side map.** The rooms you know fill more of the parchment, with space around them for your arrow.

### Controls, touch and vibration

- **On Android, the touch screen and your controller play the same hero.** Tap during play to bring the touch buttons back. Press a button or push a stick on your controller to hide them again. A friend can still join with a second controller.

### Handhelds, PCs, phones and the browser

- **Android can keep the screen the way you hold it.** Choose **Locked** under **Options > Display > Rotation**. Choose **Automatic** to let it turn again.
- **New Nintendo 3DS gets an experimental Homebrew Launcher version.** Play on the upper screen and see the rooms you have visited, your keys and your rupees below. [Bring your own original game](docs/PLATFORMS.md#new-nintendo-3ds) when the download is available.
- **PlayStation Vita gets an experimental offline version.** If the release lists a VPK, [install the game](docs/PLATFORMS.md#playstation-vita) with your own copy of the original and play in the flat view. A test on the handheld is still needed.
- **An experimental Wii U download can join a release.** With Aroma, extract the ZIP onto your SD card and put your own copy of the original game beside the app. The [Wii U instructions](docs/WIIU.md) show which file to use and where to back up your saves.

### Fixes

- **The machines in the pub and arcade use less graphics memory.** They now release their screens when you walk away or start another game from Game Over.
- **Turning a phone in the browser keeps the picture and buttons in shape.** Starting sideways from the iPhone Home Screen uses the full height of the window.

## 3.2.0 (2026-12-31)

Give the castle a song, bring a new outfit and let your friends see you wear it. There's more room to look around on wide and tall screens, clearer menus on small ones and a first download for Xbox Series X and S. [Its page](docs/releases/v3.2.0.md) has pictures.

### Highlights

- **Bring your own music and outfits.** Open Custom files in the Game options to give the castle a song of its own, dress a hero or add a new look to the line-up. On computers and handhelds it all lives in one folder beside your saves.
- **Show friends your outfit online.** Turn on Online outfits in Custom files to see what your friends wear. Pick one look to share or keep yours to yourself. Everyone still hears their own music.
- **Menus now open in a clearer font.** Choose *Classic* under *Options → Accessibility → Menu text* for the original pixel letters. You can compare both there. Dialogue keeps its familiar look.
- **Ultrawide and tall screens show more of the room in HD-2D.** Full is on by default and moves the hearts, equipment and map to the edges. Smaller shadows leave the room visible between the counters and hearts. In Options > Display > Extended view, choose Framed for the earlier layout or Off to hide the extra scenery.
- **Open doors are easier to spot in HD-2D.** Between lit rooms, a little light falls across the floor just inside the doorway. Turn off *Doorway light* under *Options → Accessibility* to keep the old look.
- **Xbox Series X and S get their own download.** Install the app in [Developer Mode](docs/PLATFORMS.md#xbox-series-x-and-s). The first start gets the original game from PortMaster. You can also bring your own copy and play offline, alone or with friends on one screen.

### Title, menus, map and status

- **First-start and view shader preparation screens now show clear progress and stay visibly alive.** First-start preparation on Windows Radeon displays the stormy castle scene with live rain, torchlight, a gold progress bar with a moving sheen, and live shader counts; in-game waiting overlays now show live percentages, counts, and a gentle moving glint while respecting reduced motion.

### Controls, touch and vibration

- **Confirm, Back and Pause go on any key you like.** Options > Controls > Keyboard now changes all sixteen actions. Backspace, Caps Lock and more signs can be chosen, too, and ESC still closes every page.

### Handhelds, PCs, phones and the browser

- **A phone with real keys gets the whole screen.** On a phone with a built-in letter keyboard, such as the Titan 2, no touch buttons cover the game any more. Every button can go on SYM, FN and the other keys of the phone.
- **Switching to Behind Link or entering the castle no longer stops to build shaders again.** On a first start the game prepares both views together, keeps unchanged shaders across updates, and shows clear progress when a view still needs a moment on this device.

### Fixes

- **Ghosts and bats fly smoothly past corners in HD-2D.** You can follow their approach even when they cross a wall.
- **Bombos Medallion no longer freezes a player in multiplayer.** Using the medallion in the same room as a friend now finishes cleanly, awakens the king at the village grave for whoever cast it, and keeps the powder and wish pond scenes with the player who triggered them.
- **Environment tiles display properly for joining players in online play.** Joining a friend's adventure no longer shifts tile graphics when the joining player started the game after the host, and shader lighting stays consistent between players on different graphics cards.
- **Menus work smoothly with controllers in online play.** Slight resting drift on a controller stick no longer locks menu navigation after joining a friend, and online input now flushes immediately after each step for more responsive controls on high-refresh-rate displays.
- **Less crackling sound on the Switch.** The game now hands the console longer pieces of sound.

## 3.1.1 (2026-12-30)

Let the first menu tell you when a new version is ready. This update also clears up white menus when you join a friend and fixes stale screenshots on Windows. [Its page](docs/releases/v3.1.1.md) has pictures.

### Highlights

- **A little gold dot beside Updates can tell you when a new version is out.** If your copy can install updates, turn on Check for updates under Options > Game on the first menu. The game asks GitHub once a day and waits for you to choose when to install.
- **Guests can read the menus when playing together online.** On some pairs of graphics cards, a guest saw bright white panels instead of the words and pictures in Pause and Items.

### Fixes

- **Fullscreen screenshots on Windows should show the current picture.** On some graphics cards Print Screen could show the last picture from before Alt+Tab and Game Bar could stay hidden.

## 3.1.0 (2026-12-30)

Up to four friends can explore the same dungeon on separate devices at home. In Rebel Village, take a turn at the ice table or step onto the dance floor. Back in the dungeon, choose a shoulder or strike with the right stick from above. [Its page](docs/releases/v3.1.0.md) has pictures.

### Highlights

- **Up to four friends can play on separate devices on the same home network.** Choose **Together** and share the four pictures on the invitation. In the browser you can still play together on one screen.
- **You can try an internet invitation again.** If the connection fails, the four pictures still work at home. Choose **Try again** to invite friends online while everyone at home keeps playing.
- **Play at the new table of ice in the arcade hall, alone or with up to three friends on one screen or online.** Push the disc with the stick or a finger and bank it off the sides. Light five lamps to win. The boy in the green cap takes the spare pole.
- **Cucco Hop for two.** Follow the arrows in the arcade hall and hop onto the plate that lights up. Dance with the girl or with a friend. With three or four, take turns every round.
- **Strike with the right stick while you walk on.** Push it from above to strike in that direction, and hold it to keep striking while B keeps charging and spinning as on the SNES. Link now looks where the left stick points most across eight even directions, while D-pads and keys stay unchanged. A new **Right stick** row under **Options > Controls** switches it off.
- **Look over either shoulder in Behind Link.** Choose the side under Display. Locking on stays close, low fences stay visible and shop prices sit above the goods. The sky stays level as you turn. Ice, pool and Cucco Hop switch to a view from above until you leave.
- **The behind-Link camera stays steady when running and turning near dungeon walls and corners.** Running toward or alongside a wall no longer lifts the view up the wall, and turning or reversing near a corner holds a calm height instead of pumping up and down.
- **When the camera behind Link goes out over a wall, the walls you look at stay upright.** Only the wall below the camera gives way, and braziers, chests and other objects on the floor stay straight. Looking steeply down over an interior wall now shows a finished stone top instead of a dark blade across the room.
- **Show your time beneath the hearts.** Turn on Run timer in Options > Display to follow the same clock that records your best time.

### Rebel Village and its arcade

- **The cobbles at the east end of the village now give way to a worn sandy path.**
  A few loose stones lie in the grass on either side.
- **More village furniture to change in Blender.** Try the square stool, three kinds of barrel and two tree stump tables.

### Looks and sound

- **The view behind Link stays steadier when you target a sandworm.** The gold arrow sits closer to its head. Link can turn to strike as it passes without swinging the whole room around him.
- **The dark line that moved ahead of Link on stone roads has faded away.**
  From behind him, the sides of each stone now catch less light as the road recedes.

### Handhelds, PCs, phones and the browser

- **In the browser you hear the sword as it swings.** On browsers with their own sound thread, the music keeps playing even while the next picture takes a moment.
- **The game gets the forest and castle ready before the title opens.** After installing an update or starting for the first time, you may see the opening light for half a minute. After ten seconds it says “Getting ready. The first start takes longest.” A fast graphics card can now start at Best straight away. Continue and joining a friend also give the game time to finish the first room in the dark.
- **The forest opens without waiting for the castle.** If the graphics driver still has work to do, a small light stays on the dark stairs until the entrance is ready. After a second it says “Loading”. After an update on Windows the old game has time to close so the new one can use what the driver has saved.
- **The arcade and rooms full of lamps run more smoothly on weak devices.** They look exactly as before.
- **Dungeons and open areas run more smoothly on weak devices in Low quality.** Everything looks exactly as before.
- **The very first start after an install or graphics driver update is much shorter.** Floors, walls, water, windows, figures and the forest look exactly as before.
- **A Radeon on Windows prepares several parts of the picture at once.** After an update the opening light shows how far the first start has come.
- **The game leaves room for other programs on a Radeon PC.** It starts fewer copies when memory is short and shares the remaining work as each copy finishes a shader.

### Installing and updates

- **RecompLauncher can install the game on a Mac from a ZIP.** On all three desktop systems the game uses the launcher's folder even when you turn off its command line. The launcher handles updates and leaves caches out of your backups.

### Fixes

- **About** shows the picture quality and speed in the language of the game. Firelight stays steady while the device asks for less motion, even with *Flickering fire* on.
- **Window light** casts the shadow of the throne's back onto its seat and the stone fairy's wing across her pool.
- **The cliffs of the village look like rock.** Behind the statues at the gate and along the other edges they now break into uneven ledges, in summer and in
  winter.
- **A short look at the title no longer switches HDR off on Windows.** Whoever closed the game within the first half minute of play started without HDR the next
  time, on a good display, too. Now the game looks for itself whether its pictures get to the display. If they do, HDR stays for two more starts, and for good as
  soon as somebody plays on. A screen that stays black still switches it off.
- **A soldier’s mace disappears with him when friends move between rooms.** It could cause an error after he was gone.
- **The title could take minutes to appear on some Macs after an update.** Even if you played an earlier version, the game now checks once how long your Mac
  takes to draw the rooms. If it takes too long, the game starts in the flat view. You can turn HD-2D back on in Options.
- **Switching graphics quality reuses old tile buffers instead of keeping them around.** Changing HD-2D quality repeatedly no longer builds up extra GPU tile memory.
- **A missing key in an older keyboard profile no longer stops the menu from opening.** Your other key choices stay in place.
- **A damaged stack of items now brings up a warning when you continue.** The game keeps the saved adventure untouched.
- **The gold rim of a clay pot stays whole.** A black band could appear across it when the pot rocked or you carried it.
- **The stonework above the prison cells goes on into the dark.** In a tall window a black patch used to cut it short between two alcoves.
- **The gold border on the merchant’s rug is whole again.** Where the rug touches a red pool in the fortress, the ends of its fringe darken in the liquid.
- **The upper walls now meet at both corners of a pillar between two alcoves.** From either end of a long hall you can see the stonework wrap around the pillar. This also closes a black gap above the red pools in the fortress.
- **Teleporter tiles stay clearly visible in water.** Where a warp lies on a flooded floor, its gold diamond and dark rim remain legible while the water still moves around it.

## 3.0.1 (2026-12-29)

Walk right up to a shop counter. You can read the prices even when a friend is about to join. This small update also puts the buttons back where you want them on a phone and gets you into the game sooner on Low.

[See the changes](docs/releases/v3.0.1.md) · [Playing on your system](docs/PLATFORMS.md)

### Handhelds, PCs, phones and the browser

- **The first start in Low prepares its shaders faster.** Unused branches and loops are left out of Low's shaders instead of staying compiled behind zeros, with the same picture on every floor.

### Fixes

- **The invitation to join no longer covers prices in the shop.** The light and the word move together to a free spot beside you.
- **Butterflies stay outside the pond cave.** Bird shadows, pollen, petals and leaves stay under the open sky too.
- **The shop lantern in the tower hangs clear of the wall.**
- **The rows in Options have more room.** Accents and letters stay clear of the row above. The pause menu says how to play together, and names and buttons have more room on the hero screen and map.
- **On a Mac whose graphics driver needs many minutes for the HD-2D view, the game now starts in the flat view.** That is probably every Mac with an AMD chip. We could only try it on Macs without a graphics chip. You can still turn HD-2D on under **Options > Display**.
- **"Defaults" works on a phone held upright without HD-2D, too.** The buttons on the glass go back to their usual places again. It stayed grey there, whatever you had moved.
- **The merchant and the goods stay in view.** In a dungeon shop, names and prices move aside when you stand below the goods.

## 3.0.0 (2026-12-29)

The path through the forest is always the same. Beyond the castle door, every adventure has different rooms and different treasures, and you have one life. Play this free Zelda fan game alone or with friends. Up to four can play on one screen or over the internet.

[See the game](docs/releases/v3.0.0.md) · [Playing on your system](docs/PLATFORMS.md)

**Coming from 2.2.4?** Finish your adventure there. Version 3.0 starts fresh on an engine of its own. Adventures from all seven betas carry over.

### Highlights

- **Take your friends along.** Share a room, go different ways, pass a shield to a friend or help them up. Play together on one screen on every system, or over the internet on Windows, macOS and Linux.
- **Every room is a little model.** Firelight reaches across the walls, trees drip after the rain and the pieces of a pot stay where they fell. Choose HD-2D, the flat picture or a view over Link's shoulder.
- **Rebel Village follows your calendar.** Blossom in April, snow in December and light in the windows at dusk. Try a game of pool in the pub or look up at the gallery over the arcade.
- **Play it your way.** Change the keys and buttons, put the stick under your thumb, turn down flashes or keep the camera still. On Windows and in Steam's Game Mode, HDR brings out the light of a flame.
- **A tent is a good place to stop.** Continue keeps the save. After an unexpected interruption you can start again where you entered the area. Death still ends an adventure.
- **Play in a browser or download one file.** The game fetches what it needs the first time and finds its own updates. The home page speaks 14 languages.

The entries below are new since beta.7. The rest of 3.0 is recorded under the seven betas, from [the first](#300-beta1-2026-12-25) to [the seventh](#300-beta7-2026-12-28).

### The adventure

- **Up to four can play together over the internet** on Windows, macOS and Linux. Show the same four things to each friend and let them in one by one. If a friend loses the connection, the others play on. Your friend can come back with the same invitation.
- **One press helps a fallen friend up.** Stay beside the crystal while the light grows. Even with your last quarter of a heart you can help, and you keep that quarter.
- **Up to four of you can play on one screen now.** Whoever presses a button on another controller steps out of Link, with a colour and a sign of their own. In the same room you share the picture. When your ways part, every room gets its part of the screen, and with three rooms the map of the floor stands in the fourth.
- **Everybody keeps up, whatever you play on.** HD-2D has as many places as your device can draw rooms for, but always two. The flat view has four everywhere, and the page *Together* says how many you can be.

### Rebel Village and its arcade

- **The arcade has a hall over its head.** Over its walls rises an old workshop of brick and steel. A gallery
  with a railing goes around it, air ducts run along the walls, and high up a cucco runs in neon tubes. Lamps
  throw magenta and turquoise light up the bricks, three spotlights wander slowly over the carpet, and behind
  the stage a small machine lets out a little haze. With *Flashes* or *Flickering fire* at their lowest all of
  these lights stand still. (HD-2D view)
- **The mugs of the pub hang from hooks behind the bar.** Four of them, of iron and of clay, each by its handle and never quite straight.
- **One sees who lives in four more houses of the village.** In the potter's house a linen apron hangs with clay on it, bowls dry on a shelf, and the first pots stand on the mantel. Cowpoke Billy has his rope and his hat on the wall and a crutch in the corner. The elder keeps long scarves, a staff and a gourd from the desert, Doris a shawl and a flower that she has not finished embroidering. The walls of red stone are a little lighter.
- **The library, the pub and the last two houses of the village show who keeps them.** Old maps lie rolled up on the wall of the library, beside a pressed fern in a frame. A towel hangs behind the bar of the pub, and hams, onions and ladles from its beams. The lady with the garden has a straw hat, a basket and a wreath of dried roses on her wall, the farmer a rake and a scythe.
- **One sees who keeps each shop of the village.** Hank has hung up his leather apron and three horseshoes, Pete the net and the tackle of his ship, Merv the pointed hat, and the Food Mart a slate that somebody has wiped clean. Hams, onions, dried flowers, fish and tongs hang from the beams.
- **Behind Link, the village's ground holds up from near.** A row of timbers with earth and grass against it borders the village. Pebbles, small bones and fallen leaves lie on the ground instead of in its picture, sand and snow lie in soft drifts, and a low stone wears its snow like a cushion. Far away the ground no longer ends in long stripes. (HD-2D view)
- **The winter hedge looks full even up close.** Leaves fill the gaps beneath the red berries by the stable and the graveyard.
- **From behind Link a house has all four walls.** Posts and rafters rise over the wall with its door as well, and the windows beside that have frames, sills and curtains. So does the wall between the two halves of a house, and the hearth of the pub has a chimney there.
- **Rebel Village takes less work to draw on slower phones.** In Low, the game skips empty patches above the roads. The houses, roofs and lights look the same.
- **Pool in the pub, for one to four.** Go to the table and press *Play*. The stick turns the cue, holding the button draws it back, and letting it go strikes. A finger simply draws back
  from the ball. Everybody has three balls in the colour of their hero, and whoever sinks those and then the golden one has won. Friends come and go whenever they like, at one screen and
  over the internet.
- **The snow behind the jeweller’s shop shares the shade of the street.** The paving stones no longer cast a stepped shadow across their own snow.
- **Snow rests on the bushes, flowers and wooden tubs of the village.** From behind Link you can see it curl down into the leaves and over the ends of the stakes.
- **Snow covers the cut ends of the village fence posts in Low and Medium.** The wooden tops used to show through a notch in the snow.
- **Soft snow gathers on the little awnings above village windows.** It thins towards the wooden edges.
- **Snow now settles on the reed roof of the old house in the south of the village.**
- **Snow settles on the rocks by the village gate.** It gathers along the lip of the cliff and rises over the stones above it.
- **The rocks above the village wall have solid undersides.** From behind Link you could see through the stones that stuck out over the edge.

### Looks and sound

- **Large chests have been shut for long.** Cold mist wells over the rim when the lid goes up, runs out over the floor and is gone after some seconds.
  (HD-2D view)
- **A fallen bough shows what blocks the way behind the oldest tree in the forest.** Its silver bark has grown moss, and ferns and brambles fill the gaps between the roots.
- **The view changes gently when the camera flies behind the player or back up.** Light and reflections fade between views. On wide screens the forest fills the window all the way back and the rain keeps falling in the same places.
- **Behind Link, footprints have clean edges.** In snow and sand they are round dents with a soft rim now. From near one saw them as little steps. (HD-2D view, High and Best)
- **Behind Link, roots and young shoots show where the forest path ends.** Ferns grow between the roots of the large trees in both rooms.
- **After a gust the trees go on dripping.** Large drops fall from the crowns of the forest while the wind rests, and open rings in the puddles below.
  (HD-2D view)
- **The forest is clearer in Low and Medium.** In Low no haze lies over the crowns any more, and in both the moon falls through the leaves onto the grass in
  patches. (HD-2D view)
- **A golden skull breaks into itself as well.** In the HD-2D view its face, its crown and its jaw come apart and lie beside its plate, gold outside and dull bone inside,
  and Link pushes them along with his feet like the pieces of a pot.
- **On Windows, too, light can be brighter than white.** On a display with HDR switched on in Windows, flames, lamps, lava, lightning and magic shine, and
  everything else keeps its colours. You do not have to do anything for it, and `Options > Display > HDR` switches it off. If the picture stays dark on your PC,
  close the game: the next start is without HDR, until you choose it again.
- **You choose how bright white is, and how bright the brightest light.** `Options > Display > HDR brightness` opens a page with a flame, a sheet to read and a
  bright light with a small sun in it. Go up until the sun has just disappeared, and no light is lost on your display. X goes back to what the display
  says of itself. The page is there on Windows and in Steam's Game Mode.
- **A long entrance scene keeps its pace.** It follows the clock now, so a handheld that misses pictures no longer stretches it, and drawing it takes a fifth of the time.
- **The rocks around the mountain doors sit closer to the wall.** They leave more of the floor in sight behind Link. The rows of black slits between the wall stones have closed up.
- **One sees at once that Link can take a pot.** In the HD-2D view the clay pots are painted as the game draws them now, on every floor and in every quality: a golden lip,
  a belt with teeth, one white gleam and a thin dark line around them. They rock a little and clink when he brushes past them or strikes beside them, and they break into
  pieces with the same paint on them.
- **Pumpkins and glass globes break into themselves, too.** In the HD-2D view a pumpkin of the last week of October goes to pieces with its lid, its face and its thick rind,
  and its candle rolls out. Whoever breaks a globe on the 25th of December finds the snowman or the fir beside its silver foot, between clear splinters that ring.
- **What falls into water sinks with a splash.** The pieces of a pot, a skull, a pumpkin or a globe leave drops and a ring there.
- **Dungeon rooms now slide past each other without tilting.** The view also holds its angle as you walk from one end of a long room to the other.

### Title, menus, map and status

- **Turn down camera shake and flashes in Options > Accessibility.** At zero the camera stays still when the ground shakes and lightning becomes a soft glow. These choices stay on this device. Infinite hearts and rupees are on the same page and still belong to each player.
- **Quit and the back button in the main menu take you straight to the title.** The opening still plays when you start the game.
- **Choose how the next room appears in Options > Accessibility.** Slide pushes the rooms past each other, Fade dips through dark and Fly follows the camera over the doorway.
- **A calmer first title screen** for players who ask their device for less motion or dimmer flashes. Options > Accessibility remembers any changes you make afterwards.
- **Keep firelight steady and brighten shadows in dark rooms** in Options > Accessibility. The two settings work independently and stay on this device.
- **Two friends at the same pot read one “Lift” now, with the button of each.** Before, one word lay on top of the other. Words at different things keep apart as well.
- **Sentences stay together on the same page.** When a sentence needs more room, it starts on the next page.

### Controls, touch and vibration

- **A small light beside your hero shows a friend how to join.** Press Start on another controller while it shines, or Enter if you just took up the keys. A press on a second controller during the opening or a message counts when you can move again.

### Handhelds, PCs, phones and the browser

- **The heaviest dungeon rooms draw faster on weak handhelds.** Skipping unused body, relief, pool and shadow work per draw brings every targeted room below the 30 fps handheld budget with the same picture.
- **Every floor draws faster on weak phones and handhelds.** The modern view skips unused lighting, shadow, backdrop and wall work without changing what is on screen.
- **A frame limit for a cooler and quieter computer.** `Options > Display > Frame limit` stops at 120, 90, 60 or 30 pictures a second instead of drawing as many as your display can show. Movement stays even with each of them, also on a display with 144 or 165 Hz.
- **The home page shows the village bridge in the afternoon sun and the green waterfall in the mines.** The camera follows Link across the wooden bridge onto the cobbles between the hedges.
- **The houses of the village run a little easier on small handhelds.** In Low nothing is drawn any more that lies hidden below the edge of a wall. The pictures are the same.
- **The Linux download brings its own page for app catalogues.** It shows four pictures of the game and explains why the first start needs an internet connection.
- **The home page opens in your browser’s language when it can.** Pick another language at the top or bottom of the page and it remembers your choice. The downloads tell you if the game itself still needs that translation.
- **The title keeps moving while the graphics driver prepares the game for the first time.** On PCs with Radeon graphics under Windows or Mesa under Linux, this work can go on in the background.
- **The title answers sooner on Windows with Radeon graphics.** On drivers that block the window while preparing shaders, the game uses the same first start as in beta.7.
- **On a phone or a window held upright, two who are in different rooms see them one above the other now, each twice as large.** Before, both stood side by side in narrow strips. And while you are together, the hearts of both stand above the room and no longer over its wall.

### Installing and updates

- **Rooms and floor plans are ready at the first start.** The game no longer needs to read through them and save a separate copy before you play.

### Fixes

- **The forest stays visible when a friend joins on the way in.** Pressing a button on a second controller during the opening flight could turn the first player’s view white for the rest of the adventure.
- **From behind Link a counter makes way in one piece.** The edges of its top stayed and hung in the air as thin red lines. What hangs on the wall behind it stays where it is.
- **You both see the crystals break the gate.** If one of you was already at the gate while the other stood far away, you both looked at an empty path until it was over.
- **Switching HDR on says what goes on.** The first time a graphics driver needs some seconds to get ready for that light. Meanwhile a window says "Preparing HDR", and after a moment a small light with a line that grows. The light before the title no longer stands still for seconds at a start with HDR either.
- **Two who play over the internet stay together in the arcade, whatever view each of them has.** Its bell tower was wider in the HD-2D view than in the flat one, so a hero could be stopped by it on one device and walk past it on the other.
- **Over the internet you no longer hear a waterfall at which only your friend stands.** And while your friend looks into the bag, your strokes in the catacombs keep their echo.
- **From behind Link one no longer looks through a hill of the village into the sky.** Whoever stood right at its foot behind the statues saw a white hole. There is dark earth now.
- **Hot rooms have no black line any more.** In windows of some heights, 900 pixels for example, a thin black line stood from top to bottom in the left part of the picture wherever the air shimmers above lava.
- **The game no longer closes when the light inviting a second player appears beside a button prompt in HD-2D.**
- **A guest can read the full offer at the arcade.** In HD-2D the machines show the item and its price beside the rupee even when the guest comes later.
- **When you join a friend online in HD-2D, you see what you can do again.** A pot says “Lift” and a fallen friend says “Help up”. The map and bag also open in the view you chose.
- **Whoever plays alone with a keyboard and a controller no longer gets a second hero by mistake.** You may change between the two, or from the touch screen to a controller, whenever you like. A friend comes in as before: with one press while you play, or with Start where the light is.
- **Two who walk into the same door side by side both get through.** They pushed each other away from it, and could stand before it for as long as both went on.
- **A star right behind a door no longer stops the room.** Whoever stepped on it while still coming in met enemies that stood still and that no sword could hit, until they left again. Now you take it as soon as you stand.
- **When you play online, you can tap an item in the bag, an answer or a choice after Game Over.** Before, only the buttons worked there.
- **A tap on an item, the map or an answer no longer brings up the buttons on the glass while you play with a controller.** They still come when you touch the game itself.

## 3.0.0-beta.7 (2026-12-28)

A small version of mends. On Windows PCs with a Radeon the game was much too bright and pale, and now it has its true colours. Two who play
over the internet stay together when one of them goes to another window.

### Highlights

- **On Windows the game has its true colours.** With a Radeon, and perhaps with other graphics cards, everything there was much too bright and
  pale, in both views and in every menu. Now it looks as it does on all other systems. If you have made your display darker for it, you can set
  it back.

### Fixes

- **A tap counts, even when the picture comes late.** On a slow phone a row of a menu or an answer sometimes did not take a finger.
- **A friend who joins over the internet hears the rain of the first night.** Before, waterfalls were silent for whoever joined until the next floor, too, and the catacombs had no echo there.
- **Going to another window no longer lets two games over the internet drift apart.** While one of you had changed over to a chat, or had the status panels open over the picture, an enemy or a throw could take another way on each device. Then both games stood still for a second until they were the same again.
- **No strip of the ground goes missing when the camera leaves its place behind Link.** It could for a moment, and the game could even stop there.

## 3.0.0-beta.6 (2026-12-28)

Play with a friend, over the internet or on one screen. The dungeons rise above their walls, the forest is an old wood with fog on its
ground, the houses of Rebel Village have become homes, and the game speaks five languages.

### Highlights

- **Play with a friend over the internet.** *Together* in the main menu and in the pause page has *Invite a friend*, on Windows, macOS and Linux. The game shows you four things, a bomb, a bow, a key and a heart perhaps. Your friend picks the same four under *Join a friend*, you say Yes, and a second hero steps out of Link, wherever you are in your adventure. Each of you has a screen of your own with your own hero on it, and you can be in different rooms. The adventure belongs to whoever invites. Your friend's saves, options and records stay as they are, and each of you keeps your own buttons, volume and picture. When the line breaks, the one who invited plays on, and your friend can join again.
  Both of you need the same version, and nobody has to sign in anywhere. Epic Online Services carries the game between you. Before the first time the game tells you what Epic gets, a network address and a random number for your device, and asks whether you want that. This is the first version of it, and an experiment.
- **Two of you can go together.** Pick up a second controller while somebody plays, press a button, and a second hero steps out of Link. One controller and the keyboard are enough, too, whoever plays with which. In one room you share the picture. When your ways part each of you has half of it, and nobody waits for the other one. There is one lamp, one map and every treasure only once, so you will have to talk. But whatever you carry or wear you can give to your friend, the sword and a full bag of bombs, too, and you have your old sword again. Whoever falls floats in a crystal at his friend's side until that one shares a heart with him or finds a small fairy. The second one can step back at any time (pause page), and what he carries goes to his friend.
  Alone, everything stays as it was.
- **Look over Link's shoulder.** `Options > Display > Camera` puts the camera behind him, and he walks where you look. The right stick, the mouse or a finger on the right half of the screen turns it, ZL holds on to an enemy, and it follows him through every door. It is an experiment: from above you see more of a room. *Above* stays as it was. (HD-2D view)
- **The basement goes on above its walls.** Low arches of small old bricks stand on the ledges there and go up into the dark. One of them is open to the castle's yard, and the storm has got in.
- **There is a passage above the cells of the prison.** It runs behind the wall, all around the room, and one sees into it through low openings with bars. In some rooms a little grey light falls through one of them. It is not always empty.
- **The dead of the catacombs look down on you.** In the HD-2D view the walls of the fourth floor go on upwards, shelf over shelf of skulls and bones, as
  far as your lamp reaches. The dust of years lies on the ground, and your steps stay in it until you leave the floor.
- **The whole storm runs down into the sewers.** Over the walls lies a channel with brick arches behind it, and water comes in there through gratings and pipes. Now and then it flashes far above, and three seconds later all of it pours down harder. You hear it growl in the pipes before it comes.
- **Something is under the sand in Lanmola’s Lair.** Morning light slips through gaps in the eastern wall. Watch the sand spill over the ledge, first at one end and then all the way across.
- **The forest has taken the Ancient Ruins back.** In the HD-2D view their rooms have sunk into the ground of a wood. A few courses are left of what
  stood over their walls, trees have grown on these, and the curtains that one cuts are their roots. Where a wall is gone, sunlight falls on the stones.
  Leaf shadows sway across them and dust drifts through the light. In a dark room a little green light slips through where roots have cracked the roof.
- **The temple stands at the bottom of a lake, and now one sees it.** Over the walls rise tall arches of glass, and behind them are weed, small fish and the light from far above. In the dark rooms weed and silt press against the panes. Something large lives out in the lake.
- **The town in the dwarven mines goes on, high above you.** Over the walls of every cave its streets are cut
  into the mountain, one above the other: low houses between boulders, rails, a lantern in front of a door, and
  here and there somebody is still awake.
- **The mountain has a pulse.** In the HD-2D view of Moldorm's tower, layers of broken rock rise into the dark. Beyond the walls, torchlight catches the edges of rocky shelves. Every seven seconds a glow travels along thin seams in the stone and brushes the wall below. Cold daylight falls through a cleft in the rock and breaks on the ripples in the pool.
- **You know this hall.** In the HD-2D view the walls of the fortress go on above, too, and its windows and its great cloth are where the castle has them. Only
  this time the cloth is torn, the glass is red and violet, and iron chains hang where the others were.
- **The last stair does not end where you think.** Every stair has led you down, and so does this one: look between its steps on the way. In the HD-2D view the last floor has a
  sky of its own now, and something that lies below it.
- **The forest is an old wood now, with more than one kind of tree.** There are oaks with boughs between their clouds of leaves, limes, dark firs at its edges, a willow beside the water whose long strands swing in the wind, and somewhere one very old tree. You meet the same ones on the title, on the way down to Link and wherever you walk.
- **Fog lies on the ground of the forest, and it answers.** It gathers between the trunks and at the banks of puddles, flows with the wind and parts
  where Link walks. A sword cuts an arc into it, a spin clears a ring and a bomb blows it away, until it creeps back.
- **The houses of Rebel Village have become homes.** In the HD-2D view their walls are built of plaster, blue blocks or red stone, with the timber of the roof above them. A chimney goes up from the hearth, whose glow
  reaches the rafters, herbs and onions hang from the beams, and cloths and pots of herbs stand at deep windows.
- **Every pot is one of its own, and breaks into itself.** In the HD-2D view they are thrown and glazed clay now. No two are the same: some have a chip or a hair
  crack, and each floor has left something on them. Whoever breaks one sees that very pot go to pieces, with glaze outside and raw clay inside. They bounce, rock,
  lie still and stay there, and Link pushes them along with his feet.
- **The game speaks French, Spanish, German and Brazilian Portuguese.** People, signs, items, menus and the very first page: every word of it. It starts in the language of your device, and Options > Game changes it at any time, also in the middle of a conversation. The French owes a lot to the community patch by Ka Wel.
- **Put the buttons on the glass where your thumbs want them.** Options > Controls > Layout lets you drag every button over the running game and pull it
  larger, swap the sides for the left hand, and try it out before you go on. A phone held across and one held upright each keep a layout of their own.
- **A call, an empty battery or a crash takes no adventure away any more.** The game writes down every floor as you reach it. If something ends it from outside, *Continue* leads you back to the beginning of that floor, with all that you had there. Whoever quits or dies gives it up as before, and Save Tents stay what they are.
- **The game comes to iPhone and iPad.** SideStore or AltStore installs the app and brings each new version. It loads the original by itself, the buttons lie on the glass beside the notch, upright and across, and controllers work too. Your saves are in the app *Files*. [How to install it](docs/PLATFORMS.md#iphone-and-ipad)

### The adventure

- **Closing the window asks first**, if a part of your adventure would be lost.
- **Stop for a moment now and then, and listen.**

### Rebel Village and its arcade

- **The doors of Rebel Village fill their frames when you look from behind Link.** The lintels follow the round tops of the doors, and the vine hangs clear of the doorway.
- **By the falls, Doris grows herbs for tea on her windowsill.** From behind Link you can see her shawl on a wooden peg, light through the lattice and the heart in the door and snow on the woven awnings.
- **In the village, the window bars sit clear of the stone and the ivy hugs the corners.** The clay bottles hang by their necks, a blue ribbon circles the philosopher's straw hat, and the smith's sword and shield stand clear of the eaves. The elder's reed mat meets the beam beneath it.
- **A tower with a bell stands in the arcade.** Strike its plate with your sword while the light is at the top, and the puck climbs past a chicken,
  a soldier and a knight, slower and slower, to the princess and her bell. A blow costs 1 rupee. The bell gives 2, once for each visit.
- **A cucco there carries whoever climbs onto it.** For 1 rupee it rocks for ten seconds, with running lamps and a small song. It wins nothing.
- **The village beds have a softer pillow and a folded blanket.** Books and glazed pots sit on deep shelves, the wardrobe has panelled doors, and the kettle hangs above the fire.
- **The green stone hearth has a soot-darkened recess and an iron rail.** A short hook holds the kettle above the logs. Iron hoops bind the worn red staves of the village barrels.
- **The low bed has a soft rose pillow and a curly sheepskin.** Beside it, four brown jugs with rose handles stand between two candle stubs. The wardrobe has a wooden panel behind the arch of its doors.
- **The two blue cupboard doors catch the light from the window.** A black iron pan rests on a cream and olive brick range. The window glints on the curved sides of the jugs. The wool on the low bed curls over the edge in one piece.
- **The smith hangs his tools on an iron rack.** His hammer rests beside the forge and the blue water of the quenching tub. The shops have counters with recessed wooden panels and the larder holds glass jars of preserves.
- **The cook has a stew on the olive brick stove.** The fire rises around the hanging kettle, the green stones have narrow joints, and the blue glass doors share a softer window reflection.
- **The village pub takes less work to light on Low.** The lamps share one reflection on a dull surface, and the walls skip the light and wear of paths outside.
- **The library has deep shelves of leather bindings and rolled maps.** A ribbon marks a page in the great orange book on the oak table. In the pub the keg has a tap, the mugs have open mouths and the bottles catch a streak of amber light.
- **The library shelves have honey-coloured frames and pale inset tops.** Cream, wine and brown books stand up to the shelf above. The publican serves red stew beside the green hearth with its toothed lintel.
- **Billy’s chests have finger holds cut into each drawer.** The farmer’s cabinet stands on four splayed feet. Bark wraps around the stump tables, and the round stools have bevelled staves.
- **The village gardens have grown.** Cacti carry their thorns on the ribs, with young plants at their feet and short arms in the sand. The clipped bushes sit snugly in their wooden tubs, and green shoots peek through the red and yellow blossoms.
- **Firelight warms the houses of Rebel Village.** It falls across the floorboards and reaches the beams above. The windows still cast patches of sunlight across the room by day.
- **Somebody else has the farmer's bed.** One of the cuccos sits in it, in a nest of straw, and is fast asleep. Nearly.
- **Time goes by in Rebel Village.** In the HD-2D view the sun rises over its roofs, shadows wander over the square, and at night there are stars in the river and lamps behind the windows. Now and then a
  shower passes, and everything glitters after it.
- **Look along the street from behind Link.** The potter leaves bowls upside down on her sill, Billy hangs his rope below the ivy and Merv dries flowers beside a violet lamp. Each home and shop has a detail of its own.
- **Their floors are boards that somebody has sawn and nailed down.** Feet have worn them pale from the door to the hearth, the table and the bed.
- **Furniture no longer cuts into its neighbour.** A shelf beside a stove shows its whole side, and in the view from behind Link no wall stands in a hearth or a shelf.
- **Whoever keeps a shop can get out from behind the counter.** Where one goes around a corner and ends at the
  wall, its last piece is a leaf with two brass hinges.
- **The food in Rebel Village looks good enough to eat.** Every house has its own meal in the kettle, in the pan and on the table, from the potter's porridge to the sausages of the pub. A few people have laid a place for themselves, and what is hot steams.
- **The lady in the garden house bakes a cake every morning.** It gets smaller all day, and what is in it goes with the season.
- **By the river.** Behind Link, timber beams carry the planks across the water. Each riverbank stake has a slanted cut that follows its bark. In autumn the rake and its smoking heap of leaves sit on the ledge above the square.
- **A walk through the village.** From behind Link you can see through the small arches in the cemetery wall. The three clay bottles cast shadows on the brickwork, and seven worn plates rise from the desert boulder.
- **A clearer view of the square.** Behind Link the gate and each stretch of fence fade with their posts. The sign rests on a wooden brace, the snowman stands on his ledge, and the Christmas globes catch just enough light to show the little firs inside.

### Looks and sound

- **Chests open like heavy ones.** The hasp springs up, the lid follows slowly, falls onto its end and comes back a little, and the hasp swings from its
  edge until it is calm. What was in it comes out of the box, past the lid. (HD-2D view)
- **A room remembers what happened in it.** In the HD-2D view bombs and fires leave soot, and ice leaves frost that melts into a wet spot. Pots, stones, bushes
  and arrows leave pieces that Link pushes along with his feet, and his wet boots leave prints that dry. All of it is still there when he comes back, until he
  leaves the floor.
- **Everything has a back.** With the camera behind Link you walk around things. So chests have hinges, shelves and counters are as deep as they look,
  thrones and beasts of stone stand on their own feet, hedges are thick down to the ground, and below the crown of a tree you see its boughs. (HD-2D view)
- **The walls of the basement and the prison are built the way they are drawn.** Their steps and ledges are cut from the stone of the wall and only their worn edges are light, ten rows of small bricks go down to the lower floor, and a low passage is a dark hole in them with a thin frame. The prison has a grating only where the game shows one, and over its cells the wall goes on.
- **The stone beasts are beasts now.** In the HD-2D view the ones in the lairs of Lanmola and Moldorm crouch under their shells and bare their teeth, and in
  Agahnim's Fortress the demon sits there with its horns, its snout and the sign on its lap, and the mask on the wall has its tusks. They stand upright, so they
  are right from every side when the camera is behind Link.
- **Every stone in the walls of the castle and the fortress has a colour of its own.** In the HD-2D view grey olive lies beside warm ochre and slate beside umber, all of them
  equally light and close to each other. Near a lamp one sees the single stones, and from afar the wall is as calm as before.
- **The catacombs answer.** What you do there comes back from high above, once and softly: the blade on stone, a pot that breaks, a bomb.
- **Treasure chests have handles and a hinged catch.** The bands bend around five boards. Open the lid and the catch hangs from its edge above the blue lining.
- **The ball of a crystal switch is polished glass.** A small light wanders over it as you
  walk past, and its red or blue glows deep inside, on the side away from the lamp.
- **The lava of the mines lies deep between boulders.** They fall away to it from the floor, large and small ones as they have come to rest, and the deeper they lie the redder it lights them.
- **From behind Link, the doors of the dungeons are as high as doors should be.** Each keeps the face that it has from above, only larger, and behind it a vaulted passage leads into the next room. Banners and chains make room for them. (HD-2D view)
- **The drains in the walls of the sewers are open.** Behind a riveted grating of rusty iron it is black, where a wooden rack hung before the wall.
- **Behind the hero, the flames over the pit sit in their brass bowls again.** The watching statue turns its eye, the rod stays in its charger and the smith’s tools hang on their board. Beside the tent, the logs lean together over cold ashes.
- **The barriers of a crystal switch are smooth enamel.** Violet and red ones look the same on every floor, up or down, and the bright line along their edge is the light of your lamp.
- **Every window gives its light.** In the HD-2D view some windows threw their pattern on the floor and the one beside them nothing at all. Now each of them lights the
  room, straight or softly, as what lies behind it does, and a wall that stands in the way keeps the pattern off the floor behind it.
- **The fairies have a pool that somebody has built for them.** Old stones laid by hand, the clearest water of the game, and two fountains that feed it. The great fairy's light lies in the water and on the walls. When she has healed you and goes, it goes with her.
- **You can now reshape a treasure chest in Blender.** The [model workshop](docs/MODELS.md) shows your changes in the room as you save. You can also try presents, village furniture and shop signs.
- **A turning bar of fire lights the sand in one soft circle.** In the lair of Lanmola its light lay there in pale tongues with hard edges.
- **The stones around a burning wall light have its light.** They are cut from the wall they hang on, and palest where the two flames are
  closest. When the light is out they look like the rest of the wall.
- **The fluted columns on the castle's walls run through from foot to head.** Above their ring stood a cage of thin bars before a black hole, where the original has the
  rest of the shaft. The same columns stand in the basement, in the prison and in the lair of Lanmola.
- **The way to the castle has grown.** Its edges wander, grass, clover and leaves lie over them, ivy hangs from the castle's wall, and here and there a
  glowworm sits at the foot of a tree until somebody comes close.
- **The light on a pot is soft around a small bright heart.** It looked like a white patch that somebody had stuck on it.
- **Light lies where the artists had painted it.** The golden bands of a chest, an old skull, the worn rim of a torch, steel and varnish
  gleam where a lamp finds them, and the gleam wanders when you carry a thing past it.
  The walls of each dungeon are built of one stone: their edges are bright because they are worn, and only on the side that a light shines on.
- **The great fairy stands in her caves.** In the HD-2D view the statues over the two basins are she herself: a woman of old golden stone with long hair and wide wings
  who holds her hands over the water. Her dress falls into it in long folds.
- **The rock of the catacombs, the mines and Moldorm's tower has grown together.** Around their lower floors lie broad lumps, shoulder to shoulder on all four sides and darker from row to row, where there were single pebbles. Large rocks hang over Moldorm's rooms with their points, the ledge of the mines is one piece of grey stone, and the rock of the tower is grey again instead of nearly black.
- **The thorns of the fortress grow out of its walls.** Their top is a thick pale lip in lobes, and each of them ends in a thorn, long and short by turns. Nothing lies on top of them any more.
- **What has grown looks grown.** The stakes of the village's palisade have bark and a pale point that was cut with an axe, in winter with a cap of snow, and
  over its gate lies a small roof of boards above carved signs. Curtains of roots are stems and loops that grow over each other and into each other, and the
  roots on the walls of the ruins and of Moldorm's floor are tied into knots. All of it is easier to know at a glance in the quality Low as well.
- **The half columns on the walls carry them.** On eleven floors they ended below the ledge like tins with a lid, and on four of them three dark dots on top looked at you like a face. Now they reach up to the ledge, and it runs around their heads.
- **Phones and tablets with HDR can show flames, lamps, lava, lightning and magic brighter than white.** That needs Android 14 or newer. It is off until you
  switch it on in Options > Display, because it takes more of the battery. White stays as bright as in your other apps. If anything looks wrong on your
  phone, wait twelve seconds and it goes off by itself. Nobody has seen it on a real phone yet, so tell us how it looks on yours.
- **Seven bright coals glow in the smith’s hearth.** The iron table stands on two broad feet, here and in the prison. Look for the same round stone posts at the graveyard gate and under the pearls in the temple.
- **Link cooks at his tent.** A small kettle of soup hangs over the wood of every save tent. Once he lights the fire, the flames go up around it and it begins to steam.
- **The doors of the houses in the village are made of one piece.** Their boards reach from the lower rail to the upper one, and the heart is
  sawn through them.
- **Lacquer, gold and silver each shine in their own way.** On red lacquer a light runs along the grain of the boards in streaks, on metal
  bands it lies a little uneven, as a hammer has left them, and beaten gold shows it in its own yellow.
- **Coals go on glowing.** When the fires of a room go out one after another, what they burnt on stays red for a moment and gets dark from its edge.
- **Whoever leaps keeps his shadow a moment longer.** In the light of a torch it slides out from under him as he goes up and fades, instead of being gone at once, and it comes back just as softly when he has landed.
- **Arrows, boomerangs and bones have a mark of their own shape on the floor below them.** Until now all of them flew over a round spot.
- **Whatever stands in the light of a window takes its piece out of it.** The bright panes on the floor of a hall end behind a throne, a jar or a step, and a soft shadow walks through them with Link.
- **In the halls nobody throws the shadow of a far away fire in the light of a window any more.** Each shadow takes only what its own light gives at that place. Right before a hearth Link throws a clear one, and it ends where the window's light begins. The light in the houses stays as it is.
- **A lock is a keyhole at first sight.** The lock on a locked door is the golden outline of a keyhole now, flat on the boards as the game draws it, and no
  longer a horseshoe on a heavy plate. One knows it on every wall, in the dark, on a small screen and from behind Link.
- **Water in the dungeons lies there like a puddle in the forest.** A fine waterline catches the light, and the shore is damp. You see the clay, the scales and the cobbles through its shallows,
  and it gets blue where it is deep. Link, the lamps and the windows are in it, now and then a drop falls in, and only where light falls do its waves throw a net of it on the ground.
- **The green water in the dwarven mines comes from somewhere.** It runs out of the basin through a notch in its
  rim, and no longer begins on dry stone.
- **Open doors tell of the room behind them.** In the HD-2D view the way through a door is dark now, as the game draws it, and lit at its far end where
  there is light in the next room. A little of that light falls through: warm from fires, pale from windows, and a breath of blue from water. Dark rooms
  and bosses keep what they have to themselves.
- **The light of a room fades along the passage to the next one.** In the HD-2D view the way from a bright room into a dark one was half lit and half
  black, with a line in its middle.
- **You see at once whether a floor switch is down.** Raised it wears its golden ring. Pressed it is a plain disc of copper, level with the floor around it.
  (HD-2D view)
- **Roots keep away from fire.** Where a bowl burns before a curtain of roots in the sewers or in the ruins, they have grown around it, and a strip of the wall is free.
- **Roots go down into the soil.** The roots of the trees no longer end on the ground: they sink into it, with grass around the place where they are gone.
  In winter snow lies on them, and on the stakes around the trees of Rebel Village.
- **Only what stands out of a rough stone shines.** A lamp on such a wall breaks into short streaks that wander with it, the hollows and
  joints stay dull, and where an edge has chipped its light line is broken.
- **The pale edges of walls keep their grain beside a lamp.** They were one flat bright band there.
- **Sand, dust and leaves come down by themselves.** In the HD-2D view sand trickles down the walls of the desert dungeon. In the catacombs dust runs from
  a ledge near Link once in a while, and in the ruins a leaf sails down through the light.
- **Sawn wood looks sawn.** The bridges in the mines are bare logs that feet have worn down in the middle, tied to each other with twisted rope. A stool in the houses of
  the village is a piece of a thick trunk now, with its bark on and rings in its cut.
- **Signs stand out from the floor behind them.** A dark line runs around their frame, as the game draws it. The hole through which Link gets into the
  castle shows its two broken stones. (HD-2D view)
- **No two stones of a rough wall are alike.** From the basement to Moldorm's tower each has a colour of its own, not far from that of its neighbours, and leans a little its own way.
  Near a lamp one sees the single stones, far from it the wall is as calm as before.
- **The ball of a crystal switch sparkles like polished glass.** Its spark is no longer a blue cross that jumps about: a light swells
  where the ball mirrors the nearest lamp, four fine rays run out of it, and it is gone. It wanders when you walk past with your lantern.
  Kinstones, gems and crystals flash in the same way, and the stars of magic and ice have become just as fine.
- **The idol in the temple puts out its tongue.** What looked like a ball in its mouth is a grey tongue with a furrow and a wet gleam, and its crown is one smooth
  dome. The knight in the fortress holds his sword in a closed steel gauntlet, the sorcerer has a robe that falls in folds to the ground, and the stone bird in the
  ruins has folded wings. All four stand upright and are right from every side when the camera is behind Link.
- **The village changes with the year.** Its trees and bushes blossom from 20 March to the end of April. Around midsummer the grass is tall and full
  of poppies, and fireflies come out at night. In October the leaves turn, each tree in its own colours, and fall until the end of November. They
  scatter when you run through a heap of them.
- **In the last week of October every pot is a pumpkin with a carved face.** From 24 to 31 October they glow in every area, and break into pieces of
  their own. Seasonal look under Options > Game switches all of this off.
- **The till in the shops turns its keys to whoever sells.** It stood with its keys to the customers. Now one sees it from its side, as in the original: low where the seller
  stands, and high at its back.
- **Crystals grow in the dark caves of the mines.** They have broken out of the rock at the foot of the walls
  and shine a little by themselves. Gold in the rock glints only while your lamp falls on it.
- **The stone owl in the fortress folds its wings over its knees.** The wizard, the boar and the horned mask there have new carvings, too, and the watching statue flashes in the dark before it shoots.
- **The watching statue stands on a carved stone base.** A polished stone glints between its bowed legs as one walks around it.
- **What hangs on a wall swings.** In the HD-2D view banners, crests, webs, old bones and curtains of roots move when Link runs past, strikes beside them or blows
  something up, or when a door falls shut. After a moment they hang still again.
- **The lamps behind the windows of Rebel Village breathe.** Every lit pane gets a little lighter and darker with its flame, and so do the lanterns beside the doors, which now burn at night, and those of paper
  on the last evening of the year. No two neighbours do it together.
- **Walk through the forest behind Link, and no two trees beside each other are the same.** Slim ones stand beside stout ones, low ones beside tall ones. Some lean, some fork, and an old oak stretches a heavy bough. You can tell each kind by its bark: dark clefts on the oaks, pale limes, red scales on the firs, and the oldest tree is silver.

### Title, menus, map and status

- **B in the main menu leads back to the title as you left it.** The camera and the name go back the way they came, the main theme begins again, and a moment later the hint stands there. Until now the whole beginning played once more.
- **Your language is not there, or you know a better joke?** A translation is one text file. Lay it into the folder `texts` beside your saves, start the game and read it, [as this page says](docs/TRANSLATING.md). Whoever has worked on one stands in the credits.
- **Loading shows how far it is.** On some computers and phones the first starts take a while, because the graphics driver gets everything ready then. A thin
  line of light now grows out of the small light in the dark, and when it has reached its end the title begins.
- **Prompts are quiet.** "Lift" and all the others have lost their dark boxes. They are half as large and stand right over the thing that they are about, with
  the button first. They come and go like a breath, make way for enemies, flames and doors, and a word that you know comes back only when you have stood still
  for a moment. Prices, first words and "Inventory full" look the same way, and so do the hints below every page.

### Controls, touch and vibration

- **PAUSE and BAG stay in their corners when you hold your phone across, too.** They used to jump to the lower edge when a page opened. Now the same
  place opens and closes it, L and R lie below them, and a page has the lower edge of the screen for itself.
- **The glass only has the buttons that do something.** The one for the thing in your hand comes with your first thing and shows it. L and R, and in a
  browser the one for the full screen, are only there on pages, PAUSE and BAG are in the upper corners, and you see an enemy through any button.

### Handhelds, PCs, phones and the browser

- **Large rooms and the village take less work on small handhelds.** What lies outside of the
  picture is no longer worked out, which saves about a tenth of the work for each picture there.
- **Rebel Village in the snow runs faster on weak handhelds.** In the smallest quality it takes about a tenth less work than before, on a chip like
  the Mali-G31 in the RG35XX Plus.

### Installing and updates

- **The first start no longer looks as if it hung.** On some PCs with a fast graphics card the small light in the dark stood still for seconds
  just before the title. Most of that work is now done while the loading page is up, and the light goes on breathing during the rest. And when the loading
  page has brought everything, it says what the game is doing until then.
- **Setup for Windows shows the terms of playing over the internet.** It does so once, and an update does not ask again. The same text is on the game's website.

### Fixes

- **The air in the castle, the prison, the catacombs and the fortress is alive again.** Dust floats in the light, drops fall in the
  damp rooms, and now and then dust trickles from a ledge of the catacombs. It was missing since the walls there are so high.
- **What Options > About > Copy puts together fits into a report on GitHub now.** With two long logs it was too long, and GitHub refused it.
- **Cracks in walls south of a lower floor lie on their wall.** Some of them hung in the air beside it, or a part of them did.
- **The pale edge of a wall in the fortress runs through.** In one room it broke off in its middle, with a small bright triangle beside it.
- **Gold stays gold beside a flame.** In the qualities Low and Medium of the HD-2D view it turned green there.
- **The Kinstone on its pedestal floats again.** In the new view the shadow below its tip was missing, and it seemed to stand on the table.
- **The game goes on when you close the launcher that started it.** On some systems it ended soon afterwards, because nobody read its messages any more. It also
  begins now if a launcher gives it no place for messages at all.
- **The game survives a window that has almost no width.** If its window was a single pixel wide while a new adventure began, for example because another program
  was arranging your windows, the game crashed.
- **The game goes on when your graphics driver needs a moment.** A phone may take the picture away from the game and give it back later. If the driver refused the
  first try to draw everything again, the game stood still until you closed it. Now it tries again every second.
- **Your saves survive a browser that does not answer at once.** Safari sometimes fails to hand them over for a moment. The game asks again, and if it still
  gets nothing, it tells you that this visit cannot save and leaves what is stored as it is.
- **Your players are kept when another program holds your save file.** If a virus scanner or a cloud folder had it open at the wrong moment, the game could begin
  a new file in its place, or say "Game saved" although nothing was.
- **Your players are found again after the power went while the game saved onto a memory card.** The new file could lie there under another name, and the game
  began without any player.
- **Whoever goes into a house takes their shadow along.** In the new view it lay on the roof over them for a moment.
- **The stairs inside of a room always let you up and down again.** If something threw you back and you fell into a pit, or you looked into your bag just then, they could stay closed as if there were a wall, and you stood in front of them.
- **The low walls that a crystal switch raises get dark where the floor around them does.** In the qualities Low and Medium of the HD-2D view a long one glowed all the way through a dark room.
- **Blocks that a crystal switch raises are of one colour on all their sides.** In the HD-2D view one saw white and grey blotches on them from the left.
- **Walls and pits of the next room have their colours from the first moment.** On the way through a door thorns were yellow for a moment, and pits beside a room with lava turned red.
- **The picture is right at once when you turn your phone.** In a browser the new space beside the room was filled with stripes for a moment, and the title
  was stretched to the other shape. While you pull at a window on a PC, the new space is dark until the window keeps its size.
- **In dark rooms the stone behind a burning wall light is bright again.** The lamp's own frame, the carved guards of a boss door and banners beside it stood in the dark
  although the flame hangs right before them.

## 3.0.0-beta.5 (2026-12-28)

The first floor of the dungeons goes on above its walls: Hyrule Castle is a hall now, with the storm behind its tall windows. Flames rise, tear and lean away when you run past, and every one of them throws shadows of its own. The trees of the forest are old, with bark, roots and moss, wood has a grain, and what Link lifts is in his hands at last. Forest, village and the land behind a dungeon's walls fill a screen of any shape. The first title comes in the quality that your device can do, and every gamepad plays on Android. This is the fifth pre-release on the way to version 3.0. [Its page](docs/releases/v3.0.0-beta.5.md) has pictures and says what is not in it yet, and beta.2, beta.3 and beta.4 find it by themselves.

### Highlights

- **The castle is a hall.** In the HD-2D view the walls of the first floor go on where they used to end: columns, niches and long cloths rise into the
  dark, and around the rooms lies solid stone instead of black. Tall windows let the storm in. Its cold light lies on the slate with the rain running down
  in it, and now and then the clouds flash far away. Cracks and hidden doors are as easy to find as before.
- **Fire burns.** In the HD-2D view flames rise, tear into licks and are gone, and no two of them are alike: a small calm drop on a candle, two fires on
  a lamp at the wall, tongues over the coals of a bowl, low flames around the kettle of a hearth, torches that the storm presses down to their rim.
  Their light goes with them. When a flame ducks, the wall behind it gets darker for a moment, and the room as a whole stays calm. Run past a bowl or
  strike beside it, and its fire leans away. A torch that you light grows out of a spark.
- **Every fire throws shadows of its own now.** Between two torches you have two, each as strong as its light is there, and they cross each other, climb walls and tables and get longer as you walk away.
  They move with the light as well: around a turning bar of fire, behind a shot or a bomb, below a rocket over the village, and past every coffin that you carry your lamp by.
- **The trees of the forest are old.** In the HD-2D view they stand on thick roots that wind, swell and dive into the ground, with bark that has plates and
  deep furrows, moss, here and there ivy or fungus. The light of Link's lamp wanders over them, and in the rain they shine. The trees of the title
  and the tubs of Rebel Village have such wood, too.
- **What Link lifts is in his hands.** In the HD-2D view a pot floated up beside him. Now he grips it, pulls it against himself and heaves it over his head,
  and it goes with his arms. So it is with skulls, bushes, bombs, orbs and chickens, and when he puts something down.
- **Link's lantern hangs at the back of his belt.** From behind you see all of it, and from the front it shines beside his leg. In rooms that are light it
  burns low. He no longer seems to hold it in his hand while he strikes or raises his shield.
- **Wood looks like wood.** In the qualities High and Best of the HD-2D view the palisade, fences, the eaves of the houses, shelves, barrels, tables and
  the beams and log bridges of the mines have a grain that runs along each piece, with a knot here and there, and rings where a log is cut off. In winter
  snow lies on every rail of a fence.
- **The world fills your whole screen, whatever its shape.** On a wide, a square or an upright display the place goes on to every edge, where black
  bars were: the forest beside the path, the village, halls and caves far away. The room is as large as before and always whole, the game plays exactly
  as before, and nothing out there gives away what comes next. A slow device keeps the bars and its speed.
- **Hearts and the map have a good place in every window.** In a square or a high one, and on a phone that is held upright, hearts, magic and
  counters stand right above the picture and cover nothing of the room any more. What you wear and have found, the small map and the floors lie
  below it, all at once. On a very wide one they stand beside the picture and no longer at the ends of the screen. Messages go down below the
  picture where there is room.
- **Menus use the height of a square or high window.** The pause menu, the options and the list of buttons show more rows at once, also on a phone
  that is held upright. The rooms on the map and the board of the game of chess are larger, and in a window of 8:9 the things in your bag are, too.
- **The title and the main menu use all of a high or square window.** On an upright monitor, a square handheld and a phone held upright the name stands large at the upper edge, the hints stand at the lower one and the menu between them. On a phone all of its lines are in sight at once, and nothing covers the hero or the light in the castle's gate any more.
- **The way from the title into a new adventure fills a window of any shape to its end.** On a high or a very wide screen the picture no longer draws together to the shape of the game's own before the hero arrives, the bush that he passes keeps out of the camera's way, and the camera follows him softly when he sets off.
- **The very first touch leads into the forest.** Whoever plays for the first time begins at once, as Link and on the Hero's Path, without a menu and without a question. Both come when this first adventure is over or left. Until you have answered the question about the statistics, nothing leaves your device, and a No deletes what has waited for it.
- **The first title comes in the quality that your device can do.** Before it shows anything the game finds out how fast the phone,
  handheld or PC is. Until now the fastest phones and some fast PCs began with *Low*, and many players never saw anything else. A device
  that has stayed in *Low* or *Medium* is measured once more.
- **Every gamepad plays on Android, also one that only has buttons.** Those without a stick came in as a few keys of a keyboard, so nobody could
  strike with them. The buttons that another app sends count now as well, and the middle of a remote control's cross confirms.

### Rebel Village and its arcade

- **The cobbles of the village no longer change their tint where one room ends and the next one begins.** Stones that lie across the border are one stone again.
- **The basin of the guardian in Rebel Village is as light as he is.** In the HD-2D view its stones had their light from the wrong side.

### Looks and sound

- **From one hall of the castle to the next the way leads through the dark.** The high walls go out behind Link, for a moment both rooms hang in the
  dark with the passage between them, and then the next hall rises around him.
- **Windows in dark rooms have panes.** In the HD-2D view they were black arches beside a burning lamp, like holes in the wall or ways out. Now their
  glass takes a little of the light of the room, between dark bars.
- **On the tables of the castle stand goblets.** In the HD-2D view the one of silver looked as if something had been shot through it. Now one looks down into it.
- **You can take the lamp off Link's belt if it distracts you.** Options > Game > Lantern on belt switches it off and on, and his light stays the same.
- **Clouds between the stars on the last way, also in the lowest quality.** Its sky was nearly black there.
- **In Low and Medium a flame throws shadows as clear as in High.** They were dark only at the feet and soon lost on the floor, and now they keep their strength on the whole way and fade at the end. Behind a wall or a counter that hides the flame nobody throws one any more.
- **The wet way before the castle is mud in the lowest quality, too.** On the title and on the first steps it was so pale there that it looked like ice.
- **You find yourself behind a railing in the dark.** Whoever a railing hides in a dark room shows through it more clearly.

### Title, menus, map and status

- **Bombs in your hand are counted once.** While they lie in the slot their number stands there, also when it is the last one, and the counter beside it makes room for the others.
- **The pause menu only tells what you have chosen.** Starting gear and challenges stand on the card of your adventure when there are some, and no longer "No starting gear" and "Hero's Path".
- **The names of all pages begin at the same place,** on the left edge of what stands below them. Until now "Who is playing?" stood in the middle, and "Statistics" beside its card.
- **"Press" and the picture of the button.** The frog and the oil lamp no longer say "the" before it.
- **The first start goes from the loading page straight on into the title.** The name stays where it is, the music begins with the light, and a second later stands there what to press. Until now the finished title went away again and came back after thirteen seconds. From the second start on the whole beginning plays as before.

### Controls, touch and vibration

- **Tap on the sign, and Link does it.** A finger on "Lift A" lifts, on "Open A" it opens, and the letter on every sign has the colour of the button that
  does the same. STATUS leaves the glass where your things and the map stand beside the picture anyway.
- **On a phone held upright the buttons stay under your thumbs when a page opens.** They used to get smaller and move up, so a second tap on
  BAG or PAUSE missed. Now it closes what the first one opened, and the stick is wherever your thumb lies there, too.

### Handhelds, PCs, phones and the browser

- **Weak handhelds have up to a tenth less work with a picture of the HD-2D view.** Most of it is saved on the title, on the way into a new
  adventure and in the village. The pictures are the same as before. On a wide or square screen of such a handheld the title has a few pixels less than
  until now, so that it runs as well as on one of 4:3.

### Fixes

- **A bar under Options stops where your finger leaves it.** On a slow phone the ones for sound and for
  the buttons on the glass stopped a little before that if you let go while the finger still moved.
- **Nobody stays behind on the border between two rooms any more.** If something solid was in his way there,
  Link could be missing in the next room, and the adventure did not go on.
- **A bomb no longer glares in a dark room on a display with HDR.** Only the middle of its fire is as bright as a flame.
- **The bridges of the village lie still in the qualities Low and Medium.** The dark joints between their boards were thinner than a pixel of a small screen, so
  they flashed with every step towards them. Now none of them is thinner than that.
- **In Medium the shadow of a corner reaches as far as the light of its torch.** It ended half way, in a round dark patch on the floor.
- **The lawn goes on where you have cut a bush.** In the qualities High and Best the ground there was a pale square with sharp edges, most of all in a flash
  of lightning.
- **On a bridge of logs one stands on the logs.** Whoever crossed one had nothing dark at his feet and seemed to hang over it.
- **Every fire on a wall lights the floor before it.** Above the door of a high room and on the wall in front, the new view had that light deep in the stone, so the way out stayed dark.
- **What you set before your first adventure stays.** Music or sound turned down to zero, "Item messages"
  and the look of an old screen went back to what they were when the first adventure of a player began.
- **On a phone the stick is there from the first picture on.** At every start a D-pad
  flashed up in its place and turned into it.
- **The flight into a new adventure begins softly, however early you press.** Whoever pressed a button within the first seconds
  saw the forest shine through the title at once, nearly twice as bright from one moment to the next.
- **A bush beside the way into a new adventure keeps its leaves.** On a wide screen its upper half was black for a moment while the camera flew past, in
  the qualities High and Best.
- **The floor keeps its own colour on the AYN Thor.** On some devices with a Snapdragon 8 Gen 2 it could take on the
  green or blue in which an enemy flashes when it is hit, and keep it in the next rooms. We mended it without one of
  them at hand, so please tell us if you still see it.
- **A blow just before a door no longer leaves Link behind.** If a foe hit him there, the picture could go on into the
  next room while he stood still, and the adventure did not go on. Now he walks on.
- **No black line stands at the right edge of a hot room any more.** Where the air shimmers with heat the last column of the new view's picture was empty.
- **Link goes into the hole in the castle's wall as a whole.** In the new view his head was gone first, and then one looked at an empty hole for a moment. Now he gets dark on his way in, and the picture begins to close with his first step inside.
- **Link is seen on his way into the hut in the south of the village.** In the new view the floor in there lay over him, and only his feet and a faint head looked out.
- **A doorway beside a fire is as bright as the wall around it.** In the qualities High and Best the ones on a lower floor stayed dark. Closed doors, lamps on walls and the trees of the village have the shade of their own place as well.
- **"Loading" stays where it is.** On a phone or tablet held upright, the small light and its word could jump up
  for a moment at the start, and shine brighter there. Now they stay in the middle until the title begins.
- **You can no longer walk off behind the walls at a door that is locked from the other side.** If you came to one
  without a key, you could step aside in the middle of the doorway, into the dark and off the map.
- **A low wall in the south has one light along its whole length.** In rooms on the lower floor its top changed from bright to dark in a straight line two steps before the corner.
- **From one page of the menu to the next the light no longer flickers.** For a tenth of a second it got brighter and then darker than both of them.
- **The pale bar along the top of a wall between two floors is pale in Low and Medium too.** It was grey there.
- **More than ten hearts fit on the card of a saved adventure.** On a phone the last line under them lay below the card.
- **A very small window no longer ends the game.** With buttons on the glass, one of a few pixels could
  crash it. On a PC a window that you pull now stops at 320x240.
- **The title stays behind the buttons while you size them.** On a phone, an old green floor
  showed there as long as a finger dragged "Button size" or "Button opacity".
- **No dark line runs across the grass of the title any more.** In the lowest quality one lay beside
  Link, there and on the way into a new adventure.
- **The farthest treetops of the title have no black outline any more.** One saw it in windows that are higher than wide, on a phone held upright for example.
- **The tops of walls have no thin bright lines.** In the qualities High and Best some graphics chips drew them there.
- **Walls in Medium are as light as in the other qualities.** They stood in their own shadow, darker than in Low, with streaks across them.
- **The picture no longer flickers white on a fast display.** On some Windows PCs with a display faster than 60 Hz
  the title and the flight into the forest flickered white, many times a second.

## 3.0.0-beta.4 (2026-12-26)

On a touch screen you walk with a stick that is wherever your thumb lands, and the buttons are as large as you like them. Link wears the lamp that lights his way. After a death any button or tap leads on, and every start goes straight into the title. Large chests have an inside, shutters fall, locks break off, and the machines in the back of the pub are made anew. This is the fourth pre-release on the way to version 3.0. [Its page](docs/releases/v3.0.0-beta.4.md) has pictures and says what is not in it yet, and beta.2 and beta.3 find it by themselves.

### Highlights

- **On a touch screen you walk with a stick that is wherever your thumb lands.** You no longer have to look where to press. Whoever likes the
  D-pad better has it back with Options > Controls > Move with.
- **The buttons on the glass are as large and as clear as you like them.** Options > Controls has a bar for each, and shows the game with the
  buttons on it while you drag one. On a phone held upright they are larger from the start. While a message is open, the buttons that it does not
  need make room for it.
- **Link wears his lamp at his belt.** The candle or the blue oil lamp hangs there in the HD-2D view. It swings when he walks, turns or strikes, and burns where it is dark: his light comes from it. How far you can see stays the same.
- **After a death nobody has to wait any more.** Once the hero has fallen, any button or tap leads on to "Start over" and the other ways, and in the HD-2D view stands below "Game Over" how far the adventure went: the floor and the minutes.
- **Every start leads straight into the title.** Before it built itself up out of the dark, the finished picture with the whole logo flashed up for half
  a second. Now there is only the small light with which the title begins, and *Loading* below it if it takes longer than a second.
- **The machines in the back of the pub are made like those of the arcade.** Their screens are glass with light behind it: cards are dealt there, and Mothula beats her wings before a lamp. Whoever stands before one has its light on them, and so have the stool and the boards, in the evening more than by day. Each stands in a table of oak with a roll of leather for the arms, and the front around the picture has the same colours while you play. The pool table has cushions and pockets. (HD-2D view)
- **A large chest has an inside.** In the HD-2D view one sees folds of cloth below a golden rim and a cushion when it opens, and boards in its lid.
- **A chest that a switch brings grows out of light.** In the HD-2D view it stands there at once, bright from top to foot. The light sinks to the
  floor and leaves wood and iron.
- **A shutter that closes behind Link falls and hits the ground.** In the HD-2D view it sank slowly and went on after the room was shut. Now it is
  down, in its dust, in the step in which he is locked in.
- **The lock of a door falls off.** In the HD-2D view it was simply gone. Now it snaps open, tips over and breaks on the floor while the door swings
  open.

### Looks and sound

- **Walls stay calm beside much light.** The light that comes back from floors made some walls and statues of the HD-2D view far too bright and too
  colourful, most of all in the narrow blue corridors of the Water Temple. Now it makes them a third lighter at most, and stone keeps its own colour.
- **What a bomb breaks out of the castle's wall are its own stones.** In the HD-2D view they had another colour than the wall, and the hole came later
  than they did.
- **The caves near the village have their stony floor back.** In the HD-2D view it was bare red earth. Now low stones look out of it, as the game draws
  them.
- **Crystal switches and Beamos look as the game draws them.** In the HD-2D view the switch was a white shell with a red spot. Now it is a cut
  stone in white claws on a dark foot, and the Beamos has a ribbed shaft and looks around out of its slot.
- **Shelves show what stands in them.** In the HD-2D view the boards cut off the pots and jars below them. Potions are of glass, and the old barrel
  is dark again.
- **No moss grows in a door any more.** In the HD-2D view a dark cushion lay in its posts here and there, or in the light below its leaf.
- **Walls stand in the light of their floor, also at the lowest quality.** In the HD-2D view on phones and handhelds the lower half of a wall was a
  dark strip, most of all in the corridors of the Water Temple and in the Sewers. Now the floor lights it there, too.
- **Pots are glazed.** In the HD-2D view lamps and windows are on them as small bright spots, which wander over a pot while Link carries it past them.
- **The wall through the middle of the pub is a wall of the house again.** Dark paving with moss lay on its top, and its end was a bare
  white slab. Now a carved beam runs along it and around its end, as on the walls around the room, and so it does in the two other houses with
  such a wall.
- **No black dashes on walls any more.** In the HD-2D view a broken dark line ran along the pale ledge of walls in the castle, the basement and the
  prison, and a broken light one around the tops of cave walls.
- **In the lowest quality the way to the castle is a way again.** The castle in its puddles had hard, dark shapes there that looked like holes, so
  now they show the sky, and the edge between mud and grass is soft instead of jagged.
- **Low walls that a crystal lowers go down in one move.** In the HD-2D view they did so in four jumps, and their light edge tore at each of them.
  Now they sink and rise smoothly, with dust along their edges as they go into the floor.
- **One sees the rod that charges in its ring.** In the HD-2D view the ring for a rod was a ball of glass without a hole, and what Link had put into
  it was not to be seen. Now each of the six rods stands in it.
- **Cut roots fall.** In the HD-2D view a curtain of roots was gone in the same moment as Link struck it. Now the blade goes through it strand by
  strand, and each drops and crumples to the heap that lies there afterwards.
- **A shut door in a side wall of Moldorm's rocks is pale, an open one dark.** In the HD-2D view both looked like rubble in the wall.
- **The skulls that Link lifts have a face.** In the HD-2D view they have deep eyes, cheeks, a jaw and four teeth, as the game draws them, also while
  they fly.
- **Blocks with spikes are of dark steel with white spikes, as the game draws them.** In the HD-2D view the whole block was white, so its spikes were
  hard to tell from it.
- **Cliffs and ledges have no streaks any more.** In the qualities High and Best of the HD-2D view the marks on the cliffs of Rebel Village and on the
  ledges of walls were drawn out wherever a stone does not face you. Now they are small pits on every side.
- **Blocks that a crystal switch raises have one colour.** In the HD-2D view their sides showed white and grey blotches beside the colour of their top.
- **Pots, skulls and bushes have a weight.** In the HD-2D view a pot comes up over Link's head in one go, leans when he starts and stops, tumbles
  through the air when he throws it, and its pieces fly on where it was going.

### Controls, touch and vibration

- **A thumb on the glass no longer has to look where it lands.** A finger that comes down just beside a button presses it, the whole lower corner
  walks, and the D-pad comes along when your thumb slides past its edge.

### Handhelds, PCs, phones and the browser

- **On Windows PCs with an AMD graphics card the title should come about seven seconds sooner.** From the second start on the game waited in the dark for
  effects that the driver of the card keeps ready by itself. Nobody has been able to try it on a real one yet.
- **On Android a thumb at the edge of the screen walks.** Until now the phone took it for a gesture of its own and laid its bars over the game.

### Installing and updates

- **In the browser the first start waits when PortMaster is busy.** In a school, a train or wherever many people share one address it gave up after a few seconds. Now it goes on by itself, for up to two minutes, and keeps what has already come.

### Fixes

- **The page of the browser version shows the castle, the way and the hero again.** Beside the name there was only dark forest to be seen, on phones as well, because the picture stood too far to one side.
- **Nothing glows in dark rooms that has no light.** In the HD-2D view the rock beside the door of a cave shone orange, and a table near a bar of fire
  was red all over. Now the day is pale in there, and a table is as light as the floor around it.
- **Pots, blocks and machines look the same in whatever light you see them first.** In the HD-2D view those that you met in the dark kept blots and wrong lines until you loaded your game again. The tent always has its red seam now.
- **On displays with more than 60 Hz the buttons of a touch screen do what they should also while Smooth motion is on.** The cross did not follow the
  thumb there, and a finger that slid on to the next button kept pressing the first one.
- **On a phone held upright the menus stay in their place when a controller connects or leaves.** Their lines ended up below the buttons on the screen, and the hints became tiny.
- **Cut flowers fall apart into petals again.** In the new view they were white leaves as large as Link's head.

## 3.0.0-beta.3 (2026-12-26)

Water looks like water in every area of the game, snow lies in Rebel Village until 6 January, and on the last evening of the year fireworks open over its roofs. Light comes back from what it falls on, flames are brighter than white on a display with HDR, and W, A, S and D walk. The first thing you find is ready on X, and the game waits for you when your controller goes. This is the third pre-release on the way to version 3.0. [Its page](docs/releases/v3.0.0-beta.3.md) has pictures and says what is not in it yet, and beta.2 finds it by itself.

### Highlights

- **Water looks like water.** You look through it at the floor, which goes on below it. The sun, a lamp or a window draws a moving net of light on
  its bed, deep water has more of its colour, flames and people are mirrored in it, and your legs send out waves. What nobody has built a basin
  for lies on the floor like a puddle. The river of Rebel Village runs over sand and stones, and every area has a water of its own.
- **Snow lies in Rebel Village from 1 December to 6 January.** It covers the roofs, the hedges and the fences, the sun is low and golden, and Link
  leaves footprints. From inside the houses you see it fall behind the windows. `Options > Game > Seasonal look` switches it off.
- **On the last evening of the year there are fireworks.** On 31 December and 1 January they open over the castle behind the storm, on the title and
  before the gate, and over the roofs of the village, where lanterns hang around the square. Puddles and the river show them, and you hear them a
  little later than you see them. At midnight there are more of them.
- **Light comes back from what it falls on.** In the qualities High and Best of the HD-2D view a patch of sun warms the pillar beside it, a red carpet
  colours the wall next to it, and lava lights the walls of its pit from below. Far from any light rooms are a little darker now, so they look deeper.
- **On displays with HDR, light is brighter than white.** Flames, lamps, lava, lightning, magic and fireworks shine as no other part of the picture
  can, and everything else looks as before. So far that goes for Steam's Game Mode. It works by itself as soon as HDR is on, and `Options >
  Display` lets you switch it off or choose how bright white is.
- **On displays with more than 60 Hz everything moves more smoothly, at 120 Hz with twice as many pictures as before.** The game stays exactly as fast and
  as hard as it is. That happens by itself while your device is plugged in, and Smooth motion under Options > Display switches it on or off for good.
- **W, A, S and D walk, J swings the sword, K acts and L uses the item in hand.** All the keys from before still work, and signs name the ones you
  use. Options > Controls > Keyboard changes both keys of an action, and you can type the name of a hero.
- **What you find is ready on X.** As long as nothing lies on X, the first thing that you can use there goes on it by itself: the bombs under the
  bushes, a boomerang from a chest, a potion from the shop. What you have put on X yourself stays there.
- **The game waits when your controller goes.** If it is switched off, runs empty or loses its connection while you play, the game pauses and says
  so. Switch it on again and press a button, or go on with another controller, a key or a finger. Not on the Switch yet.
- **Everything listens to a finger.** You can answer every question with one: tap Yes, No, Buy or what else a message asks, and tap the message to
  read on. An answer counts when you lift your finger, so you can still slide away from it. The rows of the menus are as high as a finger, long
  lists scroll, and volume and blur are dragged along their bars. The first tap on a setting only chooses it, so you can read what it does.
- **A benchmark shows how fast the game runs on your device.** `Options > Display > Benchmark` on the title is a journey of about a minute, from
  the storm before the castle to the fortress. It ends on a page with the pictures a second at every place and the quality that suits your device.
  The journey is the same everywhere, so two devices can be compared.
- **The game has a new logo, and its title only says "Press any key".** A castle's wall runs below the name, and in its gate stands another gate,
  and another one behind it. Really any key, button, click or finger begins, and on a phone the forest fills the whole screen.

### The adventure

- **"Game saved" says what a death costs: this save is lost.**
- **A full memory card no longer says "Saved".** If your adventure cannot be saved, the tent says so and you can try again as soon as there is room. Until you close the game you can play on and continue from there, and what you had saved before stays as it was.
- **Listen when your sword taps a wall.**

### Rebel Village and its arcade

- **The big neon sign in the arcade shows the new logo.** The light comes out of the last gate and runs along the castle's wall to both sides.
- **The bones of the cattle in the desert stand in the sand.** In the HD-2D view they lay flat in it, and yet nobody could walk over them.
- **Every bush and fence of the village stands where it belongs.** Close to the border of two parts of the village, copies of what grows on the other
  side lay over the real things, green hedges over pink bushes, and came and went while you walked.
- **You stand on a bridge from the first step.** On bridges that lead south the first plank hid your feet.
- **A plays and B leaves, at every machine.** Video Poker took a bet from everybody who wanted to walk away with B. Now A deals, X changes the bet and
  B leaves, and with the cards on the table A holds one and X takes new ones for the others. A also starts Pitfall and Zerberk, jumps and
  shoots. On a keyboard, where the claw machine took back its question at once, one can play it now.

### Looks and sound

- **One sees the ghost at the grave in Rebel Village at first sight.** In the HD-2D view he was so pale that he got lost in the light pavement.
  Now he is as dark as in the flat view, on snow and in the evening, too. A weak green light of his own lies on the stone, and low mist creeps
  where he ends.
- **Hedges and overgrown roofs are fresh green on phones and handhelds, too.** In the smallest and the light quality of the HD-2D view they were pale, as if
  they stood in fog.
- **The two shops in the mines are two houses.** Each has its own roof, its own wall and a whole doorstep,
  as in the game. They shared one long roof before.
- **In the forest Link stops at the roots of a tree.** In the HD-2D view a strip of grass lay between them, as if something invisible held him.
- **The gates of the village throw a shadow of their own.** Below the one of the square lay a dark patch with a ragged edge that belonged to nothing.
  Shadows also go on from one part of the village into the next now, they lie on the snow of a bridge as well, and nobody has one on a roof above them any more.

### Title, menus, map and status

- **Nobody says yes by accident.** A question only takes an answer when one could read it, also from those who press A quickly through what is said.
  And a stranger who asks for Link's hearts or his magic for good gets "No" at first.
- **What somebody asks stands together with the answers.** The offer of these strangers no longer ends on a page that only says "in exchange."
- **The bag only offers what does something.** The item in hand says "Equipped" and no longer offers "Equip", and "Use" is gone for a ring, a cape
  or a medallion without enough magic.
- **"Edit" no longer changes who is playing.** Whoever looks at another player, renames or deletes one and goes back is still the one from before.
  Only choosing a player in the list, or "Play" on that page, changes it.
- **The list of buttons can be seen to its end.** Confirm, Back and Pause, which nobody can change, stand below "Restore all defaults" and stayed out of
  sight before.
- **With the HD-2D view off, the panels at the sides lie clear of the buttons of a touch screen.**
- **A full bag says so.** What you buy or find in a chest and cannot carry lies on the floor behind you, and now "Inventory full" stands over your head.
- **Without enough magic the bar blinks twice when you use an item, and an empty bar is easy to see.**
- **An offer in a shop shows how many rupees you have, and "Info" is gone where it only said the same once more.** The sign with a name and a price no longer covers other things for sale.
- **A page of a longer text ends with the end of a sentence where there is one.**
- **"Status" in the corner no longer lies on doors and stairs.**
- **The same words everywhere.** An adventure is an adventure on every page, no longer now a run and now a game, "Start over" is called that after
  "Game Over" too, and what the options do is said in words that need no knowledge of technology.
- **Messages about new items read better.** Where one shows a button, the word "button" is gone, and the text of the candle fits on one page.

### Controls, touch and vibration

- **On a keyboard the key that opens a question also takes the marked answer, as Enter and Ctrl do, and Escape says no.** Alt asked whether to save
  and then said no. Every question shows its buttons now.
- **Changing from a controller to the keyboard, to the touch screen or to another controller does one thing at a time.** The first press of Escape in a
  shop closed the offer and opened the pause menu as well, and in the options it left two pages at once.
- **An open message shows the right button at once** when you go on with another controller or with the keyboard.
- **You see yourself behind the buttons of a touch screen: one gets faint while you stand there.**
- **On a touch screen the two long buttons say what they do: "Pause" and "Bag".**
- **A tap on a hero takes that hero, wherever they stand.**
- **While you play with the buttons on the screen, the list of the controls leaves out what has no button there, and shows where each one lies.**
- **The bag listens from the first moment on.** Whoever opened it and went on at once stood one place too early, and then dropped, used or equipped
  the thing before the one he wanted. With the HD-2D view off, *up* in the first row and *down* in the last one no longer jump to another thing.

### Handhelds, PCs, phones and the browser

- **On Linux the game is among your apps.** The AppImage puts itself there with its picture when you open it for the first time, and goes along when you move the file. Options > Game > App list takes it out again.
- **In a browser, closing the page in the middle of an adventure asks first.** F11 fills the screen, and in Chrome and Edge every key belongs to the game
  there.
- **In the browser one tab plays at a time, so none saves over what you have played in another.**
- **On Linux the game's window has its picture.** The bar of the desktop showed an empty one.
- **No line of the log that you send us says the name of your home folder any more.**
- **On a PC the game opens once at a time, so none saves over what you have played in another.**
- **On Linux the game ends well when Steam ends it.** After "Exit game" in Steam's Game Mode, or when the computer was shut down, the AppImage crashed instead of closing, sometimes before it had saved.
- **The uninstaller for Windows leaves everything alone that does not belong to the game, also in a folder with other things.**

### Installing and updates

- **In the browser the adventures from 3.0.0-beta.1 come along.**
- **A server that hardly sends anything no longer keeps you waiting for hours: after a few tries the game says what is wrong and lets you try again.**
- **Saves that the game cannot read stay beside the new ones, also if that happens a second time.**

### Fixes

- **The bottle on the table is a bottle on handhelds, too.** In the smallest quality of the HD-2D view it looked like a burger.
- **Walls that stand in the middle of a room are closed on top.** In the HD-2D view they were open like a chute, beside the bars of a cell there was a
  black hole in the wall, and some had a window at their end that looked like a small door.
- **Nothing covers the words of the end any more.** With the HD-2D view off, hearts and counters lay over the thanks to Link.
- **The frog no longer sends you to a manual that does not exist.**
- **The hole in the castle's gate lets you in at its edges too.** Link walks to its middle by himself, as at every other door.
- **The librarian answers along his whole counter,** not only right in front of him.
- **With the challenge "No lights" no chest and no shop holds an Oil Lamp any more.**
- **The pale posts of the fortress have their stern brow and their grey foot.** Both were lost in the dark in the HD-2D view.
- **The Rings of Bombs and Arrows fill your bag and your quiver,** and no ring, potion or food is used up when it could give you nothing.
- **A roller with spikes keeps its colour on its way out of the dark.** In the HD-2D view it turned from a dull brown into orange from one moment
  to the next.
- **Every room has its song again, also when you come in with a star.** Whoever went through a door while the star was fading, or through a warp, heard the old song in the next room, even in that of a boss.
- **You see the stairs in the lower wall of a room.** In the HD-2D view they were a dark wedge, and the flames of a lamp stood before their arrow.
- **Blocks that a crystal switch has sunk are plain plates in the floor.** In the HD-2D view the pattern of the floor showed through them.
- **The tent looks the same before and after a save is loaded.** In the HD-2D view it sometimes had a red line around it.
- **The HD-2D view keeps every secret that the flat view keeps.** In some walls one could see what nobody should know.

## 3.0.0-beta.2 (2026-12-25)

Shadows, sunlight and waterfalls are made anew, everything that hangs on a wall or stands in a dungeon has a body, and every controller works from the first press. Hints are one word long, a saved adventure can no longer be lost, and weak handhelds keep up better. This is the second pre-release on the way to version 3.0. [Its page](docs/releases/v3.0.0-beta.2.md) has pictures and says what is not in it yet, and [Playing a pre-release](docs/releases/pre-releases.md) how to get it, this one time by hand.

### Highlights

- **Shadows say where everything is.** Whoever and whatever stands throws one, in one place they all fall the same way, away from its
  sun, its window or its fire, and who steps into the shade gets darker with it. What flies, jumps or is thrown has a dark mark on the
  floor right below it: there it will come down.
- **The village lies in one sun, and its square looks the way you know it.** It is as bright at the edges as in the middle, and the cliffs that turn
  away from the sun are warm instead of grey. The weathercock is one body of copper that bows its head again, with feathers in rows and a mint
  wind wheel that turns with the gusts. The gate is mint with slanting shoulders and shells, and the front of the golden shop is dark, with golden
  columns and violet curtains.
- **Waterfalls fall.** They looked like syrup in the new view. Now wave after wave leaves the edge, gets faster and bursts into foam at the foot,
  and behind the clear water you see wet dark rock. On rivers and pools the light lies in fine short strokes, as blue or as green as the water.
- **More of the dungeon stands in the room.** Medusa's face, the cannons, the statues with an eye that goes around, the posts of the last gate
  and the carts of the mines were still flat drawings in the new view. The masks of the ruins look out of their niches with slanting eyes, as in
  the original, skulls have their drawn shapes, and roots have bark.
- **Every controller works from the first press, by the letters that stand on it.** A acts and confirms, B swings the sword and goes back, X uses
  the item and Y opens the map, on controllers for the Switch, the Xbox, the PlayStation, by Valve, 8BitDo and others. On a PlayStation's it is
  cross, circle, square and triangle. The hints show the buttons of the controller in your hands, and `Options > Controls` draws it. If you like
  the places of the SNES better than the letters, choose them there.
- **The Steam Controller of 2026 works on Linux without Steam**, by Bluetooth: its buttons, its cross, both sticks and its rumble. The two pads and the
  buttons on its back have no use in the game yet. With its cable, with its receiver, and on Windows and macOS the game reads it in the same way, but
  nobody has tried that with a real one yet. Tell us how it goes.
- **A hint is one word and its button,** in the same corner of the game and of every page, and it goes when you know it: the word at a thing,
  "Status" in the corner and the button below your item leave after you have used them twice, and come back when you stand still for a moment.
  There is no hint for a button that your device doesn't have, and "Status" can no longer be taken for the button R.
- **Tap what you see, or click on it.** Rows, tabs, bars, cards, letters and the hints in the corner listen to a finger and to the mouse, on every
  page from the first menu to the pause menu, the bag and the map. The buttons on the glass and on a controller go on working beside it.
- **Link no longer walks over or through what is on the walls.** Pillars, lights, doors and banners reached into the room in the new view: in the south he stood on them, at the sides he went through the feet of the pillars. Now they are in their wall, as in the flat view, and everywhere he can walk there is floor.
- **An adventure can no longer be lost while it is saved,** neither by an empty battery nor by a phone that closes the game in that moment. A file
  of saves that is damaged, cut off or from another version no longer ends the game either. What can be read of a player stays.
- **Weak handhelds keep up better.** Where a device is too slow for the new view, the rooms are drawn with fewer pixels, all by themselves.
  Link, the enemies, hearts and all writing stay as sharp as they were. Dark rooms with many lamps need much less work.
- **Every system has the file that is usual there.** On Windows a Setup installs the game without a question and puts it into the start menu. A
  Mac gets a disk image, Linux and the Steam Deck one AppImage that is the whole game, and on a handheld it is a port like any other. For a USB
  stick there is still a ZIP for Windows.
- **A file for the Nintendo Switch.** It is for consoles that open homebrew, and so far it has only been tried in an emulator. If you play it on
  a console, [tell us how it went](docs/releases/pre-releases.md#if-something-is-wrong).
- **The game asks once whether it may send anonymous statistics.** They tell us on which devices it runs well, how far adventures get and what
  ends them. **What is sent** shows all of it: never a name, an ID, your saves or the model of your device. Without a Yes nothing leaves your
  device, and you can change your mind in Options > Game.

### Rebel Village and its arcade

- **The neon tubes stand around the arcade's door,** and what is said beside a machine no longer covers its screen.

### Looks and sound

- **The look of 25 December can be switched off.** On that day the original puts snow globes in place of pots, parcels in place of chests and a red
  cap on Link's head. If you like it better as on every other day, switch Seasonal look off under Options > Game.
- **There is time to look at the stairs and at the night in the tent.** In the new view you see Link on his way down for a second and a half, and
  the night by his fire lasts for two. Any button goes on at once, and your game is saved before.

### Title, menus, map and status

- **A long curse stays inside its box in the pause menu,** and the pause menu and the bag say how much is left to do: "Collect 40 rupees (12 left)".
- **The frame rate can stand in the corner of the picture.** `Options > Display > Frame rate` shows how many pictures a second you get.
  *Details* adds the longest wait for one of them, the last two seconds as a line, and the quality that is drawn. It is off until you switch it on.
- **The charger for rods says which button charges the rod** as long as there is room in it, and the hint at a dead explorer reads "Search" instead of "Talk".
- **A price tag goes over Link's head** when he stands right in front of it.

### Controls, touch and vibration

- **Going up or down in a menu no longer changes a setting by accident.** If your thumb touches two sides of the cross, or the stick comes past a
  side on its way, only up or down counts. A clear press to the side changes the setting as before. In the inventory and other fields one press
  is one step, never two.
- **A keyboard that Linux takes for a controller no longer counts as one**, as on the Framework Laptop 16. The game took it for yours.
- **`Options > About` names your controller**, and `log.txt` says which ones came and went and what the game makes of them. If one does not work,
  send us that.
- **B says no.** On every page B goes back, and now it also declines every question, as Alt and Escape do on a keyboard: "No" or "Cancel".
  Until now it said yes to the people, at the Save Tent and at the drinks machine, so a stranger got all your magic from a hero who wanted to
  walk away.
- **ZL opens Status where there is no stick to press**, as on many handhelds and small controllers. The hints show it, `Options > Controls` draws
  your controller without sticks, and you can still choose another button there.
- **If your system does not let the game read your new Steam Controller**, the first menu and `Options > Controls` say what helps: to start the game from Steam. The game puts
  itself into Steam's library if you like.
- **The older Steam Controller**, of 2015, should no longer lose its buttons on Linux while Steam runs beside the game. We have none to try it.
- **Old controllers that nobody knows** have SELECT and START where they belong if they have ten buttons.
- **A stick moves the hero however slowly you push it**, also with the first push on a controller that you have just connected or taken up. Until
  now he sometimes stood still until you let go of it once.

### Handhelds, PCs, phones and the browser

- **A slow memory card holds nothing up any more.** The game stood still until the card had written every small file, when the menu opened, when an
  adventure began and with each change of an option. Now it waits only while your adventure is saved, and once instead of up to eight times.
- **Nothing stands still any more once the title is there.** The game stopped for a moment again and again in its first minutes, for example when the bag was opened. What takes long is made before the title now, behind the small light. That can take some seconds at the first start and is short from then on.
- **The quality that suits your device is found at the start.** Some fast computers were taken for slow ones, because their graphics chip was still asleep.
  If you choose another quality in the options the game waits until it is there.
- **Rooms over lava are as sharp as all others.** The shimmer of the heat made them coarser in a large window. It also needs less time now.

### Installing and updates

- **In the browser the game has one address,** the one behind **Play in browser** on the home page. The address of the first pre-release leads
  there, too, and your saves come along.
- **Load this version by hand once.** The files have other names than those of the first pre-release, so it does not tell you about this one.
  On Android install the app over the one you have, on a handheld unpack the ZIP into `ports` as if for the first time, and on a PC or a Mac
  take the new file. Your saves come along, and from here on **Updates** finds the next one again.
- **The game's own folder has the name of the game.** On a PC it was called `beyond`. The first start gives it the new name, with everything
  that lies in it.
- **What is new reads more easily.** Under **Updates** each part of it has a line behind its name, and no heading is left alone at the end of
  a page.

### Fixes

- **The bars beside the picture glow softly.** On upright phones and in wide windows a flame at the edge of the picture threw a hard beam into
  them.
- **The soft dark behind the words at the top and beside the picture is whole.** On large screens and with some graphics chips, such as those by
  AMD, a slanted line cut it off.
- **Enemies that fly burn in the air.** In the HD-2D view the flames of Keese, Poes and Baris stood behind them, so they were red with hardly
  any fire.
- **No adventure ends for want of a candle.** Some doors open only when all torches of the room burn. Whoever had dropped the candle and
  taken the stairs could never open them. Now there is a switch on the floor of such a room.
- **Locked doors show their keyhole again,** and shutters their eye. In the new view one could hardly see them.
- **Dark rooms are dark up to the last stone.** The tops of walls over a door and the stairs behind an exit shone in some of them.
- **Lamps over the low walls around a deeper floor have their flames again.** Some of them were dark.
- **In the quality Low you see what happens to every enemy.** Where more than a few were frozen or beaten at once, some of them did not show it.
- **Lamps stay as bright as they are in a fight.** When many enemies ended at once, a room could lose some of its light for a moment.
- **Whoever is turned to stone is grey, also beside a torch,** and a block of ice is as dark as its room instead of shining in it.
- **A switch under a pot can be seen again.** In the new view the slab on which the pot stands hid it, and one only found it by stepping onto it.
  Now it is a copper knob that goes down under your foot.
- **The next part of the village is there at once.** For a moment some of its fields and cliffs were black while the picture went there.
- **Hidden rupees are hidden again.** In the village two of them looked out from behind their hiding places.
- **The green pool in the dark of the mines is seen to its end.** Away from its waterfall it was lost in the black.
- **The roof of leaves is closed in every quality.** In the two lighter ones there were black stripes between its leaves.
- **Nine spelling mistakes in what people say are gone,** from the barkeeper's first question to the prisoner's curses.
- **The pause menu calls it "starting gear", too,** and the help of "Infinite hearts" says what it does: you lose none.

## 3.0.0-beta.1 (2026-12-25)

The HD-2D view is here: every room has depth, light and weather, and the pixel figures of the game walk through it. The game is version 1.2.1 of the original now and runs on an engine of our own, the same on handhelds, PCs, phones and in the browser. This is a pre-release on the way to version 3.0. [Its page](docs/releases/v3.0.0-beta.1.md) has pictures and says what is not in it yet, and [Playing a pre-release](docs/releases/pre-releases.md) what to open and what happens to your saves.

### Highlights

- **The HD-2D view.** Every room is a small lit model that you see from a slant, and Link, his enemies, the people and the items walk through
  it as the pixel drawings of the game. It is there from the first start. The flat picture of the original is one switch away, under
  **Options > Display**.
- **The title is the place where the adventure begins.** The camera comes from the endless castle down to the forest where Link stands with
  his lamp. **New adventure** flies down to him, and you walk on without a cut.
- **The night before the castle is a storm.** Rain falls, splashes and runs, puddles mirror the castle when lightning strikes, trees and
  bushes move leaf by leaf in the wind, and grass gives way where Link walks.
- **Every area is a place of its own:** the castle in a stormy night, the violet basement, the green catacombs, sewers with blue water,
  the village in a late sun, sand in the worms' lair, a temple under water, mines with bright lava, a fortress in wine red.
- **The arcade is a hall.** Behind its small door stand about 30 machines on a glowing carpet, a dance stage, a counter with prizes and
  guests who play. Pitfall and Zerberk can be played beside the claw.
- **The game is version 1.2.1 of the original.** Until now it was 1.1.6 with much of 1.2.1 built in. The rest has come with it, among it
  the new prisoner, video poker, Pitfall and Zerberk, and what the game wears on 25 December.
- **All menus are new,** in one look and in the right shape on every screen. The first page shows where your adventure stands, with a
  picture of its last place, and every player has one, too.
- **A saved adventure stays.** It is there until the next Save Tent, a new adventure, your death or your victory. Before, **Continue** used
  it up, and whoever closed the game afterwards had lost everything.
- **One file for each system, and nothing to prepare.** The first start gets the original game from PortMaster by itself, goes on where a
  download broke off, and then begins. After that nothing needs the network.
- **Phones can be held upright.** The picture then fills the width, and you can turn the phone in the middle of the game.

### The adventure

- **On 25 December** the pots are snow globes, the chests are parcels and Link has a red cap. That day is part of version 1.2.1.
- **Sword, shield, gloves and tunic can no longer be dropped,** as in version 1.2.1. On the first floor the sword still can.
- **Bombs lie in the bomb bag** as soon as you have one, and you equip them from there.
- **After saving you can keep playing.** A Save Tent also asks whether you go back to the title or close the game.
- **Death is final at once.** The adventure is gone as soon as the game is over, not when you leave that page.

### Rebel Village and its arcade

- **Villagers begin to talk as you pass.** The first words of what they have to say stand above them, and A brings the rest.
- **At the slot machine you can walk away** while nothing spins.
- **Houses have a front, a roof with slates and lit windows,** and inside them beds, stoves, shelves and tables that stand in the room. The
  sun is low over the village, and it comes into the houses through their windows.
- **Signs are read from wood and graves from stone.**

### Looks and sound

- **What hurts is seen first.** All spikes, also those of rollers and blocks, are white steel that stands out from every floor, pits go down,
  and floors that move show where they go.
- **It fits itself to the device.** Four qualities from Low to Best show the same shapes with more or less light, and the game chooses the
  one that runs smoothly. You can also choose it yourself, and how far the near and far ends of a room blur.
- **Light comes from somewhere.** It falls through windows and grates, from torches, lamps, fires, lava and spells, and Link's lamp shows
  what is near him in dark rooms.
- **Everything has a body and a material.** Pots, chests, statues, furniture, doors and walls are solid. Metal shines, stone is rough, cloth
  is soft, water has a bed and small waves.
- **Great moments have a stage:** the bosses, the stairs between two floors, warps, spells, explosions and the end of the game.

### Title, menus, map and status

- **Items, bags and gear lie on one page** around your hero, and the text below says what a thing does before you choose it.
- **The map is ink on parchment.** Beside it stands what each of its signs means, and all floors with their bosses and Save Tents lie along
  its edge.
- **Text boxes stand beside whoever speaks,** with a name, and never on top of what they are about.
- **The screen stays clear.** A counter for rupees, keys, arrows or bombs appears with the first one you find.
- **What a curse wants of you** stands in the status, and a map that a curse hides does not tell its signs either.
- **One page for a new adventure:** hero, starting gear and the three quests, with all twelve challenges behind **Customize**.
- **Every price can be read.** A price tag moves aside when Link stands before it, and it goes away only while the hint says the same price.
- **"Quit game" says the same in every menu.** Some called it "Quit to desktop", but a handheld and a phone have none.
- **The map can be read on the smallest displays, too.** Its walls are thinner there, so the colour of a room shows where you have been.
- **A new logo.**

### Controls, touch and vibration

- **Hints offer only what helps.** Arcade machines name the cross, which chooses cards and leaves, and what Link has in his hand already is
  no longer offered with **Equip**.
- **Buttons are changed on a picture of the controller or the keyboard.** A button that is already in use swaps its place, and Ctrl and Alt
  can be chosen as well.
- **Hints show the buttons that you use at the moment,** those of the keyboard, the controller or the touch screen.
- **The third button of a page works with every choice of buttons.** If you have put Item on the button that confirms or goes back, the page
  takes another one, and the hint shows it.
- **A tap anywhere on the title begins.** On every page after it, the buttons on the glass do what the hints at its lower edge say.

### Handhelds, PCs, phones and the browser

- **Programs for Windows, Linux and macOS.** Unpack one file and open it. Before, a PC played in the browser, or somebody had to build a
  player.
- **An engine of our own runs the game,** written for it from the first line. It is the same on every system, so the game is, too: the same
  rooms, rules and pictures on a handheld, a PC, a phone and in the browser.
- **No waiting at doors.** The next rooms are made ready while you walk, so weak devices keep going at a door as well.
- **On a phone the hearts stand in one row,** eight or ten of them, also beside the notch of its camera.
- **When a phone or browser takes the graphics away,** for example during a call, everything comes back, and the game waits until then.

### Installing and updates

- **The code is free software** under the GNU General Public License, version 3.
- **Something wrong?** **Options > About > Copy** takes along what a report needs: version, device, speed and what went wrong before.
- **Players, records, options and changed buttons of version 2.2.4 stay.** Handhelds and Android go on with them. Windows, Linux, macOS and the
  browser begin with a copy. An adventure that has begun there cannot go on.
- **New versions come from the game itself.** **Updates** in the first menu says what is new. Handhelds, Windows and Linux install it from
  there, Android and macOS open its page, and the browser has it with the next visit.

### Fixes

- **The letter Z is there in the names of items,** as in Pizza, Quartz and Topaz
  ([#18](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues/18)).
- **Menus have the right shape on 16:9 screens.** They were a third too wide
  ([#17](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues/17)).
- **Mothula's Money has its apostrophe.** The screen of the slot machine showed a quotation mark instead.

## [2.2.4](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v2.2.4) - 2026-12-22

[Play in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) or [choose your platform](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/#downloads).

### What's changed

- Controllers work in the Android app and the desktop player. The title screen ignored every button on 8BitDo, Xbox, Switch and PlayStation controllers, and on Android the touch buttons disappeared as well. The game was built for Windows and expected button numbers that gmRunner, the player those versions use, does not have.
- ZR works on those platforms. It strafes by default and did nothing on any controller.
- On Android, A and B on an 8BitDo Pro 2 match their labels. A confirms and B backs out.

Button prompts use Nintendo's letters. On an Xbox controller the right button, labelled B, confirms and the bottom one, labelled A, backs out.

ROCKNIX and PortMaster use the original GameMaker player and did not have these problems. The game there is identical to 2.2.3.

### Updating and saves

On Android install the [new APK](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.4/doi-beyond-installer.apk) over the current app. Your players and settings stay. The browser player updates itself the next time you open it online.

On ROCKNIX this update is optional. Use **Options → About → Updates** or the [PortMaster patch installer](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.4/Dungeons-of-Infinity-and-Beyond-v2.2.4-Patch-Installer.zip). The save format is unchanged.

The downloads contain no original game files. [Platform guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.4/docs/PLATFORMS.md).

### Testing

Simulated controllers with the IDs of real ones started an adventure in the Linux player and in Chrome. On an Android 16 emulator a simulated 8BitDo Pro 2 and an Xbox controller passed the title and used the menus. Physical controllers, phones and handhelds still need verification.

[Changes from v2.2.3](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v2.2.3...v2.2.4).

## [2.2.3](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v2.2.3) - 2026-12-22

[Play in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) or [choose your platform](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/#downloads).

### What's changed

- Bombing your way into Hyrule Castle no longer ends in a black screen with only the HUD and buttons visible. It depended on the random floor and stopped about two in three new adventures on Android, in the browser, on Switch and in the desktop player. Filling the ceiling around larger rooms went past a limit in gmRunner, the player those versions use. Later floors and save rooms could fail the same way.
- Rooms on those platforms use all their properties again. Push blocks that reveal a hidden chest were missing from every room that should have them, and other room details were ignored.

ROCKNIX and PortMaster use the original GameMaker player and had neither problem. The floor layouts there are unchanged.

### Updating and saves

On Android install the [new APK](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.3/doi-beyond-installer.apk) over the current app. Your players and settings stay. The browser player updates itself the next time you open it online. An adventure stuck on the black screen cannot be resumed, so start a new one.

On ROCKNIX use **Options → About → Updates** or the [PortMaster patch installer](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.3/Dungeons-of-Infinity-and-Beyond-v2.2.3-Patch-Installer.zip). The save format is unchanged.

The downloads contain no original game files. [Platform guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.3/docs/PLATFORMS.md).

### Testing

An automated run in the Linux player entered the castle, walked through doors and took the stairs down to floor 13. It also saved and continued. The new ceiling code matched the original tile for tile on more than 200 floors. Physical phones and handhelds still need verification.

[Changes from v2.2.2](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v2.2.2...v2.2.3).

## [2.2.2](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v2.2.2) - 2026-12-22

[Play in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) or [choose your platform](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/#downloads).

### What's changed

- Sliding from Up to Up-Right against the trees on the rainy path no longer throws Link through walls or out of view. The fix applies across platforms.
- [Dungeons of Infinity and Beyond for Android](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.2/doi-beyond-installer.apk) is now one app. Open it online once to download, verify and start the game. It runs offline afterward. The touch buttons use the same colors, translucent backgrounds and press feedback as the browser player.
- Install the web app from your browser on computers, Steam Deck, iPhone and iPad. It launches directly from its icon. The [desktop launcher](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.2/Beyond-Desktop-Launcher.zip) opens the web player when no local player is installed. RecompLauncher no longer asks for a ZIP.
- The [Switch download](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?download=switch) prepares the game and a dedicated launcher together. The ROCKNIX installer opens the game when setup finishes.
- Supported phones and controllers give short pulses for lost health, shield blocks, large chests with treasure and boss crystals. Adjust **Options → Audio → Vibration** or set it to zero. Walking and ordinary sword swings stay silent.

### Updating and saves

Save at a Save Tent before updating. On Android install the APK over the previous installer. **The new Android app starts fresh.** It leaves the old gmRunner saves untouched and keeps its own saves through future APK updates. Uninstalling or clearing app data removes those private saves.

On ROCKNIX use **Options → About → Updates** or the [PortMaster patch installer](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.2/Dungeons-of-Infinity-and-Beyond-v2.2.2-Patch-Installer.zip). The save format is unchanged. Keep using the same browser profile or native player for existing desktop saves.

The downloads contain no original game files. [Platform guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.2/docs/PLATFORMS.md) · [Android player source and build instructions](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.2/docs/TESTING.md#android-app).

### Testing

Automated checks cover the patch, movement, camera positions, touch controls and the Android installation path. Physical vibration, performance on the Honor MagicPad 3 and Poco M8, and the Nova, Flip 2, Apple and Switch hardware still need verification.

[Changes from v2.2.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v2.2.1...v2.2.2).

## [2.2.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v2.2.1) - 2026-12-21

[Play in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) or [choose your platform](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/#downloads).

### What's changed

- Rain now draws in groups, and lighting skips unused lights. This reduces the work per frame during movement on Android and other platforms. Walking speed and game rules are unchanged.
- The [signed Android installer](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.1/doi-beyond-installer.apk) can fetch and verify the original directly from PortMaster. Tap **Download and patch**, or choose an existing ZIP for offline use. RecompLauncher can also skip the original ZIP prompt.
- On touchscreens, the browser requests fullscreen when you start. Use the corners button to leave or re-enter fullscreen where supported. Turning quickly on the D-pad now clears the previous direction.
- The browser draws fewer pixels in intermediate passes on touch devices and avoids running a burst of steps after a stall. The HUD stays at full resolution.
- The browser player hides touch controls when you use a keyboard or connect a controller. Buttons light up under your fingers and fade on release. In portrait, the controls sit below the game.
- Browser startup downloads both PortMaster parts together and checks and patches them in a background worker. Existing browser saves and remembered downloads still work.

### Updating

**Android** — Updating the installer alone leaves the old game in place. Run it again, save Beyond.zip, then extract the updated Beyond folder into Internal storage/gmrunner. Keep the Saves folder. [gmRunner 0.3.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.1/docs/PLATFORMS.md#android) is still a separate app.

**ROCKNIX** — Use **Options > About > Updates** or the [PortMaster patch installer](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.1/Dungeons-of-Infinity-and-Beyond-v2.2.1-Patch-Installer.zip).

**Windows, Linux and macOS** — Download the [desktop launcher](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.1/Beyond-Desktop-Launcher.zip) and follow the [setup guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.1/docs/PLATFORMS.md#desktop).

These downloads contain no game or runtime. No save migration is needed. Save at a Save Tent before updating.

### Testing

Checked the game build, controller movement and drawing in the Linux runner, both browser players in Chrome, and installation and gameplay in an Android 14 emulator. The reported stalls on the Honor MagicPad 3 and Poco M8 running Android 16 still need confirmation on those devices. The Nova and Flip 2 hardware suites were not rerun.

[Changes from v2.2.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v2.2.0...v2.2.1).

## [2.2.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v2.2.0) - 2026-12-21

[Play in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/) or [choose your platform](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/#downloads). The browser downloads the original files from PortMaster, verifies them and applies Beyond on your device. Turn a phone sideways to use the D-pad and buttons.

### Downloads

- **ROCKNIX** — Use **Options > About > Updates** or the [PortMaster patch installer](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.0/Dungeons-of-Infinity-and-Beyond-v2.2.0-Patch-Installer.zip). See the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.0/README.md#install).
- **Windows, Linux and macOS** — The [desktop launcher](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.0/Beyond-Desktop-Launcher.zip) includes the patch, launch scripts and a RecompLauncher manifest. Follow the [desktop setup guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.0/docs/PLATFORMS.md#desktop) for Python and gmRunner.
- **Android** — The [signed patch installer](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/v2.2.0/doi-beyond-installer.apk) accepts the original PortMaster ZIP and includes Recompa metadata and an Obtainium update link. You can also [prepare the game in your browser](https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?download=android) with an automatic download. Both routes use [gmRunner](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.0/docs/PLATFORMS.md#android) separately.

The [platform guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.2.0/docs/PLATFORMS.md) also covers a local Steam Deck build, iPhone, iPad and Switch setup. PlayStation support is experimental and requires additional tools. These downloads contain no game or runtime.

### Saves and testing

The PortMaster game and save format are unchanged from v2.1.0. No migration is needed. Browser saves stay in that browser, separate from handheld and desktop saves. Save at a Save Tent before leaving.

The clean build matches the previous game byte for byte. Tested in desktop Chrome, Chrome touch emulation and the Linux runner. The Android installer was tested in an emulator. The Nova and Flip 2 hardware suites were not rerun for this release. Mac, iOS, Steam Deck and console hardware remain unverified.

[Changes from v2.1.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v2.1.0...v2.2.0).

## [2.1.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v2.1.0) - 2026-12-07

Assists let you play to the end at your own pace.

### Added

- A new **Assist** tab under Options has **Infinite hearts** and **Infinite rupees** for players who want to reach the end without the full challenge ([#4](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues/4)). Each player keeps their own settings, and they can be changed from the pause menu. Hits still knock you back, and a Max rupees challenge still caps the wallet. Turning Infinite rupees off keeps the rupees you have. Saves are unchanged.

Validation: 48 host tests pass, and the release delta matches a clean source build. The new device tests compile but have not yet run on a device.

From v2.0.0, update from **Options > About > Updates**, or run the **patch installer ZIP** under Assets. Existing saves remain compatible.

[Changes from v2.0.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v2.0.0...v2.1.0).

## [2.0.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v2.0.0) - 2026-09-23

The 4:3 edition becomes **Dungeons of Infinity and Beyond** and adapts to the screen it runs on.

<table>
<tr>
<th width="50%">v1.8.0 on a 16:9 screen</th>
<th width="50%">v2.0.0 on a 16:9 screen</th>
</tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v2.0.0/docs/screenshots/widescreen-v1.8.0.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v2.0.0/docs/screenshots/widescreen-v1.8.0.png" alt="Version 1.8.0 on a Retroid Pocket Flip 2, with the playfield stretched across the whole screen" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v2.0.0/docs/screenshots/widescreen.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v2.0.0/docs/screenshots/widescreen.png" alt="Version 2.0.0 on a Retroid Pocket Flip 2, with the playfield in its 4:3 shape and the equipment, minimap and floor progress panels beside it" width="640"></a></td>
</tr>
</table>

### Screens

- The playfield keeps its 4:3 SNES shape on every display, with black borders where the screen is wider or taller. It no longer stretches on 16:9 screens.
- On screens wide enough, such as 1920×1080, the equipment, minimap and dungeon panels dock beside the playfield at a whole-number scale, as in the original 16:9 game. Status starts open there, and the interaction and Status hints stay visible.
- The title shows the full original 16:9 scene on wide screens. Menus extend the landscape to the screen edges and keep button hints in the corner.
- The pause menu and Options stay over the playfield instead of stretching.
- **Options > Display** adds **Square pixels** (8:7 playfield) and **Integer scaling** (whole-number pixel rows). Both apply to the whole device.
- The title and adventure menu show the installed version, such as v2.0.0, in small grey text at the bottom left. **Options > About** shows it beside Updates, with the base game version.

### Name and installation

- The project, launcher and install folder are renamed. The game installs to `zeldadoi-beyond` and appears in Ports as **Zelda Dungeons of Infinity and Beyond**.
- The installer moves an existing `zeldadoi-43` installation, including saves and backups, to the new folder. It restores an interrupted 4:3 update first and removes the old launcher and installer. It stops if both folders exist.
- In-game updates from 1.x cannot find this release. Install it manually once; later updates work in the game again.
- The launcher selects the Freedreno graphics driver only on Qualcomm GPUs, so devices with other GPUs are no longer forced onto it.

Unedited captures from a Retroid Pocket Flip 2 with test saves. Saves, backups and remapped controls carry over unchanged.

Validation: 48 host tests and a 250-test device suite (1,751 checks) passed on a Retroid Nova (4:3) and a Retroid Pocket Flip 2 (16:9). Devices with Mali GPUs and two-screen devices are untested.

From any 1.x version, run the **patch installer ZIP** under Assets once; it moves the 4:3 edition and its saves. Later updates work from **Options > About > Updates**.

For a fresh installation, follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v2.0.0/README.md#install).

[Changes from v1.8.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.8.0...v2.0.0).

## [1.8.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.8.0) - 2026-09-23

Every menu outside gameplay is rebuilt in one consistent style, with descriptions, clearer choices and safer confirmations.

### New adventure

- A character preview sits beside the bonus and challenges, with a line below explaining the highlighted choice. Random picks another character.
- Challenges have three presets: Hero's Path, Second Quest and Master Quest. A level meter adds up every challenge, and icons show the active ones. A custom mix stays available while you browse the presets.
- Begin adventure is the most prominent choice and one press away from every row except Challenges.
- Each player's last character, bonus and challenges are remembered.
- The Challenges page has tabs, a description and icon for each challenge, marked changes and a Defaults dialog.

<table>
<tr>
<th width="50%">v1.7.3</th>
<th width="50%">v1.8.0</th>
</tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.3/screenshots/adventure-setup.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.3/screenshots/adventure-setup.png" alt="Old New adventure screen with a static sprite, Bonus None and Challenges Standard" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/adventure-setup.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/adventure-setup.png" alt="New adventure with a character preview, Wooden Shield bonus, the Second Quest preset with its level meter and icons, and Begin adventure" width="640"></a></td>
</tr>
</table>

### Pause menu

- The pause menu uses the same panel over the dimmed game. It shows the run's floor, time, hearts, bosses, bonus, challenges and any curse.
- Resume is selected when you pause. Resume, Options and a new Controls shortcut come first. Start over, Quit to title and Quit to desktop sit below a divider.
- The game saves only at Save Tents. Each quit now says that progress since the last tent is lost, and asks in a dialog that starts on Cancel.
- The HUD toggle is gone; the Status button still shows and hides the panels.

<table>
<tr>
<th width="50%">v1.7.3</th>
<th width="50%">v1.8.0</th>
</tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.3/screenshots/pause.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.3/screenshots/pause.png" alt="Old grey pause menu with Resume Game, New Game, Options and two quit options" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/pause.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/pause.png" alt="New pause menu with a run summary, a divider above the destructive options and the Save Tent warning" width="640"></a></td>
</tr>
</table>

### Options and controls

- The adventure menu and the pause menu share one Options screen. L/R switch between Game, Display, Audio and Controls. Each setting explains itself and applies immediately, and each tab has Defaults, which asks first.
- Music and sound effects have ten volume steps. Blood and title skipping can be changed in the menu.
- Controls are remapped one action at a time. A button already in use swaps between the two actions. Changed actions are marked, the help line shows the default, and Reset restores one action.
- Menu Confirm (A), Back (B) and Pause (Select) stay fixed, so remapping Sword or Interact can no longer strand you in a menu. Select cancels a remap.
- Nested pages keep the tabs and show their path, such as Options > Controls > Gamepad. Updates and Credits moved to Options > About.

<table>
<tr>
<td width="50%"><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/options.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/options.png" alt="Options with Game, Display, Audio, Controls and About tabs, volume bars and a description line" width="640"></a></td>
<td width="50%"><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/controls.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/controls.png" alt="Gamepad remapping grouped by Combat and World, with two changed actions marked and the default shown" width="640"></a></td>
</tr>
</table>

### Players

- Players appear as cards with their character, floor, play time, hearts, wins, deaths and challenge level. The list opens on the current player and says when each one last played.
- Details replaces Manage. It shows the current run, lifetime records with the best time highlighted, and Play, Rename and Delete player.
- Deleting a player opens a dialog that starts on Cancel and names the run it erases. Rename shows a letter counter; L erases a letter and R adds a space.

<a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/players.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.8.0/docs/screenshots/players.png" alt="Players as cards with character, floor, play time, challenge level, hearts, wins and deaths, and a New player card" width="640"></a>

### Fixed

- Gamepad bindings show as button glyphs instead of long text that overflowed the remapping page.

Unedited Nova captures from test saves. Existing saves and remapped controls remain compatible.

Validation: 39 unit tests and 1,704 device assertions passed. The [testing guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.8.0/docs/TESTING.md#nova-runtime-suite) records a separate, pre-existing native shutdown fault after test completion.

From v1.7.3, choose **Options > About > Updates** from the adventure menu. From v1.6.0 through v1.7.2, run the **Nova patch installer ZIP** under Assets once.

For a fresh installation, follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.8.0/README.md#install-on-the-nova).

[Changes from v1.7.3](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.7.3...v1.8.0).

## [1.7.3](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.7.3) - 2026-09-22

In-game updates install again.

### Fixed

- Fix in-game updates failing with "Close the 4:3 edition before installing the update." The launcher's controller helper, gptokeyb, keeps running during installation and was mistaken for the game.

### Updating from v1.6.0 through v1.7.2

The update step uses the check from the installed version, so **Options > Updates** cannot install this release. Install it once with the **Nova patch installer ZIP** under Assets, following the [update instructions](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.7.3/README.md#install-on-the-nova). Later releases will install from the adventure menu. The game itself is unchanged from v1.7.2. Existing saves remain compatible.

Validation: 39 unit tests passed. On the Nova, the update step installed a release while a controller helper with the game's arguments was running, and preserved saves.

For a fresh installation, follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.7.3/README.md#install-on-the-nova).

[Changes from v1.7.2](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.7.2...v1.7.3).

## [1.7.2](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.7.2) - 2026-09-21

Menu hints now match the compact gameplay HUD.

### Fixed

- Size inventory actions, item information, map and arcade hints at the same integer scale as gameplay hints, 3x on the Nova. Keep a consistent footer baseline and right margin.
- Keep smaller L/R glyphs beside the inventory heading, aligned to whole screen pixels. Item artwork and descriptions retain their reading size.
- Fix a test-suite crash caused by dormant dungeon enemies surviving the test-only jump to the village. Add a regression case for that cleanup.

### Inventory before and after

<table>
<tr>
<th width="50%">v1.7.1</th>
<th width="50%">v1.7.2</th>
</tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/inventory.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/inventory.png" alt="Bag inventory with larger shoulder glyphs and action hints" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.2/screenshots/inventory.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.2/screenshots/inventory.png" alt="Bag inventory with compact shoulder glyphs and action hints at the gameplay HUD scale" width="640"></a></td>
</tr>
</table>

Unedited Nova captures from test saves. Existing saves remain compatible.

Validation: 38 unit tests and 1,535 device assertions passed. The [testing guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.7.2/TESTING.md#nova-runtime-suite) records a separate, pre-existing native shutdown fault after test completion.

Run the **Nova patch installer ZIP** under Assets. **Options > Updates** cannot install this release; [v1.7.3](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.7.3) fixes in-game updates.

For a fresh installation, follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.7.2/README.md#install-on-the-nova).

[Changes from v1.7.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.7.1...v1.7.2).

## [1.7.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.7.1) - 2026-09-21

More room for the dungeon, smoother interaction hints, and a CRT-Lottes effect tuned for the Nova.

### Changed

- **Smaller, sharper HUD:** health, magic, equipment, counters and gameplay hints use their own integer scale, 3x on the Nova. The world still fills the 4:3 screen. Four-digit rupees and full heart rows remain visible.
- **CRT-Lottes:** replace the gameplay CRT effect with Timothy Lottes' shader, adapted from RetroArch. Gamma-correct filtering, shaped scanlines, a phosphor grille and soft bloom preserve dark detail and the full playfield. The HUD stays crisp. Arcade machines keep their original effect.
- **Smoother input hints:** fade contextual hints in and out. Keep the button in place while its label changes, including Lift to Throw. Input response remains immediate.

### Fixed

- Fix a crash when a new floor generates a Kinstone pedestal, including the transition to floor 3. Keep the candle sprite correction specific to candles.

### CRT before and after

<table>
<tr>
<th width="50%">Previous CRT effect</th>
<th width="50%">CRT-Lottes</th>
</tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/crt-before.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/crt-before.png" alt="Previous CRT effect with prominent horizontal lines" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/crt-after.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/crt-after.png" alt="CRT-Lottes with a phosphor grille, soft bloom and a crisp HUD" width="640"></a></td>
</tr>
</table>

Both captures use the compact HUD to isolate the shader change. Open an image at full size to inspect the CRT detail.

### Compact HUD

<table>
<tr>
<th width="50%">During play</th>
<th width="50%">In the inventory</th>
</tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/playfield.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/playfield.png" alt="Compact HUD leaves more of the village visible, with CRT disabled" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/inventory.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.1/screenshots/inventory.png" alt="Bag inventory beneath the compact HUD, with controller hints below the frame" width="640"></a></td>
</tr>
</table>

Unedited Nova screenshots from test saves.

### Update

Choose **Options > Updates** from the adventure menu, or download the **Nova patch installer ZIP** under Assets. Existing saves remain compatible.

For a fresh installation, follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.7.1/README.md#install-on-the-nova).

Validation: 38 unit tests and 1,498 device assertions passed. The Nova test scene ran at 60 fps with CRT both enabled and disabled.

[Changes from v1.7.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.7.0...v1.7.1).

## [1.7.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.7.0) - 2026-09-21

Take a break on floor 6: the village arcade has a claw machine, and the pub has Mothula's Money.

**Republished with corrected slot-machine visuals.** Mothula's Money uses the original 1.2.1 title font, payout layout, gold Bet/Spin buttons, reel markers, scrolling direction and CRT effect. The first download used an adapted layout and a shader that failed to compile on the Nova.

### Added

- **Claw machine:** spend ten rupees per play, move the claw left or right, and press A to grab a prize.
- **Mothula's Money:** play the pub's four slot machines. L/R changes the bet from one to five rupees. A starts a spin.
- Both games use the original 1.2.1 artwork, audio, prize pools and payout rules, adapted to the PortMaster VM build.
- Button hints follow your mappings. B closes either game. Closing a paid spin settles its result once. Closing the claw before grabbing refunds the unused play.

### In the village

Reach the village after the sewers on **floor 5**. Enter the arcade and inspect the cabinet marked **CLAW**, or visit the pub for the slots.

<table>
<tr>
<th width="50%">Arcade: claw machine</th>
<th width="50%">Pub: Mothula's Money</th>
</tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.0/screenshots/village-claw.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.0/screenshots/village-claw.png" alt="Link playing the original claw cabinet, with Grab A and Close B hints" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.0/screenshots/village-slots.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.7.0/screenshots/village-slots.png" alt="Mothula's Money with three reels, payout symbols, balance, bet and controller hints" width="640"></a></td>
</tr>
</table>

Unedited Nova captures using a test save. Select either image to view it at full size.

### Update

If you already installed v1.7.0, rerun the replacement patch installer ZIP under Assets. The in-game updater cannot detect a replacement with the same version number. Existing saves and migration backups stay intact.

From an earlier version, choose **Options > Updates** from the adventure menu or run the installer.

For a fresh installation, follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.7.0/README.md#install-on-the-nova).

Validation includes 38 unit tests, 1,349 device assertions, both buildings' entry and exit paths, and physical playtesting on the Nova.

[Changes from v1.6.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.6.1...v1.7.0).

## [1.6.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.6.1) - 2026-09-20

Continue your adventure in one press, with a simpler start menu and clearer controls throughout the game.

### Added

- Show nearby interactions beside Status: Talk to people, Open chests, Lift pots, Throw carried objects, Read signs, or Inspect shop goods. The hint follows your Interact binding and appears only when the action is available.

### Changed

- Keep the classic centered title screen, then animate its logo into the adventure menu. Continue selects your last player, with their name and floor beneath it. Character portraits and hearts stay together in Change player.
- Choose a character, bonus and challenges in one frame, with Begin adventure selected first. New players start as Link without mandatory name entry.
- Use one active menu frame over a shared scene. All five players, records, renaming, controls and credits remain available. Find Updates under Options.
- Confirm before replacing an adventure or deleting a player, with the safe choice selected first. Browsing new-run choices preserves saved progress. Close returns to the previous selection.
- Use Switch 2 button glyphs, with action labels before buttons in a consistent bottom-right row. Keep A before B Close, inventory actions in fixed positions, and L/R beside page headings.

### Before and after

**From Player Select to Continue.** The saved name and floor sit beneath the action that resumes the run.

<table>
<tr><th width="50%">Before · v1.6.0</th> <th width="50%">After · v1.6.1</th></tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.0/screenshots/profile.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.0/screenshots/profile.png" alt="Player Select in v1.6.0, with five save slots and Updates" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.1/screenshots/profile.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.1/screenshots/profile.png" alt="Adventure menu in v1.6.1, with LINK and Floor 5 beneath Continue" width="640"></a></td>
</tr>
</table>

**One place for action hints.** The footer stays below the inventory frame, while shoulder buttons stay beside its heading.

<table>
<tr><th width="50%">Before · v1.6.0</th> <th width="50%">After · v1.6.1</th></tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.0/screenshots/inventory.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.0/screenshots/inventory.png" alt="Inventory in v1.6.0, with colored button hints inside the frame" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.1/screenshots/inventory.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.1/screenshots/inventory.png" alt="Inventory in v1.6.1, with Switch 2 hints below the frame and L/R beside the heading" width="640"></a></td>
</tr>
</table>

**An action when you need it.** Talk appears beside Status when Link faces someone within reach.

<table>
<tr><th width="50%">Before · v1.6.0</th> <th width="50%">After · v1.6.1</th></tr>
<tr>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.0/screenshots/playfield.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.0/screenshots/playfield.png" alt="Gameplay in v1.6.0, with only a Status hint" width="640"></a></td>
<td><a href="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.1/screenshots/interaction.png"><img src="https://raw.githubusercontent.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/v1.6.1/screenshots/interaction.png" alt="Gameplay in v1.6.1, with Talk and its mapped A button beside Status" width="640"></a></td>
</tr>
</table>

Screenshots are unedited captures from a Nova, using test saves. Select an image to view it at full size.

### Update

On v1.6.0, open **Updates** from Player Select. After this update, it lives under **Options > Updates**. The installer preserves saves and migration backups.

For a fresh installation or an older version, use the patch installer ZIP under Assets and follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.6.1/README.md#install-on-the-nova).

[Changes from v1.6.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.6.0...v1.6.1).

## [1.6.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.6.0) - 2026-09-20

### Added

- Check for stable patch updates from the profile selection screen. Read changes since the installed version, download over Wi-Fi, and install with an automatic restart.
- Verify update checksums, preserve saves and migration backups, and recover the previous installation after an interrupted update.

### Changed

- Rework Player Select around a spacious Zelda-style frame, original character sprites, and saved hearts and floor. Keep all five profiles visible, with Updates and Exit below them and button hints clear of the frame.
- Give Updates the same frame position, title panel, and button-hint row as Player Select. Show more release notes per page.

The installer preserves existing saves and migration backups. Install this release once to get the in-game updater. Follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.6.0/README.md#install-on-the-nova).

[Changes from v1.5.3](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.5.3...v1.6.0).

## [1.5.3](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.5.3) - 2026-09-20

### Fixed

- Match ALttP's SNES walking ratio: diagonal movement uses two-thirds speed on each axis, removing DOI's diagonal speed boost. Running uses the same ratio while preserving its straight-line speed.
- Match SNES sword-ready and carrying speeds on normal ground: 1.25 pixels straight and 0.8125 per diagonal axis.
- Match the SNES 48-update sword-charge threshold and keep the charge indicator synchronized with spin readiness.
- Make diagonal turning predictable: retain Link's facing when it matches a held direction, otherwise face vertically. Fix turns that could randomly face away from both held directions.
- Keep health, magic, the equipped item, and counters visible through room scrolling, doorway exits, closing doors, and stairs. Hide the Status hint until its button is available again.
- Restore B for the sword and A for interactions on the Nova by correcting PortMaster's A/B translation. Menus use A to confirm and B to close, with matching glyphs and Controls labels.
- Close shop dialogs with B or Escape without buying or consuming a coupon. Consume the opening press so it cannot also act inside the dialog.

The installer preserves existing saves and migration backups. Follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.5.3/README.md#install-on-the-nova) to update.

[Changes from v1.5.2](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.5.2...v1.5.3).

## [1.5.2](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.5.2) - 2026-09-19

### Changed

- Place a narrower inventory below the HUD, keeping health, magic, the active item, and counters visible while browsing or reading item information.
- Switch inventory pages with remappable LB/RB controls, or Page Up/Page Down on a keyboard. D-pad navigation stays in the item grid.
- Show current bindings with the supplied Retro controller glyphs and colored face buttons. The Status hint updates after remapping. Keyboard prompts show the bound key.
- Replace the ambiguous Select hint with Actions, Open for bags, or the highlighted action's name. Show the Equip shortcut only when it applies.
- Keep inventory prompts in fixed positions: Equip on the left, Close in the middle, and the primary action on the right. Shoulder hints stay fixed beside the heading across every page.
- Reduce the Status glyph's size and spacing while keeping its label readable and its binding current.

### Fixed

- Close item actions, item information, inventory, and the map consistently with the action button or Escape. Closing consumes the input so it cannot also activate gameplay.
- Preserve existing controller and keyboard bindings while adding defaults for the new page controls.
- Keep all remapping rows inside the Controls window, including keyboard directions and the two bag controls.
- Split large migrated inventories across additional overflow pages so every retained item remains reachable in the compact layout.

The installer preserves existing saves and migration backups. Follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.5.2/README.md#install-on-the-nova) to update.

[Changes from v1.5.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.5.1...v1.5.2).

## [1.5.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.5.1) - 2026-09-19

### Changed

- Rename the right-stick hint from PANELS to STATUS to describe the equipment, stats, map, and dungeon progress it reveals.

[Changes from v1.5.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.5.0...v1.5.1).

## [1.5.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.5.0) - 2026-09-19

### Added

- Topaz, all 55 gem recipes, and gem drop weights recovered from Windows 1.2.1. Existing saves retain their original gem identities.
- Twelve challenge settings in three pages, covering hearts, defence, darkness, inventory, rupees, prices, enemies, curses, map visibility, food, and Wallmaster.
- Wallmaster mode using original game artwork and recovered combat values. Pursuit and collision handling are adaptations for the VM engine.
- Original 1.2.1 artwork for food bags, pendant bags, and the master key.

### Changed

- Rod capacities to the recovered values: 20, 16, 16, 16, 12, and 12 charges. Existing rods retain excess charges until spent.
- The installer creates `save-backups/before-content-v3.zip` before this content upgrade. Existing saves and earlier backups remain intact.

This remains a 1.1.6 backport. Arcade games, the new prisoner, seasonal decorations, and character customization remain unported. See the [backport audit](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.5.0/BACKPORTS.md) for adaptations and coverage.

Follow the [installation guide](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.5.0/README.md#install-on-the-nova) to install or update.

[Changes from v1.4.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.4.1...v1.5.0).

## [1.4.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.4.1) - 2026-09-19

### Fixed

- Dropping and recovering the starting candle from the light slot. Dropping it disables its light and torch ignition.
- Save/load retains a dropped candle's absence. Collecting an oil lamp replaces the candle without duplicating the light source.
- The dropped candle's artwork and collision bounds align, so walking onto it collects it correctly.
- The installer records the candle save-schema update while preserving the existing inventory backup.

Updates from v1.4.0 migrate candle ownership automatically. Regression tests cover dropping, pickup, lighting, and save/load.

[Changes from v1.4.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.4.0...v1.4.1).

## [1.4.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.4.0) - 2026-09-19

### Added

- Dedicated equipment storage, five main slots expandable to ten, and three-slot food and pendant bags. The treasure bag accepts wishstones.
- Sword poke, charged spin from sword level three, and pot breaking from level two.
- Hookshot and boomerang rewards in large chests and wishing ponds.
- Keyboard remapping for Menu and all four directions. Cancelling a remap restores the previous bindings.

### Fixed

- Bari shock and Guru-bar crashes, Moon Pearl pausing, and item pickups across floor boundaries.
- Dead-explorer loot restrictions, Treeman transformation/payment, Zora bow upgrades, and initial arrow positions.
- Red Armos landing and crystal fanfare recovery, Agahnim arena edges, and twelve dungeon lock/door errors.
- Lightning during death, carried-object water overlays, fortress fairy-room water, and wall-lamp floor placement.

### Changed

- Rod boss damage and charge limits, and fairy-orb contents. Some values in this release are patch adaptations, documented in the [audit](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/blob/v1.4.0/BACKPORTS.md).
- Existing inventory migrates into the new compartments. Excess items stay accessible on an overflow page.

The installer creates `save-backups/before-inventory-v1.zip` before migration. Keep it to restore saves when returning to an earlier inventory format.

[Changes from v1.3.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.3.0...v1.4.0).

## [1.3.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.3.0) - 2026-09-19

### Added

- Action-button and Escape cancellation in menus, preserving name-entry backspace.
- Skipping the title animation with Start or confirm. Set `CanSkipTitle=0` in the preferences file to require the full animation.
- Reproducible builds, GitHub CI, installer integration tests, and an isolated Nova runtime suite.

### Fixed

- Medusas and cannons firing while frozen, stoned, or paused. Attacks resume after the status ends.
- Pikits stealing items while Link falls into a pit or over an edge.

[Changes from v1.2.2](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.2.2...v1.3.0).

## [1.2.2](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.2.2) - 2026-09-19

### Fixed

- HUD alignment: balanced outer margins, more space between the item slot and rupees, counters beneath icons, and hearts beneath LIFE.
- Magic-meter proportions and stepped caps, while retaining four-digit rupees and the separate key counter.
- The unreadable right-stick hint. It uses the icon pack's explicit R3 glyph at screen resolution, including with CRT enabled.

[Changes from v1.2.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.2.1...v1.2.2).

## [1.2.1](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.2.1) - 2026-09-19

### Added

- A bottom-right stick-click hint labelled PANELS while the side panels are hidden. Opening panels or menus hides the hint.

[Changes from v1.2.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.2.0...v1.2.1).

## [1.2.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.2.0) - 2026-09-19

### Added

- A persistent classic HUD for health, magic, equipped items, rupees, bombs, arrows, and keys while panels are hidden.
- Item quantities, partial hearts, and low-health pulse using the game's existing artwork.

### Changed

- Smaller side panels below the HUD, containing equipment, attack/defence, the minimap, and dungeon progress. The panels omit duplicate metrics.
- Menus and dialogue hide both HUD layers. The CRT effect includes the HUD.

[Changes from v1.1.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.1.0...v1.2.0).

## [1.1.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.1.0) - 2026-09-19

### Fixed

- Title, credits, and profile menus fitting the Nova's 4:3 screen.
- Gameplay rendering size after leaving profile menus, keeping pause controls, play time, inventory, and the map visible.

### Changed

- Distribution to a patch-only installer. It downloads the official PortMaster package, verifies checksums, and applies the patch locally.

[Changes from v1.0.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/compare/v1.0.0...v1.1.0).

## [1.0.0](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/tag/v1.0.0) - 2026-09-19

Initial Nova 4:3 gameplay layout, hidden-by-default overlay panels, right-stick toggle, CRT composition, and Select + Start exit.

The original bundled download was withdrawn. Use the [latest patch-only installer](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/latest).
