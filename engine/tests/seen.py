#!/usr/bin/env python3
"""Is a picture the same whether the ones before it were drawn or not? A test leaves out those that nobody sees (docs/SYSTEM.md).

seen.py [SCENE …] [--quality 0,1,3,4]   plays each scene twice, once with --every-picture, and compares all pictures

It has to say `same` everywhere, to the last bit, and how long both took. Pictures and logs lie in BUILD/scenes/seen_SCENE_QUALITY and …_all. A scene is
one of those below, or FLOOR:ROOM."""
import argparse
import hashlib
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
NEW_GAME = '700:9:704,790:1:794,880:1:884'
# The steps to look at, and options for scene.py
SCENES = {
    'title': ('100,300,640', ['--raw']),
    'menu': ('720,760,800', ['--raw', '--input', '700:9:704']),
    'flight': ('760,900,930,960,1100', ['--raw', '--input', NEW_GAME]),
    'forest': ('359', ['--at', '0:0']),
    'dungeon': ('240,300,359', ['--at', '1:7']),
    'dark': ('262,300', ['--at', '10:7']),
    'water': ('230,262,300,359', ['--at', '10:6']),  # The walls in it are drawn from the picture before. In no other room one sees so many of them.
    'door': ('262,270,276,284,300,340', ['--at', '1:4', '--do', '250 leave 10']),
    'floor': ('276,300,360,420', ['--at', '9:3', '--do', '260 floor 10']),
    'village': ('240,300,359', ['--at', '6:1']),
    'talk': ('300,340', ['--at', '6:0', '--do', '240 beside oNPC 0 16', '--do', '242 face up', '--input', '270:1:274']),
    'round': ('300,420,480', ['--at', '6:7', '--do', '215 give Rupee 0 9', '--do', '240 beside oArcade_Zerberk 0 6', '--do', '242 face up',
                              '--input', '290:0:294,320:9:324']),
    'bag': ('274,290,350,366,420', ['--at', '9:7', '--input', '270:9:274,360:9:364']),
    'map': ('274,290,350,366,420', ['--at', '3:4', '--input', '270:3:274,360:3:364']),
    'pause': ('274,290,350,366,420', ['--at', '3:4', '--input', '270:8:274,360:8:364']),
    'kinds': ('300,320', ['--at', '9:1', '--kinds']),
    'film': (','.join(map(str, range(240, 300))), ['--at', '3:4']),
    # Of three steps in a row one has a picture, whichever that is. Then there are two that nobody sees.
    'seldom': (','.join(str(step) for step in range(240, 330) if step % 9 < 3), ['--at', '9:3', '--do', '260 floor 10', '--', '--every', '3']),
}


def play(name, options, *more):
    before, _, after = ('\n'.join(options) + '\n').partition('\n--\n')
    call = [sys.executable, '-B', str(ROOT / 'engine/tools/scene.py'), name, *before.split('\n'), '--', *after.split('\n'), *more]
    began = time.monotonic()
    done = subprocess.run([word for word in call if word], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if done.returncode:
        sys.exit(f'{name}:\n{done.stdout}')
    folder = ROOT / 'build/scenes' / name
    pictures = {path.name: hashlib.sha256(path.read_bytes()).digest() for path in folder.glob('*_*.png')}
    pictures['log.txt'] = (folder / 'log.txt').read_text().replace(name, '')
    return pictures, time.monotonic() - began, 'once more' in done.stdout


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('scenes', nargs='*', default=list(SCENES))
    parser.add_argument('--quality', default='0,1,3,4')
    parser.add_argument('--size', default='640x480')
    parser.add_argument('--program', default=str(ROOT / 'build/beyond'))
    given = parser.parse_args()
    wrong = 0
    for scene in given.scenes:
        shots, options = SCENES.get(scene) or ('262,300,359', ['--at', scene])
        for quality in given.quality.split(','):
            name = f'seen_{scene.replace(":", "-")}_{quality}'
            options_here = ['--shots', shots, '--quality', quality, '--size', given.size, '--program', given.program, *options]
            some, took, again = play(name, options_here)
            every, took_all, _ = play(name + '_all', options_here, '--every-picture')
            odd = [file for file in every if some.get(file) != every[file]]
            wrong += bool(odd) or len(every) < 2
            told = f'same, {took:.1f} s and {took_all:.1f} s' + (', but it had to be played twice' if again else '')
            if odd or len(every) < 2:
                told = f'not the same: {", ".join(odd)}' if odd else 'no picture'
            print(f'{scene} in quality {quality}: {told}', flush=True)
    print(f'{wrong} wrong')
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
