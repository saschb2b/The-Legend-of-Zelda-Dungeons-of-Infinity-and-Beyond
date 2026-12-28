#!/usr/bin/env python3
"""The clothes of the guests in the arcade's hall: arcade_people.py [FOLDER]

Nobody lives twice. Who stands in the village or plays at one of the author's machines does not stand in the hall as well, so the guests there have
other hair, hats and clothes. Their drawings stay in the original game. What this paints are palettes, as the game's shader takes them: the first
column has colours of a drawing, and every other one what they become for one guest. The columns have the order of the enum NovaDress in
game/scripts/NovaArcadeGuests.gml, one after the other, whichever palette they are in."""
import sys
from pathlib import Path

from PIL import Image

from arcade_paint import colour

ROOT = Path(__file__).resolve().parents[2]
MOST = 32  # colours that the shader looks for

# Pairs of a colour of the drawing and the one that it becomes
VILLAGERS = {
    'Dancer': 'a85820 d89a30  988818 a02878  d0c040 ee70b8  c83010 f0f0ff',                        # blond, in pink
    'Rider': 'bd424a 1f5c7c  f77b84 52acc8  c61821 45347e  ff7b00 8468cc  b5bd31 e8a838',                # a blue hat and a violet coat
    'Traveller': 'b0b830 d86a30  b84048 34447c  f07880 5c7cc4',                                     # a rust red shirt and blue trousers
    'Kid': '84634a 2a62b4  663300 d89a30  ffffff f0c848  ff3100 2a62b4',                            # a blue cap over fair hair, a yellow shirt
    'Player': 'b5bd31 3478c0  00a651 80303c  7cc576 c0606c',                                        # blue and wine red
    'Boy': 'b84048 24744a  f07880 58c080  8cde31 ecb438  009c39 b46a1c',                            # a green cap and a yellow shirt
    'Lady': 'f36c4f 6a50b0  00a651 a43448  7cc576 e4848c',                                          # violet hair and a red dress
    'Farmer': '867815 7c341c  b8aa38 c46438  089c39 2a56a4  8cde31 6aa0e8  f7de42 e4e4ec',           # red hair and a blue shirt
    'Baker': '4252c6 94283a  848cf7 dc6474  e7b5ef e8d090  bd6bd6 b48a40',                            # a red cap over fair hair
    'Smith': '5070c8 7c4a28  b090f8 b47c44  b0b830 2f8a68  f8f8f8 dcd0b0',                          # a black beard, a green shirt and brown trousers
    'Sister': 'a85820 a82c26  988818 24609c  d0c040 58a4dc  c83010 f0f0ff',                         # red hair and a blue dress
    'Aunt': 'f36c4f 2c8c94  ffffff c8f0ec  7cc576 f0a050  00a651 b05a24',                           # a turquoise scarf and an orange dress
    'Sailor': 'b5bd31 d8dce8  00a651 24508c  7cc576 5c94d0',                                        # white and blue
    'Weaver': 'a85820 5c3420  988818 2c7450  d0c040 74bc88  c83010 e8c060',                         # brown hair and a green dress
    'Cook': 'b0b830 e8ecf4  b84048 943044  f07880 d46870',                                          # a white shirt, he brings the pizza
    'Maid': 'a85820 2c2c50  988818 a4343c  d0c040 f07c64  c83010 f4e4b0',                           # black hair and a red dress
    'Cousin': '84634a a43c78  663300 5c3420  ffffff 90dcc4  ff3100 a43c78',                         # a pink cap and a mint green shirt
    'Nephew': 'b84048 34387c  f07880 7484d4  8cde31 f08c64  009c39 a4403c',                         # a blue cap and an orange shirt
}
PLAYERS = {
    'Reader': 'ffffff d4384c  b594ff f0847c  5273ce 383850  635a7b 7c5c3c',                         # a red shirt
    'Mole': '737373 80542f  393939 4c2e1c  9cbdf7 e8c04c',                                          # brown all over
    'Racer': '184a8c 74182c  0884bd cc3e5c  efde29 ac6434  ce9c21 804622  8c0818 185438  ef1831 34a464',  # a red helmet, a green jacket
    'Flower': '0063d6 9c2c68  8ca5ef ec94bc  ef63b5 389cc0  c684f7 5cccdc',                          # turquoise hair, a pink dress
}


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'game/pictures'
    for name, people in (('sNovaArcade_Dress', VILLAGERS), ('sNovaArcade_Dress_Players', PLAYERS)):
        dresses = [dict(zip(words[::2], words[1::2])) for words in (text.split() for text in people.values())]
        rows = list(dict.fromkeys(one for dress in dresses for one in dress))
        if len(rows) > MOST:
            raise SystemExit(f'{name}: {len(rows)} colours, and the shader looks for {MOST}')
        picture = Image.new('RGBA', (1 + len(dresses), len(rows)))
        for row, one in enumerate(rows):
            for column, dress in enumerate([{}] + dresses):
                picture.putpixel((column, row), colour(dress.get(one, one)))
        picture.save(folder / f'{name}.png', optimize=True)
        print(name, *picture.size)


if __name__ == '__main__':
    main()
