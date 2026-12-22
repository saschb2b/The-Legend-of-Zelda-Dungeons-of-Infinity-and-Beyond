"""Check actual exports and runtime behavior in disposable folders, using the checked-in delta."""
import argparse
import json
import os
import re
import struct
import subprocess
import tempfile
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
    files = {path.relative_to(expected / 'Beyond'): path for path in (expected / 'Beyond').rglob('*') if path.is_file()}
    for game in [work / 'android/Beyond', work / 'android/update']:
        if {path.relative_to(game) for path in game.rglob('*') if path.is_file()} != files.keys():
            raise RuntimeError('Unexpected files in the Android game')
        for name, path in files.items():
            if (game / name).read_bytes() != path.read_bytes():
                raise RuntimeError(f'Android and desktop exports differ in {name}')
    print(f'Android rejected the wrong ZIP and matched all {len(files)} files on first launch and offline update.')


def smoke(work, runner):
    result = subprocess.run([runner, '--headless', '--fast', '--trace', '--frames', '675',
                             '--press', '1:PAD12,40:PAD1,100:PAD1,165:PAD1,664:PAD0',
                             '--input', '222:PAD12:down,273:PAD12:up,275:PAD14:down,301:PAD14:up,'
                             '305:PAD15:down,355:PAD15:up,360:PAD14:down,384:PAD14:up,'
                             '390:PAD12:down,523:PAD15:down,557:PAD15:up,660:PAD12:up', '--save-dir',
                             (work / 'saves').as_posix(), (work / 'desktop/Beyond').as_posix()],
                            env={**os.environ, 'GMR_TRACE_CALL': 'draw_sprite,shader_set,camera_set_view_pos,gamepad_set_vibration',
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
    # Walk north into the trees, slide up-right, then resume walking north.
    # An inclusive edge used to teleport the player to the far side of the wall.
    camera = {int(n): (float(x), float(y)) for n, x, y in re.findall(
        r'\[call\] step (\d+) camera_set_view_pos\(\d+, ([.\d-]+), ([.\d-]+)\)'
        r' = undefined  \(from gml_Object_oCamera_Step_2\)', trace)}
    for n in range(359, 661):
        for path in (positions, camera):
            if max(abs(a - b) for a, b in zip(path[n], path[n - 1])) > 2.5:
                raise RuntimeError(f'Jump at step {n}: {path[n - 1]} -> {path[n]}')
        x, y = positions[n]
        cx, cy = camera[n]
        if not (0 <= x - cx < 256 and 0 <= y - cy < 224 and draws.get(n, []).count((x, y)) >= 2):
            raise RuntimeError(f'Player left the camera at step {n}')
    if positions[660][0] <= 920 or positions[660][1] >= 1180:
        raise RuntimeError(f'Failed to slide past the trees: {positions[660]}')
    if re.search(r'gamepad_set_vibration\(\d+, (?!0, 0\))', trace):
        raise RuntimeError('Walking or swinging the sword triggered vibration')
    changes = trace.count('[call] step 240 shader_set(')
    if not 0 < changes < 140:
        raise RuntimeError(f'Expected batched rain, got {changes} shader changes at step 240')
    print(f'Checked controller steps and drawn positions in the opening rain ({changes} shader changes).')


def castle(work, runner):
    # Entering the castle builds the first floor. An error there leaves the
    # screen black behind the HUD, because the fade only starts at the end.
    for seed in range(1, 4):
        result = subprocess.run([runner, '--headless', '--fast', '--trace', '--seed', str(seed), '--frames', '480',
                                 '--press', '1:PAD12,40:PAD1,100:PAD1,165:PAD1',
                                 '--set', 'oLink.Castle_Entering=1@300', '--save-dir',
                                 (work / f'castle-{seed}').as_posix(), (work / 'desktop/Beyond').as_posix()],
                                env={**os.environ, 'GMR_WATCH_GLOBAL': 'FadeIn'}, timeout=90,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        trace = result.stdout
        fades = re.findall(r'step \d+ global\.FadeIn = (\w+)', trace)
        if result.returncode or '[gml] error' in trace or fades[-2:] != ['true', 'false']:
            print(trace[-1800:])
            raise RuntimeError(f'The castle stayed black with seed {seed}')
    print('Entered the castle and faded in on three generated floors.')


def controllers(work, runner):
    # A scripted pad has no ID. Real ones do, and the game's Input library picks
    # a layout by ID: from its database, from built-in rules or from a blacklist.
    # Each has to pass the title with A and report ZR.
    shim = work / 'controller.so'
    flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl2'], check=True, stdout=subprocess.PIPE, text=True)
    subprocess.run(['cc', '-shared', '-fPIC', '-o', shim, ROOT / 'tests/portable/controller.c',
                    *flags.stdout.split(), '-ldl'], check=True)
    pads = {'8BitDo Pro 2': '2dc8:6006', 'Xbox One': '045e:02e0', 'Xbox Series': '045e:0b13',
            'Switch Pro': '057e:2009', 'DualSense': '054c:0ce6'}
    for name, pad in pads.items():
        vendor, product = (part[2:] + part[:2] for part in pad.split(':'))
        result = subprocess.run([runner, '--headless', '--fast', '--trace', '--frames', '160',
                                 '--press', '40:PAD1,100:PAD1', '--input', '60:PAD7:down', '--save-dir',
                                 (work / pad.replace(':', '-')).as_posix(), (work / 'desktop/Beyond').as_posix()],
                                env={**os.environ, 'LD_PRELOAD': shim.as_posix(), 'PAD_ID': pad,
                                     'GMR_TRACE_CALL': 'gamepad_button_check'}, timeout=90,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        trace = result.stdout
        if (result.returncode or f'(vendor={vendor}, product={product})' not in trace or '[room] -> Room_Menu' not in trace
                or not re.search(r'step 7\d gamepad_button_check\(0, 32776\) = 1', trace)):
            print(trace[-1800:])
            raise RuntimeError(f'The {name} controller ({pad}) did not reach the game')
    print(f'Passed the title and read ZR with {len(pads)} controllers the game knows by ID.')


def labels(game):
    """Name each variable slot the way gmRunner's VM.cpp does, where the last entry wins."""
    pos, names = 8, {}
    while pos < len(game):
        tag, size = struct.unpack_from('<4sI', game, pos)
        if tag == b'VARI':
            for entry in range(pos + 20, pos + 8 + size - 19, 20):
                pointer, scope, slot = struct.unpack_from('<Iii', game, entry)
                if slot >= 0 and scope != -7:
                    length, = struct.unpack_from('<I', game, pointer - 4)
                    names[slot] = game[pointer:pointer + length].decode()
        pos += 8 + size
    return names


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runner', type=Path, default=BUILD / 'gmrunner/gmrunner')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=BUILD) as folder:
        work = Path(folder)
        desktop.write_archive(work / 'launcher.zip')
        with ZipFile(work / 'launcher.zip') as launcher:
            config = json.loads(launcher.read('recomplauncher.json'))
            if config.get('inputs') or config['start']['args'] != ['--data-dir', '{data}']:
                raise RuntimeError('The launcher must start without requesting game files')
        expected = work / 'desktop'
        portable.export('desktop', expected, UPSTREAM)
        game = (expected / 'Beyond/data.win').read_bytes()
        # The mobile and Switch runners choose the save directory from GEN8.
        pointer, = struct.unpack_from('<I', game, 16 + 40)
        if game[8:12] != b'GEN8' or not game.startswith(gmrunner.SAVE_NAME.encode() + b'\0', pointer):
            raise RuntimeError('Missing portable save name')
        # Copied rooms look up their properties by these listed names.
        names = labels(game)
        for name in ('name', 'type', 'value'):
            if names.get(gmrunner.SLOTS[name]) != name:
                raise RuntimeError(f'gmRunner lists the field "{name}" as "{names.get(gmrunner.SLOTS[name])}"')
        smoke(work, args.runner)
        castle(work, args.runner)
        controllers(work, args.runner)
        android(work, expected)


if __name__ == '__main__':
    main()
