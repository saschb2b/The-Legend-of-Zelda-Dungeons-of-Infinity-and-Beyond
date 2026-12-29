"""The home page keeps the age of a recording when it is cut."""
import io
import json
import re
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

from tools import site_media as media


class SiteMediaTest(unittest.TestCase):
    def test_buttons_follow_the_opening_film(self):
        page = (Path(__file__).resolve().parents[2] / 'web/index.html').read_text()
        buttons = re.findall(r'value="([\d.]+)"><span>@@(\w+)@@', page)
        durations = {name: int(float(length) * 60) for length, name in buttons}
        scenes = {name: frames for name, frames, *_ in media.HEADER}
        self.assertEqual(list(durations), ['forest', 'sewers', 'village', 'mines'])
        self.assertEqual(list(durations.values()), [scenes['journey'], scenes['sewers'], scenes['bridge'] + scenes['road'], scenes['falls']])

    def test_room_bounds_skip_the_coordinates_of_doors(self):
        told = '[stage] 319 global CurrentRoom { Doors : [ { x : 16, y : 112 }, { x : 112, y : 216 } ], x : 768, y : 1024, width : 256, height : 256 }'
        self.assertEqual(media.room_bounds(told), (768, 1024, 256, 256))

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.out = self.root / 'media'
        (self.out / 'world').mkdir(parents=True)
        changed = patch.multiple(media, ROOT=self.root, OUT=self.out, KEPT=self.root / 'site')
        changed.start()
        self.addCleanup(changed.stop)

    def commit(self, title):
        media.git('-c', 'user.name=Test', '-c', 'user.email=test.invalid', '-c', 'commit.gpgSign=false', 'commit', '--allow-empty', '-m', title)
        return media.git('rev-parse', 'HEAD')

    def test_failed_recording_has_no_stamp(self):
        media.git('init', '-q', '-b', 'main')
        self.commit('Release')
        with patch.object(media, 'record'):
            media.play(['village'], False)
        with patch.object(media, 'record', side_effect=RuntimeError), self.assertRaises(RuntimeError):
            media.play(['village'], False)
        self.assertFalse((media.KEPT / 'village.commit').exists())

    def test_partial_cut_keeps_the_age_of_other_pictures(self):
        media.git('init', '-q', '-b', 'main')
        old = self.commit('Before the release')
        with patch.object(media, 'record'):
            media.play(['village', 'flat-village'], False)
        released = self.commit('Release')
        media.git('tag', 'v1')
        with patch.object(media, 'record'):
            media.play(['bridge'], False)
        self.commit('Cut')
        for file in ('header.mp4', 'both-village.mp4', 'end.webp'):
            (self.out / file).touch()
        media.filmed(['village', 'flat-village'], 'both-village.mp4')
        media.filmed(['bridge'], 'header.mp4')
        self.assertEqual(media.receipts(), {'both-village.mp4': old, 'header.mp4': released})
        with redirect_stdout(io.StringIO()) as log:
            self.assertEqual(media.age(), 1)
        self.assertIn('both-village.mp4', log.getvalue())
        self.assertNotIn('header.mp4', log.getvalue())
        self.assertIn('end.webp', log.getvalue())
        with self.assertRaises(ValueError):
            media.filmed(['village', 'bridge'], 'header.mp4')

    def test_age_distinguishes_the_opening_pairs_and_gallery_from_other_files(self):
        media.git('init', '-q', '-b', 'main')
        old = self.commit('Old film')
        self.commit('Release')
        media.git('tag', 'v1')
        fresh = self.commit('New film')
        for name in ('header-tall.webp', 'header.mp4', 'world/hall-old.webp', 'forest-flat.png', 'mines-deep.webp', 'both-village.mp4', 'fire.mp4'):
            path = self.out / name
            path.touch()
            with self.subTest(name=name), redirect_stdout(io.StringIO()) as log:
                (self.out / 'filmed.json').write_text(json.dumps({name: old}))
                self.assertEqual(media.age(), int(name != 'fire.mp4'))
                self.assertIn(name, log.getvalue())
            with self.subTest(fresh=name), redirect_stdout(io.StringIO()) as log:
                (self.out / 'filmed.json').write_text(json.dumps({name: fresh}))
                self.assertEqual(media.age(), 0)
                self.assertEqual(log.getvalue(), '')
            path.unlink()
