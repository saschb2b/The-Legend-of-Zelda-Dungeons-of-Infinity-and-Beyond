"""The comparison of saves that the scripts for updates use: nothing may be missing without being named."""
import base64
import copy
import json
import tempfile
import unittest
import zlib
from pathlib import Path

from tests.platforms.saves import KEPT, lost


def packed(value):
    return base64.b64encode(zlib.compress(json.dumps(value).encode('latin-1') + b'\0')).decode()


def adventure(old, rupees=137):
    """The same one in the form of the old version or the new. Bags and the numbers of gems differ."""
    items = [{'Owns': [0]} for _ in range(51)]
    items[2], items[14], items[40] = {'Index': 3} if old else {'Amount': 0}, {'Amount': [0, 1, 2] if old else [2, 0, 1]}, {'Amount': rupees}
    run = {'Level': 5, 'LinkCharacterIndex': 4, 'TimePlayed': 14611279, 'BossesDefeated': 1, 'BonusItem': 0, 'Swordless': False, 'Cursed': False,
           'CurseEffect': 0, 'CurseTask': 0}
    return {**run, 'Inventory': [], 'Inventory_ItemData': [*items, {}]} if old else {**run, 'Inventory': {'ItemData': items}}


class SavesTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.before, self.after = Path(folder.name, 'before'), Path(folder.name, 'after')
        self.player = {'Name': 'Andersson', 'Prefs': [True, False], 'Stats': [41, 3], 'SaveData': adventure(old=True)}
        self.write(self.before, self.player)

    def write(self, folder, player, scores=(5000, 3000), options='[Audio]\nMusicVol="0.4"\n'):
        folder.mkdir(exist_ok=True)
        (folder / 'Users').write_text(f'[AHS]\ndata="{packed(scores)}"\n[UserData]\ndata="{packed([player, {"Name": "", "SaveData": -1}])}"\n')
        (folder / 'options.ini').write_text(options)

    def lost(self, player=None, **files):
        self.write(self.after, {**copy.deepcopy(self.player), 'SaveData': adventure(old=False), **(player or {})}, **files)
        return [line.split(':')[0] for line in lost(self.before, self.after)]

    def test_the_new_form_of_an_adventure_loses_nothing(self):
        self.assertEqual(self.lost(), [])
        self.assertEqual(self.lost(options='[Display]\nHD2D="1"\n[Audio]\nMusicVol="0.400000"\n'), [])

    def test_whatever_is_missing_is_named(self):
        self.assertEqual(self.lost({'Name': 'Anderss'}), ['player 0 Name'])
        self.assertEqual(self.lost({'Stats': [0, 0]}), ['player 0 Stats'])
        self.assertEqual(self.lost({'SaveData': adventure(old=False, rupees=0)}), ['player 0 adventure item 40'])
        self.assertIn('player 0 adventure Level', self.lost({'SaveData': -1}))
        self.assertEqual(self.lost(scores=(5000,)), ['scores of the arcade'])
        self.assertEqual(self.lost(options='[Audio]\nMusicVol="0.7"\n'), ['options.ini [Audio] MusicVol'])

    def test_the_file_of_the_old_version_is_kept_as_it_was(self):
        self.lost()
        (self.after / KEPT).write_bytes((self.before / 'Users').read_bytes())
        self.assertEqual(lost(self.before, self.after), [])
        (self.after / KEPT).write_bytes(b'something else')
        self.assertEqual(len(lost(self.before, self.after)), 1)


if __name__ == '__main__':
    unittest.main()
