#!/usr/bin/env python3
"""Lets the programs in tests/fuzz make up files, and says which of them break something (docs/TESTS.md). It needs Clang.

fuzz.py                       every program for a minute
fuzz.py NAME … --seconds 600  only these, each for ten minutes. For a night: 28800
fuzz.py NAME --files FILE …   only gives these files to it, to see whether a mistake is gone

What a program has learned from is in build/fuzz/files/NAME, and the next call goes on with it. A file of your own there is a beginning, too. What
breaks something is in build/fuzz/found. When it is mended, that file belongs into tests/fuzz/known/NAME: then the small tests always give it.
`game` and `additions` need the original, --original FILE is its game.droid, and the second one our pack, --pack FILE.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ENGINE = Path(__file__).resolve().parents[1]
FUZZ, BUILD = ENGINE / 'tests/fuzz', ENGINE.parent / 'build/fuzz'
# Bytes in a file at most, 4096 for the others.
LONGEST = {'game': 64, 'additions': 64, 'json': 20000, 'notes': 20000, 'releases': 20000, 'save': 20000, 'archive': 30000, 'picture': 30000, 'sounds': 30000,
           'unzip': 30000, 'models': 50000}
SECONDS = {'notes': 2}  # that one file may take, 20 for the others
MOST_MEMORY = 900  # MB


def read_words():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('names', nargs='*', metavar='NAME', help='one of tests/fuzz/NAME.cpp')
    parser.add_argument('--seconds', type=int, default=60, help='for each program')
    parser.add_argument('--files', nargs='+', type=Path, default=[], metavar='FILE')
    parser.add_argument('--original', type=Path, metavar='FILE')
    parser.add_argument('--pack', type=Path, metavar='FILE')
    parser.add_argument('--jobs', type=int, default=2, help='of the compiler at the same time')
    words = parser.parse_args()
    known = {file.stem for file in FUZZ.glob('*.cpp')} - {'main'}
    needs = {'game': [words.original], 'additions': [words.original, words.pack]}
    for name in words.names:
        if name not in known:
            parser.error(f'there is no {name}, only {" ".join(sorted(known))}')
        if None in needs.get(name, []):
            parser.error(f'{name} needs --original' + ' and --pack' * (name == 'additions'))
    words.names = words.names or sorted(name for name in known if None not in needs.get(name, []))
    return words


def build(names, jobs):
    if not (BUILD / 'build.ninja').exists():
        subprocess.run(['cmake', '-S', ENGINE, '-B', BUILD, '-G', 'Ninja', '-DBEYOND_FUZZ=ON', '-DCMAKE_CXX_COMPILER=clang++', '-DCMAKE_C_COMPILER=clang'], check=True)
    subprocess.run(['nice', 'ninja', '-C', BUILD, f'-j{jobs}', *(f'fuzz_{name}' for name in names)], check=True)


def run(name, words, folder):
    """Whether nothing was found. The program may leave files where it runs."""
    learned, seeds, found = BUILD / 'files' / name, BUILD / 'seeds' / name, BUILD / 'found'
    for one in (learned, seeds, found):
        one.mkdir(parents=True, exist_ok=True)
    settings = dict(os.environ, UBSAN_OPTIONS='print_stacktrace=1')
    for variable, file in (('GAME_FILE', words.original), ('PACK_FILE', words.pack)):
        if file:
            settings[variable] = str(file.resolve())
    given = [str(file.resolve()) for file in words.files] or [str(learned), str(seeds), f'-max_total_time={words.seconds}']
    command = ['nice', str(BUILD / f'fuzz_{name}'), *given, f'-max_len={LONGEST.get(name, 4096)}', f'-timeout={SECONDS.get(name, 20)}',
               f'-rss_limit_mb={MOST_MEMORY}', f'-artifact_prefix={found}/{name}-', '-print_funcs=0', '-print_final_stats=1']
    log = BUILD / f'{name}.txt'
    with log.open('wb') as out:
        code = subprocess.run(command, cwd=folder, env=settings, stdout=out, stderr=subprocess.STDOUT).returncode
    said = log.read_text(errors='replace')
    numbers = [re.findall(pattern, said) for pattern in (r'number_of_executed_units: +(\d+)', r'cov: (\d+)', r'peak_rss_mb: +(\d+)')]
    runs, places, memory = (int(every[-1]) if every else 0 for every in numbers)
    facts = f'{len(words.files)} files' if words.files else f'{runs:,} files, {places} places in the code reached, {memory} MB at most'
    print(f'{"ok" if code == 0 else "BAD":4}{name:12}{facts}', flush=True)
    if code != 0:
        wrong = [line for line in said.splitlines() if re.search(r'WRONG|ERROR|runtime error|SUMMARY|Test unit written', line)]
        print('\n'.join('    ' + line for line in wrong[:8] + [f'All of it is in {log}']), flush=True)
    return code == 0


def main():
    words = read_words()
    build(words.names, words.jobs)
    if not words.files:
        subprocess.run([sys.executable, '-B', FUZZ / 'seeds.py', BUILD / 'seeds'], check=True)
    with tempfile.TemporaryDirectory() as folder:
        good = [run(name, words, folder) for name in words.names]
    return not all(good)


if __name__ == '__main__':
    sys.exit(main())
