"""What the scripts for the pictures of the arcade's hall share: the colours, and a picture with several frames side by side."""
from PIL import Image

# --- Colours, from dark to light -------------------------------------------------------------------------------------
# Those of the author's machines
TURQUOISE = ['012d2b', '00403e', '0b5954', '18867d', '369e93', '42beb1']
PINK = ['3a0a13', '4d0d1c', '6b273c', 'aa4465', 'de648f', 'e884ba']
RED = ['421100', '541600', '761c00', 'a62a08', 'b94429', 'e0683f']
GREEN = ['162b03', '1e3d03', '32550f', '51811d', '6e993b', '85b848']
PURPLE = ['240a1f', '330d2c', '491b41', '702e66', '894b81', 'a55b9c']
BLUE = ['0a1740', '122458', '1c3a80', '2a5cb4', '4a86d8', '86bcf4']
WOOD = ['231109', '3a2114', '5a3520', '7e5030', 'a06e44', 'c8965e']
BRASS = ['4a2c08', '7a4c0c', 'b07818', 'dd9a19', 'ffbc3a', 'ffe08a']
STONE = ['15131f', '221f33', '322e4a', '464064', '5d567e', '7d769c']
LEATHER = ['2e0610', '4d0a16', '761420', 'a02430', 'c84848', 'e88070']
IRON = ['16131c', '2a2621', '353535', '4b4b4b', '585858', '8a8a92']
LINE, SHADE, GLASS = '1a1016', '2a2621', '120e24'
BODIES = [TURQUOISE, PINK, RED, GREEN, PURPLE, BLUE]
# What shines
MAGENTA, CYAN, AMBER, WHITE = 'ff4fd0', '46f0e4', 'ffb840', 'fff6e0'
LIME, SCARLET, VIOLET, SKY = '9cf04c', 'ff4a3c', 'b070ff', '58a8ff'
SHINING = [CYAN, MAGENTA, AMBER, LIME, VIOLET, SKY]


def colour(text, alpha=255):
    return tuple(int(text[i:i + 2], 16) for i in (0, 2, 4)) + (alpha,)


def mixed(one, other, part):
    a, b = colour(one), colour(other)
    return '%02x%02x%02x' % tuple(round(a[i] + (b[i] - a[i]) * part) for i in range(3))


LETTERS = {
    'C': 'aaa/a  /a  /a  /a  /a  /aaa', 'U': 'a a/a a/a a/a a/a a/a a/aaa', 'O': 'aaa/a a/a a/a a/a a/a a/aaa',
    'H': 'a  a/a  a/a  a/aaaa/a  a/a  a/a  a', 'P': 'aaa/a a/a a/aaa/a  /a  /a  ', ' ': ' / / / / / / ',
}


class Picture:
    def __init__(self, wide, high, frames=1):
        self.wide, self.high, self.frames, self.frame = wide, high, frames, 0
        self.image = Image.new('RGBA', (wide * frames, high), (0, 0, 0, 0))

    def dot(self, x, y, text, alpha=255):
        if text and 0 <= x < self.wide and 0 <= y < self.high:
            self.image.putpixel((self.frame * self.wide + x, y), colour(text, alpha))

    def box(self, x, y, wide, high, text):
        for row in range(y, y + high):
            for column in range(x, x + wide):
                self.dot(column, row, text)

    def edge(self, x, y, wide, high, text):
        """Only its outline."""
        self.box(x, y, wide, 1, text)
        self.box(x, y + high - 1, wide, 1, text)
        self.box(x, y, 1, high, text)
        self.box(x + wide - 1, y, 1, high, text)

    def panel(self, x, y, wide, high, ramp, line=LINE):
        """A board: light above and at the left, dark below."""
        self.box(x, y, wide, high, ramp[2])
        self.box(x + 1, y + 1, wide - 2, 1, ramp[4])
        self.box(x + 1, y + 1, 1, high - 2, ramp[3])
        self.box(x + 1, y + high - 2, wide - 2, 1, ramp[1])
        self.edge(x, y, wide, high, line)

    def rows(self, x, y, text, colours):
        """A small drawing: one letter for a pixel, a space for nothing."""
        for row, line in enumerate(text):
            for column, letter in enumerate(line):
                if letter != ' ':
                    self.dot(x + column, y + row, colours[letter])

    def write(self, x, y, words, text):
        for letter in words:
            rows = LETTERS[letter].split('/')
            self.rows(x, y, rows, {'a': text})
            x += len(rows[0]) + 2

    def oval(self, x, y, wide, high, text):
        """In a box of that size."""
        for row in range(high):
            for column in range(wide):
                across, down = (column + 0.5) * 2 / wide - 1, (row + 0.5) * 2 / high - 1
                if across * across + down * down <= 1:
                    self.dot(x + column, y + row, text)

    def save(self, folder, name):
        self.image.save(folder / f'{name}.png', optimize=True)
