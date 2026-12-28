#!/usr/bin/env python3
"""Runs the small tests of a build, the ones that need neither the game nor its recordings (docs/TESTS.md).

small_tests.py BUILD [NAME ...] [--game REFERENCE] [--jobs N]    BUILD is the folder that CMake built in. With names only those tests, for example
`core draw_random`. With --jobs so many go on at a time, up to 6 GB each.

A name may be how several begin. One in quotes with more behind it is a single test and words for this test itself: `'view_owners 1 12'`.

With --game some that need the original come after them. REFERENCE is the folder that docs/TESTS.md describes. Four compare the engine with what was recorded of
the original, `view_owners` goes through a few floors, and through the whole game if its full name is given.
"""
import difflib
import os
import re
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from scene import fill_memory

ENGINE = Path(__file__).resolve().parents[1]
# Tests that can be given words, but do without them.
OTHERS = """
app_first_page app_releases app_screen app_setup app_touch catalogue_bodies catalogue_meshes core_archive core_png core_zip draw_random sound_files sound_threads
system_app_folder system_clock system_controller_letters system_controllers system_download system_files system_input system_package system_sound_device
system_touch_layout system_touch_thumb system_window view_shaders view_swings
world_bodies world_tree
""".split()
SCRIPTS = ['native_library', 'native_mistakes', 'native_names', 'native_numbers', 'native_shaders', 'native_together']
WITH_BUILD = ['network', 'first_start', 'updates']  # these get the folder as an argument
# These need the original. Each group of words is a run of its own, three go on at a time: first those of a few floors, then those of the whole game.
WITH_GAME = {'core_numbers': ('', ''), 'data_game': ('', ''), 'world_shapes': ('', ''), 'world_stage': ('lists probe trace', 'lists probe trace'),
             'view_owners': ('6|1 12|10 13', '6|12|things|11|9|7|8|10|fights|5|4|3|2|1 13')}

LONG = ['view_shaders', 'view_sums', 'native_names', 'catalogue_meshes', 'native_together', 'view_hangings']  # with several at a time these begin
WAITS = ['network', 'first_start', 'updates', 'online', 'system_clock', 'system_sound_device', 'sound_threads']  # by the clock, so they come last and two at a time

RUNS = {'view_shaders': ('|old', '|old'), **WITH_GAME}  # `old` is the language of macOS. Every other test has one run, without words

ONLY_READ = {'core_numbers', 'data_game', 'world_shapes'}  # the others get a folder of their own to write to
RECORDED = ONLY_READ | {'world_stage'}


def programs():
    """The tests that need nothing. One of them is every test whose main() takes no words."""
    alone = [path.stem for path in (ENGINE / 'tests').glob('*.cpp') if re.search(r'^int main\(\) \{', path.read_text(encoding='utf-8'), re.M)]
    return sorted({*alone, *OTHERS})


def asked(words, commands, lacks):
    """The runs that these words mean, (test, name of the run, command), or all of them without any. `commands` has the tests that can run here, `lacks` what the
    others need. A word that means none ends everything. Otherwise whoever mistypes a name reads that all is right, and nothing has run."""
    runs = {}
    for word in words or ['']:
        begin, *own = word.split() or ['']
        meant = [name for name in commands if (name == begin if own else name.startswith(begin))]
        if not meant:
            sys.exit(not_there(begin, own, commands, lacks))
        for name in meant:
            some, every = RUNS.get(name, ('', ''))
            parts = [' '.join(own)] if own else (every if name == begin else some).split('|')
            runs[name] = [*dict.fromkeys(runs.get(name, []) + parts)]
    return [(name, f'{name} {part}'.strip(), [*commands[name], *part.split()]) for name in commands for part in runs.get(name, [])]


def not_there(begin, own, commands, lacks):
    """What to say about a word that means none."""
    absent = [name for name in lacks if name.startswith(begin)]
    if absent:
        return f'{" and ".join(absent)} cannot run here without {lacks[absent[0]]} (docs/TESTS.md).'
    near = [name for name in commands if begin in name][:3] or difflib.get_close_matches(begin, commands, 3, 0.5)
    said = f'No small test is called "{begin}", and only a whole name can have words of its own.' if own else f'No small test begins with "{begin}".'
    return f'{said} ' + (f'Near it: {", ".join(near)}.' if near else "Words for a test itself stand with its name in quotes, like 'view_owners 1 12'.")


