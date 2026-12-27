"""The comparison of saves that the scripts for updates use: nothing may be missing without being named."""
import base64
import copy
import json
import re
import shutil
import tempfile
import unittest
import zlib
from pathlib import Path

from tests.platforms.saves import facts, lost

PLAYERS = Path(__file__).resolve().parents[2] / 'engine/tests/players'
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
        parts = {'AHS': scores, 'UserData': [player, {'Name': '', 'SaveData': -1}]}
        (folder / 'Users').write_text('[?]\n?="Xzip by XGASOFT"\n0="AHS"\n1="UserData"\n'
                                      + ''.join(f'[{name}]\nindex="{i}"\ndata="{packed(part)}"\n' for i, (name, part) in enumerate(parts.items())), newline='\r\n')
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

    def test_the_players_of_every_version_are_read(self):
        for file in sorted(PLAYERS.glob('3.*/players')):
            with self.subTest(file.parent.name), tempfile.TemporaryDirectory() as folder:
                shutil.copy(file, Path(folder, 'Users'))
                found = facts(Path(folder))
                self.assertEqual(len({name for name in found if re.fullmatch(r'UserData \d Name', name)}), 5)
                self.assertGreater(len(found), 200)

    def test_a_file_without_players_is_not_the_same(self):
        (self.before / 'Users').write_text(f'[AHS]\nindex="0"\ndata="{packed([5000])}"\n')
        with self.assertRaisesRegex(SystemExit, 'no player could be read'):
            lost(self.before, self.before)


if __name__ == '__main__':
    unittest.main()
