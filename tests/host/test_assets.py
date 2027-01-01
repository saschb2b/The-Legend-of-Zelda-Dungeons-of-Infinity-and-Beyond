"""The inventory follows the same replacements as the game, without the original download."""
import csv
import io
import unittest
from contextlib import redirect_stdout
from types import SimpleNamespace

import assets


class AssetInventory(unittest.TestCase):
    def test_partial_frames_and_tiles(self):
        media = {('sprite', 'jar'): ['old'] * 4, ('tileset', 'floor'): ['old'] * 4}
        assets.apply(media, [('sprite', 'jar', 1, [(2, ['picture', '2', 'new']), (3, ['picture', '4', 'last'])]),
                             ('tileset', 'floor', 4, [(5, ['tiles', '0', '3', 'stone'])])])
        self.assertEqual(media['sprite', 'jar'], ['old', 'old', 'game/new', 'old', 'game/last'])
        self.assertEqual(media['tileset', 'floor'], ['game/stone', 'old', 'old', 'game/stone'])
        self.assertEqual(list(assets.ranges([0, 1, 3, 5, 6, 7])), ['0-1', '3', '5-7'])

    def test_whole_sheet_keeps_masks_until_the_box_changes(self):
        media = {('sprite', 'jar'): ['old'] * 4, ('mask', 'jar'): ['old']}
        assets.apply(media, [('sprite', 'jar', 1, [(2, ['pictures', '2', 'sheet'])])])
        self.assertEqual(media['sprite', 'jar'], ['game/sheet'] * 2)
        self.assertEqual(media['mask', 'jar'], ['old'])
        assets.apply(media, [('sprite', 'jar', 1, [(2, ['box', '0', '0', '3', '3'])])])
        self.assertNotIn(('mask', 'jar'), media)

    def test_mixer_controls_do_not_replace_a_sound(self):
        media = {('sound', 'water'): ['audiogroup2.dat']}
        assets.apply(media, [('sound', 'water', 1, [(2, ['group', 'effects']), (3, ['volume', '0.5'])])])
        self.assertEqual(media['sound', 'water'], ['audiogroup2.dat'])
        assets.apply(media, [('sound', 'water', 1, [(2, ['file', 'water.ogg'])])])
        self.assertEqual(media['sound', 'water'], ['game/water.ogg'])

    def test_export_of_real_pack(self):
        output = io.StringIO()
        with redirect_stdout(output):
            assets.command(SimpleNamespace(name='', origin=None, csv=True))
        rows = list(csv.DictReader(io.StringIO(output.getvalue())))
        for row in rows:
            if row['source'] == 'pack':
                self.assertTrue((assets.ROOT / row['file']).is_file(), row)
            if row['origin'] != 'unknown':
                self.assertTrue(row['evidence'], row)
        origins = {(r['kind'], r['name']): r['origin'] for r in rows}
        self.assertEqual(origins['sprite', 'sNovaButtons'], 'licensed')
        self.assertEqual(origins['sound', 'Sound_NovaPot'], 'beyond')
        self.assertEqual(origins['sprite', 'sLinkCharacter_Link_Xmas'], 'zelda-derived')
        self.assertIn(('file', 'setup/scene.png'), origins)
        self.assertIn(('letters', 'letters_ja'), origins)
        self.assertIn(('mask', 'sBoss_Moldorm_Head'), origins)
        self.assertEqual({r['source']: r['parts'] for r in rows if r['name'] == 'sItem_Potion'},
                         {'original': '0-2,4', 'pack': '3'})
        self.assertEqual([r['file'] for r in rows if r['name'] == 'Sound_Frog1'], ['game.droid'])

    def test_forest_rain_uses_only_our_media_in_both_light_settings(self):
        names = {'Sound_Rain': '0', 'Sound_NovaRainLeaves': '0', 'Sound_NovaRainGrass': '0', 'Sound_NovaRainGround': '0',
                 'sRainDrop': '0', 'sRainDrop_NoLights': '0',
                 'sRainSplash': '0-2', 'sRainSplash_NoLights': '0-2'}
        rain = [row for row in assets.inventory() if row.name in names]
        self.assertEqual(len(rain), len(names))
        self.assertEqual({row.name: row.parts for row in rain}, names)
        for row in rain:
            self.assertEqual((row.source, row.origin), ('pack', 'beyond'), row)
            data = (assets.ROOT / row.file).read_bytes()
            if row.kind == 'sound':
                # The Vorbis identification header gives the channel count after the four version bytes.
                header = data.index(b'\x01vorbis', 0, 64)
                self.assertEqual(data[header + 11], 2)
                self.assertEqual(int.from_bytes(data[header + 12:header + 16], 'little'), 44100)
                # The last page ends at the same sample on every layer. Otherwise they drift apart with every lap.
                last = data.rindex(b'OggS')
                self.assertEqual(int.from_bytes(data[last + 6:last + 14], 'little'), 6 * 44100)
            else:
                size = (24, 8) if 'Splash' in row.name else (8, 16)
                self.assertEqual(assets.additions.png_size(data), size)
