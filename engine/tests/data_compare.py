#!/usr/bin/env python3
"""Compare what core/ and data/ read and write with Python's zlib, base64, Pillow and tools/gamefile.py.

  engine/tests/data_compare.py BUILD REFERENCE [zip] [png] [game] [-v]

BUILD is the build folder with the programs test_core_zip, test_core_png and test_data_game, REFERENCE the folder that
docs/TESTS.md describes. Everything is written to BUILD/compare, about 350 MB. -v shows how small each kind of data gets.
"""
import base64
import json
import random
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).parent.parent / 'tools'))
from bytecode import Bytecode
from gamefile import KINDS, GameFile

problems = 0


def check(good, what):
    global problems
    if not good:
        problems += 1
        if problems <= 40: print('wrong:', what)
    return good


def run(program, *arguments):
    done = subprocess.run([program, *map(str, arguments)], stdout=subprocess.PIPE, text=True, timeout=600)
    check(done.returncode == 0, f'{program.name} {" ".join(map(str, arguments))} ended with {done.returncode}')
    return done.stdout


def fresh(folder):
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    return folder


# --- zlib and base64 -----------------------------------------------------------------------------------------------------
def samples(reference, dice):
    """Data of many kinds as (what it is, bytes)."""
    yield 'nothing', b''
    for size in (1, 2, 3, 4, 257, 258, 259, 260, 1000, 65535, 65536, 65537): yield f'{size} zeros', bytes(size)
    for size in (1, 5, 100, 70000, 1000000): yield f'{size} random', dice.randbytes(size)
    for distance in (*range(1, 20), 31, 32, 33, 255, 4096, 4097, 32767, 32768, 32769, 40000):
        yield f'repeats after {distance}', (dice.randbytes(distance) * (100000 // distance + 2))[:100000]
    # Every byte half as frequent as the one before: codes of all lengths, up to the longest that are allowed.
    yield 'steep', bytes(min(int(dice.expovariate(0.69)), 255) for _ in range(300000))
    yield 'steeper', bytes(b for i in range(24) for b in [i] * 2 ** i)[:4000000]
    yield 'two letters', bytes(dice.choice(b'ab') for _ in range(50000))
    words = [bytes(dice.choice(b'etaoinshrdlu') for _ in range(dice.randint(1, 9))) for _ in range(3000)]
    yield 'words', b' '.join(dice.choice(words) for _ in range(100000))
    yield 'large and repetitive', (b''.join(words) * 1400)[:20000000]
    yield 'json', json.dumps([{'x': dice.random(), 'name': str(dice.choice(words)), 'items': [dice.randint(0, 9)] * 5} for _ in range(5000)]).encode()
    for path in ('game/options.ini', 'game/audiogroup1.dat', 'functions.json', 'game/game.droid'):
        if (reference / path).exists(): yield path, (reference / path).read_bytes()


def packed(data, dice, number):
    """The same data as Python's zlib packs it, with other settings each time."""
    level, window = (6, 9, 1, 0)[number % 4], dice.randint(9, 15)
    strategy = dice.choice([zlib.Z_DEFAULT_STRATEGY, zlib.Z_HUFFMAN_ONLY, zlib.Z_RLE, zlib.Z_FIXED, zlib.Z_FILTERED])
    packer = zlib.compressobj(level, zlib.DEFLATED, window, dice.randint(1, 9), strategy)
    out, at = b'', 0
    while at < len(data):  # in pieces, with empty blocks between some of them
        size = dice.randint(1, max(1, len(data)))
        out += packer.compress(data[at:at + size]); at += size
        if dice.random() < .5: out += packer.flush(dice.choice([zlib.Z_SYNC_FLUSH, zlib.Z_FULL_FLUSH, zlib.Z_PARTIAL_FLUSH]))
    return out + packer.flush()


def compare_zip(build, reference):
    folder, dice = fresh(build / 'compare/zip'), random.Random(1)
    all_samples = [(what, data) for what, data in samples(reference, dice) for _ in range(1 if len(data) > 3000000 else 4)]
    for number, (what, data) in enumerate(all_samples):
        (folder / f'{number}.raw').write_bytes(data)
        (folder / f'{number}.z').write_bytes(packed(data, dice, number))
    print(run(build / 'test_core_zip', folder), end='')
    ours = theirs = 0
    seen = set()
    for number, (what, data) in enumerate(all_samples):
        out, text = (folder / f'{number}.out').read_bytes(), (folder / f'{number}.base64').read_bytes()
        try: check(zlib.decompress(out) == data, f'zip of {what}')
        except zlib.error as error: check(False, f'zip of {what}: {error}')
        check(text == base64.b64encode(data), f'base64 of {what}')
        if what in seen: continue
        seen.add(what); usual = len(zlib.compress(data, 6))
        ours += len(out); theirs += usual
        if '-v' in sys.argv: print(f'  {what}: {len(data)} -> {len(out)}, zlib {usual}, with level 9 {len(zlib.compress(data, 9))}')
    print(f'zip: {len(all_samples)} samples, {ours} bytes packed, zlib makes {theirs} of them')


# --- PNG -----------------------------------------------------------------------------------------------------------------
def png(width, height, kind, rows, dice, extra=(), depth=8, interlaced=0, cut=1):
    """A PNG file with a random filter for every row. `rows` holds the bytes of the rows without filters."""
    def chunk(name, data): return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))
    step = max(1, {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind] * depth // 8)
    size = len(rows) // height
    out, above = b'', bytes(size)
    for y in range(height):
        row, how = rows[y * size:y * size + size], dice.randrange(5)
        line = bytearray([how])
        for i, value in enumerate(row):
            left, up, corner = (row[i - step] if i >= step else 0), above[i], (above[i - step] if i >= step else 0)
            nearest = min((abs(up - corner), 0, left), (abs(left - corner), 1, up), (abs(left + up - 2 * corner), 2, corner))[2]
            line.append((value - (0, left, up, (left + up) // 2, nearest)[how]) & 255)
        out += line; above = row
    body = zlib.compress(out)
    parts = [body[len(body) * i // cut:len(body) * (i + 1) // cut] for i in range(cut)]
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, depth, kind, 0, 0, interlaced))
            + b''.join(chunk(name, data) for name, data in extra) + b''.join(chunk(b'IDAT', part) for part in parts) + chunk(b'IEND', b''))


def compare_png(build):
    folder, dice, files = fresh(build / 'compare/png'), random.Random(2), []
    for round in range(200):
        width, height, kind = dice.randint(1, 40), dice.randint(1, 30), (0, 2, 3, 4, 6)[round % 5]
        channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind]
        colours = dice.choice([2, 5, 256])  # few of them, so that tRNS hits something
        rows = bytes(dice.randrange(colours) for _ in range(width * height * channels))
        extra = [(b'tEXt', b'Comment\0only text')] if dice.random() < .3 else []
        if kind == 3:
            extra.append((b'PLTE', dice.randbytes(3 * colours)))
            if dice.random() < .7: extra.append((b'tRNS', dice.randbytes(dice.randint(1, colours))))
        elif kind == 0 and dice.random() < .7: extra.append((b'tRNS', struct.pack('>H', dice.randrange(colours))))
        elif kind == 2 and dice.random() < .7: extra.append((b'tRNS', struct.pack('>3H', *rows[:3])))
        files.append((png(width, height, kind, rows, dice, extra, cut=dice.randint(1, 4)), True))
    # Forms that nothing in the game uses are refused.
    files.append((png(8, 8, 0, dice.randbytes(8), dice, depth=1), False))
    files.append((png(8, 8, 2, dice.randbytes(8 * 48), dice, depth=16), False))
    files.append((png(8, 8, 6, dice.randbytes(8 * 32), dice, interlaced=1), False))
    for number, (data, known) in enumerate(files):
        path = folder / f'{number}.png'
        path.write_bytes(data)
        if known: (folder / f'{number}.rgba').write_bytes(Image.open(path).convert('RGBA').tobytes())
    print(run(build / 'test_core_png', folder), end='')
    for number, (data, known) in enumerate(files):
        if not known: continue
        ours = Image.open(folder / f'{number}.out'); ours.load()
        check(ours.convert('RGBA').tobytes() == (folder / f'{number}.rgba').read_bytes(), f'write_png {number}')
    print(f'png: {len(files)} files')


# --- The game file -------------------------------------------------------------------------------------------------------
def expected(game):
    """Everything from gamefile.py in the form of the C++ structs."""
    lists = {kind: getattr(game, kind)() for kind in KINDS}
    lists['texture_items'] = list(lists['texture_items'].values())
    for texture in lists['textures']:
        texture.pop('kind')
        texture['width'], texture['height'] = struct.unpack_from('>II', game.data, texture['start'] + 16)
    for sprite in lists['sprites']:
        check(sprite.pop('sequence') == 0 and sprite.pop('kind') == 0, f'{sprite["name"]} has a sequence or a kind')
        if sprite.pop('form') == 0: sprite['speed'], sprite['speed_kind'] = 30, 0
        width, height = sprite['right'] - sprite['left'] + 1, sprite['bottom'] - sprite['top'] + 1
        sprite['masks_size'] = (width + 7) // 8 * height * sprite['masks']
        if not sprite['masks']: sprite['masks_at'] = 0
    for sequence in lists['sequences']: sequence.pop('ends_at')
    for code in lists['codes']: code['bytecode'] = code['start']
    referred = Bytecode(game).referred
    lists['references'] = [[at, index if kind == 'variable' else -1, index if kind == 'function' else -1]
                           for at, (kind, index) in sorted(referred.items())]
    return json.loads(json.dumps(lists))


def differences(ours, theirs, where=''):
    if isinstance(theirs, dict) and isinstance(ours, dict):
        for key in theirs.keys() | ours.keys():
            if key not in ours or key not in theirs: yield f'{where}.{key} is only in {"ours" if key in ours else "theirs"}'
            else: yield from differences(ours[key], theirs[key], f'{where}.{key}')
    elif isinstance(theirs, list) and isinstance(ours, list):
        if len(ours) != len(theirs): yield f'{where} has {len(ours)} entries instead of {len(theirs)}'
        for index, (a, b) in enumerate(zip(ours, theirs)): yield from differences(a, b, f'{where}[{index}]')
    elif ours != theirs: yield f'{where} is {ours!r} instead of {theirs!r}'


def numbers(value):
    if isinstance(value, dict): return sum(map(numbers, value.values()))
    return sum(map(numbers, value)) if isinstance(value, list) else 1


def compare_game(build, reference):
    program = build / 'test_data_game'
    for name in ('game', 'pictures', 'runtime-tests', 'oracle', 'stage', 'trace'):
        path = reference / f'game/{name}.droid'
        if not path.exists(): continue
        folder, game = fresh(build / f'compare/{name}'), GameFile(path)
        run(program, 'json', path, folder / 'game.json')
        ours, theirs = json.loads((folder / 'game.json').read_text()), expected(game)
        for definition in ours['filters']: definition['definition'] = json.loads(definition['definition'])
        for difference in differences(ours, theirs, name): check(False, difference)
        run(program, 'pages', path, folder)
        for number, texture in enumerate(theirs['textures']):
            (folder / 'page.png').write_bytes(game.data[texture['start']:texture['end']])
            page = Image.open(folder / 'page.png').convert('RGBA')
            check(page.size == (texture['width'], texture['height']), f'{name}: size of page {number}')
            check(page.tobytes() == (folder / f'{number}.rgba').read_bytes(), f'{name}: pixels of page {number}')
        print(f'{name}: {numbers(theirs)} values, {len(theirs["textures"])} pages')
    for number in (1, 2):
        path = reference / f'game/audiogroup{number}.dat'
        data = path.read_bytes()
        count = struct.unpack_from('<I', data, 16)[0]
        starts = struct.unpack_from(f'<{count}I', data, 20)
        theirs = [f'{at + 4} {struct.unpack_from("<I", data, at)[0]}' for at in starts]
        check(run(program, 'sounds', path).split('\n')[:-1] == theirs, f'{path.name}')
        print(f'{path.name}: {count} sounds')


def main():
    build, reference = Path(sys.argv[1]), Path(sys.argv[2])
    parts = [part for part in sys.argv[3:] if not part.startswith('-')] or ['zip', 'png', 'game']
    if 'zip' in parts: compare_zip(build, reference)
    if 'png' in parts: compare_png(build)
    if 'game' in parts: compare_game(build, reference)
    print(problems, 'problems')
    sys.exit(problems > 0)


if __name__ == '__main__':
    main()
