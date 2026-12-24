"""What the tools that paint pictures by numbers have in common: chance, noise, colours, and a sheet with a place for each picture.

Everything is measured in pixels of the game. A sheet has more pixels than that: `fine` of them for one, across and down."""
import math
from functools import lru_cache

from PIL import Image

# --- Numbers that look like chance -----------------------------------------------------------------------------------


def chance(x, y=0, salt=0):
    """A number from 0 to 1 that is always the same for the same place."""
    value = (x * 374761393 + y * 668265263 + salt * 1274126177) & 0xffffffff
    value = ((value ^ (value >> 13)) * 1274126177) & 0xffffffff
    return ((value ^ (value >> 16)) & 0xffffff) / 0xffffff


known = lru_cache(maxsize=1 << 18)(chance)


def smooth(low, high, at):
    part = min(max((at - low) / (high - low), 0), 1)
    return part * part * (3 - 2 * part)


def mix(one, other, part):
    return one + (other - one) * part


def noise(x, y, salt=0, around=0, below=0):
    """Soft hills and valleys from 0 to 1, one in every unit. They begin anew after `around` units across and `below` units down."""
    column, row = math.floor(x), math.floor(y)
    across, down = x - column, y - row
    across, down = across * across * (3 - 2 * across), down * down * (3 - 2 * down)
    right, under = column + 1, row + 1
    if around:
        column, right = column % around, right % around
    if below:
        row, under = row % below, under % below
    top = known(column, row, salt) * (1 - across) + known(right, row, salt) * across
    bottom = known(column, under, salt) * (1 - across) + known(right, under, salt) * across
    return top * (1 - down) + bottom * down


def layers(x, y, salt=0, count=4, around=0, below=0):
    """Such hills with smaller ones on them."""
    value = much = 0
    part, times = 1.0, 1
    for i in range(count):
        value += part * noise(x * times, y * times, salt + i, around * times, below * times)
        much += part
        part *= 0.5
        times *= 2
    return value / much


# --- Colours ---------------------------------------------------------------------------------------------------------
# From 0 to 1


def colour(text):
    return tuple(int(text[i:i + 2], 16) / 255 for i in (0, 2, 4))


def colours(*texts):
    return [colour(text) for text in texts]


def tone_of(ramp, at):
    """Between the colours of a list, from the first one at 0 on."""
    at = min(max(at, 0), len(ramp) - 1)
    i = min(int(at), len(ramp) - 2)
    part = at - i
    one, other = ramp[i], ramp[i + 1]
    return (one[0] + (other[0] - one[0]) * part, one[1] + (other[1] - one[1]) * part, one[2] + (other[2] - one[2]) * part)


def blend(one, other, part):
    return (one[0] + (other[0] - one[0]) * part, one[1] + (other[1] - one[1]) * part, one[2] + (other[2] - one[2]) * part)


# --- Pictures --------------------------------------------------------------------------------------------------------


def byte(value):
    return min(max(int(value * 255 + 0.5), 0), 255)


class Sheet:
    def __init__(self, width, height, fine):
        self.width, self.height, self.fine = width, height, fine
        self.image = Image.new('RGBA', (width * fine, height * fine), (0, 0, 0, 0))
        self.pixels = self.image.load()
        self.parts = {}

    def part(self, name, x, y, width, height):
        assert x + width <= self.width and y + height <= self.height, name
        self.parts[name] = (x, y, width, height)
        return Part(self, x, y, width, height)

    def go_on(self, name, across, down, beside=7):
        """A picture that is repeated goes on for some pixels beyond its own part, on both sides across, down or both. The view gives round
        edges to what stands where nothing is beside it (view/floor_shaders.h)."""
        x, y, width, height = (value * self.fine for value in self.parts[name])
        beside *= self.fine
        for row in range(max(-beside * down, -y), min(height + beside * down, self.image.height - y)):
            for column in range(max(-beside * across, -x), min(width + beside * across, self.image.width - x)):
                if not (0 <= column < width and 0 <= row < height):
                    self.pixels[x + column, y + row] = self.pixels[x + column % width, y + row % height]

    def spread(self):
        """Gives the colour of its neighbour to what is empty beside a picture, so that no dark line comes from there when it is made smaller."""
        width, height, pixels = self.image.width, self.image.height, self.pixels
        for _ in range(2):
            found = []
            for y in range(height):
                for x in range(width):
                    if pixels[x, y][3] == 0 and pixels[x, y][:3] == (0, 0, 0):
                        for at_x, at_y in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                            if 0 <= at_x < width and 0 <= at_y < height and pixels[at_x, at_y] != (0, 0, 0, 0):
                                found.append((x, y, pixels[at_x, at_y][:3] + (0,)))
                                break
            for x, y, value in found:
                pixels[x, y] = value


class Part:
    """`columns` and `rows` count the pixels of the sheet. at(i) says where the middle of one lies."""

    def __init__(self, sheet, x, y, width, height):
        self.sheet, self.x, self.y, self.width, self.height = sheet, x, y, width, height
        self.columns, self.rows = width * sheet.fine, height * sheet.fine

    def at(self, pixel):
        return (pixel + 0.5) / self.sheet.fine

    def put(self, column, row, colour, there=1.0):
        """Colours are stored as they are."""
        fine = self.sheet.fine
        self.sheet.pixels[self.x * fine + column, self.y * fine + row] = (byte(colour[0]), byte(colour[1]), byte(colour[2]), byte(there))

    def put_multiplied(self, column, row, colour, there):
        """For shaders that expect them multiplied with alpha already."""
        self.put(column, row, (colour[0] * there, colour[1] * there, colour[2] * there), there)

    def fill(self, look):
        """look(x, y) gives the colour of a place and how much of it is there, or None."""
        for row in range(self.rows):
            y = self.at(row)
            for column in range(self.columns):
                seen = look(self.at(column), y)
                if seen and seen[1] > 0.002:
                    self.put(column, row, seen[0], seen[1])
