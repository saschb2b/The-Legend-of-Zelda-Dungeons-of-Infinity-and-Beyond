#!/usr/bin/env python3
"""Runs the small tests of a build, the ones that need neither the game nor its recordings (docs/TESTS.md).

small_tests.py BUILD [NAME ...]    BUILD is the folder that CMake built in. With names only those tests, for example `core draw_random`.
"""
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ENGINE = Path(__file__).resolve().parents[1]
# Tests that can be given words, but do without them.
OTHERS = """
app_first_page app_releases app_screen app_setup app_touch core_archive core_png core_zip draw_random sound_files sound_threads system_app_folder system_clock
system_controller_letters system_controllers system_download system_files system_input system_package system_sound_device system_touch_thumb system_window view_shaders
world_bodies world_tree
""".split()
SCRIPTS = ['native_library', 'native_mistakes', 'native_names', 'native_numbers', 'native_shaders', 'native_together']
WITH_BUILD = ['network', 'first_start', 'updates']  # these get the folder as an argument


def programs():
    """The tests that need nothing. One of them is every test whose main() takes no words."""
    alone = [path.stem for path in (ENGINE / 'tests').glob('*.cpp') if re.search(r'^int main\(\) \{', path.read_text(encoding='utf-8'), re.M)]
    return sorted({*alone, *OTHERS})


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__.strip())
    build, only = Path(sys.argv[1]).resolve(), sys.argv[2:]
    # No window, no sound device, and Mesa's software renderer where there is no graphics chip.
    settings = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', LIBGL_ALWAYS_SOFTWARE='1')
    tests = [(name, [str(build / f'test_{name}')]) for name in programs()]
    tests += [('view_shaders old', [str(build / 'test_view_shaders'), 'old'])]  # in the language of macOS
    tests += [(name, [sys.executable, str(ENGINE / 'tests' / f'{name}.py')]) for name in SCRIPTS]
    tests += [(name, [sys.executable, '-B', str(ENGINE / 'tests' / f'{name}.py'), str(build)]) for name in WITH_BUILD]
    failed = []
    for name, command in tests:
        if only and not any(name.startswith(word) for word in only):
            continue
        start = time.monotonic()
        with tempfile.TemporaryDirectory() as folder:
            try:
                run = subprocess.run(command, cwd=folder, env=settings, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                     timeout=600, errors='replace', text=True)
                code, text = run.returncode, run.stdout
            except subprocess.TimeoutExpired as late:
                code, text = 'too long', (late.stdout or b'').decode(errors='replace')
            except OSError as error:
                code, text = 'missing', str(error)
        print(f'{"ok" if code == 0 else "BAD":4}{name:24}{time.monotonic() - start:6.1f} s', flush=True)
        if code != 0:
            failed.append(name)
            print(f'  ended with {code}\n' + '\n'.join('  ' + line for line in text.splitlines()[-40:]), flush=True)
    print(f'{len(failed)} of the small tests failed: {" ".join(failed)}' if failed else 'All small tests are right.')
    return bool(failed)


if __name__ == '__main__':
    sys.exit(main())
