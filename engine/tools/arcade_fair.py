#!/usr/bin/env python3
"""Paints the pictures of the two attractions in the arcade's hall (game/scripts/NovaArcadeFair.gml): arcade_fair.py [FOLDER]

The high striker is a tower that a puck climbs, past a chicken, a soldier and a knight to the princess and her bell. The other one is a cucco on a foot
of brass that rocks whoever sits on it. Both are flat pictures in the author's manner, like those of arcade_pictures.py, from the same wood and brass.
The HD-2D view builds bodies for them (engine/view/arcade_fair.cpp), which take the colours of what shines or changes from these pictures as well."""
import math
import sys
from pathlib import Path

from PIL import Image

from arcade_paint import (AMBER, BRASS, CYAN, GLASS, IRON, LEATHER, LIME, LINE, MAGENTA, RED, TURQUOISE, WHITE, WOOD, Picture, colour, mixed)

ROOT = Path(__file__).resolve().parents[2]
CREAM = ['5c4a3c', '8f7658', 'c4a878', 'e4cfa0', 'f4e6c4', 'fff8e4']
FEATHERS = ['8a86a4', 'b4b0c8', 'd8d6e4', 'f4f2f8', 'ffffff']

# --- The high striker ------------------------------------------------------------------------------------------------

STRIKER = 44, 94
# How far one gets has five steps, and each its colour: the lamps beside the plate, and what lights up on the tower. NovaFair_Steps has the same
STEPS = [WHITE, LIME, CYAN, MAGENTA, AMBER]
ZONE, HIGH, LOWEST = 26, 11, 59  # the uppermost of the four fields begins at that row, each has so many, and the lowest one begins here
SIGN, PLATE, FRONT = 70, 79, 89  # the sign with a word, the plate, and the front of the box below it
FIGURES = [  # from the lowest field on, each with what belongs to it
    (['....rr.....', '...wwww....', 'w..wkwwyy..', 'ww.wwwwy...', 'wwwwwwr....', 'wwwgwww....', '.wggwww....', '..wwww.....', '...y.y.....'],
     ['...........', '....ww.....', '...wwwc....', '..wwwwwc...', '..wwwwcc...', '..wwwwcc...', '...wwcc....', '..bbbbbb...', '.b.bbbb.b..']),
    (['....yy.....', '...uuuu....', '..uUUuuv...', '..uuuuuv...', '..yyyyyy...', '..skssks...', '..ssssss...', '.uuyyyyuu..', 'uuuuyyuuuv.', 'uu.uuuu.uv.'],
     ['..b........', '..brrrr....', '..brRRrrr..', '..brRyRrr..', '..brRRrrr..', '..brrrr....', '..b........', '..b........', '..b........', '.bbb.......']),
    (['.....rrr...', '...rrrrr...', '..mMMmmr...', '.mMMmmmn...', '.mkkkkmn...', '.mmkmmmn...', '.mmkmmnn...', '..mmmnn....', '.mMmmmmnn..', 'mMMmmmmmnn.'],
     ['...........', '.mmm.mmm...', '.mrrmyym...', '.mrrmyym...', '.mrrmyym...', '.mmmmmmm...', '.myymrrm...', '..mymrm....', '...mmm.....', '....m......']),
    (['..y.y.y....', '..yyyyy....', '.hhhhhhh...', '.hsssssh...', 'hhskskshh..', 'hhsssss hh.', 'hh.sss.hh..', '.h.ppp.h...', '..pppppq...', '.ppPPppqq..'],
     ['...........', '..rr.rr....', '.rRrrrrr...', '.rRrrrrd...', '.rrrrrrd...', '..rrrrd....', '...rrd.....', '....d......', '...........']),
]
SHADES = {'w': FEATHERS[4], 'W': FEATHERS[2], 'g': FEATHERS[1], 'c': 'd8c8a0', 'k': LINE, 'r': 'd8343c', 'R': 'f47868', 'd': '9c1c30', 'y': 'f8bc38', 'b': WOOD[3], 's': 'f8c898',
          'u': '3a62b4', 'U': '7ca4ec', 'v': '24407c', 'm': '9aa0b8', 'M': 'dce0f0', 'n': '5c6080', 'h': 'f0b43c', 'p': 'e06ca4', 'P': 'f8a8cc', 'q': 'a83c78'}
