# The direction

What this game wants to look and feel like, so that whoever works on it decides as its owner would. It is made of what the owner loved and refused while playing, in December 2026, and changes only when they say so.

Nobody has to read all of it. `python3 tools/guide.py picture real world judge water` shows the sections that a task needs: always `picture`, `real`, `world` and `judge`, and the one of your topic. The three pictures in `docs/direction/` show a place twice. The left side shows the first version and the right side shows the same scene on 29 December 2026. Open them. How the view works is in [VIEW.md](../engine/docs/VIEW.md) and not repeated here.

## Picture: what we want to see

The HD-2D view is the face of this game and its main work. It shows every room as a small model that somebody has built by hand and lit like a stage, with the game's own figures in it. The yardstick is the entry scene, the night before the castle: `python3 tools/beyond.py shot yardstick --shots 420`. The rest of the world comes to its quality.

1. **The design is the game's, the making is ours.** Silhouette, proportions, main colours, patterns and the ornament by which one remembers a thing come from the game's sprites and tiles. We add form, fineness, light, material, air and movement. Lay the flat picture beside your own and ask what somebody who loves this game would miss. Where a drawing does not work in space, it becomes a body in its shape and colours. A new drawing is made only where the game has nothing, in its palette, by hand or by a script in this repository.
2. **Drawn figures in a fine world.** What moves by itself, and what is small and picked up, stays a drawing in pixels, every pixel a square: heroes, people, animals, enemies, items. This view lives from that contrast. **Between them stands what he can take, open or break**, a pot, a chest: a round, clean body, painted as its drawing is, in clear fields with hard edges, its signs large and always the same, a thin dark line around it. One sees at once what can be used. All the rest is world, as fine as the leaves and puddles of the entry scene, on every floor and in every quality: clean outlines, shades that run into each other, a fine grain.
3. **Even, as from one hand.** Light, wind, grain, edges and fineness are the same everywhere. A beautiful thing among plain ones makes the picture worse. So look for the weakest thing in a room first. Whoever needs a new material or a new lamp first looks how the others do it, and adds it where they are.
4. **Ours or the game's.** Nothing generated, painted over or photographed. No artwork, letters, shapes or sounds of others, except what is here with its licence. From other works only ideas are taken: how light, material or depth behaves.
5. **Everything has a body.** Painted clay, wood, stone, felt, glass. Edges are worn round and lighter than the faces. Even a carpet is a finger thick. Things stand upright in their own soft shadow, darkest where they touch the floor. Nothing floats, ends in the air, shows a seam or looks like a card.
6. **Light comes from somewhere.** It is warm, the shade is cool and never black.
7. **A room is a stage.** It is open towards us and stands in a dark, soft surrounding that goes on. Its near and far ends are out of focus, but never a door that one can see.
8. **Few colours in one place, and the game's.** A floor of the dungeon is recognised by them in a picture as small as a stamp.
9. **Something small always moves,** slowly and for a reason.
10. **It could be real.** Ask it first, of everything one sees (key `real`).

When two wishes are at odds, the upper one wins:

1. **The game.** The view changes no rule, no number, no timing, no control and no chance.
2. **Reading.** First the hero, then enemies and their shots, then items and doors, then the room. The whole playfield of 256x224 is always seen. A price, a switch, a crack in a wall, a hole, the state of a door are found exactly as easily as in the flat view, not harder and not easier. What the flat view hides, in the dark or behind something, stays hidden here, and what this view hides must not matter there.
3. **Recognition.** First it is the thing of the game, then a beautiful one.
4. **Time.** Nothing takes longer than the game takes for it, and nobody has to wait for a movement.
5. **Calm.** Nothing flickers, jumps, pumps or crawls. What is built stands still: in a room the camera does not move with the hero, and indoors there is no wind. No shaking and no flash that the flat view does not have. No effect for its own sake.
6. **Weak handhelds.** They get the same shapes in a simpler light, and never a slower game.
7. **Beauty.** And here it may be as rich as the rest allows.

## Real: could it be real?

A player asks "could that be?" without wanting to, and whoever has to think about it has left the game for a moment. So we ask it first, of everything one sees.

*The same cause has the same effect:* eight windows onto one lake all let light in. One may be dimmer than the next, and then one sees why, weed before it, silt on the glass, a wall close by; none is switched off because the picture is calmer that way.

*Everything comes from somewhere and goes somewhere:* light, water, smoke, a path.

*Something carries it, something lies behind it, somebody could use it:* a beam over the door, air behind the window, room for a pot above the fire.

*What one thing does to its neighbour goes on across their border:* a shadow over boards and rug. What the rules of the game need stays as it is: rupees float, figures are drawn in pixels, and the southern wall is low so that we can look in.

## World: one world, and each area a place of its own

All areas are one world, and each is a place of its own. Nothing in it may look as if it does not belong. The owner made this the first priority on 24 December 2026, after the rich bushes of the forest had been set into plainer areas. It is the first thing by which a picture is judged, before any detail.

**Real light on handmade things.** Light, shade, air, wetness and wear behave as in reality. Shapes are made by hand, and figures are drawn. That is how far into realism this game goes: no photographic surfaces, no fine noise.

**The game's colours, our light.** Every area keeps the colours by which one knows it: its wall, its floor and the border between them stand against each other as in the game (table in `floors`). They are weathered, about two thirds as full as in the flat view, so that the few things that may sing are heard: figures, items, flames, glass, blossoms, a carpet. What holds a place together is the light on it, one lamp, one shade and one air, and not one paint for everything. Golden stone in a blue night is blue in the shade and golden again where a lamp reaches it. So whatever stands in a place belongs to it, also what is put there later.

**One story of the light.** The game is a way from one night into another, and every area takes something over from the one before.

