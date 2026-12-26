# The functions scripts call

GameMaker's manual describes them. This page only adds what the recordings of GameMaker's own player showed and the manual does not say. All of it is *measured*, unless it says *assumed*. When a recorded case disagrees with this page, the case is right.

## Yes and no

Only these answer with bools: `object_exists`, `ds_exists`, `buffer_exists`, `struct_exists`, `variable_instance_exists`, `variable_global_exists`, `string_starts_with`, `array_equals`, `audio_group_is_loaded` and everything that begins with `is_`. All others that ask something give the numbers 1 and 0 (`probe/w0`, line `bools`).

## Numbers

- Reading an argument as a whole number cuts towards zero. A text that is a number, with spaces around it at most, is read as that number by `real`, others are an error.
- `int64(text)` reads the whole number a text begins with.
- `is_real` is only true for reals (and whole constants), not for bools or int64. `is_numeric` is true for all of them. `is_struct` is also true for methods, but not for instances. `is_callable` is also true for the number of a function. `is_nan` and `is_infinity` are false for anything that is not a number.
- `frac` keeps the sign. `sign` gives -1, 0, 1. `clamp`, `lerp`, `round`: see [LANGUAGE.md](LANGUAGE.md#values).
- `angle_difference(a, b)`: in floats, `fmod(fmod(a - b, 360) + 540, 360) - 180`.
- `make_color_rgb(r, g, b)` is `r + g * 256 + b * 65536` of the cut numbers. Values above 255 run into the next colour. `merge_color` cuts each part.
- `color_get_hue` and `color_get_saturation` are floats from 0 to 255. With the highest and the lowest of the three parts, the saturation is `(highest - lowest) / highest * 255`. The hue is `degrees / 360 * 255`, where the degrees are `60 * (green - blue) / (highest - lowest)` if red is the highest, `60 * (2 + (blue - red) / (highest - lowest))` for green and `60 * (4 + (red - green) / (highest - lowest))` for blue, plus 360 below 0. `make_color_hsv` goes the other way and rounds each part.
- `random_range(a, b)` is `lower + draw * (higher - lower)`, also with the bounds the wrong way round. Every call takes its draws, also when the answer is certain. `irandom(n)` with a negative `n` gives minus the number below `1 - n`. `irandom_range(a, b)` cuts both bounds, then takes one number below `higher - lower + 1`. `choose` takes one draw `%` the number of arguments.

## Texts

- `string_char_at` before the first character gives the first one, past the last one an empty text. `string_ord_at` likewise, past the end 0.
- A number where a text is due counts as its text. That is not measured, but the game calls `string_length(-1)` for villagers without an answer and goes on.
- `string_copy(text, index, count)`: an index below 1 counts as 1. `string_delete(text, index, count)`: an index below 0 counts from the end (-1 is the last character), 0 counts as 1.
- `string_pos` finds an empty text at 1, also in an empty text. `string_count` finds it as often as the text has characters. `string_split(text, delimiter, remove_empty, max_splits)`: removed parts do not count as splits.
- `string(array)` and `string(struct)`, `string_format`: see the cases in `language/strings`.

## Arrays

- `array_contains(array, value, offset, length)`, `array_get_index`, `array_delete`, `array_shuffle` and others with an offset and a length: a negative offset counts from the end, a negative length goes backwards from there. `array_delete` outside of the array does nothing.
- `array_equals` compares inner arrays too. Something that is not an array is not equal.
- `array_sort(array, true)` puts numbers before texts, false the other way round. With a function it must give the same order for equal elements as the recordings (`language/arrays`).
- `array_create(size)` fills with 0. `array_resize` likewise.

## Lists, maps, grids, queues

- The numbers that `ds_*_create` gives count from 0 for each kind and are used again after `destroy`, the lowest free one first. `ds_exists` takes the kind as second argument: 1 map, 2 list, 3 stack, 4 queue, 5 grid, 6 priority queue.
- Finding uses 1e-8 for numbers, see [LANGUAGE.md](LANGUAGE.md#values). `ds_set_precision` changes that.
- Places are cut towards zero like every whole number, so -0.5 is the first one. Outside of a list or a grid, in an empty queue and for a key that a map does not have there is `undefined` to read. `ds_list_find_index` gives -1.
- `ds_list_set` behind the end makes the list longer, with 0 in between. *Assumed:* `ds_list_insert` does so too. `ds_list_replace`, `ds_list_delete` and `ds_grid_set` do nothing outside.
- `ds_map_add` gives 1, or 0 if the map has the key, and then the old value stays. `ds_map_find_first` gives `"b"` of a map with `"a"` and `"b"`. More is not known about GameMaker's order. Here the newest key comes first.
- `ds_priority_find_min` and the others take the first of equals. The last entry moves into the gap of one that goes, which decides who is first among equals after that.
- `ds_grid_add` adds numbers and joins texts, in every other case the new value takes the place of the old one. `ds_grid_resize` keeps what lies in both sizes, new cells hold 0. `ds_grid_set_grid_region` may copy within one grid, it reads everything first.
- `ds_grid_sort` sorts whole rows by one column, `ds_list_sort` single values. Texts go by their bytes. A number and a text have no order: the one that comes later always moves forward when the lowest comes first, and never when the highest does. So `["b", 3, "a", 1, 2.5]` becomes `[1, 2.5, "a", 3, "b"]`, and that turned around `[2.5, 1, "a", 3, "b"]`. For longer lists of both that depends on GameMaker's way of sorting and is not known. *Assumed:* equal things keep their order.
- Functions without an answer give `undefined`. Exceptions: `random_set_seed` and `buffer_write` give 0.
- *Assumed:* a list or a grid of more than 16777216 values is a mistake of the script and an error. `ds_list_write` gives JSON that only `ds_list_read` understands, GameMaker's text looks different.

## Buffers

- A buffer of kind `buffer_grow` grows to twice its size until the data fits. `buffer_get_size` says so.
- `buffer_write` cuts whole numbers and lets the upper bytes go: 300 as `buffer_u8` is 44. `buffer_bool` holds 1 for more than 0.5.
- `buffer_read` past the end gives 0 or an empty text. `buffer_u8`, `s8`, `u16`, `s16`, `s32` and `buffer_bool` are read as int32, `u32` and `u64` as int64, `f32` and `f64` as reals.
- `buffer_string` ends with a 0 and reading goes on behind it. `buffer_text` is written without one.
- `buffer_seek` stays inside of the buffer and gives the new place.
- Every piece begins at a multiple of the buffer's alignment. `buffer_peek` outside of the buffer gives `undefined`. Both are from GameMaker's manual.
- `buffer_load` without such a file and `buffer_decompress` of something else than a zlib stream give -1. So does one with more than 64 MB in it, which no save has. `buffer_save` writes up to the last byte that was written, not the room behind it.
- `buffer_compress` gives a zlib stream like GameMaker's, but not the same bytes: zlib finds other repetitions than `core/zip`. Both read what the other one wrote.
- *Assumed:* a piece that has no room in a fixed buffer is left out as a whole and the answer is -2, in one of kind `buffer_wrap` it begins at 0. `buffer_f16` is an error, because no script of the game uses it. So is a buffer above 1 GiB.

## Files and ini files

Where they are looked for and written is in [SYSTEM.md](SYSTEM.md).

- `file_text_*`: lines end with CR and LF, also a line break inside of a text that is written. `file_text_write_real` writes six decimals and a space. `file_text_read_string` gives the rest of the line and stops before its end, `file_text_readln` gives it with the end and goes on behind it. `file_text_open_read` without such a file gives -1.
- Writing to a file that is closed does nothing and is no error. *Assumed:* reading from one gives an empty text or 0, and `file_text_eof` says yes.
- *Assumed:* a text file is written as a whole by `file_text_close`, so a game that ends in between leaves the old one.
- `filename_*` know both `/` and `\`. `filename_ext` begins at the last point.
- `ini_write_real` writes six decimals. Every value that is written stands between quotes, `ini_read_*` read them without, too. Names of sections and keys count with the case of their letters.
- `ini_read_real` gives its third argument only without the key. A value that is no number, also an empty one, is 0.
- `ini_close` gives the text of the whole file. The file is only written if something changed.
- What the game does not change in an ini file stays as the player wrote it: remarks, empty lines, the order, lines that mean nothing.
- *Assumed:* `ini_open` closes a file that is still open. Reading and writing without an open one is an error.

## JSON

- `json_stringify` writes reals with 17 significant digits and `.0` for whole ones, int64 without, bools as `true` and `false`. Not a number and infinity become the texts `@@nan$$`, `@@infinity$$`, `@@-infinity$$`, which `json_parse` reads back.
- `json_parse` makes structs, arrays, reals, bools and `undefined` for null. A text that is no JSON is an error that `catch` gets. GameMaker's manual allows 128 arrays and structs inside of each other. When a name comes twice in a struct, the first one counts here. Not measured, and neither is what happens to a struct that holds itself: `json_stringify` gives an error here from 128 on, and `string` ends its text with `...`.
- The order of a struct's names in the text is not GameMaker's. We keep the order in which they were set. Nothing in the game depends on it.

## Instances

- `distance_to_point(x, y)`: in double precision from the box's sides, 0 inside. `distance_to_object`: between the boxes, in floats. Without an instance it gives 10000000000.
- `instance_nearest` and `instance_furthest` take the oldest of equals and measure from the position.
- `move_towards_point` sets the speed and the direction together.
- `instance_position`, `instance_place` give `noone` (-4) as a number when nothing is there. An instance that they find is a reference, like everything that scripts get for an instance.
- `collision_*`, `instance_place`, `instance_position` and their lists: which hit comes first is in [WORLD.md](WORLD.md#shapes).
- A layer that does not exist is no error: the `layer_*` functions then do nothing or answer 0 or -1. Only `instance_create_layer` needs one. An instance made with `instance_create_depth` has the layer -1.
- `object_get_sprite` and `object_get_mask` give plain numbers, `object_get_parent` a reference, with -100 for an object without a parent.
- Setting `sprite_index` to another sprite keeps `image_index`, but begins with 0 if the new one has no such picture. The same sprite changes nothing, nor does `mask_index`. `visible`, `solid` and `persistent` cut a number first, so 0.9 is no.
- `path_*` variables of an instance only hold their first values, because no script of the game lets an instance follow a path.
- *Assumed:* `instance_change` takes the sprite, mask, `visible`, `solid` and `persistent` of the new object. `instance_destroy(object)` goes from the oldest to the newest. Tile functions give -1 outside of the map.
- `variable_instance_get` of a name that does not exist gives `undefined`, also with a number that belongs to no instance. There `variable_instance_set` does nothing. A name given as a number counts as its text.

## Sprites, surfaces, shaders

How they are drawn is in [PICTURE.md](PICTURE.md).

- `sprite_exists`, `surface_exists`, `font_exists`, `shader_is_compiled` and `gpu_get_blendenable` answer with the numbers 0 and 1, not with bools.
- A sprite that is made while the game runs gets the next free number after those of the file (899 is the first one here) and the name `__newsprite` with this number. It plays 30 pictures a second. Its box is the smallest one that holds every pixel with an alpha above 0 of all its pictures, also of those that `sprite_add_from_surface` adds later. `sprite_get_bbox_mode` says 0 for that. *Assumed:* without any such pixel it is the first pixel. In `tour/7` a rolling spike's mask was that small in GameMaker, although its surface had been made white right before. Nobody knows why, and the same calls gave the full box in `tour12/8`. Ours is always full, so `tour/7` differs in five lines.
- Numbers of deleted sprites are not given again. *Measured* (`tour/7`).
- `sprite_duplicate` keeps the size, the origin, the box and its mode, but the copy plays 30 pictures a second whatever the original did.
- `sprite_collision_mask(sprite, separate, mode, left, top, right, bottom, kind, tolerance)`: with mode 0 the box is found in the pixels and the four numbers do not matter, with 1 it is the whole picture, with 2 the one that is given. Kind 0 is a mask of single pixels, 1 the box. Link's sprites are all made from surfaces and get their boxes this way, so where he can walk depends on it.
- `draw_get_alpha` gives the step of 256 that was kept, divided by 255, in 32 bits.
- *Assumed:* what does not exist is not drawn, without an error. A target that does not exist and a surface smaller than one pixel are errors.

## Dates

`date_current_datetime` counts days since 30 December 1899 in local time. GameMaker knows whole seconds only and adds half of one, so that the last digits never make it a second less: with the seconds since 1970, a date is `(seconds + 0.5) / 86400 + 25569`. `date_create_datetime` and `date_inc_day` give such numbers, too. The weekday of a Sunday is 0.

`date_datetime_string` gave `Wed Mar 15 12:00:00 2023` in the recordings, `date_date_string` `03/15/23` and `date_time_string` `18:00:00`. GameMaker takes the system's language for them. The game only shows them, so they are always English here.

## Things this game never needs

The removed extensions `ProcIdExists`, `ProcIdKill`, `ProcessExecuteAsync`, `ExecutedProcess…`, `FreeExecutedProcess…` and `Dungeon_LoadLevel` are missing in GameMaker's own player too. Calling them is an error there as here. The game only tries after `extension_exists` said yes. Steam, PlayStation and Switch functions of the Input library can answer 0 or nothing.