SMALL = {  # letters of three pixels, and a few that are wider, for the sign (NovaFair_Say has their order and how wide they are)
    '0': 'aaa/a a/a a/a a/aaa', '1': ' a /aa / a / a /aaa', '2': 'aaa/  a/aaa/a  /aaa', '3': 'aaa/  a/ aa/  a/aaa', '4': 'a a/a a/aaa/  a/  a', '5': 'aaa/a  /aaa/  a/aaa',
    '6': 'aaa/a  /aaa/a a/aaa', '7': 'aaa/  a/ a / a / a ', '8': 'aaa/a a/aaa/a a/aaa', '9': 'aaa/a a/aaa/  a/aaa', 'A': 'aaa/a a/aaa/a a/a a', 'C': 'aaa/a  /a  /a  /aaa',
    'D': 'aa /a a/a a/a a/aa ', 'E': 'aaa/a  /aa /a  /aaa', 'F': 'aaa/a  /aa /a  /a  ', 'G': 'aaa/a  /a a/a a/aaa', 'H': 'a a/a a/aaa/a a/a a', 'I': 'a/a/a/a/a',
    'K': 'a a/a a/aa /a a/a a', 'L': 'a  /a  /a  /a  /aaa', 'M': 'a   a/aa aa/a a a/a   a/a   a', 'N': 'a  a/aa a/a aa/a  a/a  a', 'O': 'aaa/a a/a a/a a/aaa', 'P': 'aaa/a a/aaa/a  /a  ',
    'R': 'aaa/a a/aa /a a/a a', 'S': 'aaa/a  /aaa/  a/aaa', 'T': 'aaa/ a / a / a / a ', 'U': 'a a/a a/a a/a a/aaa', 'W': 'a   a/a   a/a a a/aa aa/a   a', 'Y': 'a a/a a/ a / a / a ',
    '?': 'aaa/  a/ aa/   / a ', '!': 'a/a/a/ /a'}

def lamp(picture, x, y, wide, high, own, lit):
    """A bulb of coloured glass in the flat picture."""
    picture.box(x, y, wide, high, mixed(own, WHITE, 0.35) if lit else mixed(own, GLASS, 0.62))
    picture.dot(x, y, WHITE if lit else mixed(own, WHITE, 0.25))
    if not lit:
        picture.dot(x + wide - 1, y + high - 1, mixed(own, GLASS, 0.8))


def put_ramps(picture, x, y, rows):
    """Paints from dark to light, two pixels for each: whatever the HD-2D view builds takes its colours there."""
    for row, ramps in enumerate(rows):
        for column, shade in enumerate(shade for ramp in ramps for shade in ramp):
            picture.box(x + 2 * column, y + 2 * row, 2, 2, shade)


def crest(row):
    """Half as wide as this is the board at the tower's top."""
    return round(16 * math.sqrt(max(1 - ((17 - row) / 14.6) ** 2, 0))) if row < 17 else 16


LAMPS = [(7, 20), (7, 14), (10, 8), (15, 5), (21, 4), (27, 5), (32, 8), (35, 14), (35, 20)]  # around that board


