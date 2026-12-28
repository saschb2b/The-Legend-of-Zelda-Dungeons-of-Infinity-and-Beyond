"""text: the languages of the game (docs/TEXT.md, for translators docs/TRANSLATING.md).

  text                     every language: how much of it is there, what is new or old, and what is wrong
  text fr                  one language, with every text that somebody has to look at and the line where it stands
  text new it              begins a language: game/text/it.po, with all texts in English and nothing behind them
  text update [fr]         brings the files to today's English: new texts, their order and their notes. What has been translated stays, and a French ! gets
                           the narrow space that belongs before it
  text find WORDS          every text that has these words, in all languages, with where one reads it
  text keep KEY [fr]       the English has changed, and the translations are still right
  text drop KEY [fr]       … and they are not. The game says it in English until somebody has translated it anew
  text xx [FILE]           writes the made-up language: every vowel twice and with an accent, all in « and ». With it one sees what is cut off, and what is in no file

A language is one file. `python3 tools/beyond.py text` ends with 1 if something in it could not be used by the game."""
import re
import sys
from pathlib import Path

sys.path[:0] = [folder for folder in (str(Path(__file__).resolve().parent),) if folder not in sys.path]

import measure  # noqa: E402
import po  # noqa: E402
import text_space  # noqa: E402
import written_texts  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
TEXT = ROOT / 'game/text'

NOT_ONE, ABOVE_ONE = 'nplurals=2; plural=(n != 1);', 'nplurals=2; plural=(n > 1);'
SLAVIC = 'n%10>=2 && n%10<=4 && (n%100<12 || n%100>14) ? 1 : 2'
# The name that a language has for itself, and how it counts. Others can be begun as well, then somebody has to fill these two in.
KNOWN = {
    'ca': ('Català', NOT_ONE), 'cs': ('Čeština', 'nplurals=3; plural=(n==1 ? 0 : n>=2 && n<=4 ? 1 : 2);'), 'da': ('Dansk', NOT_ONE), 'de': ('Deutsch', NOT_ONE),
    'es': ('Español', NOT_ONE), 'et': ('Eesti', NOT_ONE), 'eu': ('Euskara', NOT_ONE), 'fi': ('Suomi', NOT_ONE), 'fr': ('Français', ABOVE_ONE), 'gl': ('Galego', NOT_ONE),
    'hr': ('Hrvatski', f'nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : {SLAVIC});'), 'hu': ('Magyar', NOT_ONE), 'it': ('Italiano', NOT_ONE),
    'ja': ('日本語', 'nplurals=1; plural=0;'), 'ko': ('한국어', 'nplurals=1; plural=0;'),
    'ru': ('Русский', f'nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : {SLAVIC});'),
    'zh-Hans': ('简体中文', 'nplurals=1; plural=0;'), 'zh-Hant': ('繁體中文', 'nplurals=1; plural=0;'),
    'nb': ('Norsk bokmål', NOT_ONE), 'nl': ('Nederlands', NOT_ONE), 'pl': ('Polski', f'nplurals=3; plural=(n==1 ? 0 : {SLAVIC});'), 'pt': ('Português', NOT_ONE),
    'pt-BR': ('Português (BR)', ABOVE_ONE), 'ro': ('Română', 'nplurals=3; plural=(n==1 ? 0 : n==0 || (n%100>0 && n%100<20) ? 1 : 2);'),
    'sk': ('Slovenčina', 'nplurals=3; plural=(n==1 ? 0 : n>=2 && n<=4 ? 1 : 2);'), 'sv': ('Svenska', NOT_ONE), 'tr': ('Türkçe', NOT_ONE),
}
STRICTEST = 'sNovaSerif'  # the font of the headings, which has the fewest letters


# --- The made-up language

ACCENTS = dict(zip('aeiouyAEIOUY', 'áéíóúýÁÉÍÓÚÝ'))
BEGIN = re.compile(r'(\?|\([^()]*\) )?')  # the sign of a question, or who speaks


def has_words(text):
    return any(letter.isalpha() for letter in po.MARKS.sub('', text))


