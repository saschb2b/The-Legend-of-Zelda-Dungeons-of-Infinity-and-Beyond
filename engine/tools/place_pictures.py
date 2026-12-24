#!/usr/bin/env python3
"""Paints the pictures of the place that the title shows: its ground, the walls and roofs of its castle, and its sky.

  engine/tools/place_pictures.py [GAME_FOLDER]

They are our own drawings, one pixel for each of the game, in colours that the game's tiles have. What lies where is written down in
engine/view/place_parts.h, which this makes, too. Whoever wants to draw something by hand can change the pictures instead.
"""
import math
import sys
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parents[1]

# --- Numbers that look like chance -----------------------------------------------------------------------------------


def chance(x, y=0, salt=0):
    value = (x * 374761393 + y * 668265263 + salt * 1274126177) & 0xffffffff
    value = ((value ^ (value >> 13)) * 1274126177) & 0xffffffff
    return ((value ^ (value >> 16)) & 0xffffff) / 0xffffff


def smooth(low, high, at):
    part = min(max((at - low) / (high - low), 0), 1)
    return part * part * (3 - 2 * part)


def noise(x, y, salt=0, around=0):
    """Soft hills and valleys from 0 to 1, one in every unit. They begin anew after `around` units across."""
    column, row = math.floor(x), math.floor(y)
    across, down = x - column, y - row
    across, down = across * across * (3 - 2 * across), down * down * (3 - 2 * down)

    def at(i, j):
        return chance(i % around if around else i, j, salt)
    top = at(column, row) * (1 - across) + at(column + 1, row) * across
    bottom = at(column, row + 1) * (1 - across) + at(column + 1, row + 1) * across
    return top * (1 - down) + bottom * down


def layers(x, y, salt=0, count=4, around=0):
    value = much = 0
    part = 1.0
    for i in range(count):
        value += part * noise(x * 2 ** i, y * 2 ** i, salt + i, around * 2 ** i)
        much += part
        part *= 0.5
    return value / much


# --- Drawing ---------------------------------------------------------------------------------------------------------


def colour(text):
    return tuple(int(text[i:i + 2], 16) for i in (0, 2, 4)) + (255,)


STONE = [colour(c) for c in ('383028', '605840', '787058', 'a09878', 'c0b088', 'e0d0c0', 'f8f8f0')]  # from dark to light
SLATE = [colour(c) for c in ('283028', '203848', '284860', '406888', '7191bc')]
WOOD = [colour(c) for c in ('24120b', '3c241b', '6e452d', '8a5a39', '9d6942', 'be8653')]
IRON = [colour(c) for c in ('171717', '292829', '525152', '636163', '9c9a9c')]
MUD = [colour(c) for c in ('504030', '605040', '705840', '847342', '907850', '987850')]
GRASS = [colour(c) for c in ('285828', '2c622d', '337036', '408240')]
GOLD = [colour(c) for c in ('a06008', 'd0a830', 'ffd639', 'fbff86')]
FIRE = [colour(c) for c in ('d8571f', 'f8a828', 'ffd639', 'fbff86')]
BLUE = [colour(c) for c in ('202848', '2c447c', '39398c', '5068a8')]
WATERS = [colour(c) for c in ('131b2e', '1a2a42', '2c4266', '7191bc')]
MOSS = [colour(c) for c in ('344034', '396339', '586848')]
NONE = (0, 0, 0, 0)


class Sheet:
    def __init__(self, width, height):
        self.image = Image.new('RGBA', (width, height), NONE)
        self.pixels = self.image.load()
        self.parts = {}

    def part(self, name, x, y, width, height):
        assert x + width <= self.image.width and y + height <= self.image.height, name
        self.parts[name] = (x, y, width, height)
        return Part(self, x, y, width, height)

    def go_on(self, name, across, down, beside=7):
        """A picture that is repeated goes on for some pixels beyond its own part, on both sides across, down or both. What stands
        needs more of them: the view gives it round edges where nothing is beside it (view/floor_shaders.h)."""
        x, y, width, height = self.parts[name]
        for row in range(-beside * down, height + beside * down):
            for column in range(-beside * across, width + beside * across):
                if 0 <= x + column < self.image.width and 0 <= y + row < self.image.height and not (0 <= column < width and 0 <= row < height):
                    if (x < LEFT) == (x + column < LEFT):
                        self.pixels[x + column, y + row] = self.pixels[x + column % width, y + row % height]


