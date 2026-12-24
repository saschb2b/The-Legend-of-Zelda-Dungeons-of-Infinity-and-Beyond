#!/usr/bin/env python3
"""Paints the pictures of everything in the hall of the arcade that the author did not draw: arcade_pictures.py [FOLDER]

They are flat pictures in his manner: his size of pixels, a dark line around everything, light from above, and the colours of his own
machines. Of what shines there is a second picture of the same size, NAME_Light, which the game draws without the light of the room."""
import math
import sys
from pathlib import Path

from PIL import Image

from arcade_paint import (AMBER, BLUE, BODIES, BRASS, CYAN, GLASS, GREEN, IRON, LEATHER, LIME, LINE, MAGENTA, PURPLE, RED, SCARLET, SHINING, SKY,
                          STONE, TURQUOISE, VIOLET, WHITE, WOOD, Picture, colour, mixed)

ROOT = Path(__file__).resolve().parents[2]

# --- The machines ----------------------------------------------------------------------------------------------------


def case(body, x, wide, high, ramp, post=2, lit=()):
    """What all machines of the author have: dark posts at both sides, a lid in the colour of the machine, and below that a lip of grey metal. The
    posts are a little lighter in some rows: beside the lid, and where the light of a screen reaches them."""
    body.box(x, 0, wide, high, LINE)
    for left, right in ((x, x + 1), (x + wide - 1, x + wide - 2)):
        for row in range(high):
            body.dot(left, row, IRON[1])
            body.dot(right, row, IRON[3] if 1 <= row <= 4 or row in lit else IRON[2])
            if post > 2:
                body.dot(right + (1 if right > left else -1), row, WOOD[0])
    inner, across = x + post, wide - 2 * post
    body.box(inner, 0, across, 1, ramp[0])
    body.box(inner, 1, across, 1, ramp[3])
    body.box(inner, 2, across, 1, ramp[4])
    body.box(inner, 3, across, 1, IRON[4])


def pinball(folder):
    """A slanted table on thin legs. Behind it the board with the score, which shines."""
    wide, high = 24, 56
    body, light = Picture(wide, high, len(BODIES)), Picture(wide, high, 3 * len(BODIES))
    for i, ramp in enumerate(BODIES):
        body.frame = i
        # The board
        case(body, 1, 22, 20, ramp)
        body.box(3, 16, 18, 3, ramp[2])
        body.box(3, 16, 18, 1, ramp[3])
        body.box(4, 4, 16, 12, GLASS)
        # The table: rails, and the field between them
        body.box(1, 20, 22, 30, LINE)
        body.box(2, 20, 2, 26, IRON[5])
        body.box(20, 20, 2, 26, IRON[4])
        body.box(4, 20, 16, 26, mixed(ramp[1], GLASS, 0.6))
        body.box(4, 20, 16, 1, LINE)
        body.box(18, 24, 1, 22, IRON[3])
        for x, y in ((6, 37), (15, 37)):
            body.rows(x, y, ['a ', 'aa', 'aa'] if x < 10 else [' a', 'aa', 'aa'], {'a': ramp[4]})
        # The front with a slot of brass
        body.box(1, 46, 22, 4, ramp[2])
        body.box(1, 46, 22, 1, ramp[5])
        body.edge(1, 46, 22, 5, LINE)
        body.box(2, 46, 20, 1, ramp[5])
        body.box(10, 47, 4, 2, BRASS[3])
        for x in (2, 20):
            body.box(x, 50, 2, 6, IRON[4])
            body.box(x + 1, 50, 1, 6, IRON[2])
        own = SHINING[i]
        other = SHINING[(i + 1) % len(SHINING)]
        for step in range(3):
            light.frame = 3 * i + step
            # A round moon over hills, a different hero before it in every colour, and the score
            light.box(4, 4, 16, 11, mixed(own, GLASS, 0.72))
            light.box(4, 11, 16, 4, mixed(other, GLASS, 0.55))
            light.oval(8 + i % 3, 5, 7, 7, own)
            light.oval(9 + i % 3, 6, 4, 4, mixed(own, WHITE, 0.6))
            for k in range(4):
                light.box(5 + 4 * k, 13, 2, 1, WHITE if (k + step) % 3 else other)
            # Bumpers, and the arch over them
            light.box(6, 22, 11, 1, mixed(own, GLASS, 0.3))
            for x, y, k in ((7, 25, 0), (13, 26, 1), (10, 30, 2)):
                lit = k == step
                light.oval(x - 1, y - 1, 5, 5, mixed(other if k % 2 else own, GLASS, 0.1 if lit else 0.5))
                light.box(x, y, 3, 3, WHITE if lit else mixed(own, WHITE, 0.3))
            for k in range(4):
                light.dot(5, 25 + 3 * k, AMBER if (k + step) % 3 == 0 else mixed(AMBER, GLASS, 0.6))
                light.dot(17, 26 + 3 * k, SCARLET if (k + step) % 3 == 1 else mixed(SCARLET, GLASS, 0.6))
            # The two hands that keep the ball, and the ball
            light.rows(7, 42, ['aa   ', ' aaa '], {'a': WHITE})
            light.rows(12, 42, ['  aa', 'aaa '], {'a': WHITE})
            light.box((9, 14, 11)[step], (35, 33, 38)[step], 2, 2, WHITE)
            light.box(3, 47, 2, 2, SCARLET)
    body.save(folder, 'sNovaArcade_Pinball')
    light.save(folder, 'sNovaArcade_Pinball_Light')