def made_up_text(text, most=9):
    """A short word becomes twice as long, a sentence by a third longer. That is how other languages are. `most`: so many letters one vowel becomes at most."""
    if not has_words(text):
        return text
    plain = po.MARKS.sub('', text)
    letters, vowels = sum(letter.isalpha() for letter in plain), sum(letter in ACCENTS for letter in plain)
    longer = letters * (1 if letters <= 6 else 0.6 if letters <= 12 else 0.5 if letters <= 30 else 0.36)
    times = min(most, max(1, round(longer / vowels)) + 1) if vowels else 1
    parts, at = [], 0
    accents = {letter: accent * times for letter, accent in ACCENTS.items()}
    for mark in po.MARKS.finditer(text):
        article, button, verb = mark.group(0).partition('@')
        parts += [re.sub('[aeiouyAEIOUY]', lambda letter: accents[letter[0]], text[at:mark.start()]), *(
            [re.sub('[aeiouyAEIOUY]', lambda letter: ACCENTS[letter[0]], article), button + verb] if button else [mark.group(0)])]
        at = mark.end()
    parts.append(re.sub('[aeiouyAEIOUY]', lambda letter: accents[letter[0]], text[at:]))
    whole = ''.join(parts)
    begin = BEGIN.match(whole).end()
    return f'{whole[:begin]}«{whole[begin:]}»'  # which every font has


def made_up(entries):
    """The made-up language. Where space.txt knows how much space a text has, it is as long as a translation may be there."""
    said, most = {entry.key: [made_up_text(text) for text in entry.english] for entry in entries}, {}
    english = {entry.key: entry.english for entry in entries}
    while tight := {key for keys, *_ in text_space.lacking(said) for key in keys if most.get(key) != 1}:
        for key in tight:
            most[key] = most.get(key, 9) - 1
            said[key] = [made_up_text(text, most[key]) for text in english[key]]
    return po.File(header=head('xx', '«Máádéé úúp»', NOT_ONE), entries=[po.Entry(entry.key, entry.source, entry.plural, said[entry.key]) for entry in entries])


# --- What is wrong with a translation

class Finding:
    """`kind`: wrong (the game cannot use it, or it would look broken), old, missing, long, or hint."""

    def __init__(self, kind, entry, text):
        self.kind, self.entry, self.text = kind, entry, text

    def __str__(self):
        file = Path(self.entry.file)
        return f'{file.relative_to(ROOT).as_posix() if file.is_relative_to(ROOT) else file}:{self.entry.line}: {self.entry.key}: {self.text}'


def count_of_speakers(text):
    return sum(bool(re.match(r'\([^()]+\) ', page)) for page in text.split('\n\n'))


