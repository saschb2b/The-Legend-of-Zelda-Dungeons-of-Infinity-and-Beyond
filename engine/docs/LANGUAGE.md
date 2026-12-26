# The scripts

The game's scripts are GML. Those in `game/` become C++ when the program is built ([COMPILER.md](COMPILER.md)), those in a game file are compiled to GameMaker's bytecode 17. This page says what that bytecode means and which rules values follow in both. GameMaker's manual describes the language itself.

Everything marked *measured* was recorded from GameMaker's own player with our test scripts. The recordings decide when this page and a recording disagree.

## Bytecode

`tools/bytecode.py` decodes every instruction and checks the stack through every path of every function. It is the exact description of the encoding. `tools/bytecode.py GAME show NAME` prints a function with the stack before each instruction, `statistics` lists every form that occurs with its count.

GameMaker's machine is a stack machine. Values on its stack have a kind that is known from the instruction: `d` real, `i` whole number of 32 bits, `l` whole number of 64 bits, `b` yes or no, `s` text, `v` any value with its kind, `e` a constant of 16 bits that is pushed as `i`. The height of the stack is the same on every path to an instruction, so a translator can give every stack place a register.

| Instruction | Meaning |
| --- | --- |
| `push`, `pushloc`, `pushglb`, `pushbltn`, `pushi` | Push a constant or a variable. The four variable forms mean the same, the variable's scope says where it lives |
| `push.i` with a name | A function to use as a value (`&name`), or the number of a variable's name for `struct_get_from_hash` (`#name`) |
| `pop` | Store into a variable. `pop.v.b` stores a `b` |
| `conv.a.b` | Change the top value from kind `a` to `b` |
| `add sub mul div rem mod and or xor shl shr` | `op.a.b` takes the right operand (kind `a`) from the top and the left one (kind `b`) below it. `div` is `/`, `rem` is GML's `div`, `mod` is `%` |
| `neg`, `not` | `not.b` is `!`, `not` on numbers is `~` |
| `cmp.a.b OP` | Compare, left operand below the right one. Gives a `b` |
| `b`, `bt`, `bf` | Jump always, if the `b` on top is true, if it is false |
| `dup.a N` | Copy the top `(N + 1)` units of the size of `a`. With a high byte of 0x80 and more it swaps instead: the top `N & 0xFF` units change places with the `((high & 0x7F) >> 3)` units below them |
| `pop.e 5`, `pop.e 6` | Move the value on top below the place under it (5: owner, 6: owner and index) |
| `call NAME #n` | Call a function with `n` arguments. The first argument is on top, so arguments are worked out from the last to the first |
| `callv #n` | Call a value: the function is on top, then `self` for it, then the arguments with the first on top |
| `ret.v`, `exit` | Leave with the value on top, or with `undefined`. The end of a code entry leaves like `exit` |
| `popz` | Drop the top value |
| `pushenv`, `popenv` | A `with` block, see below |
| `break N` | The newer instructions below |

A `call` names a function by its chain in the FUNC chunk: a script (`gml_Script_NAME`) or a function of the engine. A code entry of the kind `gml_GlobalScript_FILE` runs once at the start (GLOB) and declares the functions of a script file.

### Variables

A variable instruction holds a scope or an object's number, and how the owner is given:

