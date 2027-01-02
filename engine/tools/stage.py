#!/usr/bin/env python3
"""Makes a copy of game/ with the staging object of tools/stage/, for tests and pictures. Never for a release.

stage.py GAME_FOLDER OUT [--original GAME_FILE]

Build it with -DBEYOND_SCRIPTS=OUT/game and start the program with --additions OUT/beyond.pack. Files that stay the same are left alone,
so only what changed is compiled again."""
import argparse
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
HOOK = '\nif (!instance_exists(oNovaStage)) instance_create_depth(0, 0, -100000, oNovaStage);\n'
# This one looks at the buttons before the stage has its turn, so it asks what NovaBot has pressed
FIRST, EARLY = Path('objects/oGame/Step_1.gml'), 'NovaBot_Early();\n'
# The command "bare": the finished picture leaves out what the game shows over the room
PICTURE, BARE = Path('scripts/NovaPicture.gml'), {b'instance_exists(oHUD)': b'(instance_exists(oHUD) && !oNovaStage.Bare)', b'var status = ': b'var status = !oNovaStage.Bare && '}
# At the end of every floor's making: what it is like (NovaFloorTold.gml)
LINK, MADE = Path('scripts/__Link.gml'), {b'function Link_SetStartingPos(){': b'function Link_SetStartingPos(){ NovaFloorTold_Made();'}
# An open dungeon whose answers are late, as over a slow line (NovaOpenTrial.gml)
OPEN, LATE = Path('scripts/NovaOpenDungeon.gml'), {b'var answer = beyond_open_answer();': b'var answer = NovaOpen_LateAnswer();'}


# Loading the whole room also brings back the old staging object. The test itself goes on.
TRAIL, CLOCK = Path('scripts/NovaTrail.gml'), {
    b'var single = !retry': b'keep.clock = [oNovaStage.Commands, oNovaStage.Next, oNovaStage.Frame]; var single = !retry',
    b'function NovaTrail_Back(keep) {': b'''function NovaTrail_Back(keep) {
        oNovaStage.Commands = keep.clock[0];
        oNovaStage.Next = keep.clock[1];
        oNovaStage.Frame = keep.clock[2];
        oNovaStage.Steps = keep.clock[2] - NovaPassage_Stood();''',
}


def write(path, data):
    if not path.exists() or path.read_bytes() != data:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('game', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--original', type=Path, help='game.droid or zeldadoi.port, to check the additions against it')
    given = parser.parse_args()
    out = given.out / 'game'
    files = {path.relative_to(given.game): path.read_bytes() for path in sorted(given.game.rglob('*')) if path.is_file()}
    files.update({Path('objects/oNovaStage') / path.name: path.read_bytes() for path in sorted((HERE / 'stage').glob('*.gml'))})
    files.update({Path('scripts') / path.name: path.read_bytes() for path in sorted((HERE / 'stage/scripts').glob('*.gml'))})
    files[Path('objects/oInit/Create_0.gml')] += HOOK.encode()
    files[FIRST] = EARLY.encode() + files[FIRST]
    files[Path('additions.txt')] += b'\nobject oNovaStage\n  persistent\n\n' + files.pop(Path('later.txt'), b'')
    for file, changes in ((PICTURE, BARE), (LINK, MADE), (OPEN, LATE), (TRAIL, CLOCK)):
        for old, new in changes.items():
            if old not in files[file]:
                parser.error(f'{file} no longer has "{old.decode()}", which the stage needs')
            files[file] = files[file].replace(old, new)
    if out.exists():
        for path in sorted(out.rglob('*'), reverse=True):
            if path.is_dir():
                if not any(path.iterdir()):
                    path.rmdir()
            elif path.relative_to(out) not in files:
                path.unlink()
    for name, data in files.items():
        write(out / name, data)
    pack = [sys.executable, str(HERE / 'additions.py'), str(out), str(given.out / 'new.pack')]
    if given.original:
        pack += ['--original', str(given.original)]
    subprocess.run(pack, check=True, stdout=subprocess.DEVNULL)
    write(given.out / 'beyond.pack', (given.out / 'new.pack').read_bytes())
    (given.out / 'new.pack').unlink()


if __name__ == '__main__':
    main()
