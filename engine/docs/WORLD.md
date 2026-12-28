# The world: rooms, instances, events, collisions

GameMaker's manual describes objects, events, layers and cameras. This page adds what the manual leaves open. *Measured* rules come from recordings of GameMaker's own player and must hold exactly, because the tests compare long runs of the game.

## One step

1. `xprevious`, `yprevious` take the position of every instance. Then every instance in the room's list, one after the other, advances its picture: `image_index += image_speed * rate` in floats, joined into one rounding, where `rate` is the sprite's speed divided by 60 (pictures a second) or the speed itself (pictures a step). At or past the last picture `image_index` loses the number of pictures once, below 0 it gains it once, and Animation End runs at once. Without a sprite `rate` is 1, the pictures have no end, and Animation End runs in every step. The loop takes all it finds: also instances that were destroyed while the last frame was drawn, and those that an earlier instance's event makes. *Measured.*
2. Begin Step
3. Alarms: first every instance's alarm 0, then every alarm 1 and so on. Alarms above 0 count down by 1, and at 0 the event runs. The alarm stays 0 for the rest of the step, and the next step makes it -1 without an event. So an alarm set to 0 never runs. One list of instances is made for all twelve, before the first alarm runs. *Measured.*
4. Sequences on layers move on ([below](#paths-curves-sequences)), then Step
5. Movement: friction, then gravity, then `x += hspeed`, `y += vspeed`
6. End Step
7. Drawing, see [PICTURE.md](PICTURE.md)

The lists of instances are brought in order ([below](#lists-of-instances)) after Begin Step, after the last alarm, after Step, after End Step and after the drawing, but not between the pictures and Begin Step. *Measured.*

Time sources (`time_source_create`, used by the game's Input library to run every step) run before Begin Step. Collision, keyboard, mouse and Room Start/End events do not occur in this game. Leave room for them, but do not write them.

An event runs object by object in the order of their numbers, for each object over its own instances from the oldest to the newest. The instances of a child object run with the child's number. Instances that are destroyed or put to sleep before their turn are left out, those made or woken meanwhile wait for the next event. *Measured.*

A room change (`room_goto`, `room_goto_next`) happens as soon as the current kind of event is over. The rest of that step does not run, so a step that changes the room has no End Step, and nothing is drawn. `game_end` ends the program just as early and runs Game End. *Assumed:* the manual says that the rest of the step still runs. But when a player quits from the pause menu, the game has thrown its level away before that, in a Begin Step, and its Step and End Step events would fail.

Start of the game: the start codes (GLOB) in their order, then the first room. A room starts in this order: views, layers, instances with their Create event in the order of the room's instance list (first all of them exist, then the Create events run), the room's own code.

An instance is created with its object's defaults, then (for `instance_create_*` with a struct) the struct's values are set as its variables, then its Create event runs, before the caller goes on. Persistent instances move to the next room. The first instance that a script makes gets the number behind the one in the game file's general part. *Measured.*

*Assumed*, because no recording shows it and this game does not depend on it: a persistent instance lies in the next room on the layer with the same name as before, over everything else there, and without such a layer it only keeps its depth. Clean Up at the end of a room also runs for those who sleep. The cameras of a room's views end with the room. Backgrounds and layers with a speed move on together with the pictures of the instances.

## Lists of instances

*Measured, all of it* (`lists/*`, `probe/order`, `probe/steps`, `probe/made`). There is one list for the room, one for each object with its instances and those of its children, and one for everybody who sleeps. Whether an instance is awake and how many there are of an object counts at once. The places in the lists change later, when the current kind of event is over ("the end").

- A new instance joins the end of the room's list and of its object's lists at once.
- An instance that is destroyed or put to sleep is passed over at once by everything but a `with` that is already going on. At the end it loses its places. Those that sleep then join the list of the sleepers, in the order of the room's list. After the drawing those that were destroyed keep their place in the room's list, so that the loop over the pictures still finds them.
- One that wakes joins the end of the room's list at the end, several of them in the order of the sleepers' list. In its object's lists it stands last at once, in the order of waking, and from the end on in that of the sleepers.
- One that falls asleep and wakes in the same event keeps its places.
- `with (object)` goes through the object's list from the last to the first, but from the first to the last if exactly two are awake. Those that fell asleep and woke in the same event come before all others: the one that fell asleep last is the first, or after `instance_activate_all` the last one of the room's list. `with (all)` always goes from the newest to the oldest. See [LANGUAGE.md](LANGUAGE.md#with).
- `instance_find(object, n)` counts from the first one that is awake, `instance_nearest` takes the first on a tie. `object.variable` takes the first one that is not destroyed, also if it was put to sleep in the same event.
- `instance_change` leaves the place in the room's list and on the layer. The new object has the instance at once, at the end of its list.
- `instance_number`, `instance_exists`, `with` and events do not see sleeping instances. `id.variable` with the number of a sleeping instance still reads and writes it.
- `variable_instance_get` and `_set` with a number also reach sleeping instances and those destroyed in the same step. `variable_instance_exists` says no for both, and `instance_exists` too. With a struct that a script has kept (`self`) all of them but `instance_exists` still work, also long after.
- `instance_activate_*` and `instance_deactivate_*` go through the lists in their order. The region functions compare the instance's box: `right >= left of the region`, `left <= right of the region`, and the same for the heights.
- Destroy runs at once inside `instance_destroy`, then Clean Up, for one instance after the other. `instance_destroy` with the number of a sleeping instance does nothing. Leaving the room runs only Clean Up.

## Layers and depth

A room's layers lie in the file with their depth. A higher depth is drawn first. Every layer holds elements: instances, tile maps, backgrounds, sequences. `instance_create_layer` puts the instance on the layer and gives it the layer's depth, `instance_create_depth` puts it on a layer of its own for that depth.

- Elements that a room's file names are drawn in the file's order. *Measured:* an instance created during play is put in front of the layer's list, so that older ones are drawn over it.
- Setting `depth` to another value takes the instance off its layer. It is then drawn among the instances of that depth, before all that were there already. Setting the same value changes nothing. An instance that wakes up is also drawn first among its neighbours, several of them in the order in which they fell asleep. *Measured.*
- One that is made while a frame is drawn is drawn in the same frame if its layer comes later. One that wakes then is drawn after everything else on its layer. *Measured.*
- `layer = …` moves the instance to that layer and gives it its depth.

## Boxes

*Measured with two million cases* (`probe/collide*`, `probe/masks`, `probe/edge`). All arithmetic is in 32-bit floats and in this order. *Joined* means that a product and the sum behind it round only once (a fused multiply-add). Everywhere else each step rounds.

The box of an instance comes from its mask sprite (`mask_index`, else `sprite_index`) and that sprite's box `left, top, right, bottom` in pixels, where right and bottom are the last pixel:

- Not turned: `x1 = x + xscale * (left - origin_x)`, `x2 = x1 + xscale * (right + 1 - left)`, both joined, swapped if negative, the same for y.
- Turned: the corners `xscale * (left - origin_x)` and `xscale * (right + 1 - origin_x)`, likewise for y, times cosine and sine of the angle. With the products sorted each: `x1 = x + min(c*l, c*r) + min(s*t, s*b)`, `x2 = x + max(c*l, c*r) + max(s*t, s*b)`, `y1 = y + min(c*t, c*b) - max(s*l, s*r)`, `y2 = y + max(c*t, c*b) - min(s*l, s*r)`.
- A sprite with an active nine-slice: its box follows the slices. The borders keep their size and the middle stretches. With `whole = |xscale| * width`, the edge before pixel `p` (`left` and `right + 1`) lies at `min(p, whole)` up to the first border, at `whole - (width - p)` from the last border on, and between them at `first + (p - first) * (whole - first - last) / (width - first - last)`. This gets the sign of the scale, then `- xscale * origin_x`, and takes the place of the corner above. The position is added last, not joined.

`bbox_left` and the others give these four numbers as they are, right and bottom are just past the box. Without a sprite they give the position and nothing touches the instance.

## Shapes

A sprite's collision shape is its box or, if its `separate_masks` is 1, a picture of bits per frame. In this version a mask covers only the sprite's box, not the whole sprite. A box can be larger than the sprite and begin left of it (`sSwordBeam_0`), so its pixels can have negative numbers. Measured rules, floats throughout:

**Box with box** (`place_meeting`, `instance_place`, `instance_place_list`, `position_…` see below). First the overlap `left = max, top = max, right = min, bottom = min` of both boxes, empty if `right <= left` or `bottom <= top`. Then, when neither has a picture mask, they touch if `floor(left + 0.49999f) != floor(right + 0.5f)` and the same for top and bottom. The overlap must hold the middle of a pixel.

**With picture masks.** The middles of the pixels in the overlap are asked, columns from `floor(left) + 0.5` while `x <= right`, rows likewise. They touch if both have a set bit at the same position. A body without a picture mask counts as set inside its box.

A room position is looked up in the sprite in one of two ways, starting from `dx = x - body_x`, `dy = y - body_y` and, for a turned body, the cosine `c` and sine `s` of its angle:

| | The middle of a pixel | A single point |
| --- | --- | --- |
| Turn back | `c * dx - s * dy` and `c * dy + s * dx`, the first product joined with the sum | the same, not joined |
| Into the sprite | `u = dx * (1 / xscale) + origin_x`, joined | `u = dx / xscale + origin_x`, not joined |
| To a pixel | cut towards zero, but only if `u >= left` before the cut | `floor(u)` |

The same goes for `v`. Only pixels inside the sprite's box count. When neither body is turned, `u` of the first column is worked out and then grows by `1 / xscale` for each column, while `v` is worked out anew for each row.

**A point** (`position_meeting`, `instance_position`, `collision_point`): inside if `left <= x < right - 0.00001f`, the same for y. With a picture mask and `precise` it is looked up as a single point, with the body at `floor(body_x), floor(body_y)`, and turned only if the angle is at least 0.0001. `position_meeting` and `instance_position` are always precise.

**A rectangle** (`collision_rectangle`, `_list`): nothing if it is fully outside (`min(x1, x2) >= right`, `max(x1, x2) < left`, the same for y). The order of its corners does not matter. Without mask: the overlap needs `floor(left + 0.5f) != floor(right + 0.5f)` and the same for the heights. With a mask and `precise`: the middles of the pixels are asked as above, but only those within the overlap, so from `ceil(left - 0.5f) + 0.5f` on. For a turned body the column's `u` without turning must also be inside the box.

**A circle or ellipse** (`collision_circle`, `_ellipse`, `_list`): a circle is the ellipse from `x - r, y - r` to `x + r, y + r`. Outside as for the rectangle. Then the four sides are rounded to whole numbers (halves to even). If one side has no length now, the question is asked for the rectangle with the corners as given. Otherwise they touch if `(x1 + x2) / 2`, not rounded, lies within the box's columns or `(y1 + y2) / 2` within its rows. Else the box's nearest corner must lie in the rounded ellipse: `(dx / rx)^2 + (dy / ry)^2 <= 1`, the first square joined with the sum. With a mask and `precise`: whole positions from `floor(max(left, l))` while `<= min(right, r)`, each inside the rounded ellipse by the same formula, looked up as single points with the body's position rounded and moved by -0.5.

**A line** (`collision_line`): outside as for the rectangle. From its left end to its right one it is cut at the box's left side and at `right - 0.00001f`. It misses if both ends are then above or both below the box. With a mask and `precise`:

- If the cut left a single point, it is asked like a point above.
- Otherwise the line is walked and looked up as single points, with the body at its exact position. Nothing is rounded.
- If it is at least as wide as high: `x` from the left end in steps of 1 while `x <= x2`, `y` grows by the slope.
- If it is steeper: from the upper end down, but from the box's top at the highest. `y` grows by 1 and `x` by the inverse slope.

`distance_to_point` and `distance_to_object` measure from box to point and box to box, 0 when they overlap: `sqrt(dx * dx + dy * dy)` with the first product joined, in doubles to a point and in floats between boxes.

**Which one is hit first.** *Measured* (`probe/hits`, `language/instances`, `walk/*`, `tour*`, the leaves in `screens/castle`, `curse` and `inventory`). It decides whether something stops at a wall or in a door, and so all that follows. `collision_circle` and `collision_circle_list` go from the oldest to the newest. All other questions that give an instance or a list walk through a search tree, from the first entry of every node to the last. It is an R-tree as in A. Guttman, "R-trees: a dynamic index structure for spatial searching" (1984). What the paper leaves open, and when somebody goes into the tree, was found by trying which choices give the recorded answers.

The tree:

- A node has at most 6 entries and at least 2. In the tree is everybody who has a mask sprite. Those who sleep keep their place, the answers pass them over.
- It only knows whole numbers: the sides of a box go in rounded, halves to even ones. The exact box and the mask decide afterwards.
- *In:* down to where the cover grows least, among equals to the smallest, then to the first.
- *Division:* the quadratic one of the paper. The first pair wins with equal waste. The next entry is the one for which it matters most where it goes, with equal differences the one whose group has fewer entries, then the first. An entry that both groups like equally goes to the first group. The old node keeps the first group, the new one goes to the end of the node above, and both keep the order of the entries, the new entry last.
- *Out:* the last entry takes the place of the one that leaves. A node with a single entry left is given up, and what it held goes in again, beginning with the highest node.

Who goes in when:

- Nobody goes in at once. Who is new or has another box than at the last question *waits*. This also counts for one that was moved away and back if there was any question in between.
- A question about an object puts in those of the object and its children who wait, one after the other, each of them taken out before. A question about `all` puts in everybody who waits, one about a single instance nobody. First come those who are not in the tree yet, from the lowest depth to the highest and among equal ones from the oldest to the newest. Then the others, from the oldest to the newest.
- Who asks with `place_*` or `instance_place*` what is at another place than its own waits afterwards, although its box is the same.
- `distance_to_object` puts in the caller together with those that it asks for. Afterwards the caller waits again.
- The region functions put in everybody whom they look at and who waits, in the order in which they go through the instances.
- Who is destroyed leaves at once.

With this all recordings are equal. They leave open whether a question about a single instance puts that one in, and whether sleeping ones go in or wait until they wake. We do what costs least.

So what a floor is like hangs on everything that was in the tree before, also on what is long gone: the things of a new floor look for a free place, and which of two walls they hit first decides where they look next. Of 45,000 questions in rooms that were filled in the same way (`world_bodies`), 19,000 gave another order in a new tree than in one that had been full and empty again. A floor that is made once more after a new start of the program ([Saved at the stairs](MENUS.md#saved-at-the-stairs)) therefore gets the old tree: `NovaBodies_State` tells it with who waits, and `NovaBodies_PutBack` makes one like it. Whoever was in it and is not there any more, like a shopkeeper of the village, whom the game never takes away, keeps a place that no question finds.

The game asks for collisions thousands of times in a step, mostly against walls. Keep the boxes ready, close together in memory, and look at the numbers before anything else.

## Paths, curves, sequences

Paths, animation curves and the two sequences are only used in a few places: `path_get_y`, `animcurve_channel_evaluate`, `layer_sequence_create`, `_play`, `_pause`, `_speedscale`, `_is_finished`. The title and the game over screen are the sequences. Write just what these need.

*Measured* (`screens/title`, `screens/death`):

- A sequence moves on after the alarms and before Step, by its speed divided by 60. So one that an alarm has started is a step further in the same step's picture already, one that a Step event has started begins there. Its time has to be counted in 64 bits: in 32 the small errors add up, and after 7 seconds the title's triangles lie beside GameMaker's.
- *Assumed:* at its end it stops and goes on to show its last frame. The letters of the game over screen would disappear otherwise when the menu below them comes. No recording is that long.
- It lies over all instances of the layer on which a script has put it, also over those that come later.
