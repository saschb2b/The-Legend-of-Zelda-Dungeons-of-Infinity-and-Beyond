"""Check actual exports and runtime behavior in disposable folders, using the checked-in delta."""
import argparse
import json
import os
import re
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
    result = subprocess.run([runner, '--headless', '--fast', '--trace', '--frames', '358',
                             '--press', '1:PAD12,40:PAD1,100:PAD1,165:PAD1',
                             '--input', '222:PAD12:down,273:PAD12:up,275:PAD14:down,301:PAD14:up,'
                             '305:PAD15:down,355:PAD15:up', '--save-dir',
                             (work / 'saves').as_posix(), (work / 'desktop/Beyond').as_posix()],
                            env={**os.environ, 'GMR_TRACE_CALL': 'draw_sprite,shader_set',
                                 'GMR_DUMP_OBJ': 'oLink', 'GMR_DUMP_EVERY': '1'}, timeout=90,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    trace = result.stdout
    if result.returncode or '[room] -> Room_Dungeon' not in trace or '[gml] error' in trace:
        print(trace[-1800:])
        raise RuntimeError('The opening dungeon failed')
    # Input events apply to the following step. Compare both cameras with the
    # simulation through holds, releases and a reversal in the opening rain.
    positions = {int(n): (float(x), float(y)) for n, x, y in re.findall(
        r'\[dump\] step (\d+) oLink .*? x=([.\d]+) y=([.\d]+)', trace)}
    draws = {}
    for n, x, y in re.findall(r'\[call\] step (\d+) draw_sprite\(\d+, [^,]+, ([.\d]+), ([.\d]+)\)'
                              r' = undefined  \(from gml_Object_oLink_Draw_0\)', trace):
        draws.setdefault(int(n), []).append((float(x), float(y)))
    for n in range(223, 359):
        x, y = positions[n - 1]
        dx = -1.5 if 276 <= n <= 301 else 1.5 if 306 <= n <= 355 else 0
        dy = -1.5 if n <= 273 else 0
        if positions[n] != (x + dx, y + dy) or draws.get(n, []).count(positions[n]) < 2:
            raise RuntimeError(f'Unexpected movement or draw at step {n}: {positions[n]}, {draws.get(n)}')
    changes = trace.count('[call] step 240 shader_set(')
    if not 0 < changes < 140:
        raise RuntimeError(f'Expected batched rain, got {changes} shader changes at step 240')
    print(f'Checked controller steps and drawn positions in the opening rain ({changes} shader changes).')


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
