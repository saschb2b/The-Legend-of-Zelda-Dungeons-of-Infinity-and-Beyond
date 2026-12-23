#!/usr/bin/env python3
"""Cuts the picture of our logo for the game out of the one it was carved as.

  engine/tools/logo_picture.py LOGO.png GAME_FOLDER

game/scripts/NovaLogo.gml knows where its letters are and makes the smaller pictures that small screens need.
"""
import sys
from pathlib import Path

from PIL import Image

TOP, BOTTOM = 22, 750  # the rows with something in them, and 1600 x 728 can be halved twice

source, path = Image.open(sys.argv[1]).convert('RGBA'), Path(sys.argv[2]) / 'pictures/sNovaLogo.png'
whole = source.crop((0, TOP, source.width, BOTTOM))
# What nobody sees costs nothing: no colour where nothing covers, and the soft dark below the letters in steps of four
data = bytearray(whole.tobytes())
for at in range(0, len(data), 4):
    cover = data[at + 3]
    if cover < 2:
        data[at:at + 4] = bytes(4)
    elif cover < 200:
        for part in range(at, at + 4):
            data[part] &= 252
Image.frombytes('RGBA', whole.size, bytes(data)).save(path, optimize=True)
print(path, path.stat().st_size, 'bytes')
