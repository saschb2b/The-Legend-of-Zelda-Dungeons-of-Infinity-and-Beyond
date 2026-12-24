"""Stones for the castle behind the title: courses of them with worn edges, mouldings, windows, and what the rain does to a wall.

A wall is painted in tones first, numbers that count the colours of STONE. So what lies on it can make it darker and lighter."""
import math

from painting import blend, chance, colour, colours, layers, mix, noise, smooth, tone_of

STONE = colours('383028', '605840', '787058', 'a09878', 'c0b088', 'e0d0c0', 'f8f8f0')  # from dark to light
IRON = colours('171717', '292829', '525152', '636163', '9c9a9c')
MOSS = colours('26322a', '344034', '396339', '4c7040')
FIRE = colours('d8571f', 'f8a828', 'ffd639', 'fbff86')
BLACK = colour('100e10')


def rounded(x, y, left, top, right, bottom, radius):
    """How far a place is inside of a box with round corners, and which way its next edge lies."""
    across, down = x - (left + right) / 2, y - (top + bottom) / 2
    over, under = abs(across) - (right - left) / 2 + radius, abs(down) - (bottom - top) / 2 + radius
    side, end = (1 if across > 0 else -1), (1 if down > 0 else -1)
    if over > 0 and under > 0:
        far = math.hypot(over, under)
        return radius - far, side * over / far, end * under / far
    if over > under:
        return radius - over, side, 0
    return radius - under, 0, end


def lit_edge(inside, across, down, wide=1.5):
    """Edges are worn and lighter, most of all those towards the light, and the ones that look down are dark."""
    near = 1 - smooth(0.30, wide, inside)
    return near * (0.30 - 0.95 * down - 0.45 * across)


