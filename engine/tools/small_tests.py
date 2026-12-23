#!/usr/bin/env python3
"""Runs the small tests of a build, the ones that need neither the game nor its recordings (docs/TESTS.md).

small_tests.py BUILD [NAME ...]    BUILD is the folder that CMake built in. With names only those tests, for example `core draw_random`.
"""
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ENGINE = Path(__file__).resolve().parents[1]
PROGRAMS = """
app_options app_screen app_setup app_touch core_archive core_png core_zip draw_graphics draw_random draw_recordings native_join
script_calls script_values sound_files sound_mixer sound_threads system_clock system_controllers system_files system_input
system_package system_sound_device system_touch_controls system_window view_light view_props view_quality view_relief world_bodies
world_tree
""".split()
SCRIPTS = ['native_library', 'native_mistakes']


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__.strip())
    build, only = Path(sys.argv[1]).resolve(), sys.argv[2:]
    # No window, no sound device, and Mesa's software renderer where there is no graphics chip.
    settings = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', LIBGL_ALWAYS_SOFTWARE='1')
    tests = [(name, [str(build / f'test_{name}')]) for name in PROGRAMS]
    tests += [(name, [sys.executable, str(ENGINE / 'tests' / f'{name}.py')]) for name in SCRIPTS]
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
