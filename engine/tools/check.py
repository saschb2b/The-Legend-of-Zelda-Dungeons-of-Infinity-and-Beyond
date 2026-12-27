#!/usr/bin/env python3
"""Run the recorded cases in our engine and compare with what GameMaker's own player did (docs/TESTS.md).

  engine/tools/check.py                     every case
  engine/tools/check.py language probe/v    the cases whose names begin so
  engine/tools/check.py tour/6 --more 20    show more of the differences
  engine/tools/check.py --list              the names

A case is `ok`, or `near` if it only differs where tools/known.json says so and why, else BAD. The program is .build/plain/beyond, built
without the scripts of `game/`, which are newer than the recordings.
"""
import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from fnmatch import fnmatch
from itertools import zip_longest
from pathlib import Path

from scene import every_picture, fill_memory

ROOT = Path(__file__).resolve().parents[2]
PLACES = [Path(p) for p in (os.environ.get('BEYOND_REFERENCE'), ROOT / '.build/reference', ROOT.parent / 'own-reference') if p]
KNOWN = json.loads((Path(__file__).parent / 'known.json').read_text())
FAILS = {'tour12/13', 'walk/1'}  # the game has a mistake here and GameMaker's player ended with an error, so ours has to end in the same step


def known_for(name, table):
    """What the table says about a case or a file. A name in it can have a * in it."""
    return next((entry for pattern, entry in table.items() if fnmatch(name, pattern)), None)


def readable(text):
    """Show the exact numbers of the language tests (number:HEX) as decimals."""
    return re.sub(r'(number|int64|int32|bool):([0-9a-f]{16})',
                  lambda m: ('' if m[1] == 'number' else m[1] + ' ') + repr(struct.unpack('>d', bytes.fromhex(m[2]))[0]), text)


def plain(line):
    """References are compared by their number."""
    return re.sub(r'\bref (?:[a-z_]+ )?(-?\d+)', r'\1', line).rstrip()


def marked(log, marks):
    found = []
    for line in log.splitlines():
        places = [line.find(mark) for mark in marks if mark in line]
        if places:
            found.append(plain(line[min(places):]))
    return found


def where(a, b):
    """The parts of two lines that differ, short enough to read."""
    if '=' in a and ' random ' in a:  # a line of a tour: NAME=NUMBER ...
        x, y = (dict(re.findall(r'(\w+)=(\S+)', line)) for line in (a, b))
        parts = [f'{n} {x.get(n)} | {y.get(n)}' for n in sorted({*x, *y}) if x.get(n) != y.get(n)]
        seeds = [re.search(r'random (\S+)', line) for line in (a, b)]
        if all(seeds) and seeds[0][1] != seeds[1][1]:
            parts.insert(0, 'random seed')
        return [a.split(' random')[0] + ': ' + '; '.join(parts[:8]) + (f'; {len(parts) - 8} more' if len(parts) > 8 else '')]
    a, b = readable(a), readable(b)
    at = next((i for i, (p, q) in enumerate(zip(a, b)) if p != q), min(len(a), len(b)))
    start = max(0, at - 70)
    head = a.split(' = ')[0][:60] if ' = ' in a and start else ''
    return [f'{head}{" … " if start else ""}{a[start:start + 170]}', f'  ours: {" … " if start else ""}{b[start:start + 170]}']


def compare_lines(expected, got, more, known):
    """Whether they are equal, whether all differences are known, and what to say. `known`: how the lines begin that may differ."""
    different = [(a, b) for a, b in zip_longest(expected, got) if a != b]
    new = [(a, b) for a, b in different if a is None or not a.startswith(tuple(known))]
    text = f'{sum(a == b for a, b in zip(expected, got))} of {len(expected)} lines equal'
    if len(got) != len(expected):
        text += f', {len(got)} lines written'
    return not different, not new, text, [part for a, b in new[:more] for part in where(a or '', b or '')]


def picture(path):
    from PIL import Image
    size = re.search(r'-(\d+)x(\d+)\.rgba$', path.name)
    if size:
        return Image.frombytes('RGBA', (int(size[1]), int(size[2])), path.read_bytes())
    return Image.open(path)


def compare_pictures(expected, got, target, known):
    """The same for pictures. `known`: how many pixels may differ and by how much."""
    from PIL import Image, ImageChops
    a, b = picture(expected), picture(got)
    mode = 'RGBA' if a.mode == b.mode == 'RGBA' else 'RGB'
    a, b = a.convert(mode), b.convert(mode)
    if a.size != b.size:
        return False, False, f'{b.size} instead of {a.size}', []
    channels = ImageChops.difference(a, b).split()
    worst = channels[0]
    for channel in channels[1:]:
        worst = ImageChops.lighter(worst, channel)
    counts = worst.histogram()
    wrong = sum(counts[1:])
    if wrong:  # side by side: GameMaker, ours, and where they differ
        sheet = Image.new('RGB', (a.width * 3 + 8, a.height), (255, 0, 255))
        for i, part in enumerate((a, b, worst.point(lambda v: 255 if v else 0))):
            sheet.paste(part.convert('RGB'), (i * (a.width + 4), 0))
        sheet.save(target)
    most = max(i for i, n in enumerate(counts) if n)
    text = f'{wrong} of {a.width * a.height} pixels differ' + (f', at most by {most}, see {target}' if wrong else '')
    return not wrong, not wrong or (bool(known) and wrong <= known[0] and most <= known[1]), text, []


