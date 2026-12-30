#!/usr/bin/env python3
"""Check that a missing action in an older keyboard profile leaves the player's other keys and adventure intact.

legacy_keys.py PROGRAM PACK ORIGINAL
"""
import argparse
import json
import tempfile
from pathlib import Path

import broken_players as players


def users(data):
    return json.JSONDecoder().raw_decode(players.split(data)[1].decode())[0]


def check(given, folder):
    fixture = players.GOOD.read_bytes()
    before, _, after = players.split(fixture)
    people = users(fixture)
    keys = people[0]['InputProfile_Keyboard']
    keys['sword'][0]['__value'] = ord('V')
    del keys['up']
    source = players.join(before, json.dumps(people).encode() + b'\0', after)
    failure = players.play(given, source, folder)
    if failure:
        return failure
    saved = users((folder / 'Users').read_bytes())
    if [p['SaveData'] for p in saved] != [p['SaveData'] for p in people]:
        return 'the saved adventure changed'
    if not any(key.get('__value') == ord('V') for key in saved[0]['InputProfile_Keyboard']['sword']):
        return 'the sword lost its custom key'
    if not any(line.startswith('[state]') and 'playing; floor 7' in line for line in (folder / 'log.txt').read_text().splitlines()):
        return 'the adventure did not continue'
    return ''


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name, type=Path)
    given = parser.parse_args()
    given.limit = 300
    given.pictures = ['--every-picture']
    with tempfile.TemporaryDirectory() as place:
        error = check(given, Path(place) / 'profile')
    print(error or 'The custom sword key and saved adventure survived a missing Up binding.')
    raise SystemExit(bool(error))
