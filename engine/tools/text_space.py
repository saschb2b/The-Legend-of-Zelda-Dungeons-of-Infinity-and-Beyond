"""Whether a text has space enough where it stands. game/text/en/space.txt says how much there is, measure.py how much its letters need."""
import re
from collections import namedtuple
from fnmatch import fnmatchcase
from functools import lru_cache
from pathlib import Path

import measure
import po

TABLE = Path(__file__).resolve().parents[2] / 'game/text/en/space.txt'
LETTERS, SERIF, SERIF_SIZE, HEADING = 'sNovaLetters', 'sNovaSerif', 56, 18
# `keys` are patterns. With `between` they are texts that stand together: with a space between them, one below the other, or the first in the value of the next.
# No `spaces` for what flows, as every `message` does
Place = namedtuple('Place', 'keys between spaces message')
Space = namedtuple('Space', 'width lines serif')
# What a value is until the game says it: the longest of these texts, or as much as it often is
ONE_OF = {'quality': 'options.hd2d_quality.[2-9]', 'better': 'options.hd2d_quality.[2-9]', 'action': 'options.verbs.[a-z]*'}
OFTEN = {'name': 'Valentin', 'version': '1.2.1', 'item': 'Boomerang', 'reason': 'no space left on it', 'folder': '/games/zelda/saves'}
INSIDE = ' in '
BETWEEN = {' + ': ' ', ' / ': '\n', INSIDE: INSIDE}


def read(text):
    places = []
    for number, line in enumerate(text.splitlines(), 1):
        if not line.strip() or line.startswith('#'):
            continue
        keys, _, spaces = line.partition(' = ')
        try:
            found = [] if spaces in ('flows', 'message') else [Space(int(words[0]), int(words[1]) if len(words) > 1 and words[1] != 'serif' else 1, words[-1] == 'serif') for words in (one.split() for one in spaces.split(','))]
        except (ValueError, IndexError):
            raise po.Mistake(f'{TABLE.name}:{number}: "{line}" is not like KEYS = WIDTH [LINES] [serif], KEYS = flows or KEYS = message') from None
        sign = next((sign for sign in BETWEEN if sign in keys), ',')
        places.append(Place([key.strip() for key in keys.split(sign)], BETWEEN.get(sign, ''), found, spaces == 'message'))
    return places


@lru_cache(maxsize=None)
def places():
    return read(TABLE.read_text(encoding='utf-8'))


@lru_cache(maxsize=None)
def place_of(key):
    return next((place for place in places() if not place.between and any(fnmatchcase(key, pattern) for pattern in place.keys)), None)


def spaces_of(key):
    """The spaces in which this text has to have room. None if nobody has measured them, and an empty list if it can be as long as it likes."""
    place = place_of(key)
    return place.spaces if place else None


def is_message(key):
    """Whether it stands in the box of the game, three lines on a page."""
    place = place_of(key)
    return bool(place) and place.message


def is_measured(key):
    return any(fnmatchcase(key, pattern) for place in places() for pattern in place.keys)


def filled(text, said):
    """The text without its marks, and with something in the place of its values. `said` are the texts of this language by their keys."""
    keep = measure.without_spaces(text)

    def one(match):
        sign, name, _ = match.groups()
        if sign or not name:
            return '*' if keep and match[3] == '*' else '' if sign == '-' else sign or ''
        if '@' in name:
            article, verb = name.split('@')
            word = said.get(f'play.{verb.lower()}_button')  # in the box of the game the lines end as they do with the name of the button
            name = article + word[0] if word else 'MM'
            return '{' + name + '}' if keep else name
        if name in ONE_OF:
            return max((form for key, forms in said.items() if fnmatchcase(key, ONE_OF[name]) for form in forms), key=measure_letters, default='')
        return OFTEN.get(name, '88')
    return measure.marked(po.MARKS.sub(one, text))


def measure_letters(text):
    return measure.width(text, LETTERS)


def lines(text, width):
    """NovaUI_Lines: a line ends before the word that would be too wide."""
    return [line for part in text.split('\n') for line in measure.split(part, LETTERS, width + 1)]


def lacks(text, spaces):
    """What this text lacks in one of these spaces, as the end of a sentence, or ""."""
    for space in spaces:
        if space.serif:
            wide = round(measure.width(text, SERIF) * HEADING / SERIF_SIZE)
        elif space.lines == 1:
            wide = measure_letters(text)
        else:
            rows = lines(text, space.width)
            wide = max(map(measure_letters, rows))
            if len(rows) > space.lines:
                return f'needs {len(rows)} lines of {space.width} pixels, and there are {space.lines}'
        if wide > space.width:
            return f'is {wide} pixels wide, and there is space for {space.width}'
    return ''


def inside(place, said):
    """(key, text) for every text that this place has in the value of another one, which can be the value of a third."""
    pattern, *around = place.keys
    for key in said if all(key in said for key in around) else ():
        if fnmatchcase(key, pattern) and key not in around:
            for text in said[key]:
                for outer in around:
                    before, after = re.split(r'\{\w+\}', said[outer][0], maxsplit=1)
                    text = before + text + after
                yield key, text


def space_for(key, form, spaces):
    if not measure.without_spaces(form):
        return spaces
    if key == 'options.item_messages.sample':
        return [Space(107, 2, False)]  # NovaOptions_DrawOnStage, at 0.8
    # Five square signs. NovaOptions_DrawValue fits them at 95%, the key cap grows with
    # its name (NovaKeyWidth), and the glass fits five 0.9 em signs into 4.4 em.
    if key.startswith(('options.keys.', 'play.glass.')) or fnmatchcase(key, 'options.touch_way.[0-9]'):
        return [Space(60, 1, False)]
    return spaces


def lacking(said):
    """(keys, text, what it lacks) for every text of a language that needs more space than it has, alone or together with others. `said` has the forms of
    each text by its key."""
    for key, forms in said.items():
        spaces = spaces_of(key)
        for form in forms if spaces else ():
            room = space_for(key, form, spaces)
            if missing := lacks(filled(form, said), room):
                yield [key], form, missing
    for place in places():
        if place.between == INSIDE:
            for key, text in inside(place, said):
                content = filled(text, said)
                if place.keys[-1] == 'items.got' and measure.without_spaces(content):
                    # NovaTitle counts the wrapped title. Leave the third line for the description.
                    rows = measure.split(content, measure.MESSAGE_FONT, measure.MESSAGE_WIDTH)
                    if len(rows) > 2:
                        yield [key], text, f'needs {len(rows)} lines for a title, and there are 2'
                        continue
                else:
                    rows = [content]
                for line in rows:
                    if missing := lacks(line, place.spaces):
                        yield [key], text, missing
                        break
        elif place.between and all(key in said for key in place.keys):
            together = place.between.join(max(said[key], key=measure_letters) for key in place.keys)
            if missing := lacks(filled(together, said), place.spaces):
                yield place.keys, together, missing


def too_long(said):
    """[(key, text, what it lacks)] of a language."""
    return [(keys[0], text, missing) for keys, text, missing in lacking(said)]