def tower(body):
    # A board with a sun of painted rays, and before it the bell's place. A small crown sits on it
    for row in range(3, 25):
        half = crest(row)
        body.box(22 - half, row, 2 * half, 1, LINE)
        if row == 3:
            continue
        for column in range(22 - half + 1, 22 + half - 1):
            edge = column < 22 - half + 3 or column >= 22 + half - 3 or abs(column - 21.5) >= crest(row - 2)
            turn = math.atan2(max(21.5 - row, 0.5), column - 21.5) / math.pi
            body.dot(column, row, BRASS[4 if row < 10 else 3] if edge else (TURQUOISE[3], CREAM[4])[math.floor(turn * 9) % 2])
    for x, y in LAMPS:
        lamp(body, x, y, 2, 2, AMBER, False)
    body.rows(18, 0, ['k k  k k', 'kykyykyk', 'kyyyyyyk', ' kBBBBk '], {'k': LINE, 'y': BRASS[4], 'B': BRASS[3]})
    body.box(5, 24, 34, 2, LINE)
    body.box(6, 24, 32, 1, BRASS[4])
    # Four fields between two rails, on which the puck runs
    body.box(5, ZONE, 34, SIGN - ZONE, LINE)
    body.box(6, ZONE, 2, SIGN - ZONE, RED[3])
    body.box(36, ZONE, 2, SIGN - ZONE, RED[2])
    for field in range(4):
        top = LOWEST - field * HIGH
        for x in (8, 25):
            body.box(x, top, 11, HIGH, CREAM[3])
            body.box(x, top, 11, 1, CREAM[4])
            body.box(x, top + HIGH - 1, 11, 1, CREAM[1])
            for row in range(3, HIGH - 1, 3):          # painted stones
                body.box(x + (row % 2) * 5, top + row, 4, 1, CREAM[2])
    for row in range(ZONE, SIGN):
        body.dot(19, row, BRASS[4 if (row - ZONE) % HIGH else 5])
        body.dot(24, row, BRASS[2])
        body.box(20, row, 4, 1, GLASS)
        body.dot(20, row, LINE)


