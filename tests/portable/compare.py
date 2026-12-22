"""Play the same tour in two players and compare the state of all objects and the pictures.

Use it when a script moves from GameMaker's language to C, or when the engine changes:

    python3 -m tests.portable.compare path/to/other/gmrunner --floor 1 --floor 8 --hd2d
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import doi

FIRST, STEP = 505, 30  # a picture of every room, away from the frames in which the tour moves on


def play(player, game, floor, args, output):
    output.mkdir(parents=True)
    pictures = ','.join(str(FIRST + STEP * n) for n in range(args.rooms))
    log = doi.run(game, '1600x900', output / 'saves', '--seed', str(args.seed), '--frames', str(FIRST + STEP * args.rooms),
                  '--press', '1:PAD12,40:PAD1,100:PAD1,165:PAD1', '--set', 'oLink.Castle_Entering=1@310',
                  '--set', f'global.NovaTour={floor}@200', '--set', f'global.NovaHDView={int(args.hd2d)}@200',
                  '--screenshot', pictures, '--screenshot-dir', output, player=player, timeout=1500)
    (output / 'log.txt').write_text(log)
    steps = [line for line in log.splitlines() if '[tour] step' in line]
    if not steps or 'oLink=' not in steps[0]:
        raise doi.Problem(f'The tour did not start. See {output / "log.txt"}')
    return steps


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('other', type=Path, help='The player to compare with')
    parser.add_argument('--other-game', type=Path, help='Another build of tour.droid for the other player')
    parser.add_argument('--floor', type=int, action='append', help='Repeatable. 103 is the save room before floor 4.')
    parser.add_argument('--rooms', type=int, default=14)
    parser.add_argument('--seed', type=int, default=7)
    parser.add_argument('--hd2d', action='store_true', help='Use the HD-2D view')
    parser.add_argument('--output', type=Path, default=doi.BUILD / 'compare', help='New folder for logs and pictures')
    args = parser.parse_args()
    if args.output.exists():
        parser.error(f'{args.output} already exists. Remove it or choose another --output.')
    different = False
    try:
        for note in doi.build():
            print(note, flush=True)
        ours = doi.BUILD / 'tour.droid'
        for floor in args.floor or [1, 5, 8, 12, 103]:
            folders = [args.output / f'{floor}-ours', args.output / f'{floor}-theirs']
            with ThreadPoolExecutor(2) as pool:
                states = list(pool.map(play, (doi.PLAYER, args.other.resolve()), (ours, (args.other_game or ours).resolve()),
                                       (floor,) * 2, (args,) * 2, folders))
            changed = next((a.split(' random')[0] for a, b in zip(*states) if a != b), None)
            if len(states[0]) != len(states[1]):
                changed = f'{len(states[0])} and {len(states[1])} steps'
            names = sorted(path.name for path in folders[0].glob('*.png'))
            pictures = [name for name in names if (folders[0] / name).read_bytes() != (folders[1] / name).read_bytes()]
            print(f'Floor {floor}: state {"differs from " + changed if changed else "equal"}, '
                  f'{len(names) - len(pictures)} of {len(names)} pictures equal', *pictures, flush=True)
            different = different or changed is not None or bool(pictures) or not names
    except doi.Problem as problem:
        raise SystemExit(str(problem)) from None
    if different:
        raise SystemExit(f'Look at both versions in {args.output}')


if __name__ == '__main__':
    main()
