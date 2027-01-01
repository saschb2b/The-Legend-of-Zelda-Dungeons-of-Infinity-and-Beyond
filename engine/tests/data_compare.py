#!/usr/bin/env python3
"""Compare what core/ and data/ read and write with Python's zlib, zipfile, base64, Pillow and tools/gamefile.py.

  engine/tests/data_compare.py BUILD REFERENCE [zip] [archive] [png] [game] [additions] [-v]

BUILD is the build folder with the programs test_core_zip, test_core_archive, test_core_png, test_data_game and
test_data_additions, REFERENCE the folder that docs/TESTS.md describes. Everything is written to BUILD/compare, about 350 MB.
-v shows how small each kind of data gets.
"""
import base64
import hashlib
import json
import random
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib
from pathlib import Path

from PIL import Image

ENGINE = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ENGINE / 'tools'))
import additions
from bytecode import Bytecode
from gamefile import KINDS, GameFile

problems = 0


def check(good, what):
    global problems
    if not good:
        problems += 1
        if problems <= 40: print('wrong:', what)
    return good


def run(program, *arguments, seconds=600):
    done = subprocess.run([program, *map(str, arguments)], stdout=subprocess.PIPE, text=True, timeout=seconds)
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


# --- ZIP files -----------------------------------------------------------------------------------------------------------
def compare_archive(build, reference):
    folder, dice, wanted = fresh(build / 'compare/archive'), random.Random(3), []
    pieces = [data for _, data in samples(reference, dice) if len(data) < 3000000]
    for number in range(60):
        lines = ''
        with zipfile.ZipFile(folder / f'{number}.zip', 'w') as archive:
            for index in range(dice.choice([0, 1, 10, 300 if number == 0 else 20])):
                name = dice.choice(['', 'data/', 'data/more things/', 'Übung/']) + f'{index} {dice.choice(["x", "(1)", "é", "[a]"])}.bin'
                data = dice.choice(pieces) if dice.random() < .3 else dice.randbytes(dice.randrange(50))
                if dice.random() < .1: name, data = f'folder {index}/', b''
                info = zipfile.ZipInfo(name, (1980 + dice.randrange(100), 2, 3, 4, 5, 6))
                info.compress_type = zipfile.ZIP_STORED if name[-1] == '/' else dice.choice([zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED])
                info.extra = dice.choice([b'', struct.pack('<HH', 0x7777, 5) + b'extra'])
                info.comment = dice.choice([b'', b'of a file'])
                archive.writestr(info, data, compresslevel=dice.randrange(1, 10))
                lines += f'{hashlib.sha256(data).hexdigest()} {name}\n'
            archive.comment = dice.choice([b'', b'PK\5\6 is not its end', bytes(65535)])
        wanted.append(lines)
    print(run(build / 'test_core_archive', folder), end='')
    for number, lines in enumerate(wanted): check((folder / f'{number}.out').read_text() == lines, f'{number}.zip')
    print(f'archive: {len(wanted)} files')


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
    lists['texture_items'] = [item | dict(empty_left=0, empty_top=0, empty_right=0, empty_bottom=0) for item in lists['texture_items'].values()]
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