def run(reference, program, name, keep, more, limit, options):
    case = json.loads((reference / 'cases' / name / 'case.json').read_text())
    folder = keep / name
    shutil.rmtree(folder, ignore_errors=True)
    saves = folder / 'saves'
    saves.mkdir(parents=True)
    given = reference / 'cases' / name / 'given'
    if given.exists():
        shutil.copytree(given, saves, dirs_exist_ok=True)
    (saves / 'patch-version.txt').write_text('2.2.4')  # what stood beside the game when it was recorded: the menu shows it
    command = [str(program), '--saves', str(saves), '--screen', case.get('screen', '1280x960'), '--steps', str(case['steps']), '--fast',
               '--hidden', '--strict', '--game', case['game'], *options]
    if case.get('presses'):
        command += ['--input', ','.join(f'{down}:{button}:{up}' for down, button, up in case['presses'])]
    if case.get('shots'):
        command += ['--shots', ','.join(map(str, case['shots'])), '--shots-to', str(folder)]
    started = time.monotonic()
    try:
        result = subprocess.run([*command, str(reference / 'game')], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                timeout=limit)
        out, errors, code = result.stdout.decode(errors='replace'), result.stderr.decode(errors='replace'), result.returncode
    except subprocess.TimeoutExpired as late:
        out, errors, code = (late.stdout or b'').decode(errors='replace'), 'It took too long and was stopped.', -1
    seconds = time.monotonic() - started
    (folder / 'output.txt').write_text(out)
    (folder / 'errors.txt').write_text(errors)
    (folder / 'command.txt').write_text(' '.join([*command, str(reference / 'game')]) + '\n')
    fails = name in FAILS
    known = known_for(name, KNOWN) or {}
    ended = code == (3 if fails else 0)
    equal, expected_so, report = ended, ended, []
    if not ended:
        report.append(f'ended with code {code}: ' + ' / '.join(errors.strip().splitlines()[-3:])[:600])
    expected = reference / 'cases' / name / 'expected'
    for path in sorted(expected.iterdir()):
        allowed = known_for(path.name, known) or []
        if path.name == 'log.txt':
            wanted, got = path.read_text().splitlines(), marked(out, case['marks'])
            fine, near, text, details = compare_lines(wanted, got[:len(wanted)] if case.get('open_end') and not fails else got, more, allowed)
        elif path.suffix in ('.png', '.rgba'):
            got = next((p for p in (folder / path.name, saves / path.name) if p.exists()), None)
            fine, near, text, details = compare_pictures(path, got, folder / f'compare-{path.stem}.png', allowed) if got else (False, False, 'no such picture', [])
        else:
            got = saves / path.name
            lines = [plain(l) for l in got.read_text(errors='replace').splitlines()] if got.exists() else []
            fine, near, text, details = compare_lines([plain(l) for l in path.read_text(errors='replace').splitlines()], lines, more, allowed)
        equal, expected_so = equal and fine, expected_so and near
        if not near:
            report.append(f'{path.name}: {text}')
            report += ['  ' + line for line in details]
        elif more > 3:
            report.append(f'{path.name}: {text}')
    return name, 'ok' if equal else 'near' if expected_so else 'BAD', seconds, report


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('names', nargs='*', help='cases, or how their names begin')
    parser.add_argument('--program', type=Path, default=ROOT / '.build/plain/beyond')
    parser.add_argument('--reference', type=Path, default=next((p for p in PLACES if p.exists()), PLACES[-1]))
    parser.add_argument('--keep', type=Path, default=ROOT / '.build/check', help='what each case wrote')
    parser.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 4) // 2))
    parser.add_argument('--more', type=int, default=3, help='differing lines to show for each file')
    parser.add_argument('--limit', type=int, default=900, metavar='SECONDS', help='how long a case may take')
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--with', dest='options', action='append', default=[], metavar='OPTION', help='another option for the program, such as --with=--time')
    options = parser.parse_args()
    folder = options.reference / 'cases'
    every = sorted(str(p.parent.relative_to(folder)) for p in folder.rglob('case.json'))
    names = [n for n in every if not options.names or any(n.startswith(w) for w in options.names)]
    if options.list:
        print('\n'.join(names))
        return
    if not names:
        sys.exit(f'No case in {folder} begins so, --list has all names' if every else f'There are no recordings in {folder}, so nothing was compared')
    if not options.program.exists():
        sys.exit(f'{options.program} is not built yet, see engine/docs/TESTS.md')
    more = [*every_picture(options.program.resolve()), *options.options]
    counts = dict.fromkeys(('ok', 'near', 'BAD'), 0)
    with ThreadPoolExecutor(options.jobs) as pool:
        for name, state, seconds, report in pool.map(
                lambda n: run(options.reference, options.program.resolve(), n, options.keep.resolve(), options.more, options.limit, more), names):
            counts[state] += 1
            print(f'{state:4} {name}  {seconds:.1f} s' + (f'  ({known_for(name, KNOWN)["why"]})' if state == 'near' else ''), flush=True)
            for line in report:
                print('     ' + line, flush=True)
    print(f'{counts["ok"]} of {len(names)} cases are equal' + (f', {counts["near"]} nearly, as known' if counts['near'] else ''))
    sys.exit(counts['BAD'] > 0)


if __name__ == '__main__':
    main()
