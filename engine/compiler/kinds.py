"""The kinds of values, as sets of bits."""

LETTERS = {'R': 1, 'B': 2, 'I': 4, 'L': 8, 'U': 16, 'F': 32, 'P': 64, 'T': 128, 'A': 256, 'S': 512, 'N': 1024, 'M': 2048}
# INSTANCE is an instance as a value, which is a struct as well. All others that belong to an instance are references.
REAL, BOOL, INT32, INT64, UNDEFINED, REFERENCE, POINTER, TEXT, ARRAY, STRUCT, INSTANCE, METHOD = LETTERS.values()
ANY = 4095
NUMBERS = REAL | BOOL | INT32 | INT64


def of(letters):
    """'RU' becomes the set of a real and undefined, '?' any kind."""
    return ANY if letters == '?' else sum(LETTERS[c] for c in letters)


# What `+ - * %` give for two operands: an int64 if both are, or if one is and the other an int32, which whole constants are too.
def calculated(op, a, small_a, b, small_b):
    if op in ('/', 'div'):
        whole = [(INT64, INT64)] if op == '/' else [(NUMBERS | REFERENCE, INT64), (INT64, INT32 | (REAL if small_b else 0))]
    else:
        whole = [(INT64, INT64 | INT32 | (REAL if small_b else 0)), (INT32 | (REAL if small_a else 0), INT64)]
    result = INT64 if any(a & x and b & y for x, y in whole) else 0
    for x in (REAL, BOOL, INT32, INT64, REFERENCE):
        if a & x and any(b & y and not any(x & wx and y & wy for wx, wy in whole) for y in (REAL, BOOL, INT32, INT64, REFERENCE)):
            result |= REAL
            break
    if op == '+' and a & b & TEXT:
        result |= TEXT
    return result


def is_small(part):
    """Whether it is a whole constant, which counts as an int32."""
    return part.kind == 'number' and abs(part.parts[0]) < 2 ** 31 and part.parts[0] == int(part.parts[0])


def show(kinds):
    return '?' if kinds == ANY else ''.join(c for c, bit in LETTERS.items() if kinds & bit) or '-'