# The print of a cucco's foot is as good as an arrow: to the left, up, down and to the right
AHEAD = ['  a  ', ' aaa ', 'a a a', '  a  ', '  a  ']
ASIDE = [''.join(row[column] for row in AHEAD) for column in range(5)]
PRINTS = [ASIDE, AHEAD, AHEAD[::-1], [row[::-1] for row in ASIDE]]
EGG = ['  a  ', ' aaa ', 'aaaaa', 'aaaaa', ' aaa ']

# What one drives through: the sky above and at the horizon, the ground, the way
ROADS = [('1a1040', 'c04088', '3a2418', '7a5a3a'), ('0c2458', '58c8e8', '1c5c28', 'b08850'), ('081c48', 'f0a050', '103c80', '2e78c8'),
         ('180c30', '7048d8', '2a1c4c', '5c4a8c')]


def racer(folder):
    """A wide screen with a way that comes towards one, and a wheel below it."""
    wide, high = 32, 48
    body, light = Picture(wide, high, 4), Picture(wide, high, 16)
    for i, ramp in enumerate((RED, GREEN, BLUE, PURPLE)):
        body.frame = i
        case(body, 0, 32, 48, ramp, 3, range(30, 38))
        # The board with the wheel, and the front
        body.panel(2, 30, 28, 8, ramp)
        body.box(3, 38, 26, 9, ramp[1])
        body.box(4, 40, 24, 5, ramp[2])
        body.box(4, 40, 24, 1, ramp[3])
        body.oval(10, 28, 12, 11, WOOD[0])
        body.oval(11, 29, 10, 9, WOOD[4])
        body.oval(13, 31, 6, 5, ramp[1])
        body.box(15, 29, 2, 9, WOOD[3])
        body.box(11, 33, 10, 1, WOOD[3])
        body.box(15, 32, 2, 3, BRASS[4])
        sky, dawn, ground, way = ROADS[i]
        own = SHINING[(i * 2 + 1) % 6]
        for step in range(4):
            light.frame = 4 * i + step
            light.box(3, 4, 26, 5, mixed(own, GLASS, 0.55))
            for k in range(7):  # an arrow of lights
                light.box(3 + 4 * k, 5, 2, 3, WHITE if k % 4 == step else own)
            for row in range(18):
                if row < 8:
                    light.box(4, 11 + row, 24, 1, mixed(sky, dawn, (row / 8) ** 1.4))
                else:
                    near = (row - 8) / 10
                    light.box(4, 11 + row, 24, 1, mixed(ground, LINE, 0.25 if (int(9 / (near + 0.25)) + step) % 2 else 0))
                    half = 1 + round(8 * near)
                    light.box(16 - half, 11 + row, 2 * half, 1, way)
                    light.dot(16 - half - 1, 11 + row, WHITE if (int(7 / (near + 0.3)) + step) % 2 else SCARLET)
                    light.dot(16 + half, 11 + row, WHITE if (int(7 / (near + 0.3)) + step) % 2 else SCARLET)
                    if (int(9 / (near + 0.25)) + step) % 2:
                        light.box(15, 11 + row, 2, 1, WHITE)
            light.oval(19 if i % 2 else 7, 12, 5, 5, mixed(dawn, WHITE, 0.6))
            light.box(5, 12, 4, 1, WHITE)
            light.box(4, 32, 2, 2, SCARLET)
            light.box(26, 32, 2, 2, LIME)
    body.save(folder, 'sNovaArcade_Racer')
    light.save(folder, 'sNovaArcade_Racer_Light')

    # The seat before it, from behind: leather with nails of brass, on a foot
    seat = Picture(20, 22, 4)
    for i, ramp in enumerate((LEATHER, LEATHER, LEATHER, LEATHER)):
        seat.frame = i
        seat.box(3, 0, 14, 1, LINE)
        seat.box(1, 2, 18, 14, LINE)
        seat.box(2, 1, 16, 16, LINE)
        seat.box(3, 1, 14, 14, ramp[3])
        seat.box(2, 3, 16, 11, ramp[3])
        seat.box(4, 1, 12, 1, ramp[5])
        seat.box(5, 4, 10, 9, ramp[2])
        for x in (8, 11):
            seat.box(x, 4, 1, 9, ramp[1])
        for x in (3, 7, 12, 16):
            seat.dot(x, 14, BRASS[4])
        seat.box(3, 15, 14, 1, ramp[1])
        seat.box(7, 17, 6, 4, IRON[2])
        seat.box(7, 17, 1, 4, IRON[4])
        seat.box(5, 20, 10, 2, IRON[1])
    seat.save(folder, 'sNovaArcade_Seat')