| Form | Owner and index |
| --- | --- |
| `normal` | The scope in the instruction: `self` or `builtin` (-1, -6: the current instance or struct, or one of GameMaker's own variables), `other` (-2), `global` (-5), `local` (-7), `argument` (-15), `static` (-16), or an object's number |
| `stacktop` | An `i` on the stack: a scope, an object's number or an instance's number. -9 means that the owner itself, a `v` with an instance or a struct, lies below it |
| `array` | Two `i` on the stack, the index on top of the owner. Reads or writes one element |
| `array_push` (0x10), `array_pop` (0x90) | The same stack, but the element is itself an array, whose reference is pushed for a following `pushaf`, `popaf` or `pushac`. `array_pop` makes the array if there is none yet |

- `push.v` with the scope -9 in the form `normal` takes the member of the value on top. It comes before `callv`.
- `pop.i.*` is the end of a compound assignment such as `a.b += 1`: the value lies above the owner and index that `dup` kept. `pop.v.*` finds the value below them.
- Whether a name is one of GameMaker's own variables says VARI: those have the number -6.
- Reading `obj.name` takes the first instance of the object, writing it writes to all of them. Writing an element of an array (`obj.list[0]`) only changes the first one. That is not measured.

### Newer instructions

| `break` | Name | Meaning |
| --- | --- | --- |
| -2 | `pushaf` | Array and index on the stack, push the element |
| -3 | `popaf` | Value, array, index on the stack, store the element |
| -4 | `pushac` | Array and index on the stack, push the inner array, made if missing |
| -6 | `isstaticok` | Push whether this function's static variables exist |
| -7 | `setstatic` | They exist from now on |
| -8, -9 | `savearef`, `restorearef` | Keep the array of a compound assignment aside and bring it back. Nothing to do when the array stays on the stack |
| -10 | `isnullish` | Push whether the top value is `undefined` or a null pointer. The value stays |
| -11 | `pushref` | Push a function or an asset. The top byte of the constant is the asset's type, the rest its number |
| -1, -5 | `chkindex`, `setowner` | Do not occur in this game. Arrays are plain references, writing to one never copies it |

### `with`

`pushenv` takes an owner from the stack (an object's or instance's number, `self`, `other`, `all`, `noone`, or -9 with a struct or instance below) and collects its instances. With none it jumps behind the block. In the block `self` is the instance and `other` the one outside. `popenv` goes back to the start of the block with the next instance, or restores both and goes on. `popenv leave` restores both without going back, before a `break`, `return` or `exit` leaves the block. Struct: one pass.

*Measured:* `with (object)` and `with (all)` go from the newest instance to the oldest. An object with exactly two instances goes from the older to the newer. The list is fixed at the start: an instance that is destroyed or put to sleep before its turn still has its turn, unlike in an event, and one created meanwhile waits for the next `with`. The number of an instance that is destroyed or asleep leads nowhere. With a struct that was kept of it (`self`) the block runs.

### Errors

The compiler turns `try`/`catch` into `@@try_hook@@(catch, end)`, `@@try_unhook@@()`, `@@finish_catch@@()` and `@@throw@@(value)`, which never returns. `catch` and `end` are constants: where the `catch` block and what follows it begin, in bytes from the start of the code's bytes. The `catch` block finds the thrown value on the stack. Look at real functions with `bytecode.py show`. The game has no `finally`. An error of the engine itself reaches `catch` as a struct with `message`, `longMessage`, `script` and `stacktrace`.

In GameMaker an error that nothing catches ends the game. Here it ends the event, is logged once with the function's name and the game goes on, because a player would rather lose one enemy's step than the whole run. With `--strict` the program stops with code 3, which is what tests use.

### Functions, structs, constructors

- `method(owner, function)` binds. `script_execute` and `script_execute_ext` run such a function for whoever calls them, `method_call` and a plain call for its owner (the manual says so). A function declared inside another one or in a struct is its own code entry in the same bytes and becomes a value with `push.i &name` or `pushref`.
- A function with a name inside of another one goes into a variable of `self` with that name. In the piece of code where it stands the name means the function itself, also above it, and calling it needs no variable. Elsewhere it is the variable.
- `@@NewGMLObject@@(constructor, arguments…)` makes a struct and runs the constructor on it. SCPT marks constructors. A constructor with a parent calls it first and copies its static variables' chain.
- A name that a struct does not hold is looked up in its constructor's static variables, then in those of its parents.
- `@@This@@`, `@@Other@@`, `@@Global@@`, `@@NullObject@@` give `self`, `other`, the global struct and null. `@@NewGMLArray@@(values…)` makes an array.
- Static variables are made once at the function's first call, by the code between `isstaticok` and `setstatic`.
- A default argument also applies when `undefined` is passed. *Measured.*
- A function without `return`, or left with `exit`, gives `undefined`. *Measured.*

## Values

| Kind | `typeof` | Notes |
| --- | --- | --- |
| real | `number` | Double precision |
| whole number, 32 bits | `int32` | Constants and `buffer_read`. Becomes real when stored, passed or put into an array, except from `buffer_read` |
| whole number, 64 bits | `int64` | Enum constants, results of `& \| ^ << >> ~`, `int64()`. Stays one when stored |
| yes or no | `bool` | Constants `true` and `false`, results of comparisons, `&&`, `\|\|`, `!`. Stays one when stored |
| text | `string` | UTF-8, cannot be changed in place. Positions count characters from 1 |
| array, struct, method | `array`, `struct`, `method` | References |
| reference | `ref` | An asset or an instance |
| undefined | `undefined` | |

All of this section is *measured* (`language/*`, `probe/v*`, `probe/w*`).

**Arithmetic.** `+ - *` give int64 when both are int64, or one is int64 and the other an int32, which all whole constants are. Everything else is real. `/` of two int64 is int64, cut towards zero, else real. Real division by zero gives infinity. `div` cuts both sides to whole numbers first, a divisor that cuts to 0 is an error. It gives int64 when the right side is int64, or the left one with an int32 on the right. `%` is int64 for int64 with int64 or an int32, on either side, else the rest of the real division (`fmod`, which keeps -0), by 0 an error. `& | ^ << >> ~` cut to int64. A minus in front keeps the kind, also that of a bool. Text plus text joins. Text plus a number and the like are errors, as is arithmetic on `undefined`.

**Yes or no.** A number counts as yes above 0.5. `&&`, `||` and `!` give bools. `a ?? b` gives `a` with its kind. Not measured: we take `undefined` for no, arrays, structs and methods for yes, and a text for the number it starts with, or for `true` and `false`.

**Comparing.** Two numbers are equal within the math epsilon, which the game sets to 0.000001. `<` and `>` need more than the epsilon between them. Text next to text compares by bytes. Text next to a number counts as the number it starts with after spaces, text without a number is only `!=`. Next to an int64 it is read as a whole number (`"1e1"` is 1, `"9.5"` is 9), next to a real as a real (`"1e1"` is 10, `"inf"` is infinity). Both read `"0x1F"`. `undefined` equals only `undefined`, and an order with it is always no. References of the same thing are equal. `switch` follows the same rules. Not a number (NaN) next to a number, or to a text with one: all six comparisons say no, also `!=`. The text `"nan"` next to a real or a bool likewise. Two NaN count as greater: `!=`, `>` and `>=` say yes.

**Searching.** `array_contains`, `array_get_index` and `array_equals` use the math epsilon. `ds_list_find_index` and the searches in grids and priority queues use 1e-8. Keys of maps are exact: text never equals a number, a bool equals the same number.

**To a whole number** (indices, counts, colours, `conv.v.i`): cut towards zero.

**Kinds of results.** `min` and `max` return the argument itself with its kind. `clamp`, `abs`, `floor`, `ceil`, `round`, `sign`, `lerp`, `power` give reals. `clamp(v, a, b)` is `min(max(v, a), b)`. `lerp(a, b, t)` is `(b - a) * t + a` rounded once. `round` goes to the even neighbour at .5 and never gives -0. Real bools come from comparisons, `is_*`, `variable_*_exists`, `struct_exists`, `array_equals`, `array_contains`, `array_any`, `array_all`, `ds_exists`, `audio_group_is_loaded`, `object_exists`, `buffer_exists`, `string_starts_with`, `string_ends_with`. Other functions that answer yes or no give the numbers 1 and 0.

**References.** `sprite_index`, `object_index`, `id`, `layer` and the like read as `ref`. Arithmetic on an asset reference is an error, `real()` gives its number. `string()` gives `ref KIND NUMBER`. This is the one rule where being more generous does no harm: arithmetic with the number is fine.

**Numbers as text.** `string(real)`: whole numbers without decimals, others with two. From 1e18 on all have two. The exact binary value is rounded and a half goes to the even digit: 1.005 gives `1.00`, 0.125 gives `0.12`, -0.004 gives `-0.00`. Then there are `NaN`, `inf` and `-inf`. Bools give `1` and `0`. `string_format(value, total, decimals)` rounds likewise. Its `total` counts the characters before the point, and spaces fill up what is missing there. JSON writes bools as `true` and `false` and reals with 17 significant digits, whole ones with `.0`. Arrays and structs as text follow the recordings in `language/strings`.

**Single precision.** Positions, speeds, directions, scales, angles, `image_index` and the other fields of an instance are 32-bit floats. Trigonometry on them follows the next section.

**Order.** Arguments from the last to the first. Both sides of an operator from left to right. A plain assignment works out its value, then the owner, then the index. A compound assignment works out owner and index first. `a.f(b)` works out `a`, then `b`, and only then looks for `f`. If the owner is itself the call of a function, its turn comes after the arguments: `f(a).g(b)` works out `b`, then `f(a)`. Any other value that is called comes after its arguments.

**Constants** are worked out before the game runs, and what comes out is a plain constant, also if members of enums are in it: `Floor.Two + 1` is a real, while `Floor.Two` is an int64. `int64(5)` is an int64 constant.

**Reading past the end of an array** is an error. Writing past it makes it longer, the new places hold 0.

**Missing variables.** Reading a variable that was never set is an error.

## Numbers that must match

The tests compare long runs of the game, so these must give the same bits as GameMaker's player. All *measured*.

**Random numbers.** The generator is WELL512a with 16 words of 32 bits and an index that starts at 0. `random_set_seed(s)` fills the words in order: each is `s = (s * 214013 + 2531011) >> 16` in unsigned 32-bit arithmetic, starting from the seed. One draw with `a = state[index]`, `c = state[(index + 13) & 15]`: `b = a ^ c ^ (a << 16) ^ (c << 15)`, `c = state[(index + 9) & 15]`, `c ^= c >> 11`, `a = state[index] = b ^ c`, `d = a ^ ((a << 5) & 0xDA442D24)`, `index = (index + 15) & 15`, `a = state[index]`, `state[index] = a ^ b ^ d ^ (a << 2) ^ (b << 18) ^ (c << 28)`, which is also the result.

- `random(n)`: one draw divided by 2^32, times `n`. `random_range(a, b)` is `lower + draw / 2^32 * (higher - lower)`, whichever bound comes first.
- `irandom(n)`: two draws make a number of 64 bits, the first draw is the low half. The top bit is cleared, then the rest by `n + 1`. `irandom_range(a, b)` cuts both bounds to whole numbers and is `lower +` such a number below `higher - lower + 1`, whichever bound comes first.
- `choose(…)` takes one draw `%` the number of arguments, also when there is only one.
- `ds_list_shuffle`, `array_shuffle`: `8 * size` times two draws `% size`, and those two places swap. With an offset and a length, `size` is the length and the places count from the offset. `ds_grid_shuffle`: `8 * columns * rows` times four draws, a column, the other column, a row, the other row, and those two cells swap.
- `random_get_seed` gives the seed as it was set. `random_set_seed` returns 0.

**Trigonometry on floats.** `lengthdir_x(l, d)` is `l * cos(d)`, `lengthdir_y` is `-l * sin(d)`, in 32-bit floats, with the angle `d * 3.14159265358979f / 180.0f`. A result within 0.00001 of 0 becomes 0 and keeps its sign, also as -0. Other whole numbers attract nothing: `lengthdir_y(16, 150)` is -7.99999714 (`tour12/4`, step 1115).

The sine and cosine of a float are worked out in double precision. For `|x| < 120`: with `|x| >= 0x1.921FB6p-1` take `n = ((int32)(x * 0x1.45F306DC9C883p+23) + 0x800000) >> 24` quarter turns away (`x -= n * 0x1.921FB54442D18p0`). Then with `x2 = x * x`:

- sine: `(x + x*x2 * -0x1.555545995a603p-3) + x*x2*x2 * (0x1.1107605230bc4p-7 + x2 * -0x1.994eb3774cf24p-13)`
- cosine: `((1 + x2 * -0x1.ffffffd0c621cp-2) + x2*x2 * 0x1.55553e1068f19p-5) + x2*x2*x2 * (-0x1.6c087e89a359dp-10 + x2 * 0x1.99343027bf8c3p-16)`

chosen and signed by the quarter `n & 3`, and rounded to a float at the end. Larger angles need a reduction with more digits of 2/pi.

The arctangent is worked out in floats. For `0 <= x`: below 0.4375 as it is, below 0.6875 as `atan(0.5) + atan((2x - 1) / (2 + x))`, below 1.1875 as `atan(1) + atan((x - 1) / (x + 1))`, below 2.4375 as `atan(1.5) + atan((x - 1.5) / (1 + 1.5x))`, above as `atan(inf) + atan(-1 / x)`. The base angles are kept as a high and a low float: 4.6364760399e-01 + 5.0121582440e-09, 7.8539812565e-01 + 3.7748947079e-08, 9.8279368877e-01 + 3.4473217170e-08, 1.5707962513e+00 + 7.5497894159e-08. With `z = x * x`, `w = z * z`, `s = z * (3.3333328366e-01 + w * (1.4253635705e-01 + w * 6.1687607318e-02)) + w * (-1.9999158382e-01 + w * -1.0648017377e-01)` the reduced arctangent is `x - x * s`, and with a base angle `high - ((x * s - low) - x)`. Below 2^-12 it is `x`. For two arguments: the angle of `|y / x|`, on the left side `pi - (z - rest)` with `pi = 3.1415927410e+00` and `rest = -8.7422776573e-08`, and the usual signs. `|y / x|` beyond 2^26 is exactly a quarter turn on both sides.

- `point_direction` is `atan2(-(y2 - y1), x2 - x1) * 180.0f / 3.14159265358979f`, plus 360 when negative. Without movement it is +0, exactly to the right -0.
- `point_distance` is `sqrt(dx * dx + dy * dy)`, where the first product and the sum round once (a fused multiply-add of floats).
- `angle_difference` works in floats.
- Speeds: setting `speed` or `direction` gives `hspeed = speed * cos`, `vspeed = -(speed * sin)`; setting `hspeed` or `vspeed` gives `speed` and `direction` (270 for straight down, 90 for straight up). When both parts are 0, the direction stays. Each result within 0.0001 of a whole number becomes that number, and none of them is -0. A direction is brought into 0 to 360 with `fmod`, where -360 gives -0 and stays so. Setting `speed`, `hspeed` or `vspeed` to the value it already has changes nothing.
- Gravity and `motion_add` add `amount * cos` to `hspeed` and `-amount * sin` to `vspeed`, each rounded once.
- Friction lowers `speed` towards 0 and stops there.

The functions of reals work in double precision. `sin`, `cos`, `dsin` and `dcos` are worked out in `library/numbers.cpp`, because GameMaker's last bit is not that of every C library: the angle is brought to within an eighth of a turn, then comes the series for the sine (up to `x^13`) or the cosine (up to `x^14`) with the constants of FDLIBM. All recorded results are equal in every bit. The others (`tan`, `arctan`, `exp`, `ln`, `power` …) are those of the C library. They were equal, too, but their last bit differs between systems, so no rule of the game asks for one: `tests/native_numbers.py` looks. Only what draws or sounds does. (`power(2, n)` with a whole number is right everywhere.) The length of a path and the distances in `library/collisions.cpp` are plain roots, because each system rounds `std::hypot` in its own way, too. Where `power` has no result, like for `power(-8, 1/3)`, it gives a NaN without a sign.

Compile with `-ffp-contract=off`, so that a product and a sum only join where this page says so. Never with `-ffast-math`.
