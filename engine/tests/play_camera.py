#!/usr/bin/env python3
"""Check the camera before joining, at the table, and after leaving. Run with PROGRAM PACK ORIGINAL."""
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

GAMES = {
    'ice': (7, ['340 place 211 280', '342 face right', '440 auto ice 1 0']),
    'pool': (19, ['306 beside oPoolTable', '308 face right', '440 auto pool 1 1000']),
    'dance': (7, ['306 place 275 401', '308 face up', '440 auto dance 1']),
}


def play(program, pack, original, name, behind):
    room, start = GAMES[name]
    commands = ['1 day 5 10', '1 safe', '2 play 0', '60 floor 6', f'300 room {room}', '304 clear',
                *start, '810 auto stops 830', '831 auto press B']
    moments = (422, 475, 700, 844, 1020)
    for step in moments:
        commands += [f'{step} get oNovaPlay x', f'{step} get global NovaThird', f'{step} get global NovaCamera']
    commands.append('1020 get global NovaThirdFlight')
    commands.sort(key=lambda line: int(line.split()[0]))
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        (root / 'options.ini').write_text(f'[Display]\nHD2D="1"\nHD2DQuality="1"\nCamera="{behind}"\n')
        (root / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
        call = [program, '--additions', pack, '--saves', folder, '--hidden', '--fast', '--mute', '--strict',
                '--seed', '2', '--screen', '640x480', '--steps', '1023', '--input', '240:12:244', original]
        run = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=180, check=True)
    lines = set(line.strip() for line in run.stdout.splitlines())
    for step in moments:
        playing = step not in (422, 1020)
        prefix = f'[stage] {step} '
        if any(line.startswith(prefix + 'oNovaPlay x ') for line in lines) != playing:
            raise AssertionError(f'{name} at {step}: unexpected game state')
        for key, value in [('NovaThird', 0 if playing else behind), ('NovaCamera', behind)]:
            if f'{prefix}global {key} {value}' not in lines:
                raise AssertionError(f'{name} at {step}: expected {key} {value}')
    if behind and '[stage] 1020 global NovaThirdFlight 1' not in lines:
        raise AssertionError(f'{name}: camera did not finish returning')


if __name__ == '__main__':
    fill_memory()
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    for game in GAMES:
        for camera in (1, 0):
            play(*sys.argv[1:], game, camera)
            print(f'{game}, camera {camera}: good', flush=True)
