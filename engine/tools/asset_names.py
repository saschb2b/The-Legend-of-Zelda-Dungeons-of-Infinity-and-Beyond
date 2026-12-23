#!/usr/bin/env python3
"""Writes the names of a game file's assets by kind and in their order, which is all that the compiler has to know of it.

  engine/tools/asset_names.py GAME_FILE OUT.json

game/names.json was made from the original game file. An asset's place in its list is its number. The scripts are those that others
can call by their name, and `start_codes` the files of scripts in the order in which their code runs at the start.
"""
import json
import sys
from pathlib import Path

from gamefile import GameFile

KINDS = ('objects', 'sprites', 'sounds', 'rooms', 'paths', 'fonts', 'shaders', 'sequences', 'tilesets')


def names_of(game):
    names = {kind: [thing['name'] for thing in getattr(game, kind)()] for kind in KINDS}
    names['audio_groups'] = game.audio_groups()
    scripts = [script['name'].removeprefix('gml_Script_') for script in game.scripts() if script['name'].startswith('gml_Script_')]
    names['scripts'] = [name for name in scripts if '@' not in name and '___struct___' not in name]
    codes = game.codes()
    names['start_codes'] = [codes[number]['name'].removeprefix('gml_GlobalScript_') for number in game.start_codes()]
    return names


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    names = names_of(GameFile(sys.argv[1]))
    Path(sys.argv[2]).write_text(json.dumps(names, indent=0, ensure_ascii=False) + '\n', encoding='utf-8')
    print(', '.join(f'{len(names[kind])} {kind}' for kind in names))


if __name__ == '__main__':
    main()
