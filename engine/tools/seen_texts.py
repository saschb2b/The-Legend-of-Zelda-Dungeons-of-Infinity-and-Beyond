"""What tour.py --language finds on its pictures. In the made-up language (translations.py) every vowel has an accent and every text begins with « and ends
with ». So a plain vowel belongs to a text that stands in no file. In every language a box shows what is cut off or lies over something else."""
import re
from collections import namedtuple
from functools import lru_cache
from pathlib import Path

Line = namedtuple('Line', 'step target width height left top right bottom text')
LINE = re.compile(r'\[text\] (\d+) (-?\d+) (\d+) (\d+) (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) (.*)')
WORD = re.compile(r"[^\W\d_]+")
PLAIN = re.compile('[aeiouyAEIOUY]')
STAYS = Path(__file__).with_name('written_texts.txt')
# The same in every language: names of people and things that are no words, and what stands on keys and buttons
NAMES = set('Link Zelda Hyrule Dungeons of Infinity and Beyond Nintendo PlayStation Xbox Steam GitHub PortMaster MB'.split())
BOX = re.compile(r' asks |dialogue|menu message')  # what the stage says while a box lies over the page or the room


@lru_cache(maxsize=None)
def words_that_stay():
    """Those of written_texts.txt, which nobody translates."""
    return {word.lower() for line in STAYS.read_text(encoding='utf-8').splitlines() if line.startswith('  ') for word in WORD.findall(line)}


def lines(told):
    """The lines on every picture that can be seen there. A text with a shadow or an edge is drawn several times and counts once."""
    found = {}
    for one in LINE.findall(told):
        line = Line(*map(int, one[:4]), *map(float, one[4:8]), one[8])
        if line.text.strip():
            found.setdefault((line.step, line.target, line.text, round(line.left / 6), round(line.top / 6)), line)
    kept = []
    for line in found.values():
        if any(near(line, other) for other in kept[-12:]):
            continue
        if kept and goes_on(kept[-1], line):
            kept[-1] = kept[-1]._replace(right=line.right, text=kept[-1].text + line.text)
        else:
            kept.append(line)
    return kept


def near(a, b):
    return (a.step, a.target, a.text) == (b.step, b.target, b.text) and abs(a.left - b.left) < 6 and abs(a.top - b.top) < 6


def goes_on(a, b):
    """A heading is drawn in pieces where two of its letters come closer together."""
    high = a.bottom - a.top
    return (a.step, a.target) == (b.step, b.target) and abs(a.top - b.top) < 0.2 and abs(a.bottom - b.bottom) < 0.2 and -0.3 * high < b.left - a.right < 0.02 * high


def plain_words(text, known=()):
    """Words with plain vowels. A single letter is a key, or one of those with which somebody writes a name. The original writes what is `known` in capitals, too."""
    stays = words_that_stay() | {word.lower() for word in known}
    return [word for word in WORD.findall(text) if len(word) > 1 and PLAIN.search(word) and word not in NAMES and word.lower() not in stays]


def letters_of(line):
    """From where to where its letters go. Its box is higher, and in large ones that is much."""
    high = line.bottom - line.top
    return line.top + 0.12 * high, line.bottom - 0.15 * high


def over(a, b):
    """Whether the letters of one of these lines lie over those of the other."""
    wide = min(a.right, b.right) - max(a.left, b.left)
    (a_top, a_bottom), (b_top, b_bottom) = letters_of(a), letters_of(b)
    return wide > 2 and min(a_bottom, b_bottom) - max(a_top, b_top) > 0.25 * min(a_bottom - a_top, b_bottom - b_top)


def pairs_over(seen, box):
    """Which lines lie over one another. With a `box` over the page whatever comes before its lines is covered."""
    found = [(i, j) for i, a in enumerate(seen) for j, b in enumerate(seen[i + 1:], i + 1) if a.target == b.target and a.text != b.text and over(a, b)]
    begins = min((j for _, j in found), default=0) if box else 0
    return [(seen[i], seen[j]) for i, j in found if i >= begins]


def judge(told, pictures, size, made_up=True, known=(), states=None, presses=()):
    """`pictures` are the names of the steps, `size` that of the window, `made_up` whether this is the made-up language, `known` words that may stay as they are,
    and `states` what the stage said at a step."""
    mistakes, by_step = [], {}
    for line in lines(told):
        width, height = (line.width, line.height) if line.width else size
        # What is beside the picture altogether belongs to another room, or to a line that comes later
        if line.right > 0 and line.bottom > 0 and line.left < width and line.top < height:
            by_step.setdefault(line.step, []).append(line._replace(width=width, height=height))
    for step, seen in sorted(by_step.items()):
        name = pictures.get(step, step)
        for line in seen:
            plain = plain_words(line.text, known) if made_up else []
            if plain:
                mistakes.append(f'{name}: in no file: "{line.text}" ({", ".join(plain)})')
            top, bottom = letters_of(line)
            if line.left < -1 or top < -1 or line.right > line.width + 1 or bottom > line.height + 1:
                mistakes.append(f'{name}: cut off: "{line.text}" {line.left:.0f},{line.top:.0f} to {line.right:.0f},{line.bottom:.0f} of {line.width}x{line.height}')
        # Closing the window stops the stage while the question is open. It cannot say
        # "asks" then, but the walk knows which button brought up this picture.
        state = (states or {}).get(step, '')
        closing = not state and next((key for down, key, _ in reversed(presses) if down <= step), '') == 'CLOSE'
        for a, b in pairs_over(seen, closing or BOX.search(state)):
            mistakes.append(f'{name}: over one another: "{a.text}" and "{b.text}"')
    return list(dict.fromkeys(mistakes))
