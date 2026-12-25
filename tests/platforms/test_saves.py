"""The comparison of saves that the scripts for updates use: nothing may be missing without being named."""
import base64
import copy
import json
import tempfile
import unittest
import zlib
from pathlib import Path

from tests.platforms.saves import lost

ADVENTURE = {'Level': 5, 'Cursed': False, 'Inventory': {'ItemData': [{'Owns': [0]}, {'Amount': [2, 0, 1]}, {'Amount': 137}], 'Slot': 3}}
PLAYER = {'Name': 'Andersson', 'Prefs': [True, False], 'Stats': [41, 3], 'SaveData': ADVENTURE}


def packed(value):
    return base64.b64encode(zlib.compress(json.dumps(value).encode('latin-1') + b'\0')).decode()


class SavesTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.before, self.after = Path(folder.name, 'before'), Path(folder.name, 'after')
        self.write(self.before, PLAYER)

    def write(self, folder, player, scores=(5000, 3000), options='[Audio]\nMusicVol="0.4"\n'):
        folder.mkdir(exist_ok=True)
        (folder / 'Users').write_text(f'[AHS]\ndata="{packed(scores)}"\n[UserData]\ndata="{packed([player, {"Name": "", "SaveData": -1}])}"\n')
        (folder / 'options.ini').write_text(options)

    def lost(self, change=lambda player: None, **files):
        player = copy.deepcopy(PLAYER)
        change(player)
        self.write(self.after, player, **files)
        return [line.split(':')[0] for line in lost(self.before, self.after)]

    def test_what_is_new_may_lie_beside_the_rest(self):
        self.assertEqual(self.lost(), [])
        self.assertEqual(self.lost(lambda player: player['SaveData']['Inventory'].update(Lamp=True)), [])
        self.assertEqual(self.lost(options='[Display]\nHD2D="1"\n[Audio]\nMusicVol="0.400000"\n'), [])

    def test_whatever_is_missing_is_named(self):
        self.assertEqual(self.lost(lambda player: player.update(Name='Anderss')), ['UserData 0 Name'])
        self.assertEqual(self.lost(lambda player: player.update(Stats=[41])), ['UserData 0 Stats 1'])
        self.assertEqual(self.lost(lambda player: player['SaveData']['Inventory']['ItemData'][2].update(Amount=0)),
                         ['UserData 0 SaveData Inventory ItemData 2 Amount'])
        self.assertIn('UserData 0 SaveData Level', self.lost(lambda player: player.update(SaveData=-1)))
        self.assertEqual(self.lost(scores=(5000,)), ['AHS 1'])
        self.assertEqual(self.lost(options='[Audio]\nMusicVol="0.7"\n'), ['options.ini [Audio] MusicVol'])


if __name__ == '__main__':
    unittest.main()
