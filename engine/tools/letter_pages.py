"""Pack only the signs of each language, including the ones still being tried with --language.

The source picture is an eight-bit grey PNG. Each scan line holds one sign, unfiltered, in three hands.
The order is in the text file beside it. Only making a new drawing needs Pillow and the original fonts.
"""
import struct
import zlib
from functools import lru_cache
from pathlib import Path

import po

HERE = Path(__file__).resolve().parents[2] / 'game/pictures'
NAMES = {'ja': '日本語'}
PIXELS, SMOOTH = 20 * 20 * 2, 40 * 40
ROW = PIXELS + 2 * SMOOTH


def signs(language):
    # A sign may be outside the ranges for Japanese writing, as the arrow on a grave is.
    from measure import base_widths
    used = {c for entry in language.entries if not entry.key.startswith('site.') for text in entry.texts for c in text}
    return used - base_widths('sNovaLetters').keys() - {'\n'}


def save(code, rows):
    def chunk(name, data):
        return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))
    order = ''.join(sorted(rows))
    grey = b''.join(b'\0' + rows[c] for c in order)
    header = struct.pack('>IIBBBBB', ROW, len(order), 8, 0, 0, 0, 0)
    base = HERE / f'letters_{code}'
    base.with_suffix('.png').write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(grey, 9)) + chunk(b'IEND', b''))
    base.with_suffix('.txt').write_text(order + '\n', encoding='utf-8')


@lru_cache(maxsize=None)
def drawings(code):
    base = HERE / f'letters_{code}'
    order = base.with_suffix('.txt').read_text(encoding='utf-8').rstrip('\n')
    picture = base.with_suffix('.png').read_bytes()
    raw = zlib.decompress(picture[41:-16])  # one IDAT after IHDR
    if len(raw) != len(order) * (1 + ROW) or any(raw[::ROW + 1]):
        raise ValueError(f'Bad rows in {base}.png')
    return {c: raw[i + 1:i + 1 + ROW] for c, i in zip(order, range(0, len(raw), ROW + 1))}


def glass(language, rows):
    """The last empty cells of touch/controls.png, in the same hand as greetings above a head."""
    used = sorted({c for entry in language.entries if entry.key.startswith('play.glass.') for text in entry.texts for c in text if c in rows})
    if len(used) > 44:
        raise ValueError('The touch labels no longer fit in the last row of controls.png')
    result = bytearray()
    for c in used:
        field = rows[c][-SMOOTH:]
        result.extend(c.encode() + b' 900\n')
        # The 70 by 74 field has its baseline at 53. Half that size on the glass.
        for y in range(40):
            for x in range(32):
                u, v = round((x + 1.5) * 40 / 35), round((y - 1) * 40 / 37)
                sample = field[40 * v + u] if 0 <= v < 40 else 0
                result.append(max(0, min(255, 128 + (sample - 128) * 7)))
    return result


def pages(folder):
    files, shared = {}, set()
    for code, name in NAMES.items():
        path = folder / 'text' / (code + '.po')
        language = po.read(path) if path.exists() else None
        wanted = signs(language) - set(''.join(NAMES.values())) if language else set()
        rows = drawings(code)
        missing = (wanted | set(name)) - rows.keys()
        if missing:
            from letters import make_rows
            rows.update(make_rows(code, missing))
            import measure
            measure.widths.cache_clear()
        if language and (folder / 'touch').exists() and (labels := glass(language, rows)):
            files[f'touch/{code}/glass'] = labels
        for part, letters in [('names', ''.join(c for c in name if c not in shared)), (code, ''.join(sorted(wanted)))]:
            if not letters:
                continue
            prefix = f'letters/{part}/'
            files[prefix + 'signs'] = files.get(prefix + 'signs', b'') + letters.encode()
            for face, start, end in [('pixels', 0, PIXELS), ('heading', PIXELS, PIXELS + SMOOTH), ('world', PIXELS + SMOOTH, ROW)]:
                files[prefix + face] = files.get(prefix + face, b'') + b''.join(rows[c][start:end] for c in letters)
        shared.update(name)
    return files
