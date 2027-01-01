"""The inventory follows the same replacements as the game, without the original download."""
import csv
import io
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from types import SimpleNamespace

import assets


class AssetInventory(unittest.TestCase):
    def test_original_frames_without_a_download(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / 'base').mkdir()
            (root / 'base/sprites.txt').write_text('sprite first\n  size 4 3\n  frames 0\n  frames 1\nsprite second\n  size 4 3\n  frames 2\n')
            path = root / 'additions.txt'
            path.write_text('sprite first\n  original first 1\nsprite second\n  original first 1 0 1\n  original second 0\n')
            checker = assets.additions.Checker(root, None)
            checker.check()
            self.assertEqual(checker.sprites, {'first': (4, 3, 1), 'second': (4, 3, 4)})
            self.assertEqual(checker.files, {})
            for setting in ('original', 'original first', 'original missing 0', 'original first -1', 'original first 2',
                            'original first 0.5', 'size 4 4\n  original first 0', 'original first 0\n  apart',
                            'original first 0\n  pictures 1 additions.txt'):
                with self.subTest(setting=setting), self.assertRaises(assets.additions.Mistake):
                    path.write_text(f'sprite first\n  {setting}\n')
                    assets.additions.Checker(root, None).check()

    def test_reused_pictures_keep_their_original_source(self):
        rows = list(assets.inventory())

        def sources(name):
            return [(r.parts, r.file, r.original) for r in rows if r.kind == 'sprite' and r.name == name]

        self.assertEqual(sources('sPrisoner12'), [('0', 'game.droid', 'sPrisoner11[0]')])
        self.assertEqual(sources('sPrisoner14'), [('0', 'game.droid', 'sPrisoner13[0]')])
        self.assertEqual(sources('sItem_Lamp'), [('0', 'game/pictures/sItem_Lamp_0.png', ''), ('1', 'game.droid', 'sItem_Lamp[0]')])
        self.assertEqual(sources('sHUD_Lamp'), [('0-1', 'game.droid', 'sHUD_Candle[0,1]'), ('2', 'game.droid', 'sHUD_Lamp[0]')])
        self.assertEqual(sources('sItem_Coupon'), [('0-5', 'game.droid', 'sItem_Coupon[1,0,2,3,4,5]')])
        self.assertEqual(sources('sEnemy_Leever_Wake'), [('0-10', 'game.droid', 'sEnemy_Leever_Wake[0,1,2,1,2,7,8,9,10,11,12]')])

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
