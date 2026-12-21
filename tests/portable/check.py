"""Check actual exports and runtime behavior in disposable folders, using the checked-in delta."""
import argparse
import json
import os
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path
from zipfile import ZipFile

import portable
from platforms import desktop, gmrunner
from platforms.android.build import write_delta

ROOT = portable.ROOT
BUILD = ROOT / '.build'
UPSTREAM = BUILD / 'port.zip'


def android(work, expected):
    manifest, patch = portable.payload()
    with portable.archive(UPSTREAM, manifest, work) as (_, game):
        original = game.read('assets/game.droid')
    with (work / 'patch.bin').open('xb') as delta:
        write_delta(delta, manifest, patch, original, UPSTREAM.stat().st_size)
    subprocess.run(['javac', '-d', work, ROOT / 'platforms/android/Patch.java',
                    ROOT / 'tests/portable/PatchCheck.java'], check=True)
    subprocess.run(['java', '-cp', work, 'io.github.saschb2b.beyond.PatchCheck', work, UPSTREAM], check=True)
    with ZipFile(work / 'Beyond.zip') as archive:
        files = {path.relative_to(expected).as_posix(): path for path in expected.rglob('*') if path.is_file()}
        for name, path in files.items():
            if archive.read(name) != path.read_bytes():
                raise RuntimeError(f'Android and desktop exports differ in {name}')
        if set(archive.namelist()) != files.keys():
            raise RuntimeError('Unexpected files in the Android export')
        print(f'Android rejected the wrong ZIP and matched all {len(files)} exported files.')


def smoke(work, runner):
    result = subprocess.run([runner, '--headless', '--fast', '--trace', '--frames', '210',
                             '--press', '40:ENTER,100:ENTER,165:ENTER', '--save-dir',
                             (work / 'saves').as_posix(), (work / 'desktop/Beyond').as_posix()],
                            env={**os.environ, 'GMR_TRACE_CALL': 'draw_sprite'}, timeout=90,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    trace = result.stdout
    if (result.returncode or '[room] -> Room_Dungeon' not in trace
            or 'from gml_Object_oLink_Draw_0)' not in trace or '[gml] error' in trace):
        print(trace[-1800:])
        raise RuntimeError('The opening dungeon or player draw event failed')
    print('Reached the opening dungeon and drew the player.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runner', type=Path, default=BUILD / 'gmrunner/gmrunner')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=BUILD) as folder:
        work = Path(folder)
        desktop.write_archive(work / 'launcher.zip')
        with ZipFile(work / 'launcher.zip') as launcher:
            config = json.loads(launcher.read('recomplauncher.json'))
            dump = config['inputs'][0]['dumps'][0]
            if (dump['size'] != UPSTREAM.stat().st_size or
                    dump['crc32'] != f'{zlib.crc32(UPSTREAM.read_bytes()):08x}'):
                raise RuntimeError('RecompLauncher input is out of sync')
        expected = work / 'desktop'
        portable.export('desktop', expected, UPSTREAM)
        game = (expected / 'Beyond/data.win').read_bytes()
        # The mobile and Switch runners choose the save directory from GEN8.
        pointer, = struct.unpack_from('<I', game, 16 + 40)
        if game[8:12] != b'GEN8' or not game.startswith(gmrunner.SAVE_NAME.encode() + b'\0', pointer):
            raise RuntimeError('Missing portable save name')
        smoke(work, args.runner)
        android(work, expected)


if __name__ == '__main__':
    main()