class Part:
    def __init__(self, sheet, x, y, width, height):
        self.sheet, self.x, self.y, self.width, self.height = sheet, x, y, width, height

    def put(self, x, y, tone, around=False):
        if around:
            x %= self.width
        if 0 <= x < self.width and 0 <= y < self.height:
            self.sheet.pixels[self.x + x, self.y + y] = tone

    def get(self, x, y):
        return self.sheet.pixels[self.x + x, self.y + y]

    def box(self, x, y, width, height, tone):
        for row in range(y, y + height):
            for column in range(x, x + width):
                self.put(column, row, tone)

    def rows(self, x, y, colours, *lines):
        """A small drawing: a letter for each pixel, a blank one for nothing."""
        for row, line in enumerate(lines):
            for column, letter in enumerate(line):
                if letter not in ' .':
                    self.put(x + column, y + row, colours[letter])


# --- Stones ----------------------------------------------------------------------------------------------------------


def lay_stones(part, x, y, width, height, salt, course=6, longest=12, dark=0.0, around=False):
    """Courses of cut stones with dark joints. The upper edge of each catches the light."""
    for row in range(0, height, course):
        left = -int(chance(row, salt, 1) * longest)
        number = 0
        while left < width:
            length = longest - 4 + int(chance(row, number, salt + 2) * 5)
            if around and left + 2 * longest > width > left + length:
                length = max(width - left if width - left < longest + 2 else length, 5)
            tone = 3 if chance(row, number, salt + 3) > 0.30 + dark else 2
            for i in range(length):
                for j in range(course):
                    at_x, at_y = left + i, row + j
                    if not (0 <= at_x < width and at_y < height):
                        continue
                    here = tone
                    if j == course - 1 or i == length - 1:
                        here = 1
                    elif j == 0 and i < length - 2 and tone == 3 and chance(row, number, salt + 4) > 0.45:
                        here = 4
                    elif chance(at_x, at_y, salt + 5) > 0.94:
                        here = max(tone - 1, 1)
                    part.put(x + at_x, y + at_y, STONE[here])
            left += length
            number += 1


