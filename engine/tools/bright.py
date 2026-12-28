#!/usr/bin/env python3
"""Is the game as bright as it should be on a display with HDR, and is every pixel a colour? (docs/HDR.md)

bright.py [PLACE …] [--quality 3] [--size 1280x800]   plays each place with HDR and without, a few at a time
  --software     drawn by Mesa's own renderer, which counts with 16 bits where a shader allows it, as AMD's chips and most phones do. That takes long
  --sheet FILE   all pictures, each beside one of false colours (candelas.py)

For every picture it says how bright that is in the mean, how many times the one without HDR that is, how bright its brightest pixel is, and how many
pixels are no colour (HdrPicture::count_wrong). Three things are wrong: any of those, a mean more than a fifth above the one without HDR where
there is no lightning (not in a room that is so dark that one lamp is most of its light), and a command that found nothing to do, because then the
pictures don't show what they are for. A place is one of those below, all of them if left out, or FLOOR:ROOM. Pictures and logs lie in
BUILD/scenes/bright_PLACE and plain_PLACE."""
import argparse
import os
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import candelas
from scene import fill_memory

ROOT = Path(__file__).resolve().parents[2]
WHITE = 203
MOST = 1.2  # times the mean without HDR
DARK = 5  # candelas in the mean. In a picture that has less than that a single lamp is most of the light, and that is what it is there for
LIGHTNING = {('title', 411), ('title', 413), ('storm', 378), ('storm', 380)}  # which fills all of the picture
ALONE = '--do "204 clear" --do "206 face right"'
KEPT = '--do "1 safe"'
EVENING, MIDNIGHT = '--do "1 day 12 31"', '--do "1 day 1 1 0 3"'
# Options for scene.py
PLACES = {
    # What burns, runs or shines in the rooms of every floor
    'outside': '--shots 260', 'castle': '--at 1:4 --shots 260', 'garden': '--at 2:5 --shots 260', 'fort': '--at 3:5 --shots 260', 'temple': '--at 4:7 --shots 260',
    'sewer': '--at 5:3 --shots 260', 'village': '--at 6:0 --shots 260', 'arcade': '--at 6:7 --shots 260', 'desert': '--at 7:5 --shots 260', 'woods': '--at 8:5 --shots 260',
    'church': '--at 9:5 --shots 260', 'lava': '--at 10:1 --shots 260', 'forge': '--at 10:0 --shots 260', 'ice': '--at 11:5 --shots 260', 'basement': '--at 12:15 --shots 260',
    'tower': '--at 13:1 --shots 260', 'crystals': '--at 10:4 --shots 260',
    'winter': '--at 6:1 --shots 260 --do "1 day 12 2"',
    'new-year': f'--at 6:1 --shots 531,536,552,580 {EVENING}', 'new-year-houses': f'--at 6:0 --shots 536,552,700,860 {EVENING}',
    'new-year-river': f'--at 6:1 --shots 535,560,694,712 {EVENING} --do "240 place 128 400"',
    'new-year-forest': f'--shots 542,570,710,990 {EVENING}', 'new-year-title': f'--raw --shots 566,572,590,712,986,1000,1512 {EVENING}',
    'midnight': f'--at 6:0 --shots 552,640,720,860 {MIDNIGHT}', 'midnight-title': f'--raw --shots 590,712,860,1000 {MIDNIGHT}',
    'pub': '--at 6:19 --shots 260', 'pub-games': '--at 6:19 --shots 330 --do "202 place 128 120"',
    'shop': '--at 6:12 --shots 260', 'house': '--at 6:8 --shots 260', 'cave': '--at 6:10 --shots 260', 'night': '--at 6:3 --shots 260',
    # What Link does
    'fire': f'--at 1:4 --shots 246,252,262 {ALONE} --do "210 give Rod 2" --do "212 equip Rod" --input 240:2:244',
    'frost': f'--at 4:3 --shots 246,252,262 {ALONE} --do "210 give Rod 1" --do "212 equip Rod" --input 240:2:244',
    'cane': f'--at 2:5 --shots 246,252,262 {ALONE} --do "210 give Rod 3" --do "212 equip Rod" --input 240:2:244',
    'spin': f'--at 1:4 --shots 336,344 {ALONE} --do "210 give Sword 3" --input 246:0:330',
    'switch': f'--at 5:14 --shots 371,373,376,493 {ALONE} --do "214 beside oCrystalSwitch 26 12" --do "216 face left" --do "408 set oCrystalSwitch Hit 1"',
    'bomb': f'--at 4:3 --shots 244,248,254,262 {ALONE} --do "240 spawn oBombExplosion 40 0"',
    'bombos': f'--at 4:3 --shots 250,270,300,330,360 {ALONE} --do "240 spawn oMedallion 0 0"',
    'chest': f'--at 10:36 --shots 300,330,400 {ALONE} --do "240 beside oTreasureLarge 8 32" --do "242 face up" --input 270:1:274',
    'chest-shown': f'--at 10:36 --shots 242,246,250,256,262 {ALONE} --do "200 set oTreasureLarge visible 0" --do "240 set oTreasureLarge visible 1"',
    'wall': '--shots 380,460 --do "200 room 1" --do "260 beside oCastleWallDoor 0 40" --do "262 face up" --do "320 set oCastleWallDoor Opened 1"',
    # Fights
    'knights': f'--at 3:boss --shots 300,360,420 {KEPT}', 'worms': f'--at 7:boss --shots 300,380,460 {KEPT}', 'moldorm': f'--at 11:boss --shots 300,380,460 {KEPT}',
    'wizard': f'--at 13:boss --shots 300,420,520,620 {KEPT} --input 280:1:284,320:1:324,360:1:364,400:1:404,440:1:444',
    # Pages, and what is before the game
    'title': '--raw --shots 200,300,411,413,424,700', 'menu': '--raw --shots 760 --input 700:9:704', 'storm': '--shots 376,378,380,384,392',
    'bag': '--at 1:2 --shots 300 --input 240:9:244', 'map': '--at 1:2 --shots 300 --input 240:3:244',
    'options': '--raw --shots 800,860,920,980 --input 700:9:704,730:13:734,742:13:746,754:13:758,766:1:770,830:5:834,890:5:894,950:5:954',
}