| Floor | Time and air | Shade | Accent, less than a tenth |
| --- | --- | --- | --- |
| 0 The night before the castle | Storm, deepest night, blue green `#1C3B38` | `#0E2230`, haze `#3C6488` | the lamp, `#5F8F4E` in it |
| 1 Hyrule Castle | The same night, inside: storm light falls cold through the windows, torches make islands of warm stone | night blue `#1B2340` | wine red cloth, gold `#C99B45` |
| 2 Castle Basement | Below it, no window, damp | `#14152E` | torches, moss `#3F5A2F` |
| 3 Castle Prison | A first grey light through bars | `#1A2230` | straw `#B59A4B`, iron |
| 4 Catacombs | Nothing but lamps, dust | violet black `#17131C` | bone `#D8C9A4` |
| 5 Sewers | A green glimmer of water | `#10232B` | water, moss `#5E8A3A` |
| 6 Rebel Village | Outdoors at last: golden late sun after the rain, long shadows | violet `#4A3C5E` | roofs, blossoms |
| 7 Lanmola's Lair | Heat under the ground, low light over sand | wine `#4A2438` | turquoise `#3F8A86` |
| 8 Ancient Ruins | Sun through a broken roof, dust in it | blue green `#182A26` | the shaft of sun `#F2DFA0` |
| 9 Water Temple | Light that has come through water | petrol `#0C2C44` | coral `#E0A890`, coloured glass |
| 10 Dwarven Mining Town | Fire in the rock, soot | `#1E1010` | lava `#FF9A3C`, crystals |
| 11 Moldorm's Lair | High, thin and cold | blue black `#12141E` | red veins `#C8402E` |
| 12 Agahnim's Fortress | The second night, hostile | violet `#191230` | red eyes, blood red water |
| 13 Agahnim | Nothing around | `#140C22` | red `#D0344A`, the stars |

**The same everywhere**

1. *The lamp.* Every flame has one colour and falls off in one way. It warms what is near and leaves the colour of a floor recognisable.
2. *The shade* is the dark colour of the area, never grey and never black.
3. *Fullness.* The middle one of all colours of an area is quiet (`quiet` below about 20, before the castle 16, fire and sand up to 35), and nearly all colour leans to two hues (`two` from 0.85 on, before the castle 0.90). These are the game's: a hue that has a quarter of all colour there has a quarter here, too, at most 25 degrees away (`hues`, behind them those of the flat view). The strongest twentieth (`full` in that sheet, see below) lies between 30 and 55, as before the castle (36). Fuller than that are only figures, items, flames, lava, crystals and glass.
4. *Light and dark.* The middle of a room is lighter than its ends. Tops of walls take the light of their room and are never the lightest thing in it: around a dark room they are dark, too.
5. *Outlines.* Things of the world have no black line around them. The line is a darker tone of their own colour, and thin.
6. *Everything takes part in the light.* A barrel beside a torch is warm on that side and has the colour of the shade on the other. Nothing is brighter than the light that falls on it. Only what hurts keeps its cool white steel in every area and every light (key `ground`).
7. *Fineness.* The smallest detail has the same size on everything (`fine`, before the castle 43).
8. *The same thing is made the same way.* A pot, a torch, a chest is the same object everywhere, in the light of its area. Plants are not: each area has its own kinds and its own green.
9. *Around a room* there is something, and never a plain colour that runs into another. It goes on to the edges of every window, gets darker on the way there, so that the eye stays with the hero, and tells nothing about the other rooms.

**Whatever is richer than all around it steps back** until the rest has come up: less light and contrast, more of the area's colours. After every merge the picture is even, not only at the end.

**See it.** `python3 tools/beyond.py world` lays one room of each area onto one sheet, with the colours of the area, and lists what sticks out of all rooms, the worst first. Three questions: What is the first thing that jumps out, and is it the hero, a danger, an item or a lamp? With the names covered, is every area known at once? Could each picture be from the same film as the first one?

## Judge: how to look at your own work

A first version that works is where the work begins. Go through this in every round, and plan at least three.

1. **Take stock before you change anything.** Look at every place of your topic at full size, in all of its states, beside the flat view. Write down what is weak, the worst first. `gallery`, `find` and `shot` of `tools/beyond.py` show the places (guide: `stage`, `places`).
2. **Look at three sizes.** 640x480 first, as if it were nine centimetres wide, because most players have such a screen. Then 1280x960. Then 2880x1920, where every mistake shows.
3. **Judge movement in films only.** Pictures lie about it. Take at least five seconds, with a gust, a step or a turn in them, and look at the strip of a piece of the picture (`film NAME --crop`). `film` first proves that no step is missing. A film tool that lost pictures once let good movement look bad for hours, and bad movement good.
4. **Look at the neighbours.** The lighter qualities 1 and 2, dark rooms, rooms with two floors, boss rooms, other dungeons (`--seed 1` to 13), scrolling and changing rooms, 16:9 and upright. Rooms are random: what was made for one of them is not finished.
5. **Compare.** Before and after side by side (`--before`), and in grey: can figures, items and doors still be told from the floor? At a third of the size: is the floor still recognised? And compare with the flat view what a player has to know: a floor that moves, a pit, blood, what the dark hides, two things that are equal. `tell` does it in every room and says where to look.
6. **Ask as a strict art director:** What is the first thing that disturbs? What is the weakest thing in this picture, and does it look as if it came from the same hand as the best? Would I believe this if I held it in my hand? Where does this light come from? What does it stand on? Does it repeat? Is it louder than what matters? Would I notice if it were gone? If not, take it out.
7. **Somebody else looks.** Who has made something does not see it any more. Show the pictures at full size to an agent that knows only this document, and ask what disturbs, not whether it is good.
8. **What turned out worse than before is taken out again,** and said so.

What the player meets in the first five minutes is finished first: title, menu, the forest in the storm, the castle's wall, the first rooms.

## Materials: what things are made of

**Wanted.** One sees what a thing would feel like. Metal has a narrow highlight and bands, and takes the colour around it. Polished stone mirrors softly, more softly the further away something is. Cloth, skin and plaster are matt, hair and wet leaves have a wide gleam, jelly lets light through, bones are dull, glass is coloured light. A fine grain is felt more than seen.

**Refused.** The same shine on everything, which looks like plastic. Grain that is coarser than the thing, or that crawls when the picture moves. In the world the squares, stairs and dots of an old drawing, and just as much a blur in their place: they give way to clean fine shapes. On figures and items any shading that melts their pixels. Pots that are only painted on the floor.

**Finished when** two materials side by side can be told apart in grey, a thing keeps its material in every light, and nothing in the world shows a square beside the plants.

**In the code.** `engine/view/matter.h` has the materials and how each catches the light, `kPatches` in `engine/view/sheet.cpp` gives them to tiles, `kMadeOf` in `engine/view/thing_types.cpp` to things. All shaders ask the same functions (`kLight`, `kDull`, `kShine` in `engine/view/shaders.h`). Bodies are in `engine/view/pieces.cpp` and `engine/view/forms.cpp`.

Every surface of a room gets clean fine outlines, heights and tones by itself, out of the game's drawing: its *skin* ([VIEW.md](../engine/docs/VIEW.md#skins)). So nobody paints a finer texture by hand, and what fights the skin, squares and dots, is taken away. The table in `engine/view/skin_hands.cpp` names tiles that need thin lines, such as letters and signs, or keep their squares.

