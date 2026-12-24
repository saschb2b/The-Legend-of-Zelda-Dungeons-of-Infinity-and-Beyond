#!/usr/bin/env python3
"""Keeps the tiles of the floor in front of the castle for the title (engine/view/kept_floor.h).

scene.py kept --seed 1 --steps 340 --do "280 keep" --do "300 room 1" --do "330 keep"
keep_floor.py .build/scenes/kept/log.txt

Only the tufts of grass are thrown with dice there, so any seed will do. What lies below the upper floor is left out, because nobody sees it."""
import sys
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / 'view/kept_tiles.h'
# In the order of RoomTiles::Map
MAPS = ['FloorLower', 'WallsLower', 'DecorLower', 'Floor', 'Stairs', 'StairsDecor', 'Walls', 'Decor', 'Higher', 'Highest', 'Ceiling', 'WaterLower', 'Water', 'Lava']
HIDDEN = {'FloorLower', 'WallsLower', 'DecorLower', 'WaterLower'}
COLUMNS, ROWS = 32, 64
MIRRORED = 1 << 28
LETTERS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/'
SAME, RISING, ABOVE = range(3)


def read(log):
    rooms = {}
    maps = None
    for line in log.read_text(errors='replace').splitlines():
        if ' kept 0 ' in line:
            maps = rooms.setdefault(int(line.split(' kept 0 ')[1].split()[0]), [])
        elif line.startswith('map ') and maps is not None:
            maps.append([int(tile) for run in line[4:].split() for tile, count in [run.split('*')] for _ in range(int(count))])
    return rooms


def packed(tiles):
    """Runs of a tile, of tiles that follow one another, or of what stands two rows above, four letters each."""
    text, at = '', 0
    while at < len(tiles):
        most = min(COLUMNS * 2, len(tiles) - at)
        def run(fits):
            count = 0
            while count < most and fits(at + count):
                count += 1
            return count
        runs = [(run(lambda i: tiles[i] == tiles[at]), SAME), (run(lambda i: tiles[i] == tiles[at] + i - at and tiles[at]), RISING),
                (run(lambda i: i >= 2 * COLUMNS and tiles[i] == tiles[i - 2 * COLUMNS]), ABOVE)]
        count, kind = max(runs, key=lambda one: one[0])
        tile = 0 if kind == ABOVE else tiles[at]
        number = tile & 0x7fff | (0x8000 if tile & MIRRORED else 0) | kind << 16
        assert tile & ~MIRRORED < 0x8000
        text += LETTERS[count - 1] + LETTERS[number >> 12] + LETTERS[number >> 6 & 63] + LETTERS[number & 63]
        at += count
    return text


def main():
    rooms = read(Path(sys.argv[1]))
    lines = ['// The tiles of the floor in front of the castle, both of its fields one below the other: the northern one comes first. Written by',
             '// tools/keep_floor.py, which says what the letters mean.', '#pragma once', '', 'namespace beyond {', '',
             '// By RoomTiles::Map. Those that are empty or lie below others are nullptr.', 'constexpr const char* kKeptTiles[] = {']
    for number, name in enumerate(MAPS):
        tiles = rooms[1][number] + rooms[0][number]
        assert len(tiles) == 2 * COLUMNS * ROWS
        if name in HIDDEN or not any(tiles):
            lines.append(f'    nullptr,  // {name}')
            continue
        text = packed(tiles)
        lines.append(f'    // {name}')
        lines += [f'    "{text[at:at + 160]}"' for at in range(0, len(text), 160)]
        lines[-1] += ','
    lines += ['};', '', '}  // namespace beyond', '']
    OUT.write_text('\n'.join(lines))
    print(OUT, OUT.stat().st_size, 'bytes')


main()
