#!/usr/bin/env python3
"""Makes the sheets of letters in game/pictures/, with those that other languages need.

  engine/tools/letters.py --pages game/text/ja.po [FILE ...]    add new signs for these languages
  engine/tools/letters.py SERIF_FONT     all of them
  engine/tools/letters.py                only sNovaSans

sFont_Blue, _Green, _Grey, _Black
              The original's letters, with an outline in four colours. Its 110 signs stay as they are. The others are put together from its own letters
              and the drawings in letters.txt.
sFont_Small   The original's capitals of 5 x 5 pixels. Its 57 signs stay, letters_small.txt has the others.
sNovaLetters  The original's letters without their outline: red is the letter, green its soft shade. The brackets are twice as thick there as
              everything else. Here they are not.
sNovaSerif    A font for headings as distances: 0.5 lies on the edge of a letter, more is inside. SERIF_FONT is the file of the font Cinzel.
sNovaSans     Alegreya Sans for the world and Clear menus. Use the full Regular face (engine/docs/TEXT.md) for the Polish and Turkish letters.
              Of both it also prints the kerning for NovaUIKerning.gml: two letters and how many pixels they move together.
letters.txt   Which signs these pictures show, in their order, for font_add_letters and for the program's first page. In sFont_Small, sNovaSerif and
              for the capitals of sNovaSans a letter with a mark is two pictures, and here stands where the mark lies.
letter_widths.txt   How wide each letter is, beside this file: for tools that have to know what fits (measure.py).
"""
import math
import sys
import unicodedata
from collections import namedtuple
from multiprocessing import Pool
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

PICTURES = Path(__file__).resolve().parents[2] / 'game' / 'pictures'
HERE = Path(__file__).resolve().parent

FIRST = ''.join(map(chr, range(32, 142)))  # what the original's sheets hold. Behind the tilde lie its own signs, buttons and arrows
PUNCTUATION = '¡¿«»‹›‘’‚“”„–—…·•°ªº§£€©®™¹²³×÷'
LATIN = ''.join(chr(code) for code in range(0xC0, 0x180) if code not in (0xD7, 0xF7)) + 'ȘșȚțẞ'  # Latin-1 and Latin Extended-A
SIGNS = FIRST + PUNCTUATION + LATIN

# --- Drawings: a set of pixels (x, y) in a cell, the letter from x = 0 on


def read_drawings(name):
    """The pixels of each drawing by its name, with the row in which it begins."""
    drawings, rows = {}, []
    for line in (HERE / name).read_text(encoding='utf-8').splitlines():
        if not line.strip() or line.startswith('//'):
            continue
        if set(line) <= {'#', '.'}:
            rows.append(line)
            continue
        name, _, top = line.rpartition(' ')
        rows = []
        drawings[name if top.isdigit() else line] = (int(top) if top.isdigit() else 0, rows)
    return {name: {(x, top + y) for y, row in enumerate(rows) for x, sign in enumerate(row) if sign == '#'} for name, (top, rows) in drawings.items()}


def moved(pixels, x, y):
    return {(a + x, b + y) for a, b in pixels}


def width_of(pixels):
    return max(x for x, _ in pixels) + 1


def from_the_edge(pixels):
    return moved(pixels, -min((x for x, _ in pixels), default=0), 0)


def pixels_in(sheet, number, size):
    """The drawing in a cell of a sheet that has only ink and no ink."""
    columns = sheet.width // size
    left, top = number % columns * size, number // columns * size
    return {(x, y) for y in range(size) for x in range(size) if sheet.getpixel((left + x, top + y))}


def parts_of(sign):
    """The letter and the name of its mark: é is e and "acute". The name is None for a sign without one."""
    base, *marks = unicodedata.normalize('NFD', sign)
    if not marks:
        return sign, None
    name = unicodedata.name(marks[0]).removeprefix('COMBINING ').removesuffix(' ACCENT').lower()
    if name == 'cedilla' and base in 'GKLNRgklnr':  # that is what these letters have, whatever Unicode calls it
        name = 'comma below'
    return base, name


BELOW = ('cedilla', 'comma below', 'ogonek')


