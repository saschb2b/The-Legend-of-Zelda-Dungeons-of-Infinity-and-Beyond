"""How wide a text is in the letters of the game, and how the game breaks its lines. For tools that ask whether something fits."""
from functools import lru_cache
from pathlib import Path

FIRM_SPACE, NARROW_SPACE, SOFT_HYPHEN = '\u00a0', '\u202f', '\u00ad'
MESSAGE_FONT, MESSAGE_WIDTH = 'sFont_Blue', 186  # the box of the game: DialogueBoxW - 14


@lru_cache(maxsize=None)
def widths(font):
    found, here = {}, False
    for line in (Path(__file__).resolve().parent / 'letter_widths.txt').read_text(encoding='utf-8').splitlines():
        if line.startswith('font '):
            here = line[5:] == font
        elif here:
            width, _, letters = line.partition(' ')
            found.update(dict.fromkeys(letters, int(width)))
    found[FIRM_SPACE] = found[' ']
    found[NARROW_SPACE] = -(-found[' '] // 2)
    found[SOFT_HYPHEN] = 0
    return found


def missing(text, font):
    """The letters that this font does not have."""
    return sorted({letter for letter in text if letter not in widths(font) and letter != '\n'})


def width(text, font=MESSAGE_FONT):
    return sum(widths(font).get(letter, 0) for letter in text)


def split(sentence, font, room):
    """SplitSentenceToArray (scripts/__String.gml): a line ends at the last space before it would be as wide as its room."""
    lines, line = [], None
    for word in sentence.split(' '):
        longer = word if line is None else f'{line} {word}'
        if line is not None and width(longer, font) >= room:
            lines.append(line)
            line = word
        else:
            line = longer
    return lines + [line]


def ends_sentence(text):
    return (text.rstrip('»“”' + FIRM_SPACE + NARROW_SPACE) or text[:1])[-1:] in tuple('.!?…')


def sentence_end(line):
    """NovaMessage_SentenceEnd: where the last sentence in a line ends, or the line."""
    return next((end for end in range(len(line), 0, -1) if (end == len(line) or line[end] == ' ') and ends_sentence(line[:end])), len(line))


def break_lines(text, font=MESSAGE_FONT, room=MESSAGE_WIDTH, left=3):
    """NovaMessage_BreakLines: a page ends with a sentence if one ends in its last line. `left` lines of the first page are free."""
    lines = []
    while True:
        rest = split(text, font, room)
        if len(rest) <= left:
            return lines + rest
        rest[left - 1] = rest[left - 1][:sentence_end(rest[left - 1])]
        for line in rest[:left]:
            lines.append(line)
            text = text[len(line) + 1:]
        left = 3


def message(text, font=MESSAGE_FONT, room=MESSAGE_WIDTH, centred=False):
    """NovaWords_Lines: the lines of a message, three on a page. On a sign the first page is `centred` if it is a single line."""
    lines = []
    for page in text.split('\n\n'):
        lines += [''] * (-len(lines) % 3)
        parts = page.split('\n')
        for part in parts:
            most = room + (2 if len(parts) > 1 else 0)
            lines += [part] if width(part, font) <= most else break_lines(part, font, room, 3 - len(lines) % 3)
        if centred and len(lines) == 1:
            lines.insert(0, '')
    return lines


def left_alone(text):
    """The last word or two of a sentence that a message turns the page for, as "Gouda!". Nothing if there are none."""
    lines = message(text)
    for at in range(3, len(lines), 3):
        words = ' '.join(lines[at:at + 3]).split(' ')
        ends = [' '.join(words[:count]) for count in (1, 2) if ends_sentence(' '.join(words[:count]))]
        if ends and lines[at - 1] and not ends_sentence(lines[at - 1]):
            return ends[0]
    return ''
