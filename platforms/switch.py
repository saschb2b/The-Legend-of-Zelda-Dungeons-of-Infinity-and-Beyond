"""Build a direct-launch Switch program for the browser's on-device SD card packager."""
import os
import shutil
import subprocess
import tempfile
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

from platforms import build_runner

IMAGE = 'devkitpro/devkita64@sha256:1fc388c3a0d34bd2045a6dadcb1020e069d5f876a187fd705de14b4440c00282'
TITLE = 'Dungeons of Infinity and Beyond'


def build():
    out = build_runner.BUILD
    out.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        source = build_runner.unpack(Path(tmp))
        romfs = source / 'switch/romfs'
        romfs.mkdir(exist_ok=True)
        (romfs / 'game.txt').write_text('Beyond\n')
        # Keep the exact source used to compile this build available alongside it.
        with ZipFile(out / 'switch-source.zip', 'w', compression=ZIP_DEFLATED) as archive:
            for path in sorted(source.rglob('*')):
                if path.is_file():
                    archive.write(path, path.relative_to(source))
            archive.writestr('BUILD-BEYOND.txt', f'docker run --rm -v "$PWD:/src" -w /src {IMAGE} '
                             f'make -j4 -f Makefile.switch "APP_TITLE={TITLE}"\n')
        subprocess.run(['docker', 'run', '--rm', '--user', f'{os.getuid()}:{os.getgid()}',
                        '-v', f'{source}:/src', '-w', '/src', IMAGE,
                        'make', '-j4', '-f', 'Makefile.switch', f'APP_TITLE={TITLE}'], check=True)
        game = source / 'gmrunner.nro'
        binary = game.read_bytes()
        if binary[16:20] != b'NRO0' or TITLE.encode() not in binary or b'game.txt' not in binary:
            raise ValueError('Missing Switch application metadata or game selector')
        shutil.copyfile(game, out / 'Beyond.nro')


if __name__ == '__main__':
    build()
