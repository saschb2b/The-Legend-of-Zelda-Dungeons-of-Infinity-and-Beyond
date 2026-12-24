"""Paints the ground before the castle: an old road that has been left to the mud, short grass, and the bed of the moat."""
import math

from painting import blend, chance, colours, layers, mix, noise, smooth, tone_of
from place_masonry import MOSS, STONE

MUD = colours('504030', '605040', '705840', '847342', '907850', '987850')
GRASS = colours('285828', '2c622d', '337036', '408240')
LEAVES = colours('5e4630', '7a5a38', '886038', '996633')
WATERS = colours('131b2e', '1a2a42', '2c4266', '7191bc')

NORTH, SOUTH = 116, 420   # the rows of the place that the picture of the path shows,
WEST, WIDE = 240, 224     # and the columns
MIDDLE = 352
TURF = 112                # the side of the square after which the grass begins anew
SLAB, SLAB_HIGH = 12.5, 12.0


def way_at(y):
    """The middle of the path and half its width."""
    turn = 13 * math.sin((y - 168) / 58) * smooth(150, 230, y)
    return MIDDLE + turn, 12 + 7 * smooth(116, 170, y) + 12 * smooth(170, 400, y)


def slab_middle(i, j):
    """Every stone has a corner of its own."""
    return ((i + 0.5 + (chance(i, j, 109) - 0.5) * 0.72 + (0.5 if j % 2 else 0) - 0.25) * SLAB, (j + 0.5 + (chance(i, j, 110) - 0.5) * 0.55) * SLAB_HIGH)


def nearest_slab(x, y):
    """The number of the stone under a point, how far it is from its edge, and which way that lies."""
    column, row = math.floor(x / SLAB), math.floor(y / SLAB_HIGH)
    found = []
    for j in range(row - 1, row + 2):
        for i in range(column - 1, column + 2):
            at_x, at_y = slab_middle(i, j)
            found.append((math.hypot(x - at_x, (y - at_y) * SLAB / SLAB_HIGH), i, j, at_x, at_y))
    found.sort()
    (near, i, j, at_x, at_y), (far, _, _, to_x, to_y) = found[0], found[1]
    # The edge between them lies half way.
    long = max(math.hypot(to_x - at_x, to_y - at_y), 0.1)
    return (i, j), (far - near) * 0.62, ((to_x - at_x) / long, (to_y - at_y) / long)


def earth_at(x, y, deep, aside, half):
    """Its tone, and how much grass has come back."""
    tone = 0.8 + 3.0 * smooth(0.32, 0.68, layers(x / 24, y / 30, 103, 3))
    tone += 1.5 * (layers(x / 4, y / 2.8, 104, 4) - 0.5) + 0.4 * (noise(x * 1.4, y * 1.6, 108) - 0.5)
    # Carts have gone here. Their ruts come and go.
    rut = abs(aside) - half * 0.44
    much = smooth(0.30, 0.62, noise(3 if aside < 0 else 7, y / 17, 105))
    rut += 0.9 * (noise(x / 5, y / 7, 106) - 0.5)
    tone += much * (-1.7 * smooth(2.4, 0.5, abs(rut)) + 0.9 * math.exp(-((rut - 2.9) / 0.8) ** 2) + 0.4 * math.exp(-((rut + 2.9) / 0.8) ** 2))
    tone -= 1.4 * smooth(2.4, 0, deep)
    grown = smooth(0.58, 0.72, layers(x / 6, y / 9, 107, 3) - 0.10 * (1 - smooth(150, 230, y))) * smooth(half * 0.30, half * 0.18, abs(aside))
    return tone, grown


class Meadow:
    """Short blades on a green ground. Each is a stroke that gets lighter towards its tip."""

    def __init__(self, columns, rows, fine, around=False):
        self.columns, self.rows, self.fine, self.around = columns, rows, fine, around
        self.light = [[0.0] * columns for _ in range(rows)]

    def blade(self, x, y, high, lean, bright):
        fine = self.fine
        steps = max(int(high * fine * 1.5), 2)
        for i in range(steps):
            part = i / (steps - 1)
            at_x, at_y, wide = x + lean * part * part * high, y - high * part, 0.42 * (1 - 0.75 * part)
            for column in range(int((at_x - wide) * fine), int((at_x + wide) * fine) + 1):
                there = min(max((wide - abs((column + 0.5) / fine - at_x)) * fine + 0.5, 0), 1)
                row = int(at_y * fine)
                if there <= 0 or not self.around and not (0 <= row < self.rows and 0 <= column < self.columns):
                    continue
                line = self.light[row % self.rows]
                line[column % self.columns] = mix(line[column % self.columns], bright * (part - 0.45), there)

    def sow(self, count, salt, allowed=lambda x, y: True):
        """From the back to the front"""
        wide, high = self.columns / self.fine, self.rows / self.fine
        for i in range(count):
            x, y = chance(i, 1, salt) * wide, (i + chance(i, 2, salt)) / count * high
            if allowed(x, y):
                self.blade(x, y, 1.6 + 2.0 * chance(i, 3, salt), 0.9 * (chance(i, 4, salt) - 0.5), 0.5 + 0.7 * chance(i, 5, salt))


