#!/usr/bin/env python3
"""Hold on to a sandworm through a close pass, a dive and the next head. Then let go.

lanmola.py PROGRAM PACK ORIGINAL
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path


def check(program, pack, original, folder):
    (folder / 'options.ini').write_text('[Display]\nHD2D="1"\nHD2DQuality="2"\n[Audio]\nMusicVol="0"\nSFXVol="0"\n')
    commands = ['1 day 5 10', '1 set global NovaCamera 1', '2 play 0', '16 floor 7', '200 room boss', '201 safe', '255 set global NovaThirdHold 1']
    steps = range(450, 1001, 5)
    for step in steps:
        commands += [f'{step} get global NovaThirdHolds', f'{step} get global NovaThirdTurn']
    commands += ['1001 set global NovaThirdHold 0', '1010 get global NovaThirdHolds']
    (folder / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    call = [program, '--additions', pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', '1', '--screen', '960x540', '--steps', '1012', original]
    game = subprocess.run(call, capture_output=True, text=True, timeout=120)
    log = game.stdout + game.stderr
    if game.returncode:
        sys.exit(log[-1000:])

    def samples(field):
        return {int(t): float(v) for t, v in re.findall(r'\[stage\] (\d+) global NovaThird' + field + r' ([-0-9.]+)', log)}

    distances, turns = samples('Holds'), samples('Turn')
    held = [t for t in steps if distances[t] > 0]
    if not held or min(distances[t] for t in held) >= 14 or not any(distances[t] == 0 for t in range(held[0], held[-1], 5)):
        sys.exit('Did not see both a close pass and a dive between locks')
    if distances[1010] != 0:
        sys.exit('Still locked after release')
    # Sum the short turns so a reversal or crossing north cannot hide a swing.
    motion = [abs((turns[t + 5] - turns[t] + 180) % 360 - 180) for t in steps[:-1]]
    peak = max(sum(motion[i:i + 6]) for i in range(len(motion) - 5))
    print(f'{len(held)} samples on target, closest pass {min(distances[t] for t in held):.1f}, most travel in half a second {peak:.1f} degrees')
    if peak > 70 or peak < 5:
        sys.exit('The view spun round or never followed the head')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as where:
        check(*sys.argv[1:], Path(where))