def weather(part, water):
    """Rain has run down from the edges, and moss grows where it is wet. `water` is the row that meets the water."""
    for x in range(part.width):
        run = noise(x / 3.1, 0, 71, 0)
        for y in range(part.height):
            tone = part.get(x, y)
            if tone[3] == 0 or tone not in STONE:
                continue
            step = STONE.index(tone)
            low = water - y
            if run > 0.72 and chance(x, y // 9, 72) > 0.35 and 1 < step < 5:
                step -= 1
            if low < 0:
                step = max(step - 2, 0)
            elif low < 3:
                step = max(step - 1, 0)
            wet = 1 - low / 16 + (noise(x / 5, y / 4, 73) - 0.5) * 1.6
            if 0 <= low < 18 and wet > 0.75:
                part.put(x, y, MOSS[0 if step < 2 else 1 if wet > 0.95 else 2])
                continue
            part.put(x, y, STONE[step])


def edge(part, y, height=4):
    """A moulding all along: light on top, a shadow below."""
    for x in range(part.width):
        part.put(x, y, STONE[5])
        for row in range(1, height - 1):
            part.put(x, y + row, STONE[4 if row == 1 else 3])
        part.put(x, y + height - 1, STONE[1])
        part.put(x, y + height, STONE[0])
        if part.get(x, y + height + 1)[3]:
            part.put(x, y + height + 1, STONE[1 if chance(x, y, 5) > 0.3 else 2])


def slit(part, x, y, height=9):
    part.box(x - 1, y - 1, 4, height + 2, STONE[2])
    part.box(x - 1, y - 2, 4, 1, STONE[4])
    part.box(x, y, 2, height, STONE[0])


def window(part, x, y, lit=True):
    """Seven wide and thirteen high, with a pointed arch and a cross."""
    frame = {'l': STONE[5], 'm': STONE[4], 'd': STONE[0], 'a': FIRE[1], 'b': FIRE[2], 'c': FIRE[3], 'o': FIRE[0], 's': STONE[2]}
    if not lit:
        frame.update(a=BLUE[0], b=BLUE[0], c=BLUE[1], o=BLUE[0])
    part.rows(x - 1, y - 1, frame,
              '...lml...',
              '..mdddm..',
              '.mdbdbdm.',
              'mdbbdbbdm',
              'mdbcdcbdm',
              'mdbcdcbdm',
              'mdddddddm',
              'mdbcdcbdm',
              'mdbcdcbdm',
              'mdabdbadm',
              'mdabdbadm',
              'mdoadaodm',
              'lllllllll',
              '.sssssss.')


# --- The castle ------------------------------------------------------------------------------------------------------

WATER = 22  # so far the walls go down below the upper floor (kLowerFloor in view/cells.h)


def paint_wall(sheet, name, x, y, width, high, salt, around=False, dark=0.0):
    part = sheet.part(name, x, y, width, high + WATER)
    lay_stones(part, 0, 0, width, high + WATER, salt, dark=dark, around=around)
    return part


LEFT = 352  # where the picture of what stands begins
CURB = 24   # from one stone of the bank to the next


def paint_castle(sheet, left):
    wall = paint_wall(sheet, 'Wall', left, 0, 96, 36, 11, around=True)
    edge(wall, 0)
    for x in (20, 68):
        slit(wall, x, 12)
    weather(wall, 36)
    sheet.go_on('Wall', 1, 0)

    great = paint_wall(sheet, 'Great', left + 106, 0, 76, 112, 21)
    edge(great, 40, 3)
    edge(great, 84, 3)
    window(great, 20, 20)
    slit(great, 52, 24)
    slit(great, 26, 56)
    window(great, 46, 58)
    slit(great, 44, 94)
    weather(great, 112)

    gate = paint_wall(sheet, 'GateTower', left + 186, 0, 56, 48, 31)
    edge(gate, 0, 3)
    edge(gate, 31, 3)
    window(gate, 24, 14)
    weather(gate, 48)

    small = paint_wall(sheet, 'Small', left + 246, 0, 62, 70, 41)
    edge(small, 34, 3)
    window(small, 26, 14)
    slit(small, 14, 48)
    weather(small, 70)

    # The ring under the battlements, on small arches
    ring = sheet.part('Ring', left, 66, 96, 14)
    for x in range(96):
        on = x % 8
        for y in range(14):
            tone = 5 if y == 0 else 4 if y == 1 else 3 if y < 6 else 2
            if y == 6:
                tone = 1
            if y > 6:
                arch = abs(on - 3.5)
                inside = arch < 2.6 and y > 7 + (1 if arch > 1.6 else 0)
                tone = 0 if inside else 3 if on == 0 else 2
                if y > 11 and not inside:
                    tone = None if y > 12 else 1
                if inside and y > 11:
                    tone = None
            if tone is not None:
                ring.put(x, y, STONE[tone])

    sheet.go_on('Ring', 1, 0)

    merlon = sheet.part('Merlon', left, 82, 12, 12)
    lay_stones(merlon, 0, 0, 12, 12, 52, course=6, longest=12)
    merlon.box(0, 0, 12, 1, STONE[5])
    merlon.box(0, 1, 12, 1, STONE[4])
    merlon.box(0, 2, 12, 1, STONE[1])
    top = sheet.part('Top', left + 200, 212, 32, 16)
    for x in range(32):
        for y in range(16):
            tone = 4 if chance(x // 2, y // 2, 61) > 0.12 else 3
            if y in (0, 15) or (x + (8 if y > 7 else 0)) % 16 == 15 or y == 7:
                tone = 2
            top.put(x, y, STONE[tone])
    sheet.go_on('Top', 1, 1)

    paint_gate(sheet, left + 186, 84)

    # The floor on top of a tower, in rings
    size = 56
    floor = sheet.part('Round', left + 106, 142, size, size)
    for x in range(size):
        for y in range(size):
            across, down = x - size / 2 + 0.5, y - size / 2 + 0.5
            far = math.hypot(across, down)
            ring = int(far / 6)
            stones = max(ring * 6, 1)
            along = (math.atan2(down, across) / math.pi * 0.5 + 0.5 + chance(ring, 0, 62)) * stones
            joint = far % 6 < 1 or (along % 1) * 2 * math.pi * far / stones < 1
            tone = 1 if joint else 4 if chance(ring, int(along) % stones, 63) > 0.35 else 3
            floor.put(x, y, STONE[tone])

    slates = sheet.part('Slates', left + 252, 212, 40, 40)
    for x in range(40):
        for y in range(40):
            row = y // 5
            along = x + (2 if row % 2 else 0)
            on, tone = along % 5, 2 if chance(along // 5 % 8, row, 81) > 0.40 else 3
            if y % 5 == 4:
                tone = 0  # the shadow under the next row
            elif on == 4:
                tone = 1
            elif y % 5 == 3 and on < 3 and tone == 3:
                tone = 4  # its lower edge catches the light
            elif chance(x, y, 82) > 0.94:
                tone -= 1
            slates.put(x, y, SLATE[tone])
    sheet.go_on('Slates', 1, 1)
    lead = sheet.part('Lead', left + 54, 126, 8, 8)  # the tips of the roofs
    lead.box(0, 0, 8, 8, IRON[3])
    lead.box(0, 0, 3, 8, IRON[4])

    # Eight stones for the bank of the moat, worn and round, with moss between them. The last rows are their fronts
    curb = sheet.part('Curb', left, 240, 8 * CURB, 16)
    for i in range(8):
        for x in range(CURB - 4):
            for y in range(16):
                corner = min(x, CURB - 5 - x) + min(y, 11 - y) if y < 12 else 9
                if corner < 1:
                    continue
                tone = 4 if y == 0 or corner == 1 and y < 6 else 3 if chance(i * 40 + x // 3, y // 2, 121) > 0.30 else 2
                if y > 9:
                    tone = 2 if y == 10 else 1
                if chance(i * 40 + x, y, 122) > 0.93:
                    tone = max(tone - 1, 1)
                put = MOSS[1 if chance(x, i, 124) > 0.5 else 0] if y > 3 and layers((i * CURB + x) / 5, y / 5, 123, 2) > 0.66 else STONE[tone]
                curb.put(i * CURB + x, y, put)

    planks = sheet.part('Planks', left, 102, 24, 48)
    for y in range(48):
        board = y // 6
        for x in range(24):
            tone = 2 if chance(board, 0, 91) > 0.4 else 3
            if y % 6 == 5:
                tone = 0
            elif y % 6 == 0:
                tone += 1
            elif chance(x // 5, y, 92) > 0.80:
                tone -= 1
            if x in (0, 23):
                tone = max(tone - 1, 0)
            planks.put(x, y, WOOD[tone])
        if y % 6 == 2:
            for x in (3, 20):
                planks.put(x, y, IRON[1])
                planks.put(x, y - 1, IRON[4])
    sheet.go_on('Planks', 0, 1)
    chain = sheet.part('Chain', left + 46, 142, 3, 72)
    for y in range(72):
        link = y % 6
        if link < 4:
            for x in ((1,) if link in (0, 3) else (0, 2)):
                chain.put(x, y, IRON[3 if x < 2 else 2])
        else:
            chain.put(1, y, IRON[1])
    beam = sheet.part('Beam', left + 28, 102, 20, 8)
    for x in range(20):
        for y in range(8):
            beam.put(x, y, WOOD[3 if y == 0 else 2 if y < 3 else 1 if y < 6 else 0])

    holder = sheet.part('Holder', left + 44, 126, 9, 15)  # of the torches on the walls
    holder.rows(0, 0, {'k': IRON[1], 'i': IRON[2], 'w': IRON[4], 'b': WOOD[1], 'l': WOOD[4], 'o': FIRE[1], 'r': FIRE[0]},
                '..oorroo.',
                '.kwiiiik.',
                '.kiiiiik.',
                '..klbbk..',
                '..klbbk..',
                '..klbbk..',
                '..klbbk..',
                '.kwwiiik.',
                '.kiiiikk.',
                '..klbbk..',
                '..klbbk..',
                '..kkbbk..',
                '...kkk...',
                '...kik...',
                '....k....')

    lantern = sheet.part('Lantern', left + 82, 126, 9, 14)
    lantern.rows(0, 0, {'k': IRON[1], 'i': IRON[3], 'w': IRON[4], 'y': FIRE[2], 'c': FIRE[3], 'o': FIRE[1], 'r': FIRE[0]},
                 '...kkk...',
                 '..k...k..',
                 '...kkk...',
                 '..kwiik..',
                 '.kwiiiik.',
                 'kkkkkkkkk',
                 '.koycyok.',
                 '.kyccyok.',
                 '.kyccyok.',
                 '.koycyok.',
                 '.krooork.',
                 'kkkkkkkkk',
                 '.kwiiiik.',
                 '..kkkkk..')


def paint_gate(sheet, x, y):
    """The front between the two towers: an arch of large stones, the raised grating, and the dark behind it."""
    wide, high = 36, 40
    gate = sheet.part('Gate', x, y, wide, high + WATER)
    lay_stones(gate, 0, 0, wide, high + WATER, 51)
    edge(gate, 0, 3)
    middle, radius, foot = wide / 2 - 0.5, 11, high
    spring = foot - 19
    for row in range(high + WATER):
        for column in range(wide):
            across = column - middle
            down = row - spring
            far = math.hypot(across, down * 0.92) if down < 0 else abs(across)
            if row >= foot:
                continue
            if far < radius:
                light = smooth(6, 24, down + 5) * (1 - abs(across) / 16)
                tone = IRON[0] if light < 0.45 else WOOD[0] if light < 0.75 else WOOD[1]
                gate.put(column, row, tone)
                # The grating hangs half way down.
                if down < 4 and (int(across + 40.5) % 4 == 0 or (row + 1) % 5 == 0):
                    gate.put(column, row, IRON[2] if int(across + 40.5) % 4 == 0 else IRON[1])
                if 4 <= down < 6 and int(across + 40.5) % 4 == 0:
                    gate.put(column, row, IRON[3])
            elif far < radius + 5:
                stone = int((math.atan2(-min(down, 0), across) / math.pi * 11) if down < 0 else 0)
                joint = down < 0 and abs(math.atan2(-down, across) / math.pi * 9 % 1 - 0.5) > 0.42
                course = down >= 0 and row % 6 == 5
                tone = 1 if joint or course else 5 if far > radius + 3.6 else 4 if (stone + row // 6) % 2 else 3
                gate.put(column, row, STONE[tone])
            elif far < radius + 6:
                gate.put(column, row, STONE[1])
    weather(gate, 40)


# --- The ground ------------------------------------------------------------------------------------------------------

NORTH, SOUTH = 116, 420   # the rows of the place that the picture of the path shows,
WEST, WIDE = 240, 224     # and the columns
MIDDLE = 352


def way_at(y):
    """The middle of the path and half its width."""
    turn = 13 * math.sin((y - 168) / 58) * smooth(150, 230, y)
    return MIDDLE + turn, 12 + 7 * smooth(116, 170, y) + 12 * smooth(170, 400, y)


def nearest_stones(x, y, wide, high, salt):
    """The number of the stone under a point, how far it is from its edge, and which way that lies. Every stone has a corner of its own."""
    column, row = math.floor(x / wide), math.floor(y / high)
    found = []
    for j in range(row - 1, row + 2):
        for i in range(column - 1, column + 2):
            at_x = (i + 0.5 + (chance(i, j, salt) - 0.5) * 0.72 + (0.5 if j % 2 else 0) - 0.25) * wide
            at_y = (j + 0.5 + (chance(i, j, salt + 1) - 0.5) * 0.55) * high
            found.append((math.hypot(x - at_x, (y - at_y) * wide / high), i, j, at_x, at_y))
    found.sort()
    first, second = found[0], found[1]
    return first[1:3], second[0] - first[0], (first[3] - x, first[4] - y)


TURF = 112  # the side of the square after which the grass begins anew


def grass_at(x, y):
    """Short blades, here more of them and there less, the same at both ends of the square."""
    def soft(size, salt):
        count = TURF // size
        column, row = math.floor(x / size), math.floor(y / size)
        across, down = x / size - column, y / size - row
        across, down = across * across * (3 - 2 * across), down * down * (3 - 2 * down)

        def at(i, j):
            return chance(i % count, j % count, salt)
        return ((at(column, row) * (1 - across) + at(column + 1, row) * across) * (1 - down) +
                (at(column, row + 1) * (1 - across) + at(column + 1, row + 1) * across) * down)
    thick = 0.60 * soft(28, 124) + 0.40 * soft(14, 125)
    # A blade stands on a pixel further down, one to three above it are its own
    for up in range(4):
        foot = chance(x % TURF, (y + up) % TURF, 123)
        if foot < 0.07 + 0.20 * thick:
            high = 1 + int(foot * 9973) % 3
            if up <= high:
                return GRASS[3] if up == high and foot < 0.05 + 0.08 * thick else GRASS[2]
    return GRASS[1] if thick > 0.50 else GRASS[0]


def paint_ground(sheet):
    """An old road that has been left to the mud: paved near the bridge, and further away only some of its stones are left."""
    path = sheet.part('Path', 0, 0, WIDE, SOUTH - NORTH)
    inside = {}
    for row in range(SOUTH - NORTH):
        for column in range(WIDE):
            x, y = WEST + column, NORTH + row
            middle, half = way_at(y)
            rough = (noise(x / 9, y / 9, 101) - 0.5) * 9 + (noise(x / 3.5, y / 3.5, 102) - 0.5) * 4
            inside[column, row] = half - abs(x - middle) + rough * smooth(118, 140, y)
    for (column, row), deep in inside.items():
        x, y = WEST + column, NORTH + row
        if deep <= 0:
            path.put(column, row, GRASS[0] if deep > -1.2 else grass_at(x % TURF, row % TURF))
            continue
        middle, half = way_at(y)
        broad = layers(x / 24, y / 30, 103, 3)
        tone = 1 if broad < 0.38 else 2 if broad < 0.53 else 3 if broad < 0.66 else 4
        # Carts have gone here. Their ruts come and go.
        aside = x - middle + 5 * (noise(1, y / 31, 104) - 0.5)
        rut, much = abs(abs(aside) - half * 0.44), smooth(0.30, 0.62, noise(3 if aside < 0 else 7, y / 17, 105))
        if rut < 2.3 * much:
            tone = max(tone - (2 if rut < 1.1 * much else 1), 0)
        elif 2.6 < rut < 3.8 and much > 0.5 and abs(aside) > half * 0.44:
            tone = min(tone + 1, 5)
        if deep < 2:
            tone = min(tone, 1)
        if chance(x, y, 106) > 0.972:
            tone = max(tone - 1, 0)
        pixel = MUD[tone]
        # Between the ruts some grass has come back.
        if abs(aside) < half * 0.26 and layers(x / 6, y / 9, 107, 2) > 0.62 + 0.10 * (1 - smooth(150, 230, y)):
            pixel = GRASS[1 if chance(x, y, 108) > 0.35 else 0]
        number, edge, way = nearest_stones(x, y, 12.5, 12, 109)
        left = 1.08 - 1.02 * smooth(136, 262, NORTH + (number[1] + 0.5) * 12 - NORTH) - 0.25 * smooth(0.3, 1, abs(aside) / half)
        if deep > 2.2 and chance(*number, 110) < left and edge > 1.7:
            tone = 3 if chance(*number, 111) > 0.42 else 2
            if edge < 3.4:
                # Rounded: the side towards the light is brighter.
                tone += 1 if way[0] * 0.8 + way[1] > 0.8 else -1
            elif chance(x, y, 112) > 0.90:
                tone -= 1
            elif layers(x / 5, y / 4, 113, 2) > 0.70:
                tone = -1  # moss
            pixel = MOSS[2] if tone < 0 else STONE[tone]
        path.put(column, row, pixel)
    # Leaves that the wind has torn off
    for number in range(70):
        column, row = int(chance(number, 4, 116) * WIDE), int(chance(number, 5, 116) * (SOUTH - NORTH))
        tone = [colour('886038'), colour('996633'), GRASS[1]][number % 3]
        path.put(column, row, tone)
        path.put(column + 1, row, tone)
        if number % 2:
            path.put(column + 1, row + 1, tone)

    # It goes on at its other side. One pixel more all around keeps what lies beside it out.
    grass = sheet.part('Grass', 228, 0, TURF + 2, TURF + 2)
    for column in range(TURF + 2):
        for row in range(TURF + 2):
            grass.put(column, row, grass_at((column - 1) % TURF, (row - 1) % TURF))
    bed = sheet.part('Bed', 228, 124, 120, 60)
    for x in range(120):
        for y in range(60):
            value = layers(x / 15, y / 9, 107, 3, 8)
            bed.put(x, y, MOSS[0] if value < 0.5 else colour('4a5a4a'))
    sheet.go_on('Bed', 1, 1, 1)
    # The water itself, for where the view draws none: dark, with a few long waves that catch the sky
    moat = sheet.part('Moat', 228, 192, 120, 60)
    for x in range(120):
        for y in range(60):
            value = layers(x / 15, y / 6, 109, 3, 8)
            moat.put(x, y, WATERS[0] if value < 0.52 else WATERS[1])
    for i in range(26):
        x, y, length = int(120 * chance(i, 1, 110)), int(60 * chance(i, 2, 110)), 3 + int(6 * chance(i, 3, 110))
        for k in range(length):
            moat.put((x + k) % 120, (y + (1 if k in (0, length - 1) else 0)) % 60, WATERS[3] if 1 < k < length - 2 and i % 3 == 0 else WATERS[2])
    sheet.go_on('Moat', 1, 1, 1)


# --- The sky ---------------------------------------------------------------------------------------------------------
# Red is how much light the moon throws on a pixel, green how bright it is by itself, alpha how much of it is there. The first two are
# multiplied with that already.


STEPS = [0, 0.10, 0.24, 0.44, 0.70, 1.0]  # of the moon's light


def step_of(light):
    return min(STEPS, key=lambda step: abs(step - light))


def paint_clouds(sheet, name, y, width, height, salt, banks):
    """Banks of clouds made of round puffs, with smaller ones on their upper edges. The moon stands on the left above them. For each bank its
    middle, its lower edge, half its width, how high it is and how large its puffs are."""
    part = sheet.part(name, 0, y, width, height)
    puffs = []
    for number, (middle, foot, half, high, size) in enumerate(banks):
        count = int(half / size * 5)
        for i in range(count):
            def own(which):
                return chance(number * 97 + i, which, salt)
            along = (own(1) + own(2) - 1)
            top = high * (1 - abs(along) ** 1.6) * (0.35 + 0.65 * noise((middle + along * half) / 26, number, salt + 3))
            x, low = middle + along * half, foot - size * 0.35 - own(3) * max(top - size, 0)
            radius = size * (0.55 + 0.6 * own(4)) * (1 - 0.45 * abs(along))
            puffs.append((x, low, radius, own(5) * 0.6, foot))
            for k in range(4):
                turn, small = math.pi * (0.05 + 0.90 * chance(i * 7 + k, number, salt + 6)), radius * (0.30 + 0.34 * chance(i * 7 + k, number, salt + 7))
                puffs.append((x - math.cos(turn) * radius * 0.80, low - math.sin(turn) * radius * 0.80, small, 0.2 + 0.5 * chance(k, i, salt + 8), foot))
    # Where puffs meet they melt into each other.
    found = {}
    for x, low, radius, nearer, foot in puffs:
        for row in range(max(int(low - radius), 0), min(int(low + radius) + 1, height)):
            for column in range(int(x - radius), int(x + radius) + 1):
                across, down = (column + 0.5 - x) / radius, (row + 0.5 - low) / radius
                far = across * across + down * down
                if far >= 1 or row > foot + 3 * (noise(column / 9, 1, salt + 9) - 0.5):
                    continue
                out = math.sqrt(1 - far)
                weight = math.exp((out * radius + nearer * 5) / 2.6)
                sums = found.setdefault((column % width, row), [0, 0, 0, 0, foot])
                sums[0] += weight
                sums[1] += weight * across
                sums[2] += weight * down
                sums[3] += weight * out
                sums[4] = max(sums[4], foot)
    for (column, row), (weight, across, down, out, foot) in found.items():
        across, down, out = across / weight, down / weight, out / weight
        rough = (layers(column / 7, row / 5, salt + 11, 2, 0) - 0.5) * 0.34
        light = max(-0.50 * across - 0.80 * down + 0.10 * out - 0.12 + rough, 0) * 1.25
        # What lies deeper in the bank gets less of it.
        above = sum(1 for step in (4, 9, 15, 22) if (int(column - step * 0.5) % width, row - step) in found) / 4
        light *= 1 - 0.80 * above
        edge = ((column - 1) % width, row) not in found or (column, row - 1) not in found
        if edge:
            light = max(light, 0.44)
        low = foot - row
        own = 0.46 + 0.30 * smooth(0, 60, low) + 0.12 * (0.5 - down) + rough * 0.4
        there = 0.80 if edge else 1.0
        # The lower edge fades away.
        if low < 9:
            there *= [0.2, 0.35, 0.5, 0.62, 0.72, 0.8, 0.87, 0.93, 0.97][max(int(low), 0)]
        light, own = step_of(light), round(own * 12) / 12
        part.put(column, row, (int(light * there * 255), int(own * there * 255), 0, int(there * 255)))


def paint_mountains(sheet, name, y, width, height, salt):
    """Peaks one behind the other. Their western faces lie in the light of the moon."""
    part = sheet.part(name, 0, y, width, height)
    peaks = []
    for i in range(15):
        high = height * (0.45 + 0.52 * chance(i, 1, salt))
        peaks.append((i * width / 15 + chance(i, 2, salt) * 26, high, 1.05 + 0.5 * chance(i, 3, salt), i))
    peaks.sort(key=lambda peak: -peak[1])
    for number, (middle, high, broad, own) in enumerate(peaks):
        behind = 1 - number / len(peaks)  # the higher ones are further away
        for row in range(int(height - high), height):
            deep = row - (height - high)
            ridge = middle + 7 * (noise(deep / 9, own, salt + 4) - 0.5) + 3 * (noise(deep / 3, own, salt + 5) - 0.5)
            left = ridge - deep * broad * (0.9 + 0.25 * noise(deep / 7, own, salt + 6)) - 1
            right = ridge + deep * broad * (0.9 + 0.25 * noise(deep / 7, own, salt + 7)) + 1
            for column in range(int(left), int(right) + 1):
                west = column < ridge
                along = (ridge - column) / max(deep, 1) if west else (column - ridge) / max(deep, 1)
                gully = noise(along * 7 + own * 3, deep / 26, salt + 8)
                light = (0.58 if gully > 0.42 else 0.24) if west else (0.10 if gully > 0.66 else 0)
                if west and column - left < 1.5:
                    light = 0.70
                light *= 1 - 0.75 * smooth(height * 0.30, height * 0.9, row)
                brightness = 0.34 + 0.30 * behind + 0.36 * smooth(height * 0.35, height, row)
                part.put(column, row, (int(step_of(light) * 255), int(round(brightness * 12) / 12 * 255), 0, 255), around=True)


def paint_woods(sheet, name, y, width, height, salt):
    """The edge of a forest far away: firs of all sizes, whose western sides catch some light."""
    part = sheet.part(name, 0, y, width, height)
    for line in range(3):
        for i in range(150 - 25 * line):
            def own(which):
                return chance(i, line * 10 + which, salt)
            middle = int((i + own(1)) * width / (150 - 25 * line))
            hill = height * (0.30 + 0.20 * noise(middle / 64, line, salt + 5, 8)) - line * 9
            tall = 11 + int(13 * own(2)) - line
            top = int(height - hill - tall)
            for row in range(top, height):
                deep = row - top
                step = deep % 5
                half = 0 if deep < 2 else min(deep * 0.30 + step * 0.36 - 0.4, 5.5 + own(3) * 2)
                for column in range(int(math.ceil(middle - half)), int(math.floor(middle + half)) + 1):
                    aside = (column - middle) / max(half, 1)
                    light = 0.44 if deep < 2 else 0.24 if aside < -0.35 and step in (3, 4) and deep < tall else 0.10 if aside < 0.1 and step == 4 and deep < tall else 0
                    brightness = 0.26 + 0.12 * (2 - line) + 0.40 * smooth(height * 0.45, height, row) - (0.08 if step == 0 and deep < tall else 0)
                    part.put(column, row, (int(step_of(light) * 255), int(round(brightness * 12) / 12 * 255), 0, 255), around=True)


def paint_moon(sheet, x, y, size):
    part = sheet.part('Moon', x, y, size, size)
    half = size / 2
    seas = [(-7, -6, 7), (4, -10, 5), (9, 2, 6), (-3, 6, 8), (-12, 4, 4), (6, 12, 4)]
    for row in range(size):
        for column in range(size):
            across, down = column - half + 0.5, row - half + 0.5
            far = math.hypot(across, down)
            if far > half - 1:
                continue
            tone = 1.0
            for sea_x, sea_y, wide in seas:
                if math.hypot(across - sea_x, (down - sea_y) * 1.2) < wide * (0.8 + 0.4 * noise(column / 4, row / 4, 111)):
                    tone = 0.80
            if chance(column // 2, row // 2, 112) > 0.93:
                tone -= 0.08
            if far > half - 3:
                tone -= 0.10
            part.put(column, row, (int(255 * tone), int(250 * tone), int(226 * tone), 255))


def write_parts(path, sheets):
    lines = ['// Where the pictures of the title\'s place have what (made by tools/place_pictures.py).', '#pragma once', '',
             '#include "draw/graphics.h"', '', 'namespace beyond::place_parts {', '']
    for name, sheet in sheets:
        lines.append(f'constexpr int k{name}Width = {sheet.image.width}, k{name}Height = {sheet.image.height};')
        for part, (x, y, width, height) in sheet.parts.items():
            lines.append(f'constexpr Area k{part}{{{x}, {y}, {width}, {height}}};')
        lines.append('')
    lines += [f'constexpr int kWest = {WEST}, kNorth = {NORTH};  // the corner of the path\'s picture in the place', '',
              '}  // namespace beyond::place_parts', '']
    path.write_text('\n'.join(lines), encoding='utf-8')


def main():
    game = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent / 'game'
    place = Sheet(704, 304)
    paint_ground(place)
    paint_castle(place, LEFT)
    sky = Sheet(512, 512)
    paint_clouds(sky, 'CloudsFar', 0, 512, 64, 201, [(60, 40, 58, 20, 8), (190, 56, 46, 14, 6), (300, 34, 70, 22, 8), (430, 52, 60, 18, 7)])
    paint_clouds(sky, 'CloudsNear', 64, 512, 128, 221, [(70, 104, 120, 78, 19), (330, 118, 150, 92, 22), (200, 60, 60, 24, 10), (470, 70, 60, 34, 12)])
    paint_clouds(sky, 'Cover', 192, 512, 128, 261, [(i * 64 + 20, 116 - 18 * (i % 3), 92, 88, 22) for i in range(8)] + [(i * 73, 74, 90, 74, 24) for i in range(7)])
    paint_mountains(sky, 'Mountains', 320, 512, 80, 241)
    paint_woods(sky, 'Woods', 400, 512, 64, 251)
    paint_moon(sky, 0, 464, 48)
    place.image.save(game / 'pictures/sNovaPlace.png', optimize=True)
    sky.image.save(game / 'pictures/sNovaPlace_Sky.png', optimize=True)
    write_parts(HERE / 'view/place_parts.h', [('Place', place), ('Sky', sky)])


if __name__ == '__main__':
    main()