**To add** a thing: take one of the materials that are there. A new one needs a reason that one can see. Things that people should be able to change are files that open in Blender and not code ([MODELS.md](MODELS.md)).

## Light: lamps, shade, air and depth

**Wanted.** Every room is lit as if somebody had thought about it. A torch in a corner makes the corner glow and leaves the room behind the pillar dark. Light has touched something: a red carpet warms the foot of the wall, water throws moving light on it, lava glows from below. Where wall meets floor, under a table, between pots it is a little darker. Around the room one looks into something: dim masonry, fog, dark water, stars. Every floor has one light, one shade and one accent of its own (key `world`).

**Shadows are natural, and they tell where things stand.** A shadow has an owner that one sees, and whatever stands throws one: hero, pot, hedge, statue, house, wall. Sun, moon or window throw them all one way, and that same light falls on the things themselves. A shadow begins at the foot, dark and sharp, and gets softer and lighter on its way. It climbs whatever is there, and who walks into it gets darker. Where things touch there is a narrow dark line. What is in the air has its mark straight below, where it will come down, and the gap is its height.

**Every fire throws one of its own**, for shade answers to the light of the moment. Two torches give two, each as strong as its light is there, and darker where they cross. Each falls away from its flame, short and dark close to it, wide and faint further off, and goes with it: a bar of fire, a bomb, the lantern at Link's belt, a rocket over the village. No flame is ever still, and the far ends of its shadows sway with it. What a shadow takes comes back beside it.

**Several lights add up.** A shadow takes away only what its own light would have given there, and has the colour of what is left. In a window's light nobody has a shadow from a torch far off. Right before the torch it is dark, and ends where the window's light lies. Half way there are both, soft.

**Refused.** A shadow without an owner, an owner without a shadow, dark stains under feet. Even light everywhere. Black shade. A plain dark colour around the rooms. Coloured light that takes away the colour of a tunic, a rupee or a key. Jumps: a lamp, a mood or a shadow that comes or goes always fades.

**Dark rooms** show exactly as far as the game says. Within that they may be beautiful, warm in the middle and cool at the edge. The darkness is in the flat pictures. What takes its colour from them is dark by itself, what has a colour of its own glows (guide `places`).

**Nights stay readable** on a handheld in the sun: at most a fifth of the picture is darker than 24 of 255.

**The lens** is soft at both ends of the picture and sharp from the hero to everything that matters around him. Only real light glows.

**Finished when** the floor is recognised by its light alone, one can point at the source of every bright place, and all figures read as well as in the flat view.

**In the code.** `engine/view/mood.cpp` (the script of colours, one line for each floor), `engine/view/lighting.h`, `engine/view/lamps.h`, `engine/view/shadows.h`, `engine/view/lens.h`, `engine/view/fog.h`.

**To add.** After a change of a mood look at that floor whole (`gallery`), after one of the main light at all floors. A light for a moment is a lamp of an effect or of a stage, never a brighter picture.

**Light has an origin that one sees.** A beam and every patch on a floor begin at something in the picture: a window, a door, a lamp, a fire. Nothing shines in over the top of a wall. In houses the game has drawn windows with a lattice: their glass glows, and the lattice lies on the boards as light. Where a beam is wanted without one, a window is built first, or a stove or a lamp gives the light. Behind every window lies a free space from which the light can come, open air, water, another room or a shaft, and what one sees there fits: never earth, rock or the bed of a lake at that height. Only through a hole in a ceiling (grates of the sewers, broken roofs of the ruins) does light come from above, straight down. The side is that of outdoors.

## Water: rivers, puddles, falls and lava

**Wanted.** Water that one wants to touch: clear at the shore with the bed showing through, deep and rich further out, a slow web of light, a soft broken line of foam, few glints, a bank with thickness, a reflection that moves. Whoever wades has his legs below the surface and a ring around him. Falls fall: pieces of water leave the edge, get faster and faster and burst at the foot, and behind them the rock is wet and dark. Every water has its character: the river of the village, the moat in the rain, the clear pool of the temple, the thick green of the sewers, the red water of the fortress, the glowing one of the mines. In a basin it hardly moves.

Lava is heavy: a slow glowing mass with a dark crust that breaks and closes.

**Loved.** The puddles in the forest, with the light in them, and the blades of grass at their rims. Keep their look when something around them changes.

**Refused.** A blue area with white shreds. A pattern that slides by. A fall that creeps down like syrup. Rings made of dots, or rings without a drop. The same waves in a river and in a basin.

**Finished when** somebody who sees only a cut of it says what water it is and how deep.

**In the code.** `look_of` in `engine/view/water.cpp` has the numbers of each water, `engine/view/water_shaders.h` the surface, `engine/view/lava_shaders.h`, `engine/view/falls.h` and `engine/view/fall_shaders.h`, `engine/view/rings.h`.

## Plants: trees, bushes, grass

**Wanted.** Plants that grow, not painted shapes. A crown is made of boughs with dark gaps, a bough of single leaves of several sizes. The trunk stands on old roots, as thick as an arm, that come out of it in one flow, wind, swell at knuckles, lie with weight and dive into soil and moss. Bark has plates and dark furrows of the same size on thick and thin wood. One can count the thick roots on the smallest screen: their upper sides are light, only the seams between them are dark, and the soil around them is soft, with grass over its rim. A meadow is short turf in the open, thick grass below trees, along walls and at the edges of paths, with a little clover, a few flowers.

Wood that has been cut stays wood: a stake and a root on a wall keep their bark, and where an axe went through them they are pale. On the smallest screen there is no bark. There every piece has one line of light, one of shade and the dark beside it, and that tells it from clay.

*Wind* is what sells a tree. It leans away from the wind and comes back, first quickly, then slowly with one or two small swings. Trunk and roots stand still, and the higher something is the further it goes. Every bough answers a little later than the one before. Leaves flutter while the gust passes and rest in a lull. Bushes only shiver. Lengths stay: what bends does not stretch.

The ground of the forest has grown as well. People have trodden the way, so its edges wander and grass leans over them. Clover, broad leaves and moss lie between the tufts, and around each trunk what has fallen from it. Where a tree stops Link, he can see what stands in his way. Behind the oldest tree a great broken bough lies across the grass.

**Loved.** Grass that gives way when the hero walks through it and gets up again slowly.

