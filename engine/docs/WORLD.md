# The world: rooms, instances, events, collisions

GameMaker's manual describes objects, events, layers and cameras. This page adds what the manual leaves open. *Measured* rules come from recordings of GameMaker's own player and must hold exactly, because the tests compare long runs of the game.

## One step

1. `xprevious`, `yprevious` take the position of every instance. Then every instance in the room's list, one after the other, advances its picture: `image_index += image_speed * rate` in floats, joined into one rounding, where `rate` is the sprite's speed divided by 60 (pictures a second) or the speed itself (pictures a step). At or past the last picture `image_index` loses the number of pictures, below 0 it gains it, and Animation End runs at once. An instance without a sprite gets Animation End in every step. The loop takes all it finds: also instances that were destroyed while the last frame was drawn, and those that an earlier instance's event makes. *Measured.*
2. Begin Step
3. Alarms: first every instance's alarm 0, then every alarm 1 and so on. Alarms above 0 count down by 1, and at 0 the event runs. The event sees the alarm as 0, afterwards it is -1. An alarm set to 0 never runs. The list is made before the first alarm runs. *Measured.*
4. Step
5. Movement: friction, then gravity, then `x += hspeed`, `y += vspeed`
6. End Step
7. Instances that were destroyed leave the lists
8. Drawing, see [PICTURE.md](PICTURE.md)