def play(place, given, with_hdr):
    """The pictures, for each how many of its pixels are no colour, and which commands went wrong."""
    name = f'{"bright" if with_hdr else "plain"}_{place.replace(":", "-")}'
    call = [sys.executable, '-B', str(ROOT / 'engine/tools/scene.py'), name, *shlex.split(PLACES.get(place) or f'--at {place} --shots 260'), '--quality', given.quality, '--size', given.size,
            '--program', given.program, '--limit', '3000', *(['--', '--hdr', f'{WHITE}:1000'] if with_hdr else [])]
    done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=dict(os.environ, **({'LIBGL_ALWAYS_SOFTWARE': '1'} if given.software else {})))
    if done.returncode:
        raise SystemExit(f'{name}:\n{done.stdout}')
    folder = ROOT / 'build/scenes' / name
    lines = (folder / 'log.txt').read_text(errors='replace').splitlines()
    words = [line.split() for line in lines if line.endswith(' are no colour')]
    return folder, {int(line[5]): int(line[1]) for line in words}, [line[8:] for line in lines if line.startswith('[stage] ') and ' error: ' in line]


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('places', nargs='*', default=list(PLACES))
    parser.add_argument('--quality', default='3')
    parser.add_argument('--size', default='1280x800')
    parser.add_argument('--software', action='store_true')
    parser.add_argument('--sheet', type=Path)
    parser.add_argument('--program', default=str(ROOT / 'build/beyond'))
    given = parser.parse_args()
    wrong, pictures = 0, []
    with ThreadPoolExecutor(1 if given.software else 3) as pool:
        played = [(place, pool.submit(play, place, given, True), pool.submit(play, place, given, False)) for place in given.places]
        for place, bright, plain in played:
            (folder, no_colours, failed), (before, *_) = bright.result(), plain.result()
            wrong += bool(failed)
            for mistake in failed:
                print(f'{place}: WRONG: {mistake}', flush=True)
            for step in sorted(no_colours):
                picture = candelas.Picture(folder / f'hdr_{step}.png', WHITE, None)
                times = picture.mean / WHITE / max(candelas.ordinary(before / f'shot_{step}.png'), 1e-6)
                is_too_bright = times > MOST and picture.mean > DARK and (place, step) not in LIGHTNING
                found = [f'{no_colours[step]} pixels are no colour'] * bool(no_colours[step]) + ['too bright'] * is_too_bright
                wrong += bool(found)
                pictures.append(picture.path)
                print(f'{place} {step}: mean {picture.mean:.1f}, {times:.2f} times, brightest {picture.brightest:.0f}' + ''.join(f', WRONG: {one}' for one in found), flush=True)
    if given.sheet:
        subprocess.run([sys.executable, '-B', str(ROOT / 'engine/tools/candelas.py'), *map(str, pictures), '--sheet', str(given.sheet)], stdout=subprocess.DEVNULL, check=True)
        print(given.sheet)
    print(f'{len(pictures)} pictures, {wrong} mistakes')
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
