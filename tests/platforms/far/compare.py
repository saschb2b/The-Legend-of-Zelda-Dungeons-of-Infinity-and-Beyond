#!/usr/bin/env python3
"""compare.py host.txt guest.txt. Only print numbers and known route labels."""

import json
from pathlib import Path
import re
import sys


def report(path):
    game = json.loads(Path(path).read_text())
    steps = game['steps']
    if game['route'] not in ('direct', 'relayed') or [s[0] for s in steps] != list(range(60, 781, 60)):
        raise ValueError()
    for _, checksum, delay in steps:
        if not re.fullmatch('[a-f0-9]{8}', checksum) or type(delay) is not int:
            raise ValueError()
    if any(type(w) not in (int, float) or not 0 <= w <= 240 for w in game['waits']):
        raise ValueError()
    return game


def compare(a, b):
    if a.get('floor') != 2 or a['route'] != b['route']:
        raise ValueError()
    for (frame, left, _), (_, right, _) in zip(a['steps'], b['steps']):
        if left != right:
            sys.exit(f'Different sums at {frame}')
    print(f"{a['route']}, floor 2, {len(a['steps'])} equal sums through 780")
    for role, game in [('host', a), ('guest', b)]:
        delay = sorted(s[2] for s in game['steps'])
        waits = game['waits']
        print(f"{role} delay min/median/max {delay[0]}/{delay[len(delay)//2]}/{delay[-1]}, "
              f"waits {len(waits)}, total {sum(waits):.3f} s")


try:
    host, guest = sys.argv[1:]
    compare(report(host), report(guest))
except (OSError, ValueError, TypeError, KeyError, IndexError):
    sys.exit('Incomplete or incompatible reports')
