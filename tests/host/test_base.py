"""Asset numbers are part of saves and of the compiled scripts. Check them even without the original game."""
import json
import unittest
from pathlib import Path

GAME = Path(__file__).resolve().parents[2] / 'game'


class BaseTables(unittest.TestCase):
    def test_asset_numbers(self):
        names = json.loads((GAME / 'names.json').read_text(encoding='utf-8'))
        for kind in ('sprite', 'object', 'room', 'sound', 'path', 'sequence', 'tileset', 'font', 'shader', 'group'):
            with self.subTest(kind=kind):
                table = {'shader': 'settings', 'group': 'sounds'}.get(kind, kind + 's')
                rows = (GAME / 'base' / (table + '.txt')).read_text(encoding='utf-8').splitlines()
                found = [line.split()[1] for line in rows if line.startswith(kind + ' ')]
                self.assertEqual(found, names['audio_groups' if kind == 'group' else kind + 's'])
