# The functions scripts call

GameMaker's manual describes them. This page only adds what the recordings of GameMaker's own player showed and the manual does not say. All of it is *measured*. When a recorded case disagrees with this page, the case is right.

## Numbers

- Reading an argument as a whole number cuts towards zero. A text that is a number, with spaces around it at most, is read as that number by `real`, others are an error.
- `int64(text)` reads the whole number a text begins with.
- `is_real` is only true for reals (and whole constants), not for bools or int64. `is_numeric` is true for all of them. `is_struct` is also true for methods, but not for instances. `is_callable` is also true for the number of a function. `is_nan` and `is_infinity` are false for anything that is not a number.
- `frac` keeps the sign. `sign` gives -1, 0, 1. `clamp`, `lerp`, `round`: see [LANGUAGE.md](LANGUAGE.md#values).
- `angle_difference(a, b)`: in floats, `fmod(fmod(a - b, 360) + 540, 360) - 180`.
- `make_color_rgb(r, g, b)` is `r + g * 256 + b * 65536` of the cut numbers. Values above 255 run into the next colour.
- `random_range(a, b)` is `lower + draw * (higher - lower)`, also with the bounds the wrong way round. Every call takes its draws, also when the answer is certain. `irandom(n)` with a negative `n` gives minus the number below `1 - n`. `irandom_range(a, b)` cuts both bounds, then takes one number below `higher - lower + 1`. `choose` takes one draw `%` the number of arguments.

## Texts

- `string_char_at` before the first or past the last character is an empty text. `string_ord_at` likewise, past the end 0.
- A number where a text is due counts as its text. That is not measured, but the game calls `string_length(-1)` for villagers without an answer and goes on.
- `string_copy(text, index, count)`: an index below 0 counts from the end (-1 is the last character), 0 counts as 1.
- `string_pos` finds an empty text nowhere (0). `string_split(text, delimiter, remove_empty, max_splits)`: removed parts do not count as splits.
- `string(array)` and `string(struct)`, `string_format`: see the cases in `language/strings`.

## Arrays

- `array_contains(array, value, offset, length)`, `array_get_index`, `array_delete`, `array_shuffle` and others with an offset and a length: a negative offset counts from the end, a negative length goes backwards from there. `array_delete` outside of the array does nothing.
- `array_equals` compares inner arrays too. Something that is not an array is not equal.
- `array_sort(array, true)` puts numbers before texts, false the other way round. With a function it must give the same order for equal elements as the recordings (`language/arrays`).
- `array_create(size)` fills with 0. `array_resize` likewise.

## Lists, maps, grids, queues

- The numbers that `ds_*_create` gives count from 0 for each kind and are used again after `destroy`, the lowest free one first. `ds_exists` takes the kind as second argument.
- Finding uses 1e-8 for numbers, see [LANGUAGE.md](LANGUAGE.md#values).
- `ds_list_find_value` outside of the list gives `undefined`. `ds_list_shuffle`: `8 * size` swaps.
- `ds_grid_get` outside of the grid gives `undefined` or an error as recorded. `ds_grid_sort` sorts whole rows by one column.

## Buffers

- A buffer of kind `buffer_grow` grows to twice its size until the data fits. `buffer_get_size` says so.
- `buffer_read` past the end gives 0 or an empty text.
- Whole numbers read from a buffer are int32 or int64 as recorded, and stay so.

## JSON

- `json_stringify` writes reals with 17 significant digits and `.0` for whole ones, int64 without, bools as `true` and `false`. Not a number and infinity become the texts `@@nan$$`, `@@infinity$$`, `@@-infinity$$`, which `json_parse` reads back.
- `json_parse` makes structs, arrays, reals, bools and `undefined` for null. A text that is no JSON is an error that `catch` gets. GameMaker's manual allows 128 arrays and structs inside of each other. When a name comes twice in a struct, the first one counts here. Not measured, and neither is what happens to a struct that holds itself: `json_stringify` gives an error here from 128 on, and `string` ends its text with `...`.
- The order of a struct's names in the text is not GameMaker's. We keep the order in which they were set. Nothing in the game depends on it.

## Instances

- `distance_to_point(x, y)`: in double precision from the box's sides, 0 inside. `distance_to_object`: between the boxes, in floats. Without an instance it gives 10000000000.
- `instance_nearest` and `instance_furthest` take the oldest of equals and measure from the position.
- `move_towards_point` sets the speed and the direction together.
- `instance_position`, `instance_place` give `noone` (-4) as a number when nothing is there.
- `variable_instance_get` of a name that does not exist gives `undefined`, also with a number that belongs to no instance. There `variable_instance_set` does nothing. A name given as a number counts as its text.

## Dates

`date_current_datetime` counts days since 30 December 1899 in local time. `date_datetime_string` gives the text of the system's language, the game only shows it.

## Things this game never needs

The removed extensions `ProcIdExists`, `ProcIdKill`, `ProcessExecuteAsync`, `ExecutedProcess…`, `FreeExecutedProcess…` and `Dungeon_LoadLevel` are missing in GameMaker's own player too. Calling them is an error there as here. The game only tries after `extension_exists` said yes. Steam, PlayStation and Switch functions of the Input library can answer 0 or nothing.
