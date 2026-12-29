"""Small checks that need no copy of the game."""
import json
import unittest
from pathlib import Path

from engine.tools import levels, packed

BASE = Path(__file__).resolve().parents[2] / 'game/base'


class Levels(unittest.TestCase):
    def test_move_a_door(self):
        path = BASE / 'rooms/Main_Upper/0-1x1/022.json'
        data = json.loads(path.read_bytes())
        self.assertEqual(levels.room(data, 'Main_Upper')['DoorCode'], [260] * 4 + [2080] * 4)
        data = json.loads(path.read_bytes())
        data['Doors'][0]['Position'] = 10
        data['Sections']['0']['Zones'] = [dict(id=1, x=16, y=112, width=24, height=32)]
        changed = levels.room(data, 'Main_Upper')
        self.assertEqual(changed['DoorCode'][0], 516)
        self.assertEqual(changed['ZoneCodes'][0][0], [512, 0, 0, 0])
        self.assertEqual(changed['ZoneCodes'][1][0], [2, 0, 0, 0])

    def test_plans(self):
        plans = levels.read(BASE, 'data_d')
        self.assertEqual(sum(map(len, plans)), 279)
        lighting = [r['Lighting'] for group in plans for p in group for r in p['Rooms']]
        self.assertEqual(sum(v is False for v in lighting), 250)
        self.assertEqual(sum(type(v) is int and v == 0 for v in lighting), 6725)
        self.assertNotEqual(packed.number(False), packed.number(0))

    def test_room_numbers(self):
        count = 0
        for kind, folders in levels.room_groups(BASE):
            for folder in folders:
                names = sorted(f.name for f in folder.glob('*.json'))
                self.assertEqual(names, [f'{i:03}.json' for i in range(len(names))], kind)
                count += len(names)
        self.assertEqual(count, 644)