def stage(folder):
    """The largest machine: a screen between two horns, and before it a floor of plates that light up under somebody's feet."""
    wide, high = 80, 54
    body, light = Picture(wide, high), Picture(wide, high, 4)
    ramp = PURPLE
    body.panel(14, 0, 52, 11, ramp)                    # the sign
    body.box(12, 11, 56, 43, LINE)
    body.box(13, 11, 54, 42, ramp[1])
    body.box(17, 12, 46, 30, LINE)
    body.panel(13, 43, 54, 10, ramp)
    for x in (0, 64):                                  # the horns
        body.panel(x, 8, 16, 46, ramp)
        for y, size in ((11, 12), (26, 12)):
            body.oval(x + 2, y, size, size, LINE)
            body.oval(x + 3, y + 1, size - 2, size - 2, IRON[2])
            body.oval(x + 5, y + 3, size - 6, size - 6, BRASS[2])
            body.oval(x + 6, y + 4, size - 8, size - 8, BRASS[4])
        body.box(x + 3, 41, 10, 1, ramp[4])
        body.box(x + 3, 44, 10, 6, LINE)
    for step in range(4):
        light.frame = step
        light.box(15, 1, 50, 9, '7a3470')              # the board behind the tubes. Darker, the miniature view takes it for a line between them
        for k in range(13):                            # bulbs around the sign
            light.box(16 + 4 * k, 0, 1, 1, WHITE if (k + step) % 4 == 0 else AMBER)
            light.box(16 + 4 * k, 10, 1, 1, WHITE if (k + step) % 4 == 2 else AMBER)
        light.write(19, 2, 'CUCCO HOP', mixed(MAGENTA, WHITE, 0.6))
        for row in range(28):
            light.box(18, 13 + row, 44, 1, mixed('2a0c50', 'c81e90', (row / 27) ** 1.5))
        for k in range(5):                             # rays behind her
            light.box(20 + 9 * k + step, 13, 2, 28, mixed('c81e90', '2a0c50', 0.55))
        light.oval(30, 33, 20, 5, CYAN)
        light.oval(32, 34, 16, 3, mixed(CYAN, WHITE, 0.5))
        for k, x in enumerate((19, 25, 50, 56)):
            for m in range(2):
                y = 14 + (31 - (step * 4 + k * 7 + m * 16)) % 24
                light.rows(x, y, PRINTS[k], {'a': (CYAN, AMBER, LIME, MAGENTA)[k]})
        for x in (12, 67):                             # tubes of glass
            light.box(x, 11, 1, 42, MAGENTA)
        light.box(14, 43, 52, 1, MAGENTA)
        for x in (0, 64):
            for k in range(4):
                lit = (k + step) % 4
                light.box(x + 4, 48 - k, 8, 1, mixed((LIME, LIME, AMBER, SCARLET)[k], GLASS, 0.1 if lit else 0.6))
    body.save(folder, 'sNovaArcade_Stage')
    light.save(folder, 'sNovaArcade_Stage_Light')