def striker(folder):
    wide, high = STRIKER
    body = Picture(wide, high)
    tower(body)
    for field, (left, right) in enumerate(FIGURES):
        dim = {letter: mixed(shade, '3c2c50', 0.42) for letter, shade in SHADES.items()}
        put_figures(body, field, left, right, dim)
        for x in (6, 36):
            for k in (2, 7):
                lamp(body, x, LOWEST - field * HIGH + k, 2, 2, STEPS[field + 1], False)
    # The sign: dark glass in brass
    body.box(3, SIGN, 38, 9, LINE)
    body.box(4, SIGN, 36, 1, BRASS[4])
    body.box(4, SIGN + 8, 36, 1, BRASS[2])
    body.box(5, SIGN + 1, 34, 7, GLASS)
    # The box: its plate, five lamps on both sides of the leather, and the front with a slot
    body.box(0, PLATE, wide, high - PLATE, LINE)
    body.box(1, PLATE, wide - 2, FRONT - PLATE, RED[3])
    body.box(1, PLATE, wide - 2, 1, RED[5])
    body.box(3, PLATE, 6, 10, RED[1])
    body.box(35, PLATE, 6, 10, RED[1])
    for k in range(5):
        for x in (4, 36):
            lamp(body, x, FRONT - 2 - 2 * k, 4, 2, STEPS[k], False)
    body.box(11, PLATE, 22, 10, BRASS[2])
    body.box(12, PLATE, 20, 9, BRASS[4])
    body.box(13, PLATE + 1, 18, 7, LEATHER[1])
    body.oval(15, PLATE + 1, 14, 7, LEATHER[3])
    body.oval(18, PLATE + 2, 8, 5, LEATHER[4])
    body.oval(20, PLATE + 3, 4, 3, CREAM[4])
    body.box(1, FRONT, wide - 2, 1, BRASS[4])
    body.box(1, FRONT + 1, wide - 2, 3, RED[2])
    body.box(1, FRONT + 1, wide - 2, 1, RED[4])
    for x in (4, 38):
        body.dot(x, FRONT + 2, BRASS[4])
    body.box(29, FRONT + 1, 6, 3, BRASS[3])
    body.box(31, FRONT + 1, 1, 3, LINE)
    body.save(folder, 'sNovaFair_Tower')

    lit = Picture(wide, HIGH, 4)                       # a field that the puck has reached
    for field, (left, right) in enumerate(FIGURES):
        lit.frame = field
        own = STEPS[field + 1]
        for x in (8, 25):
            lit.box(x, 0, 11, HIGH, mixed(CREAM[5], own, 0.28))
            lit.box(x, HIGH - 1, 11, 1, mixed(CREAM[3], own, 0.45))
        put_figures(lit, field, left, right, SHADES, 0)
        for x in (6, 36):
            for k in (2, 7):
                lamp(lit, x, k, 2, 2, own, True)
    lit.save(folder, 'sNovaFair_Field')

    lamps = Picture(4, 2, 10)                          # beside the plate: dark and lit
    for k, own in enumerate(STEPS):
        for frame, on in ((k, False), (5 + k, True)):
            lamps.frame = frame
            lamp(lamps, 0, 0, 4, 2, own, on)
    lamps.save(folder, 'sNovaFair_Lamp')

    letters = Picture(5, 5, len(SMALL))
    for frame, rows in enumerate(SMALL.values()):
        letters.frame = frame
        letters.rows(0, 0, rows.split('/'), {'a': WHITE})
    letters.save(folder, 'sNovaFair_Letters')
    # The HD-2D view has the sign with four pixels for each of these: a board full of small round lamps, and those of them that shine
    round_lamp = [' oo ', 'oOOo', 'oOOo', ' oo ']
    board, shining = Picture(34 * 4, 7 * 4), Picture(20, 20, len(SMALL))
    board.box(0, 0, 34 * 4, 7 * 4, GLASS)
    for row in range(7):
        for column in range(34):
            board.rows(4 * column, 4 * row, round_lamp, {'o': '2a2240', 'O': '3c3054'})
    for frame, rows in enumerate(SMALL.values()):
        shining.frame = frame
        for row, line in enumerate(rows.split('/')):
            for column, letter in enumerate(line):
                if letter == 'a':
                    shining.rows(4 * column, 4 * row, round_lamp, {'o': 'd0d0d0', 'O': 'ffffff'})
    board.save(folder, 'sNovaFair_Board')
    shining.save(folder, 'sNovaFair_Shining')

    puck = Picture(8, 6)
    puck.rows(0, 0, [' kkkkkk ', 'kyYYYyyk', 'kyrRRryk', 'kOrrrdOk', 'kOOOOOok', ' kkkkkk '], {'k': LINE, 'y': BRASS[4], 'Y': BRASS[5], 'O': BRASS[3], 'o': BRASS[2], 'r': RED[4], 'R': RED[5], 'd': RED[3]})
    puck.save(folder, 'sNovaFair_Puck')

    shine = Picture(wide, 24, 2)                       # every other lamp around the bell
    for k, (x, y) in enumerate(LAMPS):
        shine.frame = k % 2
        lamp(shine, x, y, 2, 2, AMBER, True)
    shine.save(folder, 'sNovaFair_Shine')

    bells = Picture(16, 11, 8)
    shape = ['   kk   ', '  kyyk  ', ' kyYyOk ', ' kyYyOk ', ' kyYyOok', 'kyYyyOok', 'kYYyyOOk', 'kkkkkkkk', '  kOok  ', '   kk   ']
    for frame in range(5):
        bells.frame = frame
        for row, line in enumerate(shape):             # it hangs from its upper end
            for column, letter in enumerate(line):
                if letter != ' ':
                    bells.dot(4 + column + round((frame - 2) * row * 0.15), row, {'k': LINE, 'y': BRASS[4], 'Y': BRASS[5], 'O': BRASS[3], 'o': BRASS[2]}[letter])
    for frame in (5, 6, 7):                            # what the HD-2D view builds it from, and the board behind it with all lamps dark or every other lit
        bells.frame = frame
        put_ramps(bells, 0, 0, [[TURQUOISE], [CREAM], [BRASS], [WOOD]])
        for k in range(2):
            bells.box(12 + 2 * k, 0, 2, 2, mixed(AMBER, WHITE, 0.35) if frame == 6 + k else mixed(AMBER, GLASS, 0.62))
    bells.save(folder, 'sNovaFair_Bell')

    star = Picture(17, 11, 3)                          # where the blade meets the plate
    for frame, quarter in enumerate((['', '', '        w', '       ww', '     wwww', '    wwwww'],
                                     ['        w', '        w', '   y   ww', '    ww ww', '     wwww', 'ywwwwwwww'],
                                     ['        y', '', '  y', '    w', '', 'yy'])):
        star.frame = frame
        half = [(row.ljust(9) + row.ljust(9)[-2::-1]) for row in quarter]
        star.rows(0, 0, half + half[-2::-1], {'w': WHITE, 'y': AMBER})
    star.save(folder, 'sNovaFair_Star')

    # What the HD-2D view takes its colours from: the sign, the lamps beside the plate and those on the edges, the four fields one over the other, each paint of
    # the figures on them, and the paints of the wood (NovaFair_DrawTray). All of it is dark. What has light has other pictures, which lie over it
    tray = Picture(48, 52)
    tray.box(0, 0, 48, 52, LINE)
    tray.box(0, 0, 34, 7, GLASS)
    paints = Picture(24, 2, 4)
    for k, own in enumerate(STEPS):
        tray.box(36 + 2 * k, 0, 2, 2, mixed(own, GLASS, 0.62))
    for field, letters in enumerate(PAINTS):
        tray.box(36 + 2 * field, 3, 2, 2, mixed(STEPS[field + 1], GLASS, 0.62))
        for part, x in enumerate((8, 25)):
            row = LOWEST - field * HIGH
            tray.image.paste(body.image.crop((x, row, x + 11, row + HIGH)), (11 * part, 8 + HIGH * (3 - field)))
        paints.frame = field
        for k, letter in enumerate(letters.ljust(12, 'G')):
            own = SHADES.get(letter)
            tray.box(24 + 2 * k, 8 + 2 * field, 2, 2, mixed(own, '3c2c50', 0.42) if own else CREAM[3])
            paints.box(2 * k, 0, 2, 2, own or mixed(CREAM[5], STEPS[field + 1], 0.5))
    put_ramps(tray, 24, 18, [[RED, BRASS], [TURQUOISE, LEATHER], [CREAM, WOOD]])
    tray.save(folder, 'sNovaFair_Tray')
    paints.save(folder, 'sNovaFair_Paints')