# --- Our additions -------------------------------------------------------------------------------------------------------
def pictures_of(path, width, height, count):
    """The pictures in a sheet, row by row: where each one lies in it, and the picture."""
    sheet = Image.open(path).convert('RGBA')
    for number in range(count):
        x, y = number % (sheet.width // width) * width, number // (sheet.width // width) * height
        yield (x, y), sheet.crop((x, y, x + width, y + height))


def blank(picture):
    """The bytes of a picture with nothing where nobody can see something."""
    return Image.composite(picture, Image.new('RGBA', picture.size), picture.getchannel('A').point(lambda alpha: 255 * (alpha > 0))).tobytes()


def compare_additions(build, reference):
    """The original with our additions as the program has it, against the original with every line of additions.txt done here."""
    original, source = reference / 'original/game.droid', ENGINE.parent / 'game'
    folder = fresh(build / 'compare/additions')
    for name, added in (('old', reference / 'additions'), ('new', source)):
        done = subprocess.run([sys.executable, ENGINE / 'tools/additions.py', added, folder / f'{name}.pack', '--original', original], timeout=600)
        if not check(done.returncode == 0, f'the pack of {added}'): return
    print(run(build / 'test_data_additions', reference, folder / 'old.pack', folder / 'new.pack', seconds=1200), end='')  # it took 805

    run(build / 'test_data_game', 'json', original, folder / 'game.json', folder / 'new.pack')
    run(build / 'test_data_game', 'pages', original, folder, folder / 'new.pack')
    ours, game = json.loads((folder / 'game.json').read_text()), GameFile(original)
    theirs, pack = expected(game), zipfile.ZipFile(folder / 'new.pack')
    originals = {sprite['name']: sprite['pictures'][:] for sprite in theirs['sprites']}
    before = {kind: len(entries) for kind, entries in theirs.items() if isinstance(entries, list)}
    pages = [Image.frombytes('RGBA', (t['width'], t['height']), (folder / f'{i}.rgba').read_bytes()) for i, t in enumerate(ours['textures'])]
    data = (folder / 'new.pack').read_bytes()
    looked_at = set()

    def picture(number, wanted, what, place=(0, 0), sheet=None):
        """Looks at one of our new pictures: its page, which is its own or that of its whole sheet, its pixels, and what text measures of it."""
        item, (width, height) = ours['texture_items'][number], wanted.size
        page, (x, y) = item['page'], place
        right_page = page not in looked_at if sheet is None or place == (0, 0) else page == max(looked_at)
        check(page >= before['textures'] and right_page, f'{what}: page {page} is not its own')
        looked_at.add(page)
        all_of_it = {'source_x': x, 'source_y': y, 'source_width': width, 'source_height': height, 'target_x': 0, 'target_y': 0,
                     'target_width': width, 'target_height': height, 'bound_width': width, 'bound_height': height}
        check(pages[page].size == (sheet or wanted.size) and all_of_it.items() <= item.items(), f'{what}: is {item}')
        check(blank(pages[page].crop((x, y, x + width, y + height))) == blank(wanted), f'{what}: pixels')
        seen = Image.frombytes('RGBA', wanted.size, blank(wanted)).getchannel('A').getbbox() or (0, 0, 1, 1)
        measured = (item['empty_left'], item['empty_top'], width - item['empty_right'], height - item['empty_bottom'])
        check(measured == seen, f'{what}: text measures {measured} instead of {seen}')

    def find(kind, name): return next(i for i, entry in enumerate(theirs[kind]) if entry['name'] == name)

    for kind, name, line, settings in additions.read(source / 'additions.txt'):
        if kind == 'file': continue
        known = [entry['name'] for entry in theirs[kind + 's']]
        if name not in known:
            new = {'sprite': dict(name=name, transparent=0, smooth=0, preload=0, box_mode=0, speed=30, speed_kind=0, pictures=[]),
                   'sound': dict(name=name, effects=0, volume=1, pitch=1, group=0, seconds=0), 'shader': dict(name=name, kind=1),
                   'object': dict(name=name, sprite=-1, visible=1, managed=0, solid=0, depth=0, persistent=0, parent=-100, mask=-1, physics=0, events=[])}
            theirs[kind + 's'].append(new[kind])
        entry = theirs[kind + 's'][find(kind + 's', name)]
        file_group = entry.get('group')
        for _, (setting, *values) in settings:
            if setting == 'file':
                contents = (source / values[0]).read_bytes()
                entry |= dict(file=Path(values[0]).name, type='.wav' if values[0].endswith('wav') else None, flags=101 if values[0].endswith('wav') else 102,
                              pitch=1, effects=0, seconds=0, data=len(theirs['audio']))
                file_group = 0
                at = data.index(contents)
                theirs['audio'].append([at, len(contents), 1])
            elif setting == 'volume': entry['volume'] = struct.unpack('f', struct.pack('f', float(values[0])))[0]
            elif setting == 'group': entry['group'] = theirs['audio_groups'].index(values[0])
            elif setting == 'size': entry['width'], entry['height'] = map(int, values)
            elif setting == 'origin': entry['origin_x'], entry['origin_y'] = map(int, values)
            elif setting == 'box': entry |= dict(zip(('left', 'top', 'right', 'bottom'), map(int, values)))
            elif setting == 'speed': entry |= dict(speed=float(values[0]), speed_kind=0)
            elif setting == 'slices':
                entry['nine_slice'] = dict(zip(('left', 'top', 'right', 'bottom'), map(int, values))) | dict(enabled=1, modes=[int(v) for v in values[4:]])
            elif setting in ('vertex', 'fragment'):
                text = next(shader for shader in ours['shaders'] if shader['name'] == name)[setting]
                check(text.endswith((source / values[0]).read_text()) and 'gm_' in text[:300], f'{name}: {setting}')
                entry[setting] = text
                if setting == 'vertex': entry['attributes'] = [a for a in ('in_Position', 'in_Normal', 'in_Colour', 'in_TextureCoord') if a in text]
            elif setting in ('sprite', 'parent'): entry[setting] = find('sprites' if setting == 'sprite' else 'objects', values[0])
            elif setting in ('depth', 'width', 'height'): entry[setting] = int(values[0])
            elif setting in ('persistent', 'solid'): entry[setting] = 1
            elif setting == 'invisible': entry['visible'] = 0
            elif setting == 'view':
                number, *place = map(int, values)
                entry['views'][number] |= dict(zip(('x', 'y', 'width', 'height', 'port_width', 'port_height'), place))
        if kind == 'sound' and entry['group'] != file_group: entry['file_group'] = file_group
        if kind == 'sprite':
            if any(words[0] in ('size', 'box') for _, words in settings): entry |= dict(separate_masks=0, masks=0, masks_at=0, masks_size=0)
            items = ours['sprites'][find('sprites', name)]['pictures']
            apart = any(words[0] == 'apart' for _, words in settings)
            if any(words[0] == 'original' for _, words in settings):
                entry['pictures'] = []
            for _, (setting, *values) in settings:
                if setting == 'original':
                    for frame in values[1:]:
                        item = theirs['texture_items'][originals[values[0]][int(frame)]]
                        x, y = item['source_x'], item['source_y']
                        part = pages[item['page']].crop((x, y, x + item['source_width'], y + item['source_height']))
                        wanted = Image.new('RGBA', (entry['width'], entry['height']))
                        wanted.paste(part, (item['target_x'], item['target_y']))
                        index = len(entry['pictures'])
                        picture(items[index], wanted, f'{name} {index}')
                        entry['pictures'].append(items[index])
                elif setting == 'picture':
                    index = int(values[0])
                    for _, wanted in pictures_of(source / values[1], entry['width'], entry['height'], 1): picture(items[index], wanted, f'{name} {index}')
                    entry['pictures'][index:index + 1] = [items[index]]
                elif setting == 'pictures':
                    sheet = Image.open(source / values[1]).size
                    for index, (place, wanted) in enumerate(pictures_of(source / values[1], entry['width'], entry['height'], int(values[0]))):
                        if apart: picture(items[index], wanted, f'{name} {index}', place, sheet)
                        else: picture(items[index], wanted, f'{name} {index}')
                    entry['pictures'] = items[:int(values[0])]
        if kind == 'tileset':
            item = theirs['texture_items'][entry['picture']]
            start, end = theirs['textures'][item['page']]['start'], theirs['textures'][item['page']]['end']
            (folder / 'page.png').write_bytes(game.data[start:end])
            page, width, height = Image.open(folder / 'page.png').convert('RGBA'), entry['tile_width'], entry['tile_height']
            for _, (setting, *values) in settings:
                sheet = Image.open(source / values[-1]).convert('RGBA')
                for index, tile in enumerate(map(int, values[:-1])):
                    x, y = index % (sheet.width // width) * width, index // (sheet.width // width) * height
                    part = sheet.crop((x, y, x + width, y + height))
                    border_x, border_y = entry['border_x'], entry['border_y']
                    left = item['source_x'] + tile % entry['columns'] * (width + 2 * border_x)
                    top = item['source_y'] + tile // entry['columns'] * (height + 2 * border_y)
                    for to_y in range(height + 2 * border_y):
                        for to_x in range(width + 2 * border_x):
                            pixel = part.getpixel((min(max(to_x - border_x, 0), width - 1), min(max(to_y - border_y, 0), height - 1)))
                            page.putpixel((left + to_x, top + to_y), pixel)
            check(page.tobytes() == pages[item['page']].tobytes(), f'{name}: pixels of its page')
            changed = item['page']

    # Everything else is as it was. The new pictures were looked at one by one, and so were the new pages.
    for kind in ('texture_items', 'textures'): ours[kind] = ours[kind][:before[kind]]
    for definition in ours['filters']: definition['definition'] = json.loads(definition['definition'])
    for difference in differences(ours, theirs, 'additions'): check(False, difference)
    for number in range(before['textures']):
        start, end = theirs['textures'][number]['start'], theirs['textures'][number]['end']
        (folder / 'page.png').write_bytes(game.data[start:end])
        check(number == changed or Image.open(folder / 'page.png').convert('RGBA').tobytes() == pages[number].tobytes(), f'pixels of page {number}')
    check(len(looked_at) == len(pages) - before['textures'], 'a new page without a picture')
    print(f'additions: {numbers(theirs)} values, {len(looked_at)} new pages')


def main():
    build, reference = Path(sys.argv[1]), Path(sys.argv[2])
    parts = [part for part in sys.argv[3:] if not part.startswith('-')] or ['zip', 'archive', 'png', 'game', 'additions']
    if 'zip' in parts: compare_zip(build, reference)
    if 'archive' in parts: compare_archive(build, reference)
    if 'png' in parts: compare_png(build)
    if 'game' in parts: compare_game(build, reference)
    if 'additions' in parts: compare_additions(build, reference)
    print(problems, 'problems')
    sys.exit(problems > 0)


if __name__ == '__main__':
    main()
