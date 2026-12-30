"""Whoever has chosen an option has been in the menu, so their next start is not the very first one (game/scripts/NovaFirst.gml). It has to know every
option that the game writes."""
import re
import unittest
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parents[2] / 'game/scripts'
# The options.ini of the original has the first three from the beginning. The game writes the others by itself
NOT_CHOSEN = {'Audio MusicVol', 'Audio SFXVol', 'Preferences Gore', 'Controls SteamTold', 'Display HDR', 'Display HDRWhite', 'Display HDRLight', 'Display HD2DSlow',
              'Updates Read', 'Updates Unread'}


class FirstTouchTests(unittest.TestCase):
    def test_the_very_first_start_knows_every_option(self):
        written = {' '.join(names) for file in SCRIPTS.glob('*.gml') for names in re.findall(r'NovaOption_Write\("(\w+)", "(\w+)"', file.read_text(encoding='utf-8'))}
        lists = re.search(r'var chosen = \{(.*?)\};', (SCRIPTS / 'NovaFirst.gml').read_text(encoding='utf-8'), re.S)[1]
        known = {f'{section} {key}' for section, keys in re.findall(r'(\w+): \[(.*?)\]', lists) for key in re.findall(r'"(\w+)"', keys)}
        self.assertTrue(NOT_CHOSEN <= written, 'an exception that is none any more')
        self.assertEqual(sorted(known), sorted(written - NOT_CHOSEN), 'NovaFirst_HasChosen has to have all of them')


if __name__ == '__main__':
    unittest.main()