# The paints of each figure and of what belongs to it, from the lowest field on, and then the ground. engine/view/arcade_fair.cpp has the same order
PAINTS = ['wgrykcb', 'uUvyskrRb', 'mMnrky', 'yhskpPqrRd']

def put_figures(picture, field, left, right, shades, top=None):
    top = LOWEST - field * HIGH if top is None else top
    for x, rows in ((8, left), (25, right)):
        for row, line in enumerate(rows):
            for column, letter in enumerate(line):
                if letter not in '. ':
                    picture.dot(x + column, top + HIGH - 1 - len(rows) + row, shades[letter])


# --- The cucco -------------------------------------------------------------------------------------------------------

RIDE = 44, 42
TILTS, MOST = 7, 9.0  # pictures from one end to the other, and how far it rocks to each side, in degrees
PIVOT = 22, 31  # around this pixel, where its foot of brass ends


def tilted(image, degrees):
    """Around the end of its foot, in three steps that push rows and columns aside. So every pixel stays one, and none gets lost."""
    if degrees == 0:
        return image
    turn = math.radians(degrees)
    across, down = -math.tan(turn / 2), math.sin(turn)
    for is_row, much in ((True, across), (False, down), (True, across)):
        other = Image.new('RGBA', image.size, (0, 0, 0, 0))
        for y in range(image.height):
            for x in range(image.width):
                pixel = image.getpixel((x, y))
                if pixel[3]:
                    to = (x + round((y - PIVOT[1]) * much), y) if is_row else (x, y + round((x - PIVOT[0]) * much))
                    if 0 <= to[0] < image.width and 0 <= to[1] < image.height:
                        other.putpixel(to, pixel)
        image = other
    return image


