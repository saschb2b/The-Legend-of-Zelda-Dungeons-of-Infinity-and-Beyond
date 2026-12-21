"""Build a private desktop runner from pinned upstream source, without bundling it."""
import argparse
import os
import subprocess
import tempfile
from pathlib import Path
from zipfile import ZipFile

import portable

COMMIT = '4094404046e5824584c8ba171024bc9d268697d8'
SOURCE = 'https://codeload.github.com/KliffDesaix/gmrunner/zip/' + COMMIT
SHA256 = '65471578d03f662701eee518288b00a9dcb913a92526075a547736288c91c978'
BUILD = portable.ROOT / '.build'


def edit(path, old, new):
    text = path.read_text(encoding='utf-8')
    if text.count(old) != 1:
        raise ValueError(f'Unexpected gmRunner source in {path}: {old!r}')
    path.write_text(text.replace(old, new), encoding='utf-8', newline='\n')


def unpack(directory, archive=None):
    if archive is None:
        archive = BUILD / 'gmrunner-0.3.1.zip'
        if not archive.exists():
            BUILD.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=BUILD) as temp:
                new = Path(temp) / archive.name
                portable.download(SOURCE, new, SHA256)
                new.replace(archive)
    portable.verify_file(archive, SHA256)
    with ZipFile(archive) as source:
        source.extractall(directory)
    return directory / ('gmrunner-' + COMMIT)


def windows(source):
    fs = source / 'src/util/Fs.h'
    edit(fs, '#include <dirent.h>', '#include <dirent.h>\n#include <direct.h>')
    edit(fs, 'mkdir(cur.c_str(), 0755);', '_mkdir(cur.c_str());')
    edit(source / 'src/platform/sdl/Options.cpp', 'setenv(', 'SDL_setenv(')
    edit(source / 'CMakeLists.txt', 'gmrunner PRIVATE gmcore ${SDL2_TARGET}',
         'gmrunner PRIVATE gmcore SDL2::SDL2main ${SDL2_TARGET}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source-zip', type=Path, help='Use an offline copy of the pinned gmRunner source ZIP.')
    args = parser.parse_args()
    source = unpack(BUILD / 'desktop-src', args.source_zip)
    build = BUILD / 'gmrunner'
    options = []
    if os.name == 'nt':
        windows(source)
        options = ['-G', 'Ninja']
    subprocess.run(['cmake', '-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release', *options], check=True)
    subprocess.run(['cmake', '--build', build, '--target', 'gmrunner', '-j4'], check=True)
    print(f'Built gmRunner in {build}. Start Beyond with python -m portable play.')


if __name__ == '__main__':
    main()
