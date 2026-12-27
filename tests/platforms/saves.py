#!/usr/bin/env python3
"""Compares a player's saves before and after an update: players with their adventures, records, options and buttons.

  python3 tests/platforms/saves.py BEFORE AFTER

BEFORE is a copy of the folder savedata from before the update, AFTER the folder itself once the new version has opened the adventures in it.
Whatever BEFORE has must be in AFTER with the same value. New things may lie beside it."""
import base64
import json
import re
import sys
import zlib
from pathlib import Path

PLAYING_CHANGES = 'nova-menu.ini [LastPlayed]', 'options.ini [Display] HD2DMeasured'


def values(name, inside):
    """Each number and each word in it, by the way that leads there."""
    if not isinstance(inside, (dict, list)):
        return {name: inside}
    found = {}
    for step, value in inside.items() if isinstance(inside, dict) else enumerate(inside):
        found |= values(f'{name} {step}', value)
    return found


def facts(folder):
    """Everything that a player would miss."""
    found = {}
    # A section has its name, its number and then what is in it
    for name, text in re.findall(r'\[(\w+)\]\r?\n(?:\w+="[^"]*"\r?\n)*?data="([^"]*)"', (folder / 'Users').read_text('latin-1')):
        found |= values(name, json.loads(zlib.decompress(base64.b64decode(text)).rstrip(b'\0').decode('latin-1')))
    if not any(name.startswith('UserData ') for name in found):
        raise SystemExit(f'{folder / "Users"}: no player could be read')
    for name in ('options.ini', 'nova-menu.ini'):
        section = ''
        for line in (folder / name).read_text('latin-1').splitlines() if (folder / name).exists() else ():
            section = line if line.startswith('[') else section
            key, equals, value = line.partition('=')
            if equals:
                value = value.strip('"')
                found[f'{name} {section} {key}'] = float(value) if re.fullmatch(r'-?[\d.]+', value) else value
    return found


def lost(before, after):
    old, new = facts(before), facts(after)
    return [f'{name}: {value} is now {new.get(name, "gone")}' for name, value in old.items()
            if new.get(name) != value and not name.startswith(PLAYING_CHANGES)]


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    missing = lost(*map(Path, sys.argv[1:]))
    print('\n'.join(missing) or 'Players, adventures, records, options and buttons are the same.')
    return bool(missing)


if __name__ == '__main__':
    raise SystemExit(main())