def ride(folder):
    wide, high = RIDE
    foot = Picture(wide, high)
    foot.oval(3, 29, 38, 13, LINE)                     # a round box of painted wood, on which lamps run around
    foot.oval(4, 32, 36, 9, RED[2])
    for column in range(4, 40):
        if (column - 4) // 3 % 2:
            for row in range(35, 41):
                if foot.image.getpixel((column, row)) == colour(RED[2]):
                    foot.dot(column, row, CREAM[3])
    foot.oval(4, 29, 36, 10, BRASS[2])
    foot.oval(4, 28, 36, 10, BRASS[4])
    foot.oval(6, 29, 32, 8, RED[3])
    foot.oval(7, 29, 30, 7, RED[1])
    for row in range(24, 34):                          # the foot of brass
        foot.box(20, row, 5, 1, LINE)
        foot.box(21, row, 3, 1, BRASS[4] if row % 2 else BRASS[2])
        foot.dot(21, row, BRASS[5])
    foot.box(4, 21, 7, 13, LINE)                       # a box for the rupee
    foot.box(5, 22, 5, 11, TURQUOISE[3])
    foot.box(5, 22, 5, 1, TURQUOISE[5])
    foot.box(6, 24, 3, 3, BRASS[4])
    foot.box(7, 24, 1, 3, LINE)

    bird = Picture(wide, high)
    shades = {'k': LINE, 'w': FEATHERS[4], 'W': FEATHERS[3], 'g': FEATHERS[2], 'G': FEATHERS[1], 'r': 'd8343c', 'R': 'f47868', 'd': '9c1c30', 'y': 'f8bc38', 'Y': 'ffe08a', 'o': 'c07818',
              'l': LEATHER[3], 'L': LEATHER[4], 'e': LEATHER[1], 'b': BRASS[4], 'B': BRASS[5], 't': 'c4a070', 'T': '9a7448', 'c': '2c9cb4', 'C': '6cd0dc', 'v': '7a50b8'}
    # It looks to the left. Where hands and legs have been the wood comes through
    bird.rows(5, 0, [
        '     kkkkk                        ',
        '    krRkrrk                       ',
        '    krrrrrkk                 kkk  ',
        '   kkkwwwwwwk               kccck ',
        '  kwwwwwwwwwwk          kkkkCccck ',
        '  kwwkkwwwwwWk         kvvvvkCcck ',
        ' kkwwkBwwwwwWk        kwvvvvvkcck ',
        'kyykwwwwwwwwWk        kwwwvvvkrck ',
        'kYyykwwwwtwwWk       kwwwwwwvkrrk ',
        ' kooykwwwttwWkk     kkwwwwwwwkrrk ',
        '  kkkrrkwwwwbWkkkkkkeewwwwwwwkrk  ',
        '   krRrkwwwbbWgkLLLLLkkwwwwwwkrk  ',
        '    krrkwbbbwWWkLLLLLLkWwwwWWkk   ',
        '     kkkwbwwwwWWkllllkWWwwwWgk    ',
        '      kwwwwwwwwWWkkkkWWwwwWWgk    ',
        '      kwwwwwwwwwWWWWWWwwwWWgk     ',
        '      kwtwwwwwwwwwwwwwwwWWggk     ',
        '      kwttwwwwwwwwwwwwwWWggk      ',
        '       kwtwwwwwwwwwwwwWWWgk       ',
        '       kWwwwwwwwwwwwWWWWggk       ',
        '        kWWwwwwwwwWWWWWggk        ',
        '         kgWWWWWWWWWWgggk         ',
        '          kggWWWWWWggggk          ',
        '           kkGGGGGGGGkk           ',
        '             kkkkkkkk             ',
    ], shades)
    wing = Picture(wide, high)
    wing.rows(17, 12, [
        '  kkkkkkk     ',
        ' kwwwwwwwkk   ',
        'kwcccwwwwwwk  ',
        'kwcCcwwwccwwk ',
        'kwwccwwcCcwwwk',
        'kwtwwwwccwwWWk',
        ' kttwwwwwwWWgk',
        '  kwwWkwwWkWgk',
        '   kkgWkgWkgk ',
        '     kkkkkkk  ',
    ], shades)
    # Whoever rides sits between the two. So the wing has a place of its own before him, three rows further to the front (NovaFair_AddCucco)
    whole, over = Picture(wide, high, TILTS), Picture(wide, high + 3, TILTS)
    for frame in range(TILTS):
        degrees = MOST * (2 * frame / (TILTS - 1) - 1)
        whole.image.paste(foot.image, (frame * wide, 0))
        moved = tilted(bird.image, degrees)
        whole.image.paste(moved, (frame * wide, 0), moved)
        over.image.paste(tilted(wing.image, degrees), (frame * wide, 0))
    whole.save(folder, 'sNovaFair_Ride')
    over.save(folder, 'sNovaFair_Wing')

    bulbs = Picture(2, 2, 6)                           # on the rim: dark and lit, in three colours
    for k, own in enumerate((AMBER, MAGENTA, CYAN)):
        for on in range(2):
            bulbs.frame = 2 * k + on
            lamp(bulbs, 0, 0, 2, 2, own, on)
    bulbs.save(folder, 'sNovaFair_Bulb')

    feather = Picture(7, 6, 12)                        # of cloth: how one falls
    for k, own in enumerate(('ffffff', '6cd0dc', 'f47868')):
        shade = {'a': own, 'b': mixed(own, '4a3c78', 0.35), 'k': mixed(own, '2c2048', 0.62)}
        for step, rows in enumerate((['    k  ', '   kak ', '  kaak ', ' kaabk ', ' kabk  ', '  k    '], ['       ', '  kkkk ', ' kaaaak', 'kkbbbk ', '   k   ', '       '],
                                     ['  k    ', ' kak   ', ' kaak  ', ' kbaak ', '  kbak ', '    k  '], ['       ', ' kkkk  ', 'kaaaak ', ' kbbbkk', '   k   ', '       '])):
            feather.frame = 4 * k + step
            feather.rows(0, 0, rows, shade)
    feather.save(folder, 'sNovaFair_Feather')

    # Two hands that clap, apart and together, of whoever looks down, to the left and to the right. Three strokes over them say that one hears it
    hands = Picture(15, 9, 6)
    skin = {'s': 'f0a068', 'S': 'b06028', 'k': '282828', 'w': WHITE}  # as the villagers have it, so that a dress changes it as well
    for frame, rows in enumerate((['', '', '', '', 'kk           kk', 'ssk         kss', 'sSsk       ksSs', ' kSk       kSk ', '  k         k  '],
                                  ['   w   w   w   ', '    w  w  w    ', '', '     kk kk     ', '    kssksskk   ', 'k  ksssksSsk  k', 'sksSsSskSsSsksS', ' kkkSSSkSSSkkk ', '    kkk kkk    '],
                                  ['', '  kk           ', ' kssk          ', ' kssSkk        ', '  kSSsSk       ', '   kkkSSk  kk  ', '      kk  kssk ', '         ksSSk ', '          kkk  '],
                                  ['w  w           ', ' w w           ', '     kk        ', 'ww  kssk       ', '   ksssSkk     ', '   kssSSssk    ', '    kSSssSk    ', '     kkkkk     ', ''])):
        hands.frame = frame
        hands.rows(0, 0, rows, skin)
    for frame in (4, 5):
        other = hands.image.crop(((frame - 2) * 15, 0, (frame - 1) * 15, 9)).transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        hands.image.paste(other, (frame * 15, 0))
    hands.save(folder, 'sNovaFair_Hands')