class Courses:
    """Rows of cut stones. Some of them are two rows high. `around`: the wall begins anew at its right end."""

    def __init__(self, width, height, salt, course=6, longest=12, dark=0.0, around=False):
        self.width, self.salt, self.course, self.around = width, salt, course, around
        self.rows = []
        for row in range(math.ceil(height / course) + 1):
            left, stones, number = -chance(row, salt, 1) * longest, [], 0
            first = left
            while left < width + (first if around else 0) - 0.01:
                length = longest - 4 + 5 * chance(row, number, salt + 2)
                tone = (3.0 if chance(row, number, salt + 3) > 0.30 + dark else 2.35) + 0.5 * (chance(row, number, salt + 4) - 0.5)
                tall = row % 2 == 0 and chance(row, number, salt + 6) < 0.13
                stones.append([left, left + length, number, tone, tall])
                left += length
                number += 1
            if around:
                times = width / (left - first)
                for stone in stones:
                    stone[0], stone[1] = first + (stone[0] - first) * times, first + (stone[1] - first) * times
            self.rows.append(stones)

    def at(self, x, y):
        """How far inside of its stone a place is, which way the edge lies, and which stone that is: its row, its number, its tone, and how
        far beside its middle this is."""
        row, best = int(y // self.course), (-9, 0, 0, 0, 0, 2, 0)
        for level in (row - 1, row):
            if not 0 <= level < len(self.rows):
                continue
            for left, right, number, tone, tall in self.rows[level]:
                if level < row and not tall:
                    continue
                for turn in ((0, self.width, -self.width) if self.around else (0,)):
                    if not left - 1 < x + turn < right + 1:
                        continue
                    top, own = level * self.course, self.salt + 7
                    aside, down = x + turn > (left + right) / 2, y > top + self.course * (1 if tall else 0.5)
                    worn = chance(number * 4 + aside * 2 + down, level, own)
                    inside, across, along = rounded(x + turn, y, left, top, right, top + self.course * (2 if tall else 1), 0.7 + 2.0 * worn ** 3)
                    found = (inside, across, along, level, number, tone, x + turn - (left + right) / 2)
                    if tall and inside > -0.5:
                        return found
                    if inside > best[0] and level == row:
                        best = found
        return best


class Wall:
    """Tones of a part, with colours where something else than stone is."""

    def __init__(self, part, salt):
        self.part, self.salt = part, salt
        self.tones = [[0.0] * part.columns for _ in range(part.rows)]
        self.joints = [[0.0] * part.columns for _ in range(part.rows)]  # how much of a stone is there
        self.tints = [[0.0] * part.columns for _ in range(part.rows)]
        self.others = [[None] * part.columns for _ in range(part.rows)]

    def around(self, left, top, right, bottom):
        """Every pixel of a box, with its place."""
        part, fine = self.part, self.part.sheet.fine
        for row in range(max(int(top * fine), 0), min(int(math.ceil(bottom * fine)), part.rows)):
            for column in range(max(int(left * fine), 0), min(int(math.ceil(right * fine)), part.columns)):
                yield row, column, part.at(column), part.at(row)

    def lay(self, courses):
        salt, repeats = self.salt, courses.around
        width = self.part.width
        for row, column, x, y in self.around(0, 0, width, self.part.height):
            # No edge is straight.
            bent_x = x + 0.75 * (noise(x / 3, y / 2.4, salt + 20, width // 3 if repeats else 0) - 0.5) + 0.30 * (noise(x, y / 0.9, salt + 21, width if repeats else 0) - 0.5)
            bent_y = y + 0.65 * (noise(x / 3, y / 2.4, salt + 22, width // 3 if repeats else 0) - 0.5) + 0.30 * (noise(x, y / 0.9, salt + 23, width if repeats else 0) - 0.5)
            inside, across, down, level, number, tone, aside = courses.at(bent_x % width if repeats else bent_x, max(bent_y, 0))
            stone = smooth(0.16, 0.62, inside)
            broad, fine = layers(aside / 6 + number * 7, y / 4, salt + 24, 3) - 0.5, noise(x * 1.5, y * 1.5, salt + 27, width * 3 // 2 if repeats else 0) - 0.5
            tone += 1.05 * broad + 0.42 * fine + lit_edge(inside, across, down)
            # Holes that the weather has made
            pit = smooth(0.74, 0.86, noise(x / 1.0, y / 0.9, salt + 28, width if repeats else 0)) * (0.3 + 0.7 * chance(level, number, salt + 9))
            tone -= 0.75 * pit
            if chance(level, number, salt + 10) < 0.16:  # it has a crack
                begin, slant = chance(level, number, salt + 11), chance(level, number, salt + 12) - 0.5
                line = aside - (begin - 0.5) * 6 - slant * 1.4 * (y - level * courses.course) - 1.5 * (noise(y / 1.3, number, salt + 13) - 0.5)
                tone -= 1.3 * (1 - smooth(0.10, 0.34, abs(line))) - 0.35 * (1 - smooth(0.15, 0.40, abs(line - 0.45)))
            self.tones[row][column] = mix(0.55 + 0.7 * (noise(x / 1.4, y / 1.4, salt + 29) - 0.3), tone, stone)
            self.joints[row][column] = stone
            self.tints[row][column] = chance(level, number, salt + 8) - 0.5

    def moulding(self, y, high=4.0, every=13, repeats=False):
        """A round band of stone all along, with its shadow below."""
        salt, width = self.salt + 40, self.part.width
        count = max(round(width / every), 1)
        for row, column, x, at_y in self.around(0, y - 0.5, width, y + high + 3.5):
            down = at_y - y + 0.35 * (noise(x / 4, y, salt, width // 4 if repeats else 0) - 0.5)
            if down < 0:
                self.tones[row][column] -= 0.4 * smooth(-0.5, 0, down)
                continue
            if down > high:
                self.tones[row][column] -= 1.9 * (1 - smooth(0, 3.0, down - high)) ** 1.5
                continue
            part = down / high
            tone = 3.9 + 0.9 * smooth(0, 0.14, part) - 1.0 * smooth(0.22, 0.45, part) - 0.8 * smooth(0.5, 0.86, part) - 1.6 * smooth(0.84, 1.0, part)
            tone += 1.0 * (layers(x / 4, at_y / 1.8, salt + 1, 4, width // 4 if repeats else 0) - 0.5)
            worn = smooth(0.70, 0.88, noise(x / 2.0, y, salt + 4, width // 2 if repeats else 0)) * (1 - smooth(0.05, 0.35, part))
            joint = abs(((x / width * count + 0.3 * chance(int(x / width * count), y, salt + 5)) % 1) - 0.15) * width / count
            self.tones[row][column] = tone - 1.3 * worn - 1.6 * (1 - smooth(0.12, 0.42, joint))
            self.joints[row][column] = 1
            self.tints[row][column] = 0.2 * (chance(int(x / width * count), y, salt + 6) - 0.5)

    def slit(self, x, y, high=9.0):
        """For archers: a narrow hole between dressed stones."""
        middle = x + 1
        for row, column, at_x, at_y in self.around(x - 2.5, y - 3, x + 4.5, y + high + 2.5):
            hole = rounded(at_x, at_y, middle - 0.85, y, middle + 0.85, y + high, 0.8)[0]
            frame, across, down = rounded(at_x, at_y, middle - 2.3, y - 1.8, middle + 2.3, y + high + 1.3, 0.7)
            if frame > 0:
                there = smooth(0, 0.35, frame)
                tone = 3.75 + lit_edge(frame, across, down) + 0.6 * (noise(at_x, at_y, self.salt + 50) - 0.5)
                tone -= 1.0 * (1 - smooth(0.1, 0.3, abs(at_y - y - high / 2))) + 0.8 * (1 - smooth(0, 0.7, -hole))
                self.tones[row][column] = mix(self.tones[row][column] - 0.8 * (1 - there), tone, there)
                self.joints[row][column] = mix(self.joints[row][column], 1, there)
            elif frame > -1.2:
                self.tones[row][column] -= 0.6 * (1 + frame / 1.2)
            if hole > -0.2:
                # One of its sides catches some light.
                self.others[row][column] = (blend(BLACK, STONE[1], 0.75 * smooth(0.1, -0.9, at_x - middle) * smooth(0, 2, at_y - y)), smooth(-0.2, 0.2, hole))

    def window(self, x, y, wide=7.0, high=12.0):
        """With a pointed arch, a cross of stone and small panes in lead. Somebody has a light on."""
        middle, half, spring = x + wide / 2, wide / 2, y + 5.0

        def inside_of(at_x, at_y, more):
            """How far a place is inside of its arch, made larger by `more`."""
            aside = abs(at_x - middle)
            if at_y > spring:
                return min(half + more - aside, y + high + more - at_y)
            radius = wide * 1.02 + more
            return radius - math.hypot(aside + wide * 1.02 - half, at_y - spring)
        for row, column, at_x, at_y in self.around(x - 3, y - 4.5, x + wide + 3, y + high + 4):
            hole, frame = inside_of(at_x, at_y, 0), inside_of(at_x, at_y, 1.45)
            sill, sill_x, sill_y = rounded(at_x, at_y, x - 2.0, y + high, x + wide + 2.0, y + high + 1.7, 0.5)
            if frame > -1.3 and sill < 0:
                self.tones[row][column] -= 0.8 * smooth(-1.3, 0, frame)
            if frame > 0:
                there = smooth(0, 0.35, frame)
                # Light on its upper left side, and the depth of the wall around the panes
                lit = 0.6 if at_y < spring else 0.35 * (1 if at_x < middle else -0.4)
                tone = 4.3 + lit * (1 - smooth(0.2, 0.9, frame)) + 0.5 * (noise(at_x * 1.2, at_y * 1.2, self.salt + 51) - 0.5) - 1.4 * (1 - smooth(0, 0.5, -hole))
                self.tones[row][column] = mix(self.tones[row][column], tone, there)
                self.joints[row][column] = 1
            if sill > 0:
                self.tones[row][column] = mix(self.tones[row][column], 4.6 + lit_edge(sill, sill_x, sill_y, 0.8), smooth(0, 0.3, sill))
                self.joints[row][column] = 1
                self.others[row][column] = None
                continue
            if -1.3 < sill <= 0 and at_y > y + high + 1.5:
                self.tones[row][column] -= 0.9 * (1 + sill / 1.3)
            if hole > -0.15:
                deep = (at_y - y) / high
                shine = 0.75 + 1.75 * math.exp(-((at_x - middle) / 2.6) ** 2 - ((deep - 0.52) / 0.36) ** 2) + 0.7 * (noise(at_x / 1.3, at_y / 1.3, self.salt + 52) - 0.5)
                pane = tone_of(FIRE, min(shine * smooth(-0.2, 1.1, hole) + 0.1, 2.75))
                # Lead between the panes, and the cross
                lead = min(abs((at_x - middle + at_y * 0.8) % 2.4 - 1.2), abs((at_x - middle - at_y * 0.8) % 2.4 - 1.2))
                pane = blend(pane, colour('7a3412'), 0.55 * (1 - smooth(0.05, 0.28, lead)))
                bar = min(abs(at_x - middle) - 0.36, abs(at_y - y - 6.3) - 0.36)
                pane = blend(colour('241a14'), pane, smooth(0, 0.30, bar))
                self.others[row][column] = (pane, smooth(-0.15, 0.2, hole))

    def weather(self, water, repeats=False):
        """Rain has run down from the edges, and moss grows where it is wet. `water` is the row that meets the water."""
        salt, width = self.salt + 60, self.part.width
        moss = [[0.0] * self.part.columns for _ in range(self.part.rows)]
        for row, column, x, y in self.around(0, 0, width, self.part.height):
            low, joint = water - y, self.joints[row][column]
            run = smooth(0.52, 0.80, noise(x / 2.0, 0, salt, width // 2 if repeats else 0)) * smooth(0.25, 0.70, noise(x / 2.0, y / 15, salt + 1, width // 2 if repeats else 0))
            tone = self.tones[row][column] - 0.75 * run
            ragged = 2.6 * (layers(x / 6, 0, salt + 2, 3, width // 6 if repeats else 0) - 0.5)
            tone -= 0.9 * (1 - smooth(0, 7, low + ragged)) + 1.0 * (1 - smooth(-0.8, 0.8, low + 0.3 * ragged))
            wet = 1.05 - low / 17 + 2.7 * (layers(x / 8, y / 6, salt + 5, 4, width // 8 if repeats else 0) - 0.5) + 0.30 * (1 - joint)
            much = smooth(0.92, 1.22, wet) * smooth(-2.5, 0.5, low)
            self.tones[row][column] = tone
            moss[row][column] = much
        for row, column, x, y in self.around(0, 0, width, self.part.height):
            much = moss[row][column]
            stone = tone_of(STONE, self.tones[row][column])
            tint = 0.10 * self.tints[row][column]
            stone = (stone[0] * (1 + tint), stone[1], stone[2] * (1 - tint))
            if much > 0:
                # Small cushions, lighter on their upper sides
                above = moss[max(row - 2, 0)][column]
                cushion = noise(x * 1.25, y * 1.4, salt + 9, width * 5 // 4 if repeats else 0)
                green = tone_of(MOSS, 0.4 + 1.7 * cushion + 1.0 * max(much - above, 0) + 0.25 * (self.tones[row][column] - 2.5))
                stone = blend(stone, green, min(much * (0.55 + 0.9 * cushion), 1))
            other = self.others[row][column]
            self.part.put(column, row, blend(stone, other[0], other[1]) if other else stone)