# A plate has this colour. On the four at the sides of the middle one is the print of a cucco's foot, and on that an egg
PLATES = 'mcmcacmcm'
PADS = 2, 41  # where each begins on the floor before the stage
ON_PLATES = {3: PRINTS[0], 1: PRINTS[1], 7: PRINTS[2], 5: PRINTS[3], 4: EGG}


def prints(folder):
    """The same as the HD-2D view shows them on the screen of the stage. It gives them their colours."""
    rows = ['     .     ', '    .a.    ', '  ..aaa..  ', ' .aaaaaaa. ', '.aa..a..aa.', 'aa. .a. .aa', 'a.  .a.  .a', '.   .a.   .', '    .a.    ', '    .a.    ', '     .     ']
    turned = [''.join(row[column] for row in rows) for column in range(11)]
    picture = Picture(11, 11, 4)
    for i, one in enumerate((turned, rows, rows[::-1], [row[::-1] for row in turned])):
        picture.frame = i
        picture.rows(0, 0, one, {'a': 'ffffff', '.': '2c1c3c'})
    picture.save(folder, 'sNovaArcade_Print')


def plates(folder):
    """The floor before the stage: twice nine plates of glass, one half for who dances there and one for whoever comes. The script lights them."""
    wide, high = 80, 44
    colours = {'m': MAGENTA, 'c': CYAN, 'a': AMBER}
    floor, light, lit = Picture(wide, high), Picture(wide, high, 4), Picture(15, 15, 3)
    floor.box(1, 0, 78, 44, LINE)
    floor.box(0, 1, 80, 42, LINE)
    floor.box(1, 1, 78, 37, STONE[3])
    floor.box(2, 1, 76, 1, STONE[5])
    floor.box(1, 38, 78, 5, STONE[1])
    floor.box(1, 38, 78, 1, STONE[4])
    for left in PADS:
        floor.box(left, 1, 37, 37, LINE)
    for step in range(4):
        light.frame = step
        for k in range(20):
            light.box(2 + 4 * k, 40, 2, 1, WHITE if (k + step) % 4 == 0 else MAGENTA)
        for left in PADS:
            for k, letter in enumerate(PLATES):
                x, y, own = left + 1 + 12 * (k % 3), 2 + 12 * (k // 3), colours[letter]
                light.box(x, y, 11, 11, mixed(own, GLASS, 0.70))
                light.edge(x, y, 11, 11, mixed(own, GLASS, 0.42))
                light.rows(x + 3, y + 3, ON_PLATES.get(k, []), {'a': mixed(own, GLASS, 0.18)})
    # One that is lit, and its light on what lies around it
    for i, own in enumerate(colours.values()):
        lit.frame = i
        for ring, alpha in ((0, 70), (1, 130)):
            for k in range(15 - 2 * ring):
                for x, y in ((k + ring, ring), (k + ring, 14 - ring), (ring, k + ring), (14 - ring, k + ring)):
                    lit.dot(x, y, own, alpha)
        lit.box(2, 2, 11, 11, mixed(own, WHITE, 0.30))
        lit.edge(2, 2, 11, 11, own)
        lit.box(4, 4, 7, 7, mixed(own, WHITE, 0.62))
    floor.save(folder, 'sNovaArcade_Plates')
    light.save(folder, 'sNovaArcade_Plates_Light')
    lit.save(folder, 'sNovaArcade_Plate')


def rain(folder):
    """A narrow machine: small balls run down between pins, like rain."""
    wide, high = 16, 44
    body, light = Picture(wide, high, 3), Picture(wide, high, 12)
    for i, (ramp, own) in enumerate(((TURQUOISE, CYAN), (BLUE, SKY), (PURPLE, VIOLET))):
        body.frame = i
        case(body, 0, 16, 44, ramp, 2, range(33, 38))
        body.box(2, 35, 12, 3, WOOD[3])
        body.box(2, 35, 12, 1, WOOD[5])
        body.box(2, 39, 12, 4, ramp[1])
        body.box(6, 40, 4, 2, BRASS[3])
        for step in range(4):
            light.frame = 4 * i + step
            light.box(2, 4, 12, 4, mixed(own, GLASS, 0.35))
            for k in range(3):
                light.box(3 + 4 * k, 5, 2, 2, WHITE if k == step else own)
            for row in range(24):
                light.box(3, 9 + row, 10, 1, mixed(own, GLASS, 0.62 + 0.24 * row / 23))
            for row in range(4):
                for column in range(3 - row % 2):
                    light.dot(4 + 4 * column + 2 * (row % 2), 12 + 6 * row, mixed(BRASS[4], GLASS, 0.3))
            for k in range(6):  # what falls
                x = 3 + (k * 7 + i * 3) % 10
                y = (k * 11 + step * 6 + i * 5) % 24
                for tail in range(4):
                    light.dot(x, 9 + max(y - tail, 0), mixed(own, WHITE if tail < 2 else GLASS, (0.9, 0.5, 0.1, 0.45)[tail]))
            for k in range(6):
                light.dot(3 + (k * 2 + step) % 10, 36, WHITE)
    body.save(folder, 'sNovaArcade_Rain')
    light.save(folder, 'sNovaArcade_Rain_Light')


# --- To sit, to eat, to win ------------------------------------------------------------------------------------------


def tables(folder):
    """A large round table with a game under its glass, for four. A small one for two, and stools."""
    body, light = Picture(44, 38), Picture(44, 38, 4)
    body.box(16, 28, 12, 9, IRON[1])
    body.box(16, 28, 3, 9, IRON[4])
    body.oval(12, 33, 20, 5, LINE)
    body.oval(0, 4, 44, 28, LINE)
    body.oval(1, 4, 42, 26, WOOD[1])
    body.oval(1, 1, 42, 27, WOOD[4])
    body.oval(2, 2, 40, 25, WOOD[3])
    body.oval(7, 5, 30, 19, BRASS[2])
    body.oval(8, 6, 28, 17, LINE)
    for step in range(4):
        light.frame = step
        light.oval(9, 6, 26, 16, '10285c')
        light.oval(11, 7, 22, 14, '143c78')
        for k, (x, y, own) in enumerate(((13, 10, AMBER), (28, 11, LIME), (16, 16, MAGENTA), (26, 17, CYAN))):  # four fish that chase each other
            move = (0, 1, 2, 1)[(step + k) % 4]
            light.rows(x + move, y, ['aa a', 'aaaa'], {'a': own})
        light.oval(20, 11, 5, 5, WHITE if step % 2 else CYAN)
        for x, y in ((21, 3), (21, 25), (4, 13), (38, 13)):
            light.box(x, y, 2, 1, SCARLET)
    body.save(folder, 'sNovaArcade_Table')
    light.save(folder, 'sNovaArcade_Table_Light')

    body, light = Picture(26, 26), Picture(26, 26, 2)
    body.box(11, 18, 4, 7, IRON[3])
    body.oval(7, 21, 12, 4, LINE)
    body.oval(0, 2, 26, 18, LINE)
    body.oval(1, 2, 24, 17, WOOD[1])
    body.oval(1, 0, 24, 17, WOOD[4])
    body.oval(2, 1, 22, 15, WOOD[3])
    body.oval(6, 3, 14, 11, BRASS[2])
    body.oval(7, 4, 12, 9, LINE)
    for step in range(2):
        light.frame = step
        light.oval(7, 4, 12, 9, '143c78')
        light.box(8, 7 + step, 1, 3, LIME)  # two who hit a ball
        light.box(17, 8 - step, 1, 3, AMBER)
        light.box(11 + step * 3, 7 + step, 1, 1, WHITE)
    body.save(folder, 'sNovaArcade_SmallTable')
    light.save(folder, 'sNovaArcade_SmallTable_Light')

    seat = Picture(12, 14, 2)
    for i, ramp in enumerate((LEATHER, TURQUOISE)):
        seat.frame = i
        seat.box(5, 7, 2, 6, IRON[4])
        seat.box(3, 12, 6, 2, IRON[1])
        seat.oval(0, 1, 12, 8, LINE)
        seat.oval(1, 0, 10, 7, ramp[3])
        seat.oval(2, 1, 7, 4, ramp[4])
    seat.save(folder, 'sNovaArcade_Stool')


# What one can win, on the boards behind the counter
PRIZES = {
    'cucco': (['    r   ', '   ww   ', '  awkw  ', ' www w  ', 'wwwwww  ', 'wwwwwww ', ' wwwww  ', '  a a   '],
              {'r': SCARLET, 'w': 'f4efe0', 'a': 'e0a030', 'k': LINE}),
    'sword': (['   ss  ', '   ss  ', '   ss  ', '   ss  ', '   ss  ', '   ss  ', ' wwwwww', '   dd  ', '   dd  '], {'s': WOOD[5], 'w': WOOD[2], 'd': LEATHER[3]}),
    'kite': (['   m    ', '  mmc   ', ' mmmcc  ', 'mmmmccc ', ' yyycc  ', '  yyc   ', '   y    ', '    l   ', '   l    '],
             {'m': 'd84898', 'c': '38b8c0', 'y': 'e8b030', 'l': 'e8d8c0'}),
    'mask': (['h     h', 'hh   hh', 'ooooooo', 'owoooWo'.lower(), 'okoooko', 'ooroorr'[:7], ' oorro ', '  ooo  '],
             {'h': 'd8c090', 'o': 'c86828', 'w': 'f8e8a0', 'k': LINE, 'r': '702010'}),
    'bear': (['b    b', 'bbbbbb', 'bkbbkb', 'bbppbb', ' bbbb ', 'bbbbbb', 'bbbbbb', 'b bb b'], {'b': '9a6a3c', 'k': LINE, 'p': 'e8c090'}),
    'heart': ([' rr rr ', 'rrRrrrr', 'rRrrrrr', 'rrrrrrr', ' rrrrr ', '  rrr  ', '   r   '], {'r': 'd83848', 'R': 'ff9090'}),
    'bomb': (['    y ', '   s  ', ' bbb  ', 'bBbbb ', 'bbbbb ', 'bbbbb ', ' bbb  '], {'y': AMBER, 's': 'c0b0a0', 'b': '3858a8', 'B': '90b0f0'}),
}
BOARDS = [['cucco', 'mask', 'kite', 'heart', 'cucco', 'bomb', 'mask', 'bear', 'kite', 'cucco'],
          ['sword', 'bear', 'cucco', 'sword', 'kite', 'heart', 'sword', 'cucco', 'bear', 'sword'],
          ['bomb', 'cucco', 'heart', 'bear', 'mask', 'cucco', 'bomb', 'heart', 'cucco', 'mask']]


def prizes(folder):
    """The boards behind the counter."""
    wide, high = 104, 46
    body = Picture(wide, high)
    body.panel(0, 0, wide, high, WOOD)
    body.box(3, 4, wide - 6, high - 8, WOOD[0])
    for i, board in enumerate(BOARDS):
        foot = 15 + 13 * i
        body.box(3, foot, wide - 6, 2, WOOD[4])
        body.box(3, foot + 1, wide - 6, 1, WOOD[1])
        for k, name in enumerate(board):
            rows, colours = PRIZES[name]
            body.rows(6 + 10 * k - (i % 2), foot - len(rows), rows, colours)
    for x in (0, wide - 3):
        body.box(x, 0, 3, 3, BRASS[3])
        body.box(x, high - 3, 3, 3, BRASS[2])
    body.save(folder, 'sNovaArcade_Prizes')
    light = Picture(wide, high, 2)
    for step in range(2):                              # bulbs over them
        light.frame = step
        for k in range(17):
            light.box(3 + 6 * k, 1, 2, 2, mixed(AMBER, WHITE, 0.55) if (k + step) % 2 else AMBER)
    light.save(folder, 'sNovaArcade_Prizes_Light')


# --- The hall itself -------------------------------------------------------------------------------------------------


def post(folder):
    """A low post of wood with a jar on it, and in that a fairy, who likes it there. She is the lamp. The jar has a cork, in case."""
    wide, high = 14, 28
    body, light = Picture(wide, high), Picture(wide, high, 8)
    glass = 'bfe8f4'
    body.box(5, 0, 4, 3, LINE)
    body.box(6, 0, 2, 2, WOOD[4])
    for row, half in enumerate((2, 4, 5, 5, 5, 5, 5, 5, 5, 4)):
        for column in range(7 - half, 7 + half):
            edge = column in (7 - half, 6 + half) or row in (0, 9)
            body.dot(column, 3 + row, mixed(glass, GLASS, 0.35) if edge else glass, 255 if edge else 46)
    body.rows(3, 5, ['a', 'a', 'a'], {'a': WHITE})
    body.panel(1, 13, 12, 4, BRASS)
    body.box(3, 17, 8, 7, LINE)
    for column, tone in enumerate((3, 3, 2, 2, 1, 1)):
        body.box(4 + column, 17, 1, 7, WOOD[tone])
    body.box(5, 18, 1, 3, WOOD[1])
    body.panel(1, 23, 12, 5, BRASS)
    for i, own in enumerate((MAGENTA, CYAN)):
        for step in range(4):
            light.frame = 4 * i + step
            y = (8, 7, 8, 9)[step]
            for row in range(4, 12):
                for column in range(3, 11):
                    far = math.hypot(column + 0.5 - 7, row + 0.5 - y)
                    if far < 5:
                        light.dot(column, row, own, round(190 * (1 - far / 5)))
            wings = mixed(own, WHITE, 0.62)
            light.rows(4, y - 2, (['a    a', ' aa a ', ' a  aa'], ['      ', 'aa  aa', ' a  a '])[step % 2], {'a': wings})
            light.box(6, y - 1, 2, 2, WHITE)
            light.dot(6 + step % 2, y + 1, mixed(own, WHITE, 0.4))
    body.save(folder, 'sNovaArcade_Post')
    light.save(folder, 'sNovaArcade_Post_Light')


def pizza(folder):
    """On its board, as somebody carries it."""
    shades = {'k': LINE, 'w': WOOD[4], 'W': WOOD[2], 'c': 'd8923c', 'C': 'f0b85c', 'y': 'f8dc78', 'r': 'c43c28', 'g': '58923c'}
    board = Picture(13, 9)
    board.rows(0, 0, ['   kkkkkkk   ', ' kkccCCCcckk ', 'kccyyryygycck', 'kCyryyyyyrCck', 'kcyygyryyyyck', 'kWccyyyygccWk', ' kkcccccccckk'[:13], '  kkwwwwwkk  ', '    kkkkk    '], shades)
    board.save(folder, 'sNovaArcade_Pizza')


def glint(folder):
    """What a prize behind the glass of the claw shows when it catches the light, small, larger and large."""
    shine = Picture(5, 5, 3)
    for i, rows in enumerate((['', '', '  w'], ['', '  y', ' ywy', '  y'], ['  y', '  w', 'ywwwy', '  w', '  y'])):
        shine.frame = i
        shine.rows(0, 0, rows, {'w': WHITE, 'y': 'fff0b0'})
    shine.save(folder, 'sNovaArcade_Glint')


def hall(folder):
    """The mat, the ground on which the racers stand, and what one reaches over the bar."""
    Picture(48, 52).save(folder, 'sNovaArcade_Reach')

    mat = Picture(48, 18)
    mat.box(0, 0, 48, 18, LINE)
    mat.box(1, 1, 46, 16, LEATHER[1])
    mat.edge(3, 3, 42, 12, BRASS[3])
    mat.box(5, 5, 38, 8, LEATHER[2])
    for k in range(7):
        mat.box(9 + 5 * k, 8, 2, 2, BRASS[4])
    mat.save(folder, 'sNovaArcade_Mat')

    ground = Picture(32, 50, 4)
    for i, own in enumerate((SCARLET, LIME, SKY, VIOLET)):
        ground.frame = i
        ground.box(0, 0, 32, 50, LINE)
        ground.box(1, 1, 30, 48, STONE[1])
        for row in range(48):
            for column in range(30):
                if (row + column) % 6 == 0 and row % 3 == 0:
                    ground.dot(1 + column, 1 + row, STONE[3])
        ground.edge(1, 1, 30, 48, mixed(own, GLASS, 0.35))
    ground.save(folder, 'sNovaArcade_Ground')


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    folder.mkdir(parents=True, exist_ok=True)
    for paint in (pinball, racer, stage, prints, plates, rain, tables, prizes, post, pizza, glint, hall):
        paint(folder)


if __name__ == '__main__':
    main()
