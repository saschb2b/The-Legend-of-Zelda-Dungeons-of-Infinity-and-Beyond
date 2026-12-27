"""The lists of the bodies that are not yet as they should be, engine/tests/known_bodies.h. The small test catalogue_bodies says who is on one of them and is
right now, and `beyond.py bodies --mended` takes those off. So a merge of two that have both shortened them is easy: take either one, and let it do the rest."""
import re
import subprocess
import textwrap

from shared import BUILD, ROOT, Problem, build

LISTS = ROOT / 'engine/tests/known_bodies.h'
BEGIN, END = 'kKnown[kRules] = {\n', '};\n'
ONE = re.compile(r' {4}// (.+)\.\n((?: {4}".*",?\n)+)')  # what is wrong, and who has that
RIGHT = re.compile(r'^WRONG (\S+) is right now\..*: (.+)$', re.M)
GONE = re.compile(r'^WRONG there is no (\S+) any more', re.M)
WIDE = 140


def shorter(text, told):
    """The file without those of whom the test has told that they are right now, or that there is none any more. And how many that were."""
    before, rest = text.split(BEGIN)
    lists, after = rest.split(END, 1)
    found = ONE.findall(lists)
    if '<<<<<<<' in text or not found or ONE.sub('', lists).strip():
        raise Problem(f'{LISTS} has something else in it than lists. After a merge take one of the two: git checkout --ours {LISTS.relative_to(ROOT)}')
    right, gone, many, out = {(name, wrong.lower()) for name, wrong in RIGHT.findall(told)}, {*GONE.findall(told)}, 0, ''
    for wrong, names in found:
        names, areas = {*' '.join(re.findall(r'"(.*?)"', names)).split()}, {}
        left = {name for name in names if name not in gone and (name, wrong.lower()) not in right}
        many += len(names) - len(left)
        for name in sorted(left):
            areas.setdefault(name.split('/')[0], []).append(name)
        # Every area begins on a line of its own, so that two who mend different ones do not meet.
        lines = [line for here in areas.values() for line in textwrap.wrap(' '.join(here), WIDE, break_on_hyphens=False, break_long_words=False)] or ['']
        out += f'    // {wrong}.\n' + ' "\n'.join(f'    "{line}' for line in lines) + '",\n'
    return before + BEGIN + out + END + after, many


def mended():
    build(['test_catalogue_bodies'])
    told = subprocess.run([BUILD / 'test_catalogue_bodies'], capture_output=True, text=True, errors='replace').stdout
    text, many = shorter(LISTS.read_text(), told)
    LISTS.write_text(text)
    others = [line for line in told.splitlines() if line.startswith('WRONG') and not RIGHT.match(line) and not GONE.match(line)]
    print(f'{many} taken off {LISTS.relative_to(ROOT)}', *others, sep='\n')
    if others:
        print('Whoever has made these mends them. The page shows what is wrong: tools/beyond.py bodies NAME')
    return bool(others)
