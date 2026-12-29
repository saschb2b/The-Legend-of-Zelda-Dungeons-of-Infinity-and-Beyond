"""How wide a text is in the letters of the game, and how the game breaks its lines. For tools that ask whether something fits."""
import re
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
    if '{' in text and without_spaces(text):
        text = re.sub(r'\{([^}]*)\}', r'\1', text)
    return sum(widths(font).get(letter, 0) for letter in text)


# Same table as the engine, including the pairs that may stand on opposite sides of a break.
@lru_cache(maxsize=1)
def line_rules():
    source = (Path(__file__).resolve().parents[1] / 'core/line_words.h').read_text(encoding='utf-8')
    rows = re.findall(r"""{'(.)', "([a-z]*)", U"([^"]*)"}""", source)
    return [(kind, before, re.compile(f'[{signs}]' if signs else '.')) for kind, before, signs in rows]


@lru_cache(maxsize=4096)
def line_rule(sign):
    return next((kind, before) for kind, before, pattern in line_rules() if pattern.match(sign))


def without_spaces(text):
    return any(ord(sign) >= 0x3000 and line_rule(sign)[0] in 'iocp' for sign in text)


def marked(text):
    """The game sees *this* as {this}. Keep its boundaries until we have measured the line."""
    return re.sub(r'(?<!\\)\*([^*\n]+)\*', r'{\1}', text) if without_spaces(text) else text


def line_words(text):
    """As in core/line_words.cpp, a real space belongs to the word after it."""
    start, before = 0, ''
    for match in re.finditer(r'\{[^}]*\}|.', text):
        kind, after = line_rule(match[0][0])
        if kind in before:
            yield text[start:match.start()]
            start = match.start()
        before = after
    yield text[start:]


def split(sentence, font, room):
    """The message box keeps one pixel free. Callers with room for an exact fit give it one more."""
    if without_spaces(sentence):
        lines, line = [], ''
        for word in line_words(sentence):
            if line and width(line + word, font) >= room:
                lines.append(line)
                line = word.removeprefix(' ')
            else:
                line += word
        return lines + [line]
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
    return text.rstrip('»“”」』）】〉》\'"' + FIRM_SPACE + NARROW_SPACE).endswith(tuple('.!?…。！？'))


def thoughts(text):
    """Stop only between words. Keep the author's line breaks inside a sentence, and let a list turn between entries."""
    start = 0
    for match in re.finditer(r'[^\n]+', text):
        part = match[0]
        words = line_words(part) if without_spaces(part) else re.findall(r' *[^ ]+', part)
        at = match.start()
        for word in words:
            at += len(word)
            # As in NovaPassing_Ends, the stop in "B.O. and" does not begin a sentence.
            next_sign = text[at:match.end()].lstrip()[:1]
            if ((ends_sentence(word) and next_sign.upper() == next_sign)
                    or (at == match.end() and word.endswith((':', ')')))):
                yield text[start:at]
                start = at
    if start < len(text):
        yield text[start:]


def message(text, font=MESSAGE_FONT, room=MESSAGE_WIDTH, centred=False, answers=False):
    """NovaWords_Lines. In the flat view the answers need the third line of the last page."""
    lines = []
    pages = text.split('\n\n')
    for index, page in enumerate(pages):
        most = room + (2 if '\n' in page else 0)

        def wrapped(part):
            return [line for piece in part.split('\n')
                    for line in ([piece] if width(piece, font) <= most else split(piece, font, room))]

        lines += [''] * (-len(lines) % 3)
        here = ''
        sentences = list(thoughts(page))
        for number, sentence in enumerate(sentences, 1):
            longer = here + sentence
            limit = 2 if answers and index == len(pages) - 1 and number == len(sentences) else 3
            if here and len(wrapped(longer)) > limit:
                lines += wrapped(here)
                lines += [''] * (-len(lines) % 3)
                longer = sentence.strip()
            here = longer
        lines += wrapped(here)
        if centred and len(lines) == 1:
            lines.insert(0, '')
    return lines


def cut_sentences(text):
    """Where the next page goes on in mid-sentence, even after moving whole sentences to a fresh page."""
    lines = message(text.replace('^', '\n').replace('|', ''))
    for at in range(3, len(lines), 3):
        last = next((line for line in reversed(lines[at - 3:at]) if line), '')
        # A book title may have a short first page to itself. A lower-case continuation still needs a warning.
        if not lines[at - 1] and not lines[at][:1].islower() and not last.endswith(','):
            continue
        if last and not ends_sentence(last) and not last.endswith((':', ')')):
            yield at // 3, last, lines[at]