def glass(folder):
    """The edges of the plate catch the light. The first picture takes the player's colour, the other is its glint."""
    picture = Picture(64, 64, 2)
    for x in range(64):
        for y in range(64):
            edge = min(x, 63 - x, y, 63 - y)
            bright = x == edge or 63 - y == edge
            # At the back its light is behind the dancer's boots.
            alpha = min(1, y / 30)
            picture.frame = 0
            picture.dot(x, y, 'ffffff' if bright or edge > 5 else 'b8b2c0', round(255 * alpha))
            picture.frame = 1
            if edge < 6:
                picture.dot(x, y, 'fff7ff' if bright else 'a899aa', round(240 * alpha * (1 - abs(edge - 3) / 4)))
    picture.save(folder, 'sNovaDance_Glass')


def plume(folder):
    """The white feather in the close picture of Cucco Hop. Its shaft lifts at the tip and fine barbs run away from it."""
    picture = Picture(64, 28)
    for x in range(64):
        t = x / 63
        spine = 16 + 3 * math.sin(t * math.pi) - 10 * t * t
        breadth = 9.5 * math.sin(math.pi * max(0, (t - 0.14) / 0.86)) ** 0.75
        for y in range(28):
            away = y - spine
            grain = (x - 1.3 * abs(away)) % 5
            edge = breadth * (1.1 if away < 0 else 0.8) - (2 if grain < 0.8 else 0)
            if abs(away) < 0.75:
                picture.dot(x, y, 'dfcadc')
            elif abs(away) < edge:
                picture.dot(x, y, ('ffffff' if away < 0 else 'f3eef5') if grain > 1.5 else 'cfc5d6')
    picture.save(folder, 'sNovaDance_Feather')


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    folder.mkdir(parents=True, exist_ok=True)
    for paint in (striker, ride, glass, plume):
        paint(folder)


if __name__ == '__main__':
    main()