Time sources (`time_source_create`, used by the game's Input library to run every step) run before Begin Step. Collision, keyboard, mouse and Room Start/End events do not occur in this game. Leave room for them, but do not write them.

An event runs object by object in the order of their numbers, for each object over its own instances from the oldest to the newest. The instances of a child object run with the child's number. Instances that are destroyed or put to sleep before their turn are left out, those made or woken meanwhile wait for the next event. *Measured.*

A room change (`room_goto`, `room_goto_next`) happens as soon as the current kind of event is over. The rest of that step does not run, so a step that changes the room has no End Step. `game_end` ends the program after the current step and runs Game End.

Start of the game: the start codes (GLOB) in their order, then the first room. A room starts in this order: views, layers, instances with their Create event in the order of the room's instance list (first all of them exist, then the Create events run), the room's own code.

An instance is created with its object's defaults, then (for `instance_create_*` with a struct) the struct's values are set as its variables, then its Create event runs, before the caller goes on. Persistent instances move to the next room.

## Lists of instances

*Measured, all of it* (`lists/*`, `probe/order`, `probe/steps`, `probe/made`).

- A new instance joins the end of the room's list and of its object's list at once.
- An instance that is destroyed or put to sleep is passed over at once by everything, but its place in the lists is only taken away when the current kind of event is over. One that wakes joins the end of the lists at that same moment. Before that moment `with (object)` and the like already find it, before the others.
- When several wake in the same event, they join in the order in which they had left.
- `with` runs from the newest to the oldest, and from the older to the newer when the object has exactly two instances. See [LANGUAGE.md](LANGUAGE.md#with).
- `instance_find(object, n)`, `obj.variable` and `instance_nearest` on a tie take the oldest.
- `instance_number`, `instance_exists`, `with` and events do not see sleeping instances. `id.variable` with the number of a sleeping instance still reads and writes it.
- `variable_instance_get` and `_set` with a number also reach sleeping instances and those destroyed in the same step. `variable_instance_exists` says no for both, and `instance_exists` too.
- `instance_activate_*` and `instance_deactivate_*` go through the lists in their order. The region functions compare the instance's box: `right >= left of the region`, `left <= right of the region`, and the same for the heights.
- Destroy runs at once inside `instance_destroy`, then Clean Up. Leaving the room runs only Clean Up.

## Layers and depth

A room's layers lie in the file with their depth. A higher depth is drawn first. Every layer holds elements: instances, tile maps, backgrounds, sequences. `instance_create_layer` puts the instance on the layer and gives it the layer's depth, `instance_create_depth` puts it on a layer of its own for that depth.

- Elements that a room's file names are drawn in the file's order. *Measured:* an instance created during play is put in front of the layer's list, so that older ones are drawn over it.
- Setting `depth` to another value takes the instance off its layer. It is then drawn among the instances of that depth, before all that were there already. Setting the same value changes nothing. An instance that wakes up is also drawn first among its neighbours. *Measured.*
- `layer = …` moves the instance to that layer and gives it its depth.

## Boxes

*Measured with 700,000 cases* (`probe/collide*`, `probe/masks`, `probe/edge`). All arithmetic is in 32-bit floats and in this order.

The box of an instance comes from its mask sprite (`mask_index`, else `sprite_index`) and that sprite's box `left, top, right, bottom` in pixels, where right and bottom are the last pixel:

- Not turned: `x1 = x + xscale * (left - origin_x)`, `x2 = x1 + xscale * (right + 1 - left)`, swapped if negative, the same for y.
- Turned: the corners `xscale * (left - origin_x)` and `xscale * (right + 1 - origin_x)`, likewise for y, times cosine and sine of the angle. With the products sorted each: `x1 = x + min(c*l, c*r) + min(s*t, s*b)`, `x2 = x + max(c*l, c*r) + max(s*t, s*b)`, `y1 = y + min(c*t, c*b) - max(s*l, s*r)`, `y2 = y + max(c*t, c*b) - min(s*l, s*r)`.
- A sprite with an active nine-slice: its box follows the slices. The borders keep their size and the middle stretches, see `tools/gamefile.py` for the slices and `probe/edge` and `probe/masks` for cases.

`bbox_left` and the others give these four numbers as they are, right and bottom are just past the box. Without a sprite they give the position and nothing touches the instance.

## Shapes

A sprite's collision shape is its box (`box_mode` and mask kind in SPRT) or, with separate masks, a picture of bits per frame. In this version a mask covers only the sprite's box, not the whole sprite. Measured rules, floats throughout:

**Box with box** (`place_meeting`, `instance_place`, `instance_place_list`, `position_…` see below). First the overlap `left = max, top = max, right = min, bottom = min` of both boxes, empty if `right <= left` or `bottom <= top`. Then, when neither has a picture mask, they touch if `floor(left + 0.49999f) != floor(right + 0.5f)` and the same for top and bottom. The overlap must hold the middle of a pixel.

**With picture masks.** The middles of the pixels in the overlap are asked, column by column from `floor(left) + 0.5` while `x <= right`, rows likewise. A room position is looked up in the sprite with `u = (x - body_x) * (1 / xscale) + origin_x` (one rounding for product and sum), for a turned body after turning `dx, dy` by the negative angle: `u' = c * dx + s * dy`, `v' = c * dy - s * dx`. The pixel is `trunc(u), trunc(v)`, and only inside the sprite's box. When neither body is turned, `u` of the first column is worked out and then grows by `1 / xscale` for each column. They touch if both have a set bit at the same position. A body without a picture mask counts as set inside its box.

**A point** (`position_meeting`, `instance_position`, `collision_point`): inside if `left <= x < right - 0.00001f`, the same for y. With a picture mask and `precise`: the pixel at `floor` of the looked up position, where `dx = x - floor(body_x)`, `dy = y - floor(body_y)`, turned if the angle is at least 0.0001, divided by the scale, plus the origin.

**A rectangle** (`collision_rectangle`, `_list`): nothing if it is fully outside (`min(x1, x2) >= right`, `max(x1, x2) < left`, the same for y). The overlap uses `x1, y1, x2, y2` as given. Without mask: `floor(left + 0.5f) != floor(right + 0.5f)` and the same for the heights. With a mask and `precise`: pixel middles as above, for a turned body the column's untransformed `u` must also be inside the box.

**A circle or ellipse** (`collision_circle`, `_ellipse`, `_list`): a circle is the ellipse from `x - r, y - r` to `x + r, y + r`. Outside as for the rectangle. The four sides are rounded to whole numbers (halves to even). If one side has no length, it is a rectangle. If the ellipse's middle lies neither within the box's columns nor its rows, the box's nearest corner must lie in the ellipse: `(dx / rx)^2 + (dy / ry)^2 <= 1`. With a mask and `precise`: whole positions from `floor(max(left, l))` while `<= min(right, r)`, each inside the ellipse by the same formula, looked up in the mask with the body's position rounded and moved by -0.5.

**A line** (`collision_line`): outside as for the rectangle, then the line is cut at the box's left side and at `right - 0.00001f`. It misses if both ends are then above or both below the box. With a mask and `precise`: the ends are rounded to whole numbers, a level or upright line is a rectangle, else it is walked along its longer axis one unit at a time.

`distance_to_point` and `distance_to_object` measure from box to point and box to box, 0 when they overlap.

**Which one is hit first.** `instance_place`, `collision_*` and the lists of the `_list` functions give their hits in the order of GameMaker's internal search tree. We give them from the oldest to the newest. This differs in rare steps where one body touches two others at once (`probe/hits`). It is a known and accepted difference.

The game asks for collisions thousands of times in a step, mostly against walls. Keep the boxes ready, close together in memory, and look at the numbers before anything else.

## Paths, curves, sequences

Paths, animation curves and the two sequences are only used in a few places: `path_get_y`, `animcurve_channel_evaluate`, `layer_sequence_create`, `_play`, `_pause`, `_is_finished`. The title and the game over screen are the sequences. Write just what these need.