**Refused.** Crowns that swing to and fro like a ball on a spring. A star of leaves on the top. The same tree twice beside itself. Trunks like corrugated board, roots like blades or pipes, bark as a stretched stripe of colour, orange wood without a warm light. All trees moving together. A meadow so full of flowers and tufts that it is louder than the way through it. Too much movement: too little is always better.

**Finished when** a film of ten seconds with a gust in it feels like weather, and no two trees in it do the same thing.

**In the code.** `engine/view/crowns.h`, `engine/view/plants.h`, `engine/view/plant_shaders.h`, `engine/view/meadow_builder.h`, `engine/view/undergrowth.cpp`, `engine/view/woodland.h`, `engine/view/trail.h`. The two lighter qualities show pictures of them: `engine/view/plant_page.h`, `engine/view/meadow_pictures.h`. A new plant needs both.

## Weather: one wind, rain, lightning, mist

![Left: drops as symbols, trees as balls, puddles as blue areas. Right: rain in a lamp's light, puddles that mirror, leaves, grass at the rims](direction/storm.jpg)

**One wind for everything** (`engine/view/wind.h`): gusts of two to five seconds that cross the picture, lulls, now and then a strong one. Crowns, grass, rain, leaves, smoke and the surface of water ask it at their own place, so that one sees a gust come, pass and go. Nothing ever sways by a clock of its own.

**Rain.** The same drop falls, hits and splashes. Nothing splashes without a drop, and the eye believes it at once. Drops fall near and far, come in curtains with the gusts, and are seen where light is in them. What happens where they land depends on what is there: earth, puddle, leaves, a shoulder. Everything wet is darker and shines more.

**Under the trees** the rain sounds soft. The crowns rustle above you. Water brushes the grass and runs down the bark. The mud swallows the heavier drops. Even when heard alone, each rustle trails into the next. Walk out onto the path and the ground comes forward. The same gust that moves the branches shakes water from them. From indoors you can still hear the distant trees. A hard, ringing patter belongs on a metal roof.

**Lightning** flickers behind the clouds, strikes for the steps in which the game has its flash, and leaves the eye blind for a moment. It is never brighter or longer than in the flat view.

**Fog on the ground** lies in the forest where it would gather: between the trunks, around roots, in hollows and at the banks of puddles, a hand deep, cold and blue. It flows slowly, in threads and swirls, and it answers. Whoever walks parts it, and it closes behind him. A sword cuts an arc into it, a bomb blows it away, and then it creeps back. A lamp shines through it, so in its light one sees more of the ground and not less.

**Refused.** Fog that covers more than an ankle, lies everywhere in the same thickness, or looks like bare earth where a lamp shines on it. Strokes of one length and one angle, and rings on grass: drops as symbols. Rain that hides the hero, the way or a sign. Mist that stands in front of a figure.

**Behind Link.** Keep him in view from cap to boots, close enough to read the next sword stroke. The player chooses a shoulder under Display. Locking on gives just a little more room. Turning beside a wall keeps the horizon steady. A low rail stays visible. When the camera circles someone, show the side facing the camera. Prices sit above the goods and grow with them. Show the entire ice table, pool table or Cucco Hop floor from above while playing. Return to the chosen view on leaving. The arcade cabinets already have screens of their own.

**The sky** belongs to the weather and is worth a look of its own: great clouds that nobody has seen twice, with light at their edges, and behind Link they stand above the roofs and the trees. At night nothing lights it up but a few windows. So there are more stars than one can count, small and large ones, and a pale band of them, but no nebula and no galaxy in colours.

**Finished when** the storm can be heard with the sound off, and one still finds the way at once.

**In the code.** `engine/view/rain.h`, `engine/view/storm.h`, `engine/view/night.h`, `engine/view/fog.h`, `engine/view/ground_fog.h`. Another place gets rain by giving a `Rain` its own `Rain::Sky`.

## Figures: the hero, people, animals, enemies, bosses

**Wanted.** Everybody is a small painted figure that stands in the room and is lit by it. They keep their drawings: the same outline, the same frames, every pixel a square. The owner has decided it (26 December 2026): the pixels of heroes, people, animals and enemies are "the charm of the game", and "we should keep it and embrace it". So nobody smooths them or makes bodies of them. Where they seem to stand out too much, the room around them is too empty: give it light, depth and something that lives, and a floor in which they lie mirrored in their own pixels. Every part is round in itself, head, arm, shield, and the whole is as thick as a toy of clay. The black line around a drawing takes part in the light: a darker tone of the colour beside it where light falls, dark in the shade. Who walks past a torch shows it.

**On the ground.** Dark contact under the feet, a shadow of their own shape that climbs a wall. In grass blades stand before the feet. What flies tells its height by its shadow.

**Loved.** The frog in the storm, who opens one eye. Small things that only happen for who looks.

**Refused.** A hero who floats a little. Figures cut out with scissors. Pixels that swim over the body when it moves. A light on the figure that comes from elsewhere than the light on the floor. Eyes that glow where the flat view shows no enemy.

**States** are materials: frozen is a block of ice around him, a statue is stone until it wakes, a burning one is the light itself.

**Finished when** the figure stands in every room as if it had always been there, and reads better than the flat one in grey.

**In the code.** `engine/view/figures.h`, `engine/view/figure_page.h` (how round, how thick), `engine/view/figure_matter.h` (states), `engine/view/standing.h` (order), `engine/view/things.h` and `kMadeOf` in `engine/view/thing_types.cpp`. Link and eight other heroes have the same poses: look at all nine (`--character 0` to `8`).

## Effects: what flashes, burns, breaks and flies

**Wanted.** Every blow, fire, splash and find is a small event of three things: light that falls on the room, matter that flies and comes to rest, and air that moves. Plain figures and rich effects around them are what this look lives from.

- *Breaking.* A pot goes to pieces, and they are pieces of that very pot, its painted fields outside and raw clay inside. They fly away from the blow, knock on the floor, rock, lie still and stay there, and one hears each of them. A breath of dust. Bushes give leaves, ice gives splinters, rocks give stones.
- *Sword.* A bright arc that follows the blade and fades quickly, in the colour of the sword. Sparks where it meets a wall or a shield.
- *Fire and bombs.* A flash, a ball in lit puffs, smoke that is lit from inside and drifts with the wind, a scorch mark that fades.
- *Finds.* Slow rays, a glint, rising sparks. Picking something up answers with a small sparkle.
- *Quiet life.* While nobody does anything a room goes on in the way of its floor: drops, dust in the light, a moth at a lamp, sand that trickles. All of it is small and dim, keeps away from whoever stands there, and tells nothing.

**The truth.** An arc is not longer than the sword reaches, a fire not wider than it burns, a ring ends where the bomb stops to hurt. The last blinking of a bomb is information and stays.

**Refused.** Anything that covers a danger: shots of enemies are seen first. Particles that look like something to pick up. Pictures of smoke or fire from elsewhere: particles are pieces of the thing itself, sparks, or soft light. Effects that last after the player has gone on.

**Finished when** it reads in its first tenth of a second, is over in one, and looks right in slow motion.

**In the code.** The table in `engine/view/effects.cpp` names the objects of the game that have an effect, and the function that makes it (`engine/view/effects_breaking.cpp`, `engine/view/effects_sword.cpp`). `engine/view/particles.h` moves everything small and has what stays on the floor for a while (`kPool`, `kSoot`), `engine/view/prints.h` the prints of boots, `engine/view/life.h` the quiet life.

**To add.** A line in that table and a function. It says also whether the game's own picture is still shown. Then the lighter qualities: fewer particles of the same shape.

## Dungeons: walls, doors, floors and what is built in

![Left: drawings smeared along the side walls, a blurred top, painted flames. Right: a stone wall with depth, cloth between the windows, firelight and two shafts of moonlight](direction/castle.jpg)

On the right the bodies are there, but everything shows the squares of its drawing, and it is noon in the room. Skins (key `materials`) have since given floor and walls clean outlines. What comes next: cloth and furniture as clean, a floor that is laid and not printed, and the same night as outside, with islands of warm light.

**Wanted.** Straight thick walls of real stones with worn edges, tops that belong to the floor of the dungeon, and things that hang on them as bodies: cloth with folds, shields of metal, round roots, windows that sit deep and glow. The stones of a floor differ a little in tone and height, and some are cracked. A pit is a hole: at its top the stones of its shaft have the light of the room, on the way down they get dark, and below that there is nothing but black. No haze is down there, and no rim shines.

**Doors** have deep frames in thick walls and recessed leaves. On all four walls you see at a glance which are open. Light crosses the sill only from a lit room beyond. Secrets stay hidden.

**A frame stands out from its own wall.** The owner on 2 January 2027, about paler frames on every floor: over the sand of Lanmola's Lair they were "more in line with the color and brightness of the wall they are sitting next to", so a door has to be "not just brighter" but in contrast to where it is. Beside dark stone its frame is paler, as in the drawing. Beside the pale stone over that sand it is of the plum of the bricks below. In a dark room it has the tone of its wall and tells no more than the flat view.

**Each floor has the walls of the game,** built as bodies: the crown that breaks up into thorns of stone in the fortress, folds and points of stone that hang down in the temple, blocks with a square eye on top in sewers and ruins, long smooth golden steps in the castle, large round sandstones, rows of pointed rocks. What is smooth there is quiet here. The table in `floors` has all of them.

**One stands in the room and does not look down into a tray.** The owner on 27 December 2026, about the first halls of the castle: the whole castle, and then every floor goes this way. Above the drawn wall the building goes on, a hand further back, until the picture ends, and in the south the room is cut out of solid stone. What rises there takes up what the drawing has below it, in the same stones and measures: a column over a pilaster, a window only over bare wall. It hides no place of the room, stands still, tells nothing about secrets and gets darker with every pixel up, so the eye stays on the floor. Light that comes in has a window which one sees.

**Where Link can walk there is floor, and what stands in the way is in the way.** Nothing that has a height stands where the game lets feet be. What the game calls a wall or a solid thing looks like one. What is nearer to us than Link's feet covers him, never the other way round. The owner saw him walk over the heads of pillars, through flames and over the banners of the south wall, "which looks wrong". Pillars, lights, doors and banners keep the game's shape and lie further back, or are let into the wall.

**Refused.** The same rough blocks on every floor, only tinted. Walls that sway: the camera once leaned a little with every step of the hero to show depth, and they looked like trees in the wind. Crooked or sloping walls. Walls without thickness. The drawing of a north wall smeared along a side wall. The same tops on every floor. Doors as dark smears. Pits that look like corrugated iron, or like a flat blue plane. Stones so lively that they look like a switch or a hole.

**Rules for whatever is added.** Rooms are random, so a rule places it, never a hand. Nothing lies where one walks if it could be taken for an obstacle, an item or a switch. What is on the floor stays faint, and only the edge along the walls may be covered. Nothing reaches over the ground on which one walks. Cracked walls and secret doors stay as hard to find as they are.

**Finished when** an empty room is worth a look, and a full one is still read in a second.

**In the code.** `engine/view/walls.h`, `engine/view/wall_stones.cpp` (tops and sides, one line for each floor), `engine/view/carvings.h` and `engine/view/hangings.h` (what hangs), `engine/view/doorways.h` and `engine/view/door_drawing.h`, `engine/view/pieces.cpp` (furniture). A model of its own for one piece of furniture or one thing on a wall: `engine/view/models.h`.

## Ground: what one walks on

**Wanted.** A place, not a painted plane. The ground is laid, poured, trodden, woven or grown. Which stones lie there, how large they are, what pattern they make and which border runs around them says the game: even round cobbles in the ruins, rose tiles with a cut frame in the castle. A stone has edges that catch the light, joints with something in them, a height and a tone of its own. Sand lies in waves and against the walls. A carpet is as thick as a finger. A floor tells where people walk, where it is damp and what has fallen on it, so no pattern repeats before the eye. It answers a step a little, as the grass does.

**Loved.** Field stones with small cobbles, earth and moss between them. Sand in waves that keeps the print of a boot and fills it up again.

**Refused.** The same stones every two tiles. Highlights and joints that are only drawn. Plain cloth in one colour. Borders between two grounds that follow the tiles. Large natural flags where the game has small even stones.

**It tells the truth.** What moves is seen to move, and where to: nothing lies over it, no light plays on it. What one falls into is the darkest thing on its floor. What hurts has points, and they are the lightest thing on their floor: slender blades of polished steel, seen from the front, with a glint on every point, on a plate that is darker than any floor. That goes for spikes, for blocks, rollers and traps, and no area tints them. The owner missed them when they were dark cones on a dark plate. A switch, a warp and a floor that gives way stay exactly as easy to find as in the flat view, so nothing that is only there to be beautiful may crack, sink or shine in the middle of a room. In a dark room the ground is as dark as the game has it, and nothing on it has light of its own there.

**First the figures.** The ground may have as much form as it wants and only as much contrast as it needs. It is quiet in the middle of a room and richer at its edges. Nothing on it looks like an item, an obstacle, a hole or a switch.

**Finished when** an empty room makes one want to walk through it, and hero, enemies and items stand out as clearly as in the flat view, also in grey.

**In the code.** `engine/view/ground_styles.cpp` is a table with one entry for every kind of ground: how its stones are laid and cut, how wide their joints are and what is in them, their tone and gloss, what grows, gathers and lies on them, how damp they are and whether they keep prints. A floor changes there, and all rooms with it. `engine/view/ground_reader.cpp` says which tiles of the game are which kind. Everything else of the `ground_` files paints what the table says, for all areas in the same way. `engine/view/trail.h` and `engine/view/prints.h` are what answers a step. More in [VIEW.md](../engine/docs/VIEW.md#the-ground).

## Floors: what belongs only to one of them

Every floor is a place of its own. It is recognised by its light and colours, which are in the table of `world`, and by one or two things that no other floor has.

| Floor | Its walls | Its floor and the border around it | Belongs only to it |
| --- | --- | --- | --- |
| 0 The night before the castle | the castle's outer wall at the end of a valley | grass, wet earth | Rain, puddles, the castle seen in lightning |
| 1 Hyrule Castle | golden sandstone `#847329`, long smooth blocks in three steps, a cream ledge `#AD9C6B` | slate green slabs `#5A737B` as diamonds, or rose tiles `#885858` with a cut frame; red bricks `#733939` | Cloth and gold: banners, carpets with fringes. The storm behind tall windows, and its light on the slate with the rain running down in it |
| 2 Castle Basement | the same steps, violet `#504878` with a pale edge, over small dark bricks `#383058` | petrol cobbles `#203848`; bricks of rust `#523021` | Damp, moss in the joints |
| 3 Castle Prison | the same steps, grey violet `#505060`, the edge nearly white | olive brown cobbles `#605840`; green bricks `#306030` | Chains and iron, straw |
| 4 Catacombs | swollen grey rubble `#747474` | grey green slabs `#48584C`, woven; a chain of bones | Rows of skulls that look down, bones, dust in which only his footprints are |
| 5 Sewers | violet `#504878`, on top blocks with a square eye, below small dark bricks | brown earth `#504030` or petrol `#203848`; brown with a cord | Slime, pipes, red brown roots, drops that open a ring |
| 6 Rebel Village | cream stone `#B8B088`, golden wood `#987850` | wine red earth `#5A3831`, sand `#907850`, pale green stone `#78B890` | Everything that lives, see `village` |
| 7 Lanmola's Lair | large round sandstones `#CEBD94`, joints and lower bricks of plum `#5A314A` | sand with some olive `#847939`; petrol `#396363` with a zigzag | Sand that has blown into the corners and trickles from above |
| 8 Ancient Ruins | leaf green `#407048`, on top blocks with a square eye, below grooved and cracked ones | even round violet cobbles `#505070`; a key pattern | Violet roots that break the stones, leaves |
| 9 Water Temple | royal blue `#4850D0`, here half as full: folds and points of stone under a wavy crown | slate blue `#47599B` or sage `#6C826C`, like shells or ribbons; sage | Wet shining tiles, shells |
| 10 Dwarven Mining Town | upright lumps of brown rock `#524131`; in the shops blue grey, brick red or cream | gravel `#524131`; jade `#478566` with a chain | Crystals in their own light, embers, steam, rails |
| 11 Moldorm's Lair | rows of pointed grey rocks `#636163`, below smaller and darker ones | blue black basalt `#393A4D`; dark red with a chain | Sharp black rock with red veins |
| 12 Agahnim's Fortress | iron grey `#636163`, a crown that breaks up into thorns pointing downwards | wine red tiles `#683030` with cut corners, slate plates `#505870` with waves; red | Inlays, spikes, skulls with red eyes |
| 13 Agahnim | none | chevrons of grey slate `#606060` that break off over the black; a red carpet `#733939` | The stars below and around |

These are the colours of the flat view. In the finished picture they keep their hue and take the light of their place (key `world`).

Boss rooms are harder and redder than their floor, rooms where one saves are warmer and calmer.

**One day passes on the way down.** The adventure begins in a storm at midnight, the prison has the first grey light, the temple lies under a lake at noon, the snow blows into the lair in the afternoon, and in the fortress it is evening and the second storm comes. Whoever goes down does not see the end coming: the last stairs lead out onto the top of the tower, above the clouds, under the stars. The tower stands on the title from the first second.

**To add** something to a floor: the table says what is wanted, not what is there. So look first at what it has (`gallery 7`), and choose what tells its story, not what is missing in a list. Take it from the game's own drawings of that floor if there is one. Its ground is in `engine/view/ground_styles.cpp`. In `kStyles` of `engine/view/wall_stones.cpp` a line belongs to a kind of dungeon, which is the number of its floor less one. `engine/view/mood.cpp` has the light and what is in the air, `all_floors` in `engine/view/life.cpp` what moves there by itself. One strong thing beats five weak ones. It has to be in at least every third room, and never in the way.

## Village: outdoors, houses and mines

**Wanted.** Places where a player stands still to look. The houses of the game: a broad low roof in one calm colour, wine red, steel blue or green, with a lighter raised field in a thin golden moulding, light lines along its edges, and around it all a thick rim of golden brown wood with notches, which throws its shadow on a low front of cream stone. Two small windows that glow softly, a door with a heart between two posts. The pub's sign hangs at the lower edge of the field, shops have a golden frame like a stage. Ground whose kinds grow into each other: earth with pebbles, plates with grass between them, trodden edges of a path. Rooms that somebody lives in: things that stand on shelves, cloth on beds, light from the stove. Mines with rough rock, props of wood, rails on sleepers, crystals that glow.

**Life** is small and rare: smoke, washing on a line, a cat, birds that fly up. It never looks like something of the game.

**Refused.** What the game's houses do not have: roofs of many small tiles, ridges, chimneys, dormer windows, half-timbering, carpets of moss. A roof without form, wear or light. Edges of ground cut along the tiles. A thing that looks like an obstacle where one can walk, or hides an item, a sign or a secret.

**In the code.** `engine/view/roofs.h`, `engine/view/growth.h`, `engine/view/props.h`, `engine/view/prop_shapes.cpp`, `engine/view/pieces.cpp`, `engine/view/slopes.h`. The village scrolls: nothing may appear or vanish at the edge of the picture.

## Arcade: the hall behind the small door of the village

**Wanted.** A hall that a player shows to a friend. One comes in from a warm evening and stands before a dark, deep place where everything that is bright belongs to a machine, a sign or a lamp. All of it is handmade: painted wood with worn edges, thick bent glass, neon as blown tubes, leather, a woven carpet with threads that shine, and the author's humour in every name.

**The author's machines are his.** One knows each at first sight as that of the game: the dark posts, the bright lid, its sign, its black stick and four buttons, the ornament below them, the claw, the drinks, the counter and who stands behind it. Under the threads the carpet still has his grey cord and coloured chips. We make them finer, we do not design them. What we add has the same posts and lids, as if it had been drawn for the same room.

**Three colours.** Blue violet for the room, magenta and turquoise for the large lights, and amber only where somebody serves. Everything else that has a colour is small.

**The screens are the brightest.** Neither neon nor carpet is as bright as a screen that runs. Its light lies on the floor before the machine, and on head and shoulders of whoever plays there.

**Two things there have no screen.** A tower with a bell at its top and a cucco to ride come from the same workshop: painted wood, brass, bulbs of coloured glass, leather. How far the puck flies lies in the player's hand, never in the dice, and a chicken, a soldier, a knight and the princess say how far that was, each with a higher note. It is quick at first and slow at the end, because the moment in which nobody knows yet is the joy of such a tower. The bell is a real one: the whole hall hears it, and somebody turns round and claps. The cucco wins nothing. It is only fun, and children watch.

**Over the walls it goes on.** The hall is an old workshop that somebody has filled with machines and light: brick, posts of steel, a gallery over the heads, ducts for the air, and a roof that one only guesses. Whatever stands up there is carried by something and leads somewhere, and nobody gets there. It gets darker with every step up, and its lamps are as calm as the hall: they turn as slowly as somebody looks around, and nothing flashes.

**It leads.** From the door one sees the stage, and from every place something that one wants to look at next. A way is 32 pixels wide everywhere, and what can be played is less than four seconds from the door. One bumps into what one sees, and into nothing else.

**It lives, and it is calm.** Screens run small scenes from the game, bulbs go around a sign, balls fall, somebody wins and hops, somebody carries a pizza. Only the stage may be loud. One hears a machine when one stands near it, and never louder than the music.

**Nobody lives twice.** Who stands in the village does not stand in the hall as well. The guests are people of the game with other hair, hats and clothes, and figures keep their own colours in every light.

**Refused.** Names, figures, shapes or logos of real machines. Lamps that hang between us and the hero, and light whose source one does not see. Posts that hide somebody. A glow that lies over everything like fog: what we allow is haze that one sees coming, a breath now and then out of a small box behind the stage, thin on the carpet there and in the beams of the lamps that turn, and nowhere else. A thing that looks as if it could be played and cannot, right at the door.

**Finished when** a picture from any place in it is one that somebody would send to a friend, in the flat view as well, and when it comes from the same hand as the forest.

**In the code.** `game/scripts/NovaArcadeHall.gml` is the plan, the section on the arcade in [VIEW.md](../engine/docs/VIEW.md) says how each thing is made. After every change in the plan run `engine/tools/arcade_light.py`, then `engine/tests/walks.py`, which walks to every thing and back, and `engine/tests/own_rooms.py`: every other room stays the author's.

## Moments: what a player remembers

**Wanted.** The turning points are staged: the first steps in the rain, a wall that opens, a chest, the way down, a boss, a death. Light, camera and air do it. The room steps back, one light stays on what matters, the camera comes near and returns exactly.

**Loved.** The frog and his tree. The castle in the puddles. The hen in the farmer's bed.

**Small joys** wait for whoever looks: a meal on a table, a frog in a helmet, a mouse in the pub. Each is there once, at a place where it belongs, and one understands it in half a second. Food is fresh, warm and ready to be eaten, on a plate or in a bowl with a rim, and somebody was just here. A bottle is as high as a face, a plate as wide as a head. Nothing of it looks as if one could take it, and there are few, for joys that lie everywhere are none.

**Refused.** A red screen when the hero dies: the room stays, goes dark and soft, and the last light is on him. Anything that takes a step longer than the game does, takes the control away, or cannot be broken off. If a moment needs more time, that is a question for the owner, with a film.

**Finished when** it looks right as well when it is paused, talked over, saved in, switched to the flat view and back.

**In the code.** `engine/view/staging.h` sees what the game does, `engine/view/stage.h` says what that does to light, lens and camera, `engine/view/staging_beginning.cpp` is a good example.

## Together: up to four in one adventure

**Wanted.** Two, three or four friends and one adventure, on one couch or each at home. It is the game that one knows alone and no second one beside it. Every thing in it is there once, so they talk about who takes the bow. Keys and maps belong to all of them, and whatever one carries or wears he can give away. They may go different ways. The stairs, the great doors and the tent wait for everybody, and say so.

**Refused.** Friends who hurt each other. A second one who only watches, or waits and does not know why. A rule that one has to read somewhere.

**Finished when** somebody who has never played takes another controller, and nobody has to explain anything.

**In the code.** [PARTY.md](../engine/docs/PARTY.md) for one screen, [ONLINE.md](../engine/docs/ONLINE.md) for friends who are at home.

## Interface: messages, hearts, hints and menus

![Left: a blue box with a yellow frame and outlined letters. Right: dark glass with a thin golden line, cream letters, the key word in orange](direction/message.jpg)

**Wanted.** Dark glass over a living picture: clear at first sight, quiet, precious, quick. Everything is made of the same parts (`game/scripts/NovaUI.gml`): a glass panel with cut corners, a fine weave of diamonds and a thin golden line. Four corners of light glide to what is chosen. Cream letters, key words in orange, headings in Cinzel. Menus use Alegreya Sans unless you choose Classic in Accessibility. Dialogue keeps the game's pixel letters without their outline. What stands in the room itself has no glass: prompts, prices and first words are written small in Alegreya Sans, with a soft rim, all of them equally large. Lines are thin and letters sharp on every screen, because they are drawn in its own pixels.

**It belongs to the picture.** Behind a page stands the place or the game, out of focus. A message never covers the hero or who speaks. A hint stands at the thing that it is about. Hearts are polished glass and answer when something happens, low ones beat calmly.

[Japanese](../engine/docs/TEXT.md#japanese-letters) keeps narrow Latin letters and numbers, with upright ！ and ？ in full cells.

**What is written keeps its material.** Who speaks speaks on glass. A sign is read from its board, a grave from its stone, a letter and a book from parchment, with the name as a heading in ink on the same sheet. So one sees before reading whether somebody speaks. The map is a sheet of that parchment, too: rooms one has been in are washed in the colour of the area, the others are only drawn.

**Only what is there.** A counter comes softly with the first thing that it counts and stays for the rest of the adventure. Nothing is counted twice: what lies in the slot has its number there. The pause menu names gear and challenges only when somebody has chosen some. The first room shows four hearts and the room.

**A hint is a button and one word,** and it is for who needs it. The picture of the button says how to press it. It has no box and stands right over the thing that it is about, never at the side of the hero: whoever looks at a thing must not look away from it to know what it is good for. It covers no face, no flame and no way out. It comes and goes like a breath. After a player has used a button twice for something, its hint goes, and the picture belongs to the room. It comes back when he has stood still for a second and a half, because who doesn't know what to do stands still.

**People say the beginning of their words** to whoever passes: one at a time, once in a visit, for two seconds, and never something that is only told in a conversation.

**Small screens first.** On 640x480 no letter is smaller than 14 pixels, on every other screen not smaller for the eye. Then square ones, 16:9, and phones, where thumbs and touch buttons cover the corners.

**The stage stays whole.** Full shows the room to the edges by default. Hearts and panels move out on wide and tall screens. Framed keeps them near the stage. What fits around the stage covers none of it. Shade follows each number and row of hearts. The room stays bright between them.

**Quick.** A page takes buttons from its first step. Things come in 5 to 10 steps and stay.

**Refused.** Green boards, deep blue boxes with yellow frames, letters with a blue outline, black bars behind numbers. Colour as the only sign for something. A new page that takes more presses than the old one. Small dots that show where a button lies on the controller: a question one asks once, and too fine for a small screen.

**The flat view keeps its classic** status display, messages, names of places, map and inventory. All other pages are the new ones there, too.

**Finished when** a stranger finds what they want in one look at nine centimetres, and the tour through all pages ends with 0 mistakes.

**In the code.** [INTERFACE.md](../engine/docs/INTERFACE.md) and [MENUS.md](../engine/docs/MENUS.md) say which script draws what, their sizes and rules. How the buttons work is decided: guide `decisions`.

## Discovery: what the game never says

**Finding out is the best thing that a Zelda game has to give,** so nobody is led by the hand. A new player stood at the castle's wall, saw a crack, a hedge and a frog, and asked what they wanted from him. The owner on 25 December 2026: "we don't babysit. mystery and discovery are THE big game points for any zelda game. we want to keep that magic".

**The game does not tell** what a crack means, where the bombs lie, behind which wall there is a room, what a grey shape in the status display will become or what a crystal is good for. No hint, no message, no mark on the map and no light that points there, and nobody says more about it than the author wrote. Not every crack has something behind it. Who stands there and wonders is where the game wants them to be.

**It does tell how to use one's hands:** a button and one word at what can be lifted, read or opened (`interface`). And what costs something says so before: a price, a purchase, an adventure that is given up, how long a save lasts.

**What one does is answered,** at once and clearly: a tone, a light, a wall that falls, an empty bar that blinks.

**A mystery is not a mistake.** Stairs that nobody can recognise because our view draws them badly, a hole that is open and holds back who walks into it, a sign that lies on a door, a key that says no where its sign says yes: mend them. Would somebody find it out by trying, and smile? Then leave it. Would they lose something, or think the game is broken? Then not.

## Title: the name, the logo and the first minute

**The name** is Dungeons of Infinity and Beyond. The logo shows it in engraved gold. Under its large line lies a long, low castle wall, and in the gatehouse stands a gate behind a gate behind a gate, with light at the end: the dungeon, its infinity and what is beyond. That is how it comes, too. The first light in the dark is the one at the end, one goes backwards out of one gate after the other until the castle's front stands there, and its wall runs out to both sides. Then the light in the gate lives on, so little that one has to look at it.

There was a ring between two keys before. Two rounds and a shaft read as something else, so it went, everywhere. These rules stay for every drawing of the name, large and small and while it comes: no other letters, no triangle, no sword, no other game's name, and nothing long with something round at its end, in no direction. `game/pictures/sNovaLogo.png` is all of it.

**The place** behind it is the beginning of the game itself: floor 0 as the player walks through it a moment later, drawn by our own view, in the same storm and the same light. The hero stands with his lamp where a new adventure begins, the wet path leads between the trees to the castle's wall, and there, between two torches, is the cracked place that he will blow open. Ours are only the things out of reach: the forest on the slopes at both sides, and over the wall the castle without an end, a shade up into the clouds that lightning shows for a moment. So the title gets better with every step that the first floor makes, and it promises nothing that the game doesn't keep. The way from the title into the menu and into the game is one flight of the camera without a cut, and one hears the same rain on all of it.

**The words.** One faint line stands below the hero, on the axis of the name: "Press any button", "Press any key" or "Touch to begin", for whatever the player used last. Name, wall, hero and words read as one line from top to bottom, so nothing else is written there: no box, no picture of a button, no version. The camera stands low enough for free ground under him. The line is the quietest thing of the picture. It has the letters of the logo as small capitals in a dimmer gold, and a soft dark pool behind them instead of an edge. It comes a second after the name is whole and breathes with the music, one breath in two bars, never so faint that one has to look for it. Anything that is pressed counts, except a stick that moves and the keys of the system. Then the words light up once in the gold of the logo and are gone.

**In a window of any shape** the place goes on to all edges, and nothing hangs in the air. In a high one the name goes up and gets larger, what one can press stands at the lower edge, and the rows of the menu in the middle between. The way to the hero fills it to the end, and nothing gets smaller there.

**The very first touch** leads from there straight into the forest, as Link and on the Hero's Path. Whoever has never played here is asked nothing and sees no menu, because nobody can choose among things that they do not know yet. The question about the statistics and the main menu come when this adventure is over or left ([MENUS.md](../engine/docs/MENUS.md#the-very-first-start)).

**Refused.** A place that nobody reaches in the game: a gate with a moat, and an endless castle behind a lake with a long bridge, were both handsome and both wrong. The title of the original with its presentation and its emblems. A painting or a film instead of the living place. The castle or the hero under the name.

**Finished when** the name is whole and readable on every screen, also upright, and one would like to go on looking.

**In the code.** `game/scripts/NovaTitle.gml` (its course follows the fixed places of the music), `game/scripts/NovaTitleWords.gml`, `game/scripts/NovaLogo.gml`, `game/scripts/NovaFlight.gml` and `NovaReturn.gml` (the way into the game), `engine/view/vista.h`, `engine/view/valley.h`, `engine/view/woods.h`, `engine/view/heights.h`. `game/setup/scene.png` is the same place for the page that loads the game.
