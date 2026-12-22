"""Build a private desktop runner from the engine in this repository."""
import os
import shutil
import subprocess
from pathlib import Path

import portable

ENGINE = portable.ROOT / 'engine'
BUILD = portable.ROOT / '.build'


def stage(directory):
    """Copy the engine for a build that adds files to its source."""
    return Path(shutil.copytree(ENGINE, directory / 'engine'))


def main():
    build = BUILD / 'gmrunner'
    cache = build / 'CMakeCache.txt'
    # CMake refuses a folder made from other source, as releases before the engine's own left behind.
    if cache.is_file() and f'CMAKE_HOME_DIRECTORY:INTERNAL={ENGINE.as_posix()}\n' not in cache.read_text():
        shutil.rmtree(build)
    options = ['-G', 'Ninja'] if os.name == 'nt' else []
    subprocess.run(['cmake', '-S', ENGINE, '-B', build, '-DCMAKE_BUILD_TYPE=Release', *options], check=True)
    subprocess.run(['cmake', '--build', build, '--target', 'gmrunner', '-j4'], check=True)
    print(f'Built the player in {build}. Start Beyond with python -m portable play.')


if __name__ == '__main__':
    main()