def pages(text):
    """How many pages it fills in the box, as far as that can be told without its values."""
    plain = text_space.filled(text, {}) if measure.without_spaces(text) else po.MARKS.sub('', text)
    lines = measure.message(re.sub(r'(^|\n\n)\([^()]+\) ', r'\1', plain).replace('^', '\n').replace('|', ''))
    return -(-len(lines) // 3)


def compare_text(text, english):
    """What is wrong with this text beside the English one, and what is only worth a look: two lists."""
    wrong, hints = [f'{fault}' for fault in po.faults(text)], []
    if wrong:
        return wrong, hints
    more, less = po.values(text) - po.values(english), po.values(english) - po.values(text)
    if re.fullmatch(r'\{\w+\}', english):  # a quotation that the author has taken from somebody: every language has something of its own there
        less = set()
    wrong += [f'the English text has no {{{name}}}' for name in sorted(more)] + [f'the English text has no button {{{name}}}' for name in sorted(po.buttons(text) - po.buttons(english))]
    hints += [f'{{{name}}} of the English text is not there' for name in sorted(less)] + [f'the button {{{name}}} is not there' for name in sorted(po.buttons(english) - po.buttons(text))]
    plain, plain_english = po.MARKS.sub('', text), po.MARKS.sub('', english)
    out, out_in_english = (bool(re.search(r'(?<!\\)\*', one)) for one in (text, english))
    if out and not out_in_english:
        wrong.append('no word stands out in the English text, so none can here')
    elif out_in_english and not out:
        hints.append('a word stands out in the English text, and none does here: put *…* around it')
    if text.count('^') != english.count('^') or text.count('|') > english.count('|'):
        wrong.append('"^" ends a title and "|" what is said in passing. They stand where the English text has them')
    elif text.count('|') < english.count('|'):
        hints.append('it lacks a "|". So all of it is said in passing')
    elif re.search(r'[^.!?,。！？，、]\|', text):
        hints.append('what stands before "|" is read by itself, so it ends with a sentence or a comma')
    if count_of_speakers(text) != count_of_speakers(english):
        wrong.append('a page that begins with (Somebody) in English has to begin so here')
    lacks = measure.missing(re.sub('[\\^|]', '', plain), measure.MESSAGE_FONT) + [letter for letter in measure.missing(plain, STRICTEST) if letter.isalpha()]
    if lacks:
        wrong.append(f'the game has no letter {" ".join(lacks)}')
    if text != text.strip() and plain_english == plain_english.strip():
        wrong.append('there is a space or a line end at its begin or end')
    return wrong, hints


def is_too_long(key, text, english):
    """For a text whose space nobody has measured (text_space.py). The walk through all pages with the made-up language shows that they have room for that.
    Nobody has seen what is longer."""
    if text_space.is_measured(key) or not has_words(english) or not has_words(text):
        return False
    room = max(measure.width(line) for line in re.split(r'[\n^|]', po.MARKS.sub('', made_up_text(english))))
    if '\n\n' in english or room > 3 * measure.MESSAGE_WIDTH:  # a text of several pages
        return pages(text) > pages(made_up_text(english))
    return sum(measure.width(line) for line in re.split(r'[\n^|]', po.MARKS.sub('', text))) > sum(
        measure.width(line) for line in re.split(r'[\n^|]', po.MARKS.sub('', made_up_text(english))))


def form_count(language):
    found = re.match(r'\s*nplurals\s*=\s*(\d+)', language.field('Plural-Forms'))
    return int(found.group(1)) if found else 0


def look_at(language, english):
    """All findings of a language's file. `english` are the entries of game/text/en."""
    found, known, head_line = [], {entry.key: entry for entry in english}, po.Entry('', line=1, file=language.path)
    said = {}
    if language.field('Language') != Path(language.path).stem:
        found.append(Finding('wrong', head_line, f'its head needs "Language: {Path(language.path).stem}"'))
    if not language.field('X-Language-Name'):
        found.append(Finding('wrong', head_line, 'its head needs "X-Language-Name: " and the name that the language has for itself'))
    forms = form_count(language)
    for entry in language.entries:
        if entry.key not in known:
            found.append(Finding('hint', entry, 'the game has no such text any more'))
            continue
        if entry.key in said:
            found.append(Finding('wrong', entry, f'it stands there twice, also in line {said[entry.key].line}'))
            continue
        said[entry.key] = entry
        if not any(entry.texts):
            continue
        source = known[entry.key]
        if source.plural is not None and len(entry.texts) != forms:
            found.append(Finding('wrong', entry, f'it needs {forms or "a line Plural-Forms in the head of the file, and as many"} forms'))
            continue
        if not all(entry.texts):
            found.append(Finding('wrong', entry, 'one of its forms is empty'))
            continue
        longest = max(source.english, key=len)
        for form, text in enumerate(entry.texts):
            wrong, hints = compare_text(text, source.english[min(form, len(source.english) - 1)])
            found += [Finding('wrong', entry, one) for one in wrong] + [Finding('hint', entry, one) for one in hints]
            if not wrong and is_too_long(entry.key, text, longest):
                found.append(Finding('long', entry, f'"{text}" is longer than there is room for sure. Look at it in the game, or find a shorter word for "{longest}"'))
        if is_old(entry, source):
            found.append(Finding('old', entry, f'the English was "{entry.source}" and is now "{source.source}"'))
    texts = {key: entry.texts for key, entry in said.items() if key in known and any(entry.texts)}
    for key in filter(text_space.is_message, texts):
        for alone in sorted({measure.left_alone(text_space.filled(text, texts)) for text in texts[key]} - {''}):
            found.append(Finding('hint', said[key], f'"{alone}" stands on a page of its own. Say it a little shorter, or let the next page begin before that sentence, with an empty line'))
    for key, text, lacks in text_space.too_long(texts):
        found.append(Finding('long', said[key], '"{}" {}'.format(text.replace('\n', ' / '), lacks)))
    lines = {entry.key: entry for entry in language.entries}
    for entry in english:
        if entry.key not in said or not any(said[entry.key].texts):
            found.append(Finding('missing', lines.get(entry.key, po.Entry(entry.key, line=0, file=language.path)), f'"{entry.source}"'))
    return found


def is_old(entry, source):
    return 'fuzzy' in entry.flags or entry.source != source.source or (source.plural is not None and entry.plural != source.plural)


# --- Spaces at which no line ends. Nobody has to know how to write them: `text update` makes them of plain ones

FIRM, NARROW = '\u00a0', '\u202f'


def spaced(code, text):
    """A text in which no line ends between a number and its unit, and in French none before a sign."""
    if code == 'fr':
        text = re.sub(' ([!?;]+)', NARROW + r'\1', text).replace(' :', FIRM + ':').replace('« ', '«' + FIRM).replace(' »', FIRM + '»')
    return re.sub(r'(?<=[\d}]) (?=(%|€|[KMG][Bo]|h|min|Min\.|Std\.|nits|Nits)(?!\w))', FIRM, text)


# --- The files

def head(code, name, rule):
    return (f'Language: {code}\nX-Language-Name: {name}\nX-Translators: \nPlural-Forms: {rule}\nMIME-Version: 1.0\nContent-Type: text/plain; charset=UTF-8\n'
            'Content-Transfer-Encoding: 8bit\n')


def updated(language, english):
    """The file with today's texts, in the order of the English ones. What was translated from another English is marked as `fuzzy`, as editors for translators
    do it, and shows what the English was. Texts that the game does not have any more go."""
    said, forms = {entry.key: entry for entry in language.entries}, form_count(language) or 2
    entries = []
    for source in english:
        before = said.get(source.key)
        texts = before.texts if before and any(before.texts) else [''] * (forms if source.plural is not None else 1)
        texts = [spaced(language.field('Language'), text) for text in texts]
        flags, was = [flag for flag in before.flags if flag != 'fuzzy'] if before else [], None
        if before and any(before.texts) and is_old(before, source):
            flags, was = ['fuzzy', *flags], before.was if 'fuzzy' in before.flags and before.source == source.source else before.source
        entries.append(po.Entry(source.key, source.source, source.plural, texts, source.notes, before.remarks if before else [], flags, was=was))
    return po.File(language.path, language.header, entries, language.remarks)


def files():
    return sorted(TEXT.glob('*.po'), key=lambda path: path.stem.lower())


def path_of(code):
    given = Path(code)
    path = given if given.suffix == '.po' else TEXT / f'{code}.po'
    if not path.is_file():
        there = ', '.join(file.stem for file in files()) or 'none yet'
        raise po.Mistake(f'There is no language {code}. There are: {there}. `text new {code}` begins one.')
    return path


KINDS = (('wrong', 'cannot be used'), ('missing', 'missing'), ('old', 'old'), ('long', 'too long'), ('hint', 'worth a look'))


def show_all(english):
    wrong = 0
    print(f'English: {len(english)} texts, {sum(len(" ".join(entry.english).split()) for entry in english)} words')
    for path in files():
        language = po.read(path)
        found = look_at(language, english)
        count = {kind: len({finding.entry.key for finding in found if finding.kind == kind}) for kind, _ in KINDS}
        wrong += count['wrong']
        there = len(english) - count['missing']
        rest = ', '.join(f'{count[kind]} {word}' for kind, word in KINDS if count[kind])
        print(f'{path.stem} {language.field("X-Language-Name")}: {100 * there // len(english)} %{", " + rest if rest else ""}{"" if language.in_the_game else ", not in the game"}')
        print(*(f'  {finding}' for finding in found if finding.kind == 'wrong'), sep='\n', end='\n' if count['wrong'] else '')
    in_scripts = written_texts.look()
    print(*in_scripts, sep='\n', end='\n' if in_scripts else '')
    return bool(wrong or in_scripts)


def show_one(code, english):
    found = look_at(po.read(path_of(code)), english)
    for kind, word in KINDS:
        these = [finding for finding in found if finding.kind == kind]
        if these:
            print(f'{len(these)} {word}:', *(f'  {finding}' for finding in these), sep='\n')
    if not found:
        print('All of it is there, and nothing is wrong with it.')
    return any(finding.kind == 'wrong' for finding in found)


def begin(code, english, path=None):
    path = path or TEXT / f'{code}.po'
    if path.exists():
        raise po.Mistake(f'{path} is there already.')
    if not re.fullmatch(r'[a-z]{2,3}(-[A-Z]{2}|-[A-Z][a-z]{3})?', code):
        raise po.Mistake(f'A language is called like fr or pt-BR, not {code}.')
    name, rule = KNOWN.get(code, ('', NOT_ONE))
    language = updated(po.File(path, head(code, name, rule), remarks=[f'{name or code}: the words of the game. docs/TRANSLATING.md says how this file works.']), english)
    po.write(language)
    print(f'{path}: {len(english)} texts' + ('' if name else '. Its head needs the name that the language has for itself (X-Language-Name) and how it counts (Plural-Forms)'))


def lay_out(folder):
    """For translators who have no copy of the repository (docs/TRANSLATING.md): every language, brought to today's English, and new.po to begin another one
    with. Gives the codes and names of those that are there."""
    english = po.english(TEXT / 'en')
    languages = [po.read(path) for path in files()]
    remarks = ['The words of the game in another language. docs/TRANSLATING.md says how this file works.']
    po.write(updated(po.File(None, head('', '', ''), remarks=remarks), english), folder / 'new.po')
    for language in languages:
        po.write(updated(language, english), folder / Path(language.path).name)
    return [(Path(language.path).stem, language.field('X-Language-Name')) for language in languages]


def find(words, english):
    wanted = ' '.join(words).lower()
    others = [(path.stem, {entry.key: entry.texts for entry in po.read(path).entries}) for path in files()]
    for entry in english:
        texts = [('en', entry.english), *((code, said[entry.key]) for code, said in others if any(said.get(entry.key, [])))]
        if wanted in entry.key or any(wanted in re.sub(r'\s+', ' ', text).lower() for _, forms in texts for text in forms):
            print(entry.key, *(f'  ({note})' for note in entry.notes), *(f'  {code}: {" / ".join(forms)}'.replace('\n', ' ⏎ ') for code, forms in texts), sep='\n')


def settle(key, codes, english, keeps):
    source = next((entry for entry in english if entry.key == key), None)
    if not source:
        raise po.Mistake(f'There is no text {key}.')
    for path in [path_of(code) for code in codes] or files():
        language = po.read(path)
        for entry in language.entries:
            if entry.key == key and any(entry.texts) and is_old(entry, source):
                entry.source, entry.plural, entry.flags, entry.was = source.source, source.plural, [flag for flag in entry.flags if flag != 'fuzzy'], None
                if not keeps:
                    entry.texts = [''] * len(entry.texts)
                po.write(language)
                print(f'{path}: {key} {"stays" if keeps else "is empty now"}')


def main(words):
    if {'-h', '--help'} & set(words):
        print(__doc__)
        return 0
    english = po.english(TEXT / 'en')
    if not words:
        return show_all(english)
    what, rest = words[0], words[1:]
    if what == 'new' and len(rest) in (1, 2):
        begin(rest[0], english, Path(rest[1]) if len(rest) > 1 else None)
    elif what == 'update' and len(rest) < 2:
        for path in [path_of(rest[0])] if rest else files():
            po.write(updated(po.read(path), english))
        return main(rest)
    elif what == 'find' and rest:
        find(rest, english)
    elif what in ('keep', 'drop') and rest:
        settle(rest[0], rest[1:], english, what == 'keep')
    elif what == 'xx' and len(rest) < 2:
        out = Path(rest[0]) if rest else ROOT / 'build/xx.po'
        out.parent.mkdir(parents=True, exist_ok=True)
        po.write(made_up(english), out)
        print(out)
    elif len(words) == 1:
        return show_one(what, english)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv[1:]))
    except po.Mistake as mistake:
        sys.exit(str(mistake))
