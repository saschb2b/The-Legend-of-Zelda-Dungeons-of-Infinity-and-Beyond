#!/usr/bin/env python3
"""Show a part of the game's tile sheet, with the numbers of columns and rows that view/sheet.cpp uses (docs/VIEW.md).

  engine/tools/sheet.py GAME OUT.png LEFT TOP RIGHT BOTTOM [ZOOM]     in tiles, the last column and row are not in it
"""
import io
import sys

from PIL import Image, ImageDraw

from gamefile import GameFile

COLUMNS, ROWS, SIZE = 156, 100, 8  # the sheet as its author drew it. In the file its tiles lie in another order, each with a border


def read_sheet(path):
    game = GameFile(path)
    tiles = next(t for t in game.tilesets() if t['tiles'] == COLUMNS * ROWS)
    picture = list(game.texture_items().values())[tiles['picture']]
    texture = game.textures()[picture['page']]
    page = Image.open(io.BytesIO(game.data[texture['start']:texture['end']])).convert('RGBA')
    wide, high = SIZE + 2 * tiles['border_x'], SIZE + 2 * tiles['border_y']
    sheet = Image.new('RGBA', (COLUMNS * SIZE, ROWS * SIZE))
    for number in range(COLUMNS * ROWS):
        place = tiles['tile_ids'][number * tiles['frames']]
        x = picture['source_x'] + place % tiles['columns'] * wide + tiles['border_x']
        y = picture['source_y'] + place // tiles['columns'] * high + tiles['border_y']
        sheet.paste(page.crop((x, y, x + SIZE, y + SIZE)), (number % COLUMNS * SIZE, number // COLUMNS * SIZE))
    return sheet


def with_numbers(sheet, left, top, right, bottom, zoom):
    size, edge = SIZE * zoom, 24
    out = Image.new('RGB', (edge + (right - left) * size, edge + (bottom - top) * size), (90, 60, 110))
    part = sheet.crop((left * SIZE, top * SIZE, right * SIZE, bottom * SIZE)).resize(((right - left) * size, (bottom - top) * size), Image.NEAREST)
    out.paste(part, (edge, edge), part)
    draw = ImageDraw.Draw(out)
    for column in range(left, right):
        x = edge + (column - left) * size
        draw.line([(x, edge), (x, out.height)], fill=(220, 220, 220) if column % 10 == 0 else (120, 120, 120))
        draw.text((x + 2, 6), str(column), fill=(255, 255, 0))
    for row in range(top, bottom):
        y = edge + (row - top) * size
        draw.line([(edge, y), (out.width, y)], fill=(220, 220, 220) if row % 10 == 0 else (120, 120, 120))
        draw.text((2, y + 2), str(row), fill=(255, 255, 0))
    return out


def main():
    if len(sys.argv) not in (7, 8):
        sys.exit(__doc__)
    left, top, right, bottom, zoom = (int(number) for number in [*sys.argv[3:7], *(sys.argv[7:] or ['4'])])
    with_numbers(read_sheet(sys.argv[1]), left, top, right, bottom, zoom).save(sys.argv[2])


if __name__ == '__main__':
    main()
