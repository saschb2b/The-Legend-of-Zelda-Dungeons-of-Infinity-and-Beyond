#!/usr/bin/env python3
"""Builds the package of a platform around the program in engine/ into dist/. engine/docs/PLATFORMS.md describes the packages.

  python3 platforms/build.py handheld|linux|windows [--version X.Y.Z] [--program FILE]

The compilers are Docker images, made from platforms/docker. Releases still come from build.py at the top of the repository.
"""
import argparse
import hashlib
import json
import os
import re
import stat
import struct
import subprocess
import sys
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
HERE = ROOT / 'platforms'
WORK = ROOT / '.build/packages'
NAME = 'Dungeons-of-Infinity-and-Beyond'
TITLE = 'Dungeons of Infinity and Beyond'


def run(*command):
    subprocess.run([str(part) for part in command], check=True)


def image(target):
    name = f'doi-beyond-{target}'
    run('docker', 'build', '--quiet', '-t', name, '-f', HERE / f'docker/{target}.Dockerfile', HERE / 'docker')
    return name


def compile(target, version, *options, strip=None, ending=''):
    """The program with our additions in it, from engine/ and game/ alone."""
    out = WORK / target
    out.mkdir(parents=True, exist_ok=True)
    run(sys.executable, ROOT / 'engine/tools/additions.py', ROOT / 'game', out / 'beyond.pack')
    script = ' '.join(('cmake -S /source/engine -B /out -DCMAKE_BUILD_TYPE=Release -DBEYOND_PACK=/out/beyond.pack', f'-DBEYOND_VERSION={version}',
                       *options, f'&& cmake --build /out --target beyond -- -j{len(os.sched_getaffinity(0))}',
                       f'&& {strip} /out/beyond{ending}' if strip else ''))
    run('docker', 'run', '--rm', '--network', 'none', '--user', f'{os.getuid()}:{os.getgid()}', '-v', f'{ROOT}:/source:ro', '-v', f'{out}:/out',
        image(target), 'nice', 'sh', '-c', script)
    return out / f'beyond{ending}'


def needs(program):
    """The libraries that a Linux program asks for, and the newest glibc of its functions as the number after 2."""
    data = program.read_bytes()
    table, size, count = *struct.unpack_from('<Q', data, 32), *struct.unpack_from('<2H', data, 54)
    segments = [struct.unpack_from('<2I6Q', data, table + size * index) for index in range(count)]
    start, length = next((offset, file) for kind, _, offset, _, _, file, *_ in segments if kind == 2)
    dynamic = list(struct.iter_unpack('<qQ', data[start:start + length]))
    address = next(value for tag, value in dynamic if tag == 5)
    names = next(address - virtual + offset for kind, _, offset, virtual, _, file, *_ in segments
                 if kind == 1 and virtual <= address < virtual + file)
    return ({data[names + value:data.index(b'\0', names + value)].decode() for tag, value in dynamic if tag == 1},
            max(int(minor) for minor in re.findall(rb'\0GLIBC_2\.(\d+)', data)))


def licenses():
    """Ours, and those of what the program contains, as one text for the player."""
    return (ROOT / 'LICENSE').read_text() + '\n\n' + (HERE / 'licenses.txt').read_text()


def check_needs(program, libraries, glibc):
    asked, newest = needs(program)
    if asked - libraries:
        raise SystemExit(f'{program.name} asks for {", ".join(sorted(asked - libraries))}. Not every system has that.')
    if newest > glibc:
        raise SystemExit(f'{program.name} asks for glibc 2.{newest}. Some systems have 2.{glibc}.')


def write_zip(target, files):
    """`files` has a path or a text for each name. Programs and shell scripts can be started. The same files always give the same package."""
    target.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(target, 'w') as package:
        for name, content in files.items():
            data = content.read_bytes() if isinstance(content, Path) else content.encode()
            entry = ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            entry.create_system = 3
            entry.compress_type = ZIP_DEFLATED
            starts = data.startswith((b'\x7fELF', b'#!'))
            entry.external_attr = (stat.S_IFREG | (0o755 if starts else 0o644)) << 16
            package.writestr(entry, data, compresslevel=9)
    print(f'{target.relative_to(ROOT) if target.is_relative_to(ROOT) else target}: {target.stat().st_size / 1e6:.1f} MB')
    return target


# Handhelds with PortMaster

