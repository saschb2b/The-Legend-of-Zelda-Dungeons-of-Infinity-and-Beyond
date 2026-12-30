"""Player files in a disposable copy. Run through tools/beyond.py run python3 engine/tests/custom_files.py."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SHEET = ROOT / 'game/pictures/sLinkCharacter_Link_Xmas.png'
PALETTE = ROOT / 'game/pictures/sPalette_Link_Xmas.png'


def start(home, build, data, commands, steps=205):
    saves = home / 'savedata'
    saves.mkdir(exist_ok=True)
    (saves / 'nova-stage.txt').write_text(commands + '\n')
    program = [build / 'beyond', '--additions', build / 'stage/beyond.pack', '--saves', saves, '--hidden', '--fast', '--strict',
               '--seed', '6', '--screen', '640x480', '--steps', str(steps), data]
    ran = subprocess.run(program, env=dict(os.environ, DO_NOT_TRACK='1'), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True, errors='replace', timeout=90)
    if ran.returncode:
        raise RuntimeError(ran.stdout[-2000:])
    return ran.stdout


def third(log, name):
    return re.search(r'global LinkCharacter' + name + r' \[ (.+?) \]', log)[1].split(',')[2]


def characters(home, build, data):
    def play():
        log = start(home, build, data, '2 play 2\n3 get global LinkCharacterSpr\n4 get global LinkCharacterPal\n16 floor 1\n196 state')
        assert '[state] 196 playing' in log, log[-500:]
        return third(log, 'Spr'), third(log, 'Pal')

    original = play()
    old = home / 'data/Characters/3'
    (old / 'Pal').mkdir(parents=True)
    shutil.copyfile(SHEET, old / 'hero.png')
    shutil.copyfile(PALETTE, old / 'Pal/colours.png')
    look = play()
    assert all(v.startswith('ref sprite ') and v != original[i] for i, v in enumerate(look)), (original, look)
    print('The original third character folder supplies both pictures.')
    (old / 'hero.png').write_bytes(b'broken')
    assert play() == original
    print('A damaged sheet keeps the original character and palette.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--data', type=Path, default=os.environ.get('BEYOND_ORIGINAL'), required=not os.environ.get('BEYOND_ORIGINAL'))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=args.build) as folder:
        characters(Path(folder), args.build, args.data)


if __name__ == '__main__':
    main()
