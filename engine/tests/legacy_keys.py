#!/usr/bin/env python3
"""Check old profiles and inventories on copies, including a custom key. Run legacy_keys.py PROGRAM PACK ORIGINAL."""
import argparse
import json
import tempfile
from pathlib import Path

import broken_players as players


def users(data):
    return json.JSONDecoder().raw_decode(players.split(data)[1].decode())[0]


def cases():
    fixture = players.GOOD.read_bytes()
    before, _, after = players.split(fixture)
    yield 'valid', fixture
    for action in ['all', 'up', 'down', 'left', 'right', 'sword', 'action', 'item', 'map', 'strafe', 'inventory', 'hud', 'stack', 'custom', 'custom-missing']:
        people = users(fixture)
        keys = people[0]['InputProfile_Keyboard']
        if action == 'all':
            keys.clear()
        elif action == 'stack':
            people[0]['SaveData']['Inventory']['Bags'][5]['Slots'][14]['ItemIndex'] = -1
        elif action.startswith('custom'):
            keys['sword'][0]['__value'] = ord('V')
            if action == 'custom-missing':
                del keys['up']
        else:
            del keys[action]
        yield action, players.join(before, json.dumps(people).encode() + b'\0', after)


def check(given, folder, name, source):
    failure = players.play(given, source, folder)
    if failure:
        return failure
    saved = users((folder / 'Users').read_bytes())
    if [p['SaveData'] for p in saved] != [p['SaveData'] for p in users(source)]:
        return 'the saved adventure changed'
    if name.startswith('custom') and not any(key.get('__value') == ord('V') for key in saved[0]['InputProfile_Keyboard']['sword']):
        return 'the sword lost its custom key'
    expected = 'menu save-error' if name == 'stack' else 'playing; floor 7'
    if not any(line.startswith('[state]') and expected in line for line in (folder / 'log.txt').read_text().splitlines()):
        return f'never reached {expected}'
    return ''


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name, type=Path)
    given = parser.parse_args()
    given.limit = 300
    given.pictures = ['--every-picture']
    wrong = 0
    with tempfile.TemporaryDirectory() as place:
        for count, (name, data) in enumerate(cases(), 1):
            error = check(given, Path(place) / name, name, data)
            print(name, error or 'passed')
            wrong += bool(error)
    print(f'{count} profiles, {wrong} wrong')
    raise SystemExit(bool(wrong))