def grass_tone(x, y, light, around):
    broad = 0.6 * noise(x / 28, y / 28, 124, around // 28, around // 28) + 0.4 * noise(x / 14, y / 14, 125, around // 14, around // 14)
    return 0.55 + 1.1 * (broad - 0.35) + 0.25 * (noise(x / 1.0, y / 1.0, 126, around, around) - 0.5) + 1.7 * light


def scatter(count, salt):
    """Places on the picture of the path: numbers from 0 to 1 for what lies there, too."""
    for i in range(count):
        yield i, WEST + chance(i, 1, salt) * WIDE, NORTH + chance(i, 2, salt) * (SOUTH - NORTH), lambda which, i=i: chance(i, which, salt)


def paint_path(part):
    """Paved near the bridge, and further away only some of its stones are left."""
    fine, columns, rows = part.sheet.fine, part.columns, part.rows

    def inside_of(x, y):
        middle, half = way_at(y)
        rough = (noise(x / 9, y / 9, 101) - 0.5) * 9 + (noise(x / 3.5, y / 3.5, 102) - 0.5) * 4 + (noise(x / 1.1, y / 1.1, 100) - 0.5) * 1.2
        return half - abs(x - middle) + rough * smooth(118, 140, y), x - middle + 5 * (noise(1, y / 31, 104) - 0.5), half
    meadow = Meadow(columns, rows, fine)
    meadow.sow(25000, 131, lambda x, y: inside_of(WEST + x, NORTH + y - 1)[0] < 0.5)
    seen = [[None] * columns for _ in range(rows)]
    lies = [[0.0] * columns for _ in range(rows)]  # how much bare earth is there, for the pebbles
    for row in range(rows):
        for column in range(columns):
            x, y = WEST + part.at(column), NORTH + part.at(row)
            deep, aside, half = inside_of(x, y)
            green = tone_of(GRASS, grass_tone(part.at(column) % TURF, part.at(row) % TURF, meadow.light[row][column], TURF))
            if deep <= -0.7:
                # Turf stands over the road a little, so its edge is dark.
                seen[row][column] = blend(green, GRASS[0], 0.5 * smooth(-2.5, -0.7, deep))
                continue
            tone, grown = earth_at(x, y, deep, aside, half)
            pixel = tone_of(MUD, tone)
            bent_x, bent_y = x + 1.5 * (noise(x / 4, y / 4, 113) - 0.5) + 0.5 * (noise(x, y, 114) - 0.5), y + 1.5 * (noise(x / 4, y / 4, 115) - 0.5) + 0.5 * (noise(x, y, 116) - 0.5)
            (i, j), edge, way = nearest_slab(bent_x, bent_y)
            left = 1.08 - 1.02 * smooth(136, 262, (j + 0.5) * SLAB_HIGH) - 0.25 * smooth(0.3, 1, abs(aside) / half)
            slab = 0
            if chance(i, j, 117) < left:
                # Some have sunk in, and mud lies on them.
                sunk = 0.9 + 1.6 * chance(i, j, 118) * smooth(130, 200, y) + 1.6 * (layers(x / 4, y / 4, 119, 3) - 0.5)
                slab = smooth(sunk, sunk + 0.55, edge) * smooth(1.2, 2.6, deep)
                if slab > 0:
                    grey = (3.15 if chance(i, j, 111) > 0.42 else 2.5) + 0.4 * (chance(i, j, 112) - 0.5)
                    grey += 1.1 * (layers(x / 5 + i * 3, y / 4, 120, 4) - 0.5) + 0.3 * (noise(x * 1.5, y * 1.5, 121) - 0.5) - 0.6 * smooth(0.74, 0.86, noise(x / 1.1, y, 122))
                    grey += (1 - smooth(sunk + 0.4, sunk + 1.9, edge)) * (0.25 - 0.85 * way[1] - 0.45 * way[0])
                    stone = tone_of(STONE, grey)
                    moss = smooth(0.58, 0.68, layers(x / 5, y / 4, 123, 4) + 0.08 * (1 - smooth(1.5, 3, edge)))
                    stone = blend(stone, tone_of(MOSS, 0.6 + 2.0 * noise(x * 1.2, y * 1.3, 127)), 0.8 * moss)
                    pixel = blend(pixel, stone, slab)
                if slab < 1:
                    # The gaps between them
                    pixel = blend(pixel, tone_of(MUD, tone - 1.3), (1 - slab) * smooth(-0.8, 0.8, edge - sunk + 0.9) * 0.6)
            pixel = blend(pixel, green, grown * (1 - 0.7 * slab))
            seen[row][column] = blend(green, pixel, smooth(-0.7, 0.3, deep))
            lies[row][column] = (1 - slab) * (1 - grown) * smooth(0.5, 2, deep)

    def lay(x, y, reach, look):
        """look(across, down) gives a colour and how much of it is there."""
        for row in range(max(int((y - NORTH - reach) * fine), 0), min(int((y - NORTH + reach) * fine) + 1, rows)):
            for column in range(max(int((x - WEST - reach) * fine), 0), min(int((x - WEST + reach) * fine) + 1, columns)):
                found = look(WEST + part.at(column) - x, NORTH + part.at(row) - y)
                if found and found[1] > 0:
                    seen[row][column] = blend(seen[row][column], found[0], found[1])
    for i, x, y, own in scatter(5200, 141):
        row, column = int((y - NORTH) * fine), int((x - WEST) * fine)
        if lies[row][column] < 0.7:
            continue
        size, flat, turn = 0.32 + 0.75 * own(3) ** 3, 0.62 + 0.3 * own(4), own(5) * 3.14
        grey, brown, sine, cosine = 1.9 + 1.3 * own(6), 0.25 + 0.35 * own(7), math.sin(turn), math.cos(turn)

        def pebble(across, down):
            u, v = across * cosine + down * sine, (down * cosine - across * sine) / flat
            far = math.hypot(u, v) / size
            shadow = math.hypot(across - 0.25 * size, down - 0.4 * size) / size
            if far < 1.15:
                tone = grey - 0.9 * (across * 0.5 + down * 0.9) / size
                return blend(tone_of(STONE, tone), tone_of(MUD, 1.2 * tone - 1), brown), smooth(1.15, 0.85, far)
            return (MUD[0], 0.5 * smooth(1.35, 0.8, shadow)) if shadow < 1.35 else None
        lay(x, y, size * 1.6 + 0.4, pebble)
    # Leaves that the wind has torn off
    for i, x, y, own in scatter(76, 116):
        turn, long = own(3) * 6.28, 1.5 + 0.9 * own(4)
        sine, cosine, colour = math.sin(turn), math.cos(turn), GRASS[2] if own(5) < 0.25 else tone_of(LEAVES, 3 * own(6))

        def leaf(across, down):
            u, v = across * cosine + down * sine, down * cosine - across * sine + 0.25 * math.sin((across * cosine + down * sine) * 1.2)
            wide = 0.42 * long * max(1 - (u / long) ** 2, 0) ** 0.8
            inside = wide - abs(v)
            if abs(u) < long and inside > -0.15:
                return blend(blend(colour, (1, 0.9, 0.6), 0.14 if v < 0 else 0), (0.12, 0.08, 0.05), 0.35 * (1 - smooth(0.05, 0.22, abs(v)))), smooth(-0.15, 0.2, inside)
            under = 0.42 * long * max(1 - ((u - 0.2) / long) ** 2, 0) - abs(v - 0.45)
            return ((0.10, 0.08, 0.05), 0.45 * smooth(-0.2, 0.5, under)) if under > -0.2 else None
        lay(x, y, long + 0.8, leaf)
    for row in range(rows):
        for column in range(columns):
            part.put(column, row, seen[row][column])


def paint_grass(part):
    """It goes on at its other side. One pixel more all around keeps what lies beside it out."""
    fine = part.sheet.fine
    meadow = Meadow(TURF * fine, TURF * fine, fine, around=True)
    meadow.sow(4600, 132)
    for row in range(part.rows):
        for column in range(part.columns):
            x, y = (part.at(column) - 1) % TURF, (part.at(row) - 1) % TURF
            part.put(column, row, tone_of(GRASS, grass_tone(x, y, meadow.light[int(y * fine)][int(x * fine)], TURF)))


def paint_bed(part):
    """Mud and moss below the water"""
    def look(x, y):
        value = layers(x / 15, y / 10, 151, 5, 8, 6)
        tone = 0.6 + 2.2 * smooth(0.30, 0.70, value) + 0.5 * (noise(x, y, 157, 120, 60) - 0.5)
        return blend(tone_of(MOSS, tone), (0.29, 0.35, 0.29), 0.5), 1
    part.fill(look)


def paint_moat(part):
    """The water itself, for where the view draws none: dark, with a few long waves that catch the sky"""
    waves = [(120 * chance(i, 1, 110), 60 * chance(i, 2, 110), 2 + 4 * chance(i, 3, 110), 0.35 + 0.65 * chance(i, 4, 110)) for i in range(44)]

    def look(x, y):
        tone = 0.2 + 1.1 * smooth(0.35, 0.70, layers(x / 15, y / 6, 109, 3, 8, 10))
        for at_x, at_y, long, bright in waves:
            across, down = (x - at_x + 60) % 120 - 60, (y - at_y + 30) % 60 - 30
            if abs(down) < 1.6 and abs(across) < long:
                part_of = across / long
                tone += bright * 1.5 * (1 - part_of * part_of) * math.exp(-((down - 0.7 * part_of * part_of) / 0.42) ** 2)
        return tone_of(WATERS, tone), 1
    part.fill(look)


def paint_ground(sheet):
    paint_path(sheet.part('Path', 0, 0, WIDE, SOUTH - NORTH))
    paint_grass(sheet.part('Grass', 228, 0, TURF + 2, TURF + 2))
    paint_bed(sheet.part('Bed', 228, 124, 120, 60))
    sheet.go_on('Bed', 1, 1, 1)
    paint_moat(sheet.part('Moat', 228, 192, 120, 60))
    sheet.go_on('Moat', 1, 1, 1)
