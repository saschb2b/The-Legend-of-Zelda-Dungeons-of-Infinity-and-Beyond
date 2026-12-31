"""Take the game's existing 48-pixel PNG from the icon written by platforms/icons.py."""

import struct
import sys
from pathlib import Path


def icon():
    data = (Path(__file__).resolve().parents[1] / 'windows/beyond.ico').read_bytes()
    for i in range(struct.unpack_from('<H', data, 4)[0]):
        width, height, size, offset = struct.unpack_from('<BB6xII', data, 6 + 16 * i)
        if width == height == 48:
            return data[offset:offset + size]
    raise ValueError('Missing 48-pixel icon')


if __name__ == '__main__':
    Path(sys.argv[1]).write_bytes(icon())