def mark_for(drawings, name, width):
    """The drawing of a mark for a letter of this width: its name, and where it begins."""
    even = width % 2 == 0
    if name not in drawings:
        name = f'{name} {"even" if even else "odd"}'
    # Slanted ones point at the middle
    slanted = {'grave': width // 2 - 1, 'acute': width // 2 - even, 'cedilla': width // 2 - 1, 'comma below': width // 2 - 1, 'ogonek': max(0, width - 2),
               'tilde': (width - 4) // 2, 'double acute': (width - 4) // 2}
    return name, slanted.get(name, (width - width_of(drawings[name])) // 2)


def lower(pixels, top):
    """A letter that begins in this row: some of its rows go away where it has several alike, out of the longest stretch of them."""
    rows = [frozenset(x for x, b in pixels if b == y) for y in range(2, 13)]
    while len(rows) > 13 - top:
        best, begin = (0, 0), 0
        for y in range(1, len(rows) + 1):
            if y == len(rows) or rows[y] != rows[begin]:
                best, begin = max(best, (y - begin, -begin)), y
        del rows[-best[1]]
    return {(x, top + y) for y, row in enumerate(rows) for x in row} | {(x, y) for x, y in pixels if y > 12}


class Letters:
    """The original's letters and those made of them."""

    def __init__(self, sheet):
        self.drawings = read_drawings('letters.txt')
        self.known = {sign: from_the_edge(pixels_in(sheet, number, 16)) for number, sign in enumerate(FIRST)}

    def get(self, sign):
        if sign not in self.known:
            self.known[sign] = from_the_edge(self.make(sign))
        return self.known[sign]

    def make(self, sign):
        sign = {'Ð': 'Đ'}.get(sign, sign)  # two letters that look alike
        if sign in self.drawings:
            return self.drawings[sign]
        if sign in 'ĲĳĿŀ':  # two signs side by side
            one, other = unicodedata.normalize('NFKD', sign)
            return self.get(one) | moved(self.get(other), 2 if other == '·' else width_of(self.get(one)) + 2, 0)
        base, name = parts_of(sign)
        assert name, f'{sign} has no drawing'
        if name == 'caron' and base in 'dlLt':  # beside the letter, there is no room above
            return self.get(base) | {({'d': 5, 't': 3}.get(base, 2), y) for y in (2, 3)}
        above = name not in BELOW or sign == 'ģ'
        letter = self.get('ı' if above and base == 'i' else base)
        if above and base == 'j':
            letter = {(x, y) for x, y in letter if y > 4}
        name, x = mark_for(self.drawings, 'acute' if sign == 'ģ' else name, width_of(letter))
        mark = self.drawings[name]
        if not above:
            return letter | moved(mark, x, 13)
        height = max(y for _, y in mark) + 1
        top = min(y for _, y in letter)
        if top < 5:
            top = max(height, 2) + 1
            letter = lower(letter, top)
        return letter | moved(mark, x, top - 1 - height)


# --- The original's sheets


def is_ink(sheet, colour):
    """The pixels of a sheet that have this colour."""
    image = Image.new('L', sheet.size)
    image.putdata([255 if pixel == colour else 0 for pixel in sheet.convert('RGBA').getdata()])
    return image


def outlined(pixels):
    return {(x + a, y + b) for x, y in pixels for a in (-1, 0, 1) for b in (-1, 0, 1)} - pixels


def add_to_sheet(name, letters):
    """Puts the other signs below the first ones. The picture keeps its palette."""
    file = PICTURES / f'{name}.png'
    old = Image.open(file)
    # The exclamation mark has both colours: numbers of the palette
    outline, ink, empty = old.getpixel((16, 1)), old.getpixel((17, 2)), old.getpixel((255, 0))
    sheet = Image.new('P', (256, -(-len(SIGNS) // 16) * 16), empty)
    sheet.putpalette(old.getpalette())
    sheet.paste(old.crop((0, 0, 256, 112)), (0, 0))
    for number, sign in enumerate(SIGNS[len(FIRST):], len(FIRST)):
        left, top = number % 16 * 16, number // 16 * 16
        pixels = moved(letters.get(sign), 1, 0)
        for colour, places in ((outline, outlined(pixels)), (ink, pixels)):
            for x, y in places:
                if 0 <= y < 16:  # a mark over a capital goes to the edge
                    sheet.putpixel((left + x, top + y), colour)
    sheet.save(file, optimize=True, transparency=old.info['transparency'])


# --- The small capitals

SMALL = " .,!?':;-+*=<>()[]\\/_0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
MARKS = 768  # the marks get the numbers from here on, where Unicode has such ones, too


def add_to_small():
    """Gives the lines for letters.txt."""
    file = PICTURES / 'sFont_Small.png'
    old = Image.open(file)
    empty, ink = old.getpixel((254, 9)), old.getpixel((SMALL.index('E') * 5, 0))
    drawings = read_drawings('letters_small.txt')
    signs = [sign for sign in drawings if len(sign) == 1]
    marks = [name for name in drawings if len(name) > 1]
    columns = old.width // 5
    sheet = Image.new('P', (old.width, -(-(len(SMALL) + len(drawings)) // columns) * 5), empty)
    sheet.putpalette(old.getpalette())
    sheet.paste(old.crop((0, 0, old.width, 5)), (0, 0))
    sheet.paste(old.crop((0, 5, (len(SMALL) - columns) * 5, 10)), (0, 5))
    for number, name in enumerate(signs + marks, len(SMALL)):
        for x, y in drawings[name]:
            sheet.putpixel((number % columns * 5 + x, number // columns * 5 + y), ink)
    sheet.save(file, optimize=True, transparency=old.info['transparency'])

    ink = sheet.convert('RGBA').getchannel('A')
    letters = {sign: pixels_in(ink, number, 5) for number, sign in enumerate(SMALL + ''.join(signs))}
    lines = []
    for sign in LATIN:
        base, name = parts_of(sign)
        if name is None or base not in letters:
            continue
        name, x = mark_for(drawings, name, width_of(letters[base]))
        height = max(y for _, y in drawings[name]) + 1
        y = {'cedilla': 5, 'ogonek': 5, 'comma below': 6}.get(name, -1 - height)
        lines.append(f'marked {sign} {base} {MARKS + marks.index(name)} {x} {y}')
    return ['sheet sFont_Small', 'signs ' + SMALL + ''.join(signs), f'from {MARKS} {MARKS + len(marks) - 1}', *lines]


# --- Ours

CELL, COLUMNS = 20, 11
MARGIN = 3   # empty columns at both sides of a letter, for its shade
SPACE = 3    # width of the space, one more follows every letter
FINE = 8     # the shade is worked out in parts of a pixel


def shade_of(letter):
    """The letter's soft shade in the same cell: a little below it, dark near the letter and gone after two pixels."""
    large = letter.resize((CELL * FINE, CELL * FINE), Image.NEAREST)
    large = ImageChops.offset(large, 0, FINE * 3 // 4).filter(ImageFilter.GaussianBlur(FINE * 0.85))
    twice = large.point(lambda value: round(255 * (1 - (1 - value / 255) ** 2.4)))
    return twice.resize((CELL, CELL), Image.BOX)


def thin(pixels, first):
    """Leaves one pixel of each row: the first one or the last one."""
    rows = {}
    for x, y in pixels:
        rows.setdefault(y, []).append(x)
    return {(min(row) if first else max(row), y) for y, row in rows.items()}


def our_letters(letters):
    sheet = Image.new('RGBA', (COLUMNS * CELL, -(-len(SIGNS) // COLUMNS) * CELL))
    for number, sign in enumerate(SIGNS):
        pixels = letters.get(sign)
        if sign in '()':
            pixels = from_the_edge(thin(pixels, sign == '('))
        letter = Image.new('L', (CELL, CELL))
        for x, y in pixels:
            letter.putpixel((MARGIN + x, y + 2), 255)
        width = (width_of(pixels) if pixels else SPACE) + 2 * MARGIN
        inside = Image.new('L', (CELL, CELL))
        inside.paste(255, (0, 0, width, CELL))  # text measures the part that is not transparent
        cell = Image.merge('RGBA', (letter, shade_of(letter), Image.new('L', (CELL, CELL)), inside))
        cell.paste((0, 0, 0, 0), (width, 0, CELL, CELL))
        sheet.paste(cell, (number % COLUMNS * CELL, number // COLUMNS * CELL))
    sheet.save(PICTURES / 'sNovaLetters.png', optimize=True)


# --- Letters as distances

SIZE, SPREAD = 56, 7   # pixels: of the font, and how far the distances reach
EDGE = SPREAD + 3      # empty room around a letter, some reach out of their own width
FINER = 4
WIDE, HIGH, ROW = 78, 74, 8  # a cell, cells in a row
PLAIN = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 !\"'(),-./:;?&+%"
COMMA = chr(806)  # below a letter, or beside it
SERIF_MARKS = ''.join(map(chr, (768, 769, 770, 771, 772, 774, 775, 776, 778, 779, 780, 807, 808))) + COMMA
SERIF = PLAIN + PUNCTUATION + 'ÆæŒœßØøĐđÐðÞþĦħŁłŊŋŦŧıĲĳĿŀ'
SANS = PLAIN + PUNCTUATION + 'ÆæŒœßØøÐðÞþıÇçàáâãäåèéêëìíîïñòóôõöùúûüýÿĄąćĘęğŁłńśŞşźż'
# The letters in `marked` are made of a capital and one of the `marks`. Behind such a mark stands the letter from which it is cut, if the font does not have it alone
Font = namedtuple('Font', 'sheet file weight features signs marks marked')


def serif_font(file):
    return Font('sNovaSerif', file, 480, None, SERIF, dict.fromkeys(SERIF_MARKS, ''), LATIN)


def sans_font():
    marks = {unicodedata.normalize('NFD', sign)[1]: sign for sign in 'ÀÁÂÃÄÅĞİ'}
    return Font('sNovaSans', str(HERE.parents[1] / 'build/fonts/alegreyasans/AlegreyaSans-Regular.ttf'), None, ['lnum', '-liga', '-clig', '-dlig', '-calt'], SANS, marks,
                'ÀÁÂÃÄÅÈÉÊËÌÍÎÏÑÒÓÔÕÖÙÚÛÜÝŸĆĞİŃŚŹŻ')


def distances(inside, width, height):
    """The square of the distance from every pixel to the next one that is inside, after Felzenszwalb and Huttenlocher."""
    far = 1e12
    field = [[0.0 if inside[y * width + x] else far for y in range(height)] for x in range(width)]
    field = [envelope(column) for column in field]
    return [envelope([field[x][y] for x in range(width)]) for y in range(height)]


def envelope(values):
    """The lower envelope of the parabolas that stand on the values."""
    count, place, starts, last = len(values), [0], [-math.inf], 0
    for q in range(1, count):
        while True:
            p = place[last]
            cross = (values[q] + q * q - values[p] - p * p) / (2 * q - 2 * p)
            if cross > starts[last]:
                break
            place.pop()
            starts.pop()
            last -= 1
        place.append(q)
        starts.append(cross)
        last += 1
    starts.append(math.inf)
    result, k = [], 0
    for q in range(count):
        while starts[k + 1] < q:
            k += 1
        result.append((q - place[k]) ** 2 + values[place[k]])
    return result


def open_font(font, size):
    opened = ImageFont.truetype(font.file, size)
    if font.weight:
        opened.set_variation_by_axes([font.weight])
    return opened


def draw_sign(image, font, opened, sign, x, line):
    """A sign with its place on the line there. A mark that is cut from a letter is what lies above that."""
    whole = font.marks.get(sign)
    ImageDraw.Draw(image).text((x, line), whole or sign, font=opened, fill=255, anchor='ls', features=font.features)
    if whole:
        image.paste(0, (0, line + opened.getbbox('H', anchor='ls')[1] - FINER, *image.size))


def letter_cell(job):
    """One cell. The sign's `left` and `top`, counted from its place on the line, lie at the inner corner of the cell's empty edge."""
    font, sign, advance, left, top = job
    large = Image.new('L', (WIDE * FINER, HIGH * FINER))
    draw_sign(large, font, open_font(font, SIZE * FINER), sign, EDGE * FINER - left, EDGE * FINER - top)
    field = distance_field(large, FINER)
    return sign, field.resize((WIDE, HIGH), Image.BOX), round(advance) + 2 * EDGE


def distance_field(large, finer):
    values = large.tobytes()
    width, height = large.size
    out = distances([value >= 128 for value in values], width, height)
    into = distances([value < 128 for value in values], width, height)
    fine = Image.new('L', large.size)
    # Between two pixels lies the edge, half a pixel from the middle of both
    fine.putdata([max(0, min(255, round(255 * (0.5 + distance / finer / (2 * SPREAD))))) for distance in
                  (math.sqrt(into[y][x]) - 0.5 if values[y * width + x] >= 128 else 0.5 - math.sqrt(out[y][x]) for y in range(height) for x in range(width))])
    return fine


class Measured:
    """Where the ink of the letters lies, in quarters of a pixel from their place on the line."""

    def __init__(self, font):
        self.font, self.opened = font, open_font(font, SIZE * FINER)
        self.capital, self.small = (self.opened.getbbox(sign, anchor='ls')[1] for sign in 'Hx')

    def ink(self, sign):
        image = Image.new('L', (3 * SIZE * FINER, 3 * SIZE * FINER))
        draw_sign(image, self.font, self.opened, sign, SIZE * FINER, 2 * SIZE * FINER)
        return image.point(lambda value: 255 if value >= 128 else 0)

    def box(self, sign, first=-2 * SIZE * FINER, last=SIZE * FINER):
        """Left, top, right and bottom of what lies between two heights."""
        line = 2 * SIZE * FINER
        left, top, right, bottom = self.ink(sign).crop((0, line + first, 3 * SIZE * FINER, line + last)).getbbox()
        return left - SIZE * FINER, top + first, right - SIZE * FINER, bottom + first

    def mark(self, sign):
        """The letter below a mark, the mark, and where it lies on the letter."""
        base, mark = unicodedata.normalize('NFD', sign)
        top = self.capital if base.isupper() else self.small
        if sign in 'Ľľ':  # beside the letter
            left, high, right, _ = self.box(COMMA)
            return base, COMMA, self.box(sign, last=top + 8 * FINER)[2] - (right - left), top
        if parts_of(sign)[1] in BELOW:
            mark = COMMA if parts_of(sign)[1] == 'comma below' else mark
            low = 3 * FINER  # there is nothing left of the letter
            here, alone, whole = self.box(sign, first=low), self.box(mark, first=low), self.box(mark)
            return base, mark, whole[0] + here[0] - alone[0], whole[1] + here[3] - alone[3]
        left, high, _, _ = self.box(sign, last=top - FINER)
        return 'ı' if base == 'i' else base, mark, left, high

    def is_right(self, sign, base, mark, left, top):
        """Whether both pictures together are the letter that the font has."""
        alone = self.box(mark)
        both = ImageChops.lighter(self.ink(base), ImageChops.offset(self.ink(mark), left - alone[0], top - alone[1]))
        wrong = ImageChops.difference(both, self.ink(sign)).filter(ImageFilter.MinFilter(5))  # a pixel on an edge does not count
        return not wrong.getbbox()


def distance_sheet(font):
    """Gives the lines for letters.txt."""
    large = open_font(font, SIZE * 16)
    length = lambda text: large.getlength(text, features=font.features) / 16
    measured = Measured(font)
    jobs = [(font, sign, length(sign), 0, measured.capital) for sign in font.signs]
    for mark in font.marks:
        left, top, right, _ = measured.box(mark)
        jobs.append((font, mark, (right - left) / FINER, left, top))
    sheet = Image.new('RGBA', (ROW * WIDE, -(-len(jobs) // ROW) * HIGH))
    with Pool(3) as pool:
        for number, (sign, cell, width) in enumerate(pool.map(letter_cell, jobs)):
            if width > WIDE:
                sys.exit(f'{sign} does not fit into its cell')
            inside = Image.new('L', cell.size)
            inside.paste(255, (0, 0, width, HIGH))
            cell.paste(0, (width, 0, WIDE, HIGH))
            sheet.paste(Image.merge('RGBA', (cell, cell, cell, inside)), (number % ROW * WIDE, number // ROW * HIGH))
    sheet.save(PICTURES / f'{font.sheet}.png', optimize=True)
    letters = [letter for letter in PLAIN if letter.isalnum()]
    pairs = {a + b: round(length(a + b) - length(a) - length(b)) for a in letters for b in letters}
    print(font.sheet, ''.join(f'{pair}{-amount:02}' for pair, amount in sorted(pairs.items()) if amount <= -2))

    lines = []
    for sign in font.marked:
        if sign in font.signs or parts_of(sign)[1] is None:
            continue
        base, mark, left, top = measured.mark(sign)
        if not measured.is_right(sign, base, mark, left, top):
            print(f'{sign} is not {base} with its mark', file=sys.stderr)
        lines.append(f'marked {sign} {base} {ord(mark)} {round(left / FINER)} {round((top - measured.capital) / FINER)}')
    return [f'sheet {font.sheet}', 'signs ' + font.signs, 'codes ' + ' '.join(str(ord(mark)) for mark in font.marks), *lines]


# --- What fits

# And what is added to each
SHEETS = {'sFont_Blue': (16, 16, 0), 'sFont_Small': (5, 5, 1), 'sNovaLetters': (CELL, CELL, -5), 'sNovaSerif': (WIDE, HIGH, -20), 'sNovaSans': (WIDE, HIGH, -20)}


def write_widths():
    """How far each letter moves the pen, as the program works it out (engine/draw/text.cpp): the part of its picture that is not transparent."""
    lines = ['# How many pixels wide each letter is, by its font. engine/tools/letters.py makes this file, measure.py reads it']
    signs, sheet = {}, ''
    for line in (PICTURES / 'letters.txt').read_text(encoding='utf-8').splitlines():
        kind, _, rest = line.partition(' ')
        if kind == 'sheet':
            sheet = rest.split()[0]
            signs[sheet] = [], {}
        elif kind == 'signs':
            signs[sheet][0].extend(rest)
        elif kind == 'codes':
            signs[sheet][0].extend(chr(int(code)) for code in rest.split())
        elif kind == 'from':
            signs[sheet][0].extend(map(chr, range(int(rest.split()[0]), int(rest.split()[1]) + 1)))
        elif kind == 'marked':
            signs[sheet][1][rest[0]] = rest[2]
    sheets = {'sFont_Blue': 'sFont_Blue', 'sFont_Small': 'sFont_Small', 'sNovaLetters': 'sFont_Blue', 'sNovaSerif': 'sNovaSerif', 'sNovaSans': 'sNovaSans'}
    for name, (wide, high, more) in SHEETS.items():
        ink = Image.open(PICTURES / f'{name}.png').convert('RGBA').getchannel('A')
        widths = {}
        for number, sign in enumerate(signs[sheets[name]][0]):
            left, top = number % (ink.width // wide) * wide, number // (ink.width // wide) * high
            box = ink.crop((left, top, left + wide, top + high)).getbbox() or (0, 0, 1, 1)
            widths.setdefault(sign, box[2] - box[0] + more)
        widths.update({sign: widths[base] for sign, base in signs[sheets[name]][1].items()})
        lines.append(f'font {name}')
        for width in sorted(set(widths.values())):
            shown = ''.join(sign for sign in widths if widths[sign] == width and unicodedata.combining(sign) == 0 and sign.isprintable())
            lines += [f'{width} {shown}'] if shown else []
    (HERE / 'letter_widths.txt').write_text('\n'.join(lines) + '\n', encoding='utf-8')


def all_but_sans(serif_file):
    """Gives their lines for letters.txt."""
    letters = Letters(is_ink(Image.open(PICTURES / 'sFont_Grey.png'), (255, 255, 255, 255)))
    for name in ('sFont_Blue', 'sFont_Green', 'sFont_Grey', 'sFont_Black'):
        add_to_sheet(name, letters)
    our_letters(letters)
    return ['# Which signs the pictures of the letters show, in their order. engine/tools/letters.py makes this file and the pictures',
            'sheet sFont_Blue sFont_Green sFont_Grey sFont_Black sNovaLetters', f'from {ord(FIRST[0])} {ord(FIRST[-1])}', 'signs ' + SIGNS[len(FIRST):],
            *add_to_small(), *distance_sheet(serif_font(serif_file))]


def hebrew_rows(signs):
    import letters_he
    pixels = read_drawings('letters_he.txt')
    rows = {}
    for c in sorted(signs):
        if c not in pixels or c not in letters_he.STROKES:
            raise ValueError(f'No Hebrew drawing for {c}. See engine/docs/TEXT.md.')
        tile = Image.new('L', (CELL, CELL))
        for x, y in pixels[c]:
            tile.putpixel((x + MARGIN, y + 2), 255)
        row = tile.tobytes() + shade_of(tile).tobytes()
        for heading in (True, False):
            field = distance_field(letters_he.ink(c, heading), 2).resize((40, 40), Image.Resampling.LANCZOS)
            row += field.point(lambda n: round(n / 8) * 8).tobytes()
        rows[c] = row
    return rows


def make_rows(code, signs):
    """The game's ink and shade, then two small distance fields. Keep the outlines outside the pack."""
    import letter_pages
    if code == 'he':
        return hebrew_rows(signs)
    global SIZE, FINER
    folder = HERE.parents[1] / 'build/fonts'
    faces = {'ja': ('fusion12/fusion-pixel-12px-monospaced-ja.ttf', 'zenantique/ZenAntique-Regular.ttf', 'zenkakugothicnew/ZenKakuGothicNew-Medium.ttf')}
    for language, variant, region in [('ko', 'ko', 'kr'), ('zh-Hans', 'zh_hans', 'sc'), ('zh-Hant', 'zh_tw', 'tc')]:
        faces[language] = (f'fusion12/fusion-pixel-12px-monospaced-{variant}.ttf', f'notoserif{region}/NotoSerifCJK{region}-SemiBold.otf',
                           f'notosans{region}/NotoSansCJK{region}-Medium.otf')
    faces['ru'] = ('fusion12/fusion-pixel-12px-monospaced-latin.ttf', 'ptserif/PT_Serif-Web-Bold.ttf', 'alegreyasans/AlegreyaSans-Medium.ttf')
    body, title, screen = [folder / file for file in faces[code]]
    if not all(path.exists() for path in (body, title, screen)):
        raise ValueError(f'New letters for {code} need the fonts in build/fonts. See engine/docs/TEXT.md. Missing signs: {"".join(sorted(signs))}')
    pixel = ImageFont.truetype(str(body), 12)
    latin = Letters(is_ink(Image.open(PICTURES / 'sFont_Grey.png'), (255, 255, 255, 255)))
    # Fusion Pixel's Cyrillic capitals are only eight rows tall beside our eleven. Keep the same strokes as the Latin letters.
    russian = read_drawings('letters_ru.txt')
    for c, base in zip('АВЕКМНОРСТХЁаеорсухё', 'ABEKMHOPCTXËaeopcyxë'):
        russian[c] = latin.get(base)
    fonts = [Font(path.stem, str(path), None, None, '', {}, '') for path in (title, screen)]
    old = SIZE, FINER
    SIZE, FINER = 50, 2
    rows = {}
    try:
        opened = [pixel, *(open_font(f, SIZE) for f in fonts)]
        for c in sorted(signs):
            if c == '　':
                rows[c] = bytes(letter_pages.ROW)
                continue
            for face in opened:
                if not face.getmask(c).getbbox() or bytes(face.getmask(c)) == bytes(face.getmask(chr(0xffff))):
                    raise ValueError(f'{face.getname()} has no {c}')
            tile = Image.new('L', (CELL, CELL))
            if c in russian:
                for x, y in russian[c]:
                    tile.putpixel((x + MARGIN, y + 2), 255)
            elif c in '！？':
                points = latin.get(unicodedata.normalize('NFKC', c))
                left = MARGIN + (12 - width_of(points)) // 2
                for x, y in points:
                    tile.putpixel((x + left, y + 2), 255)
            else:
                ImageDraw.Draw(tile).text((MARGIN, 13), c, anchor='ls', font=pixel, fill=255)
                tile = tile.point(lambda n: 255 if n >= 128 else 0)
            row = tile.tobytes() + shade_of(tile).tobytes()
            for font in fonts:
                _, field, _ = letter_cell((font, c, SIZE, 0, -43 * FINER))
                field = field.crop((0, 0, 70, 74)).resize((40, 40), Image.Resampling.LANCZOS)
                row += field.point(lambda n: round(n / 8) * 8).tobytes()
            rows[c] = row
    finally:
        SIZE, FINER = old
    return rows


def update_pages(path):
    import letter_pages
    import po
    code = path.stem
    wanted = letter_pages.signs(po.read(path)) | set(letter_pages.NAMES[code])
    if code == 'ru':
        wanted.update(chr(n) for n in range(0x410, 0x450))
        wanted.update('Ёё')
    source = PICTURES / f'letters_{code}.png'
    old = letter_pages.drawings(code) if source.exists() else {}
    letter_pages.save(code, {**old, **make_rows(code, wanted - old.keys())})


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == '--pages':
        for path in sys.argv[2:]:
            update_pages(Path(path))
        return
    if len(sys.argv) > 2 or sys.argv[1:] in (['-h'], ['--help']):
        sys.exit(__doc__)
    file = PICTURES / 'letters.txt'
    lines = all_but_sans(sys.argv[1]) if sys.argv[1:] else file.read_text(encoding='utf-8').partition('\nsheet sNovaSans')[0].splitlines()
    file.write_text('\n'.join([*lines, *distance_sheet(sans_font())]) + '\n', encoding='utf-8')
    write_widths()


if __name__ == '__main__':
    main()