def run(name, command, settings):
    """Runs one test and prints how it went. Gives back its name if it is wrong."""
    start = time.monotonic()
    with tempfile.TemporaryDirectory() as folder:
        try:
            done = subprocess.run([word if word != '{}' else folder for word in command], cwd=folder, env=settings, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                  timeout=1500, errors='replace', text=True)
            code, text = done.returncode, done.stdout
        except subprocess.TimeoutExpired as late:
            code, text = 'too long', (late.stdout or b'').decode(errors='replace')
        except OSError as error:
            code, text = 'missing', str(error)
    lines = '' if code == 0 else f'\n  ended with {code}\n' + '\n'.join('  ' + line for line in text.splitlines()[-40:])
    print(f'{"ok" if code == 0 else "BAD":4}{name:24}{time.monotonic() - start:6.1f} s{lines}', flush=True)
    return name if code else None


def side_by_side(runs, settings, jobs):
    """Runs these tests, `jobs` at a time. What one program does with several words stays one after the other, because the largest needs most of a machine's memory."""
    if jobs < 2:
        return [run(name, command, settings) for _, name, command in runs]
    rows = {}
    for test, name, command in runs:
        rows.setdefault(test, []).append((name, command))
    failed, early = [], [test for test in LONG if test in rows]
    for tests, places in ((early + [test for test in rows if test not in LONG + WAITS], jobs), ([test for test in WAITS if test in rows], 2)):
        with ThreadPoolExecutor(places) as together:
            failed += [name for row in together.map(lambda test: [run(*one, settings) for one in rows[test]], tests) for name in row]
    return failed


def main():
    fill_memory()
    words = sys.argv[1:]
    game = Path(words[words.index('--game') + 1]).resolve() if '--game' in words[:-1] else None
    jobs = int(words[words.index('--jobs') + 1]) if '--jobs' in words[:-1] else 1
    for option in ('--game', '--jobs'):
        if option in words[:-1]:
            del words[words.index(option):words.index(option) + 2]
    if not words:
        sys.exit(__doc__.strip())
    build, only = Path(words[0]).resolve(), words[1:]
    # No window, no sound device, and Mesa's software renderer where there is no graphics chip.
    settings = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy')
    commands = {name: [str(build / f'test_{name}')] for name in programs()}
    commands |= {name: [sys.executable, str(ENGINE / 'tests' / f'{name}.py')] for name in SCRIPTS}
    commands |= {name: [sys.executable, '-B', str(ENGINE / 'tests' / f'{name}.py'), str(build)] for name in WITH_BUILD}
    commands['online'] = [sys.executable, '-B', str(ENGINE / 'tests/online.py'), '--small', '--build', str(build)]
    lacks = {}
    if not game:
        lacks = dict.fromkeys(WITH_GAME, 'the original, --game REFERENCE')
    elif not (game / 'cases').is_dir():
        lacks = dict.fromkeys(RECORDED, f'the recordings, {game / "cases"}')
    commands |= {name: [str(build / f'test_{name}'), str(game), *([] if name in ONLY_READ else ['{}'])] for name in WITH_GAME if name not in lacks}
    runs = asked(only, commands, lacks)
    failed = side_by_side([one for one in runs if one[0] not in WITH_GAME], dict(settings, LIBGL_ALWAYS_SOFTWARE='1'), jobs)
    with ThreadPoolExecutor(3) as together:
        failed += together.map(lambda one: run(*one[1:], settings), [one for one in runs if one[0] in WITH_GAME])
    failed = [name for name in failed if name]
    print(f'{len(failed)} of the small tests failed: {", ".join(failed)}' if failed else f'All small tests are right, {len(runs)} ran.')
    return bool(failed)


if __name__ == '__main__':
    sys.exit(main())