LAUNCHER = 'Zelda Dungeons of Infinity and Beyond.sh'
PORTMASTER = {
    'upstream_url': 'https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip',
    'upstream_sha256': 'cf13009f3f8f5578a17ca4a45de051ea1315280037f01434c187ebc9d9e91353',
}
ORIGINAL_GAME = ('d1c7f76420650d27d1abd6003657e81841efe5c28d35f012166a3ec4b981c047', 5048816)
# Up to version 2.2.4 the game brought itself up to date with a script that refuses a package without these files.
FOR_OLD_VERSIONS = ('controller.py', 'updater.py', 'patches/game.droid.bsdiff')
OLD_LIMIT, OLD_LIMIT_UNPACKED = 8 << 20, 32 << 20


def handheld(version, program=None, out=ROOT / 'dist'):
    if not program:
        program = compile('handheld', version, '-DCMAKE_TOOLCHAIN_FILE=/opt/toolchain.cmake',
                          "-DCMAKE_EXE_LINKER_FLAGS='-static-libstdc++ -static-libgcc'", strip='aarch64-linux-gnu-strip')
        # ArkOS has the oldest glibc, 2.30.
        check_needs(program, {'libc.so.6', 'libm.so.6', 'libdl.so.2', 'libpthread.so.0', 'librt.so.1', 'libSDL2-2.0.so.0',
                              'ld-linux-aarch64.so.1'}, 30)
    note = '# Not used. Versions up to 2.2.4 only accept an update that has a file of this name.\n'
    old_game, old_size = ORIGINAL_GAME  # the changes are in the program now, the game file stays the original
    manifest = {'version': version, 'program_sha256': hashlib.sha256(program.read_bytes()).hexdigest(), **PORTMASTER,
                'original_game_sha256': old_game, 'patched_game_sha256': old_game, 'patched_game_size': old_size,
                'patch_sha256': hashlib.sha256(note.encode()).hexdigest()}
    files = {'install.py': HERE / 'handheld/install.py', LAUNCHER: HERE / 'handheld' / LAUNCHER, 'beyond.aarch64': program,
             'cover.png': HERE / 'handheld/cover.png', 'gameinfo.xml': HERE / 'handheld/gameinfo.xml',
             'README.md': ROOT / 'README.md', 'LICENSE': licenses(), 'manifest.json': json.dumps(manifest, indent=2) + '\n',
             **{name: note for name in FOR_OLD_VERSIONS}}
    package = write_zip(out / f'{NAME}-v{version}-Patch-Installer.zip',
                        {'Install ' + LAUNCHER: HERE / 'handheld' / ('Install ' + LAUNCHER),
                         **{'zeldadoi-beyond-installer/' + name: content for name, content in files.items()}})
    with ZipFile(package) as archive:
        if package.stat().st_size > OLD_LIMIT or sum(entry.file_size for entry in archive.infolist()) > OLD_LIMIT_UNPACKED:
            raise SystemExit('Versions up to 2.2.4 refuse an update of more than 8 MiB, or 32 MiB unpacked.')
    return package


# PCs

def linux(version, program=None, out=ROOT / 'dist'):
    if not program:
        program = compile('linux', version, '-DCMAKE_PREFIX_PATH=/opt/sdl2',
                          "-DCMAKE_EXE_LINKER_FLAGS='-static-libstdc++ -static-libgcc -no-pie'", strip='strip')  # file managers do not start a PIE
        check_needs(program, {'libc.so.6', 'libm.so.6', 'libdl.so.2', 'libpthread.so.0', 'librt.so.1', 'ld-linux-x86-64.so.2'}, 31)
    return write_zip(out / f'{NAME}-Linux.zip', {TITLE: program, 'LICENSE.txt': licenses()})


def windows(version, program=None, out=ROOT / 'dist'):
    if not program:
        program = compile('windows', version, '-DCMAKE_TOOLCHAIN_FILE=/opt/toolchain.cmake', '-DCMAKE_PREFIX_PATH=/opt/sdl2',
                          "-DCMAKE_EXE_LINKER_FLAGS='-static -mwindows'", strip='x86_64-w64-mingw32-strip', ending='.exe')
    return write_zip(out / f'{NAME}-Windows.zip', {TITLE + '.exe': program, 'LICENSE.txt': licenses()})


TARGETS = {'handheld': handheld, 'linux': linux, 'windows': windows}


def version(text):
    if not re.fullmatch(r'(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)', text):
        raise argparse.ArgumentTypeError('expected three numbers, such as 2.3.0')
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('target', choices=TARGETS)
    parser.add_argument('--version', type=version, default='0.0.0')
    parser.add_argument('--program', type=Path, help='take this program instead of building one')
    args = parser.parse_args()
    TARGETS[args.target](args.version, args.program)


if __name__ == '__main__':
    main()
