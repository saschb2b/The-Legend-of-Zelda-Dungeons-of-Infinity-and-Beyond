#!/usr/bin/env python3
"""Runs the small tests of a build, the ones that need neither the game nor its recordings (docs/TESTS.md).

small_tests.py BUILD [NAME ...] [--game REFERENCE]    BUILD is the folder that CMake built in. With names only those tests, for example `core draw_random`.

With --game some that need the original come after them. REFERENCE is the folder that docs/TESTS.md describes. Four compare the engine with what was recorded of
the original, `view_owners` goes through a few floors, and through the whole game if its full name is given.
"""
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

ONLY_READ = {'core_numbers', 'data_game', 'world_shapes'}  # the others get a folder of their own to write to
RECORDED = ONLY_READ | {'world_stage'}


def programs():
    """The tests that need nothing. One of them is every test whose main() takes no words."""
    alone = [path.stem for path in (ENGINE / 'tests').glob('*.cpp') if re.search(r'^int main\(\) \{', path.read_text(encoding='utf-8'), re.M)]
    return sorted({*alone, *OTHERS})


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


def main():
    fill_memory()
    words = sys.argv[1:]
    game = Path(words[words.index('--game') + 1]).resolve() if '--game' in words[:-1] else None
    if game:
        del words[words.index('--game'):words.index('--game') + 2]
    if not words:
        sys.exit(__doc__.strip())
    build, only = Path(words[0]).resolve(), words[1:]
    # No window, no sound device, and Mesa's software renderer where there is no graphics chip.
    settings = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy')
    tests = [(name, [str(build / f'test_{name}')]) for name in programs()]
    tests += [('view_shaders old', [str(build / 'test_view_shaders'), 'old'])]  # in the language of macOS
    tests += [(name, [sys.executable, str(ENGINE / 'tests' / f'{name}.py')]) for name in SCRIPTS]
    tests += [(name, [sys.executable, '-B', str(ENGINE / 'tests' / f'{name}.py'), str(build)]) for name in WITH_BUILD]
    tests.append(('online', [sys.executable, '-B', str(ENGINE / 'tests/online.py'), '--small', '--build', str(build)]))
    asked = [(name, command) for name, command in tests if not only or any(name.startswith(word) for word in only)]
    missing = RECORDED if game and not (game / 'cases').is_dir() else set()
    played = [(f'{name} {part}'.strip(), [str(build / f'test_{name}'), str(game), *([] if name in ONLY_READ else ['{}']), *part.split()])
              for name, (some, every) in WITH_GAME.items() if game and name not in missing and (not only or any(name.startswith(word) for word in only))
              for part in (every if name in only else some).split('|')]
    failed = [run(name, command, dict(settings, LIBGL_ALWAYS_SOFTWARE='1')) for name, command in asked]
    with ThreadPoolExecutor(3) as together:
        failed += together.map(lambda test: run(*test, settings), played)
    failed = [name for name in failed if name]
    print(f'{len(failed)} of the small tests failed: {", ".join(failed)}' if failed else 'All small tests are right.')
    return bool(failed)


if __name__ == '__main__':
    sys.exit(main())
