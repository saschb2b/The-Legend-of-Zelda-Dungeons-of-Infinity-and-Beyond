#!/usr/bin/env python3
"""Compares a player's saves before and after an update: players, records, options, buttons, and what is carried in a saved adventure.

  python3 tests/platforms/saves.py BEFORE AFTER

BEFORE is a copy of the folder savedata of version 2.2.4, AFTER the folder itself once the new version has opened the adventures in it."""
import base64
import json
import re
import sys
import zlib
from pathlib import Path

KEPT = 'Users-before-1.2.1'  # the file of the old version, which the new one puts beside its own
# Slots of the bag, gems and lamps have other numbers in the new version (game/scripts/NovaConvert.gml).
SLOTS, GEMS, LAMP = 2, 14, 24


def parts(file):
    """The players, and the best scores of the arcade."""
    found = dict(re.findall(r'\[(\w+)\]\r?\ndata="([^"]*)"', file.read_text('latin-1')))
    return [json.loads(zlib.decompress(base64.b64decode(found[name])).rstrip(b'\0').decode('latin-1')) for name in ('UserData', 'AHS')]


def carried(adventure):
    items = adventure.get('Inventory_ItemData') or adventure['Inventory']['ItemData']
    things = {number: {name: item[name] for name in ('Amount', 'Owns', 'Index') if name in item}
              for number, item in enumerate(items) if isinstance(item, dict) and number not in (SLOTS, LAMP) and number < 51}
    things[GEMS]['Amount'] = sorted(things[GEMS]['Amount'])
    return things


def facts(folder):
    """Everything that a player would miss, by a name for it."""
    players, scores = parts(folder / 'Users')
    found = {'scores of the arcade': scores}
    for number, player in enumerate(players):
        for name, value in player.items():
            if name != 'SaveData' or not isinstance(value, dict):
                found[f'player {number} {name}'] = value
                continue
            found.update({f'player {number} adventure {part}': value[part] for part in (
                'Level', 'LinkCharacterIndex', 'TimePlayed', 'BossesDefeated', 'BonusItem', 'Swordless', 'Cursed', 'CurseEffect', 'CurseTask')})
            found.update({f'player {number} adventure item {item}': has for item, has in carried(value).items()})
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
    missing = [f'{name}: {value} is now {new.get(name, "gone")}' for name, value in old.items() if new.get(name) != value
               and not name.startswith('nova-menu.ini [LastPlayed]')]
    if (after / KEPT).exists() and (after / KEPT).read_bytes() != (before / 'Users').read_bytes():
        missing.append(f'{KEPT} is not the file of the old version')
    return missing


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    missing = lost(*map(Path, sys.argv[1:]))
    print('\n'.join(missing) or 'Players, records, options, buttons and adventures are the same.')
    return bool(missing)


if __name__ == '__main__':
    raise SystemExit(main())
