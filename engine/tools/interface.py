#!/usr/bin/env python3
"""Makes the pictures of the interface in game/pictures/. game/scripts/NovaUI.gml and its shaders draw with them.

  engine/tools/interface.py SERIF_FONT

sNovaLetters  The game's own letters (sFont_Grey.png) without their outline: red is the letter, green its soft shade. The brackets are
              twice as thick there as everything else. Here they are not.
sNovaSerif    A font for headings as distances: 0.5 lies on the edge of a letter, more is inside. SERIF_FONT is the file of the
              font Cinzel. Also prints its kerning for NovaUIText.gml: two letters and how many pixels they move together.
sNovaHeart    A heart of glass: red is the distance to its edge, green the light on it, blue how much of it lies below.
"""
import math
import sys
from multiprocessing import Pool
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

PICTURES = Path(__file__).resolve().parents[2] / 'game' / 'pictures'

# --- The game's letters

LETTERS, CELL, COLUMNS = 110, 20, 11  # from the space on, pixels of a cell
MARGIN = 3   # empty columns at both sides of a letter, for its shade
SPACE = 3    # width of the space, one more follows every letter
FINE = 8     # the shade is worked out in parts of a pixel


def shade_of(letter):
    """The letter's soft shade in the same cell: a little below it, dark near the letter and gone after two pixels."""
    large = letter.resize((CELL * FINE, CELL * FINE), Image.NEAREST)
    large = ImageChops.offset(large, 0, FINE * 3 // 4).filter(ImageFilter.GaussianBlur(FINE * 0.85))
    twice = large.point(lambda value: round(255 * (1 - (1 - value / 255) ** 2.4)))
    return twice.resize((CELL, CELL), Image.BOX)


def thin(letter, first):
    """Leaves one pixel of each row: the first one or the last one."""
    for y in range(letter.height):
        row = [x for x in range(letter.width) if letter.getpixel((x, y))]
        for x in row[1:] if first else row[:-1]:
            letter.putpixel((x, y), 0)


def letters():
    font = Image.open(PICTURES / 'sFont_Grey.png').convert('RGBA')
    red, _, _, alpha = font.split()
    white = ImageChops.multiply(red.point(lambda value: 255 if value > 150 else 0), alpha)
    sheet = Image.new('RGBA', (COLUMNS * CELL, LETTERS // COLUMNS * CELL))
    for number in range(LETTERS):
        x, y = number % 16 * 16, number // 16 * 16
        found = white.crop((x, y, x + 16, y + 16))
        if chr(32 + number) in '()':
            thin(found, chr(32 + number) == '(')
        box = found.getbbox()
        letter = Image.new('L', (CELL, CELL))
        if box:
            letter.paste(found.crop((box[0], 0, box[2], 16)), (MARGIN, 2))
        width = (box[2] - box[0] if box else SPACE) + 2 * MARGIN
        inside = Image.new('L', (CELL, CELL))
        inside.paste(255, (0, 0, width, CELL))  # text measures the part that is not transparent
        cell = Image.merge('RGBA', (letter, shade_of(letter), Image.new('L', (CELL, CELL)), inside))
        cell.paste((0, 0, 0, 0), (width, 0, CELL, CELL))
        sheet.paste(cell, (number % COLUMNS * CELL, number // COLUMNS * CELL))
    sheet.save(PICTURES / 'sNovaLetters.png', optimize=True)


# --- The serif letters

SERIF = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 !\"'(),-./:;?&+%"
SIZE, SPREAD = 56, 7   # pixels: of the font, and how far the distances reach
EDGE = SPREAD + 3      # empty room around a letter, some reach out of their own width
FINER = 4
WIDE, HIGH, ROW = 78, 74, 8  # a cell, cells in a row
WEIGHT = 480


def distances(inside, width, height):
    """The square of the distance from every pixel to the next one that is inside, after Felzenszwalb and Huttenlocher."""
    far = 1e12
    field = [[0.0 if inside[y * width + x] else far for y in range(height)] for x in range(width)]
    field = [lower(column) for column in field]
    return [lower([field[x][y] for x in range(width)]) for y in range(height)]


def lower(values):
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


def open_serif(file, size):
    font = ImageFont.truetype(file, size)
    font.set_variation_by_axes([WEIGHT])
    return font


def serif_letter(job):
    file, letter, advance = job
    large = Image.new('L', (WIDE * FINER, HIGH * FINER))
    font = open_serif(file, SIZE * FINER)
    top = font.getbbox('H')[1]
    ImageDraw.Draw(large).text((EDGE * FINER, EDGE * FINER - top), letter, font=font, fill=255)
    values = large.tobytes()
    width, height = large.size
    out = distances([value >= 128 for value in values], width, height)
    into = distances([value < 128 for value in values], width, height)
    fine = Image.new('L', large.size)
    # Between two pixels lies the edge, half a pixel from the middle of both
    fine.putdata([max(0, min(255, round(255 * (0.5 + distance / FINER / (2 * SPREAD))))) for distance in
                  (math.sqrt(into[y][x]) - 0.5 if values[y * width + x] >= 128 else 0.5 - math.sqrt(out[y][x]) for y in range(height) for x in range(width))])
    return letter, fine.resize((WIDE, HIGH), Image.BOX), round(advance) + 2 * EDGE


def serif(file):
    font = open_serif(file, SIZE * 16)
    length = lambda text: font.getlength(text) / 16
    sheet = Image.new('RGBA', (ROW * WIDE, -(-len(SERIF) // ROW) * HIGH))
    with Pool(4) as pool:
        for number, (_, cell, width) in enumerate(pool.map(serif_letter, [(file, letter, length(letter)) for letter in SERIF])):
            if width > WIDE:
                sys.exit(f'{SERIF[number]} does not fit into its cell')
            inside = Image.new('L', cell.size)
            inside.paste(255, (0, 0, width, HIGH))
            cell.paste(0, (width, 0, WIDE, HIGH))
            sheet.paste(Image.merge('RGBA', (cell, cell, cell, inside)), (number % ROW * WIDE, number // ROW * HIGH))
    sheet.save(PICTURES / 'sNovaSerif.png', optimize=True)
    letters = [letter for letter in SERIF if letter.isalnum()]
    pairs = {a + b: round(length(a + b) - length(a) - length(b)) for a in letters for b in letters}
    print(''.join(f'{pair}{-amount:02}' for pair, amount in sorted(pairs.items()) if amount <= -2))


# --- The heart

HEART = 48  # pixels


def heart():
    side = HEART * FINER
    large = Image.new('L', (side, side))
    draw = ImageDraw.Draw(large)
    unit = side / 48
    for x in (15.2, 32.8):
        draw.ellipse([unit * value for value in (x - 10.4, 5.6, x + 10.4, 26.4)], fill=255)
    # From the sides of both circles down to the tip, a little curved
    right = [(43.1 - 19.1 * t, 17.0 + 26.0 * t ** 0.86) for t in (step / 24 for step in range(25))]
    draw.polygon([(unit * x, unit * y) for x, y in [(24, 11.5), *right, *((48 - x, y) for x, y in reversed(right))]], fill=255)
    values = large.tobytes()
    into = [[math.sqrt(value) for value in row] for row in distances([value < 128 for value in values], side, side)]
    out = [[math.sqrt(value) for value in row] for row in distances([value >= 128 for value in values], side, side)]
    dome = [[1 - (1 - min(1, into[y][x] / unit / 9)) ** 2 for x in range(side)] for y in range(side)]
    rows = [sum(value >= 128 for value in values[y * side:(y + 1) * side]) for y in range(side)]
    distance, light, below = [], [], []
    for y in range(side):
        under = sum(rows[y:]) / sum(rows)
        for x in range(side):
            inside = values[y * side + x] >= 128
            far = into[y][x] - 0.5 if inside else 0.5 - out[y][x]
            distance.append(round(255 * max(0, min(1, 0.5 + far / unit / 10))))
            slope_x = dome[y][min(x + 2, side - 1)] - dome[y][max(x - 2, 0)]
            slope_y = dome[min(y + 2, side - 1)][x] - dome[max(y - 2, 0)][x]
            lit = 0.42 + 1.5 * (slope_x * 0.6 + slope_y * 0.8)
            u, v = x / unit, y / unit
            spot = max(0, 1 - math.hypot((u - 14.5) + (v - 13) * 0.55, (v - 13) * 1.35 - (u - 14.5) * 0.35) / 6.2)
            back = max(0, 1 - math.hypot((u - 32) / 9, (v - 27) / 7))
            light.append(round(255 * max(0, min(1, lit + 1.1 * spot ** 0.7 + 0.28 * back))) if inside or out[y][x] < 3 * unit else 0)
            below.append(round(255 * under))
    channels = []
    for data in (distance, light, below):
        channel = Image.new('L', (side, side))
        channel.putdata(data)
        channels.append(channel.resize((HEART, HEART), Image.BOX))
    Image.merge('RGBA', (*channels, Image.new('L', (HEART, HEART), 255))).save(PICTURES / 'sNovaHeart.png', optimize=True)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    letters()
    heart()
    serif(sys.argv[1])


if __name__ == '__main__':
    main()
