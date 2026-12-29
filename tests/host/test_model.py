"""The catalogue transfer keeps the order of corners and the pivot of a moving part."""
import io
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

import model


class ModelTransfer(unittest.TestCase):
    def test_round_trip(self):
        rows = ['paint iron drawing iron aabbcc 900', 'view body 0 1 1', 'foot.body.0 0 1 2', 'face 0 bell 8 6 -1']
        rows += [f'{x} {z} 9 4278222976 131072.5 262145.5' for x, z in [(2, 1), (6, 1), (2, 5), (6, 5)]]
        palette, scenes = model.capture(io.StringIO('\n'.join(rows)))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'bell.glb'
            model.binary.write(path, palette, scenes)
            parts = model.binary.read(path)['body']
        self.assertEqual(parts['foot.body.0'], ([0, 1, 2], []))
        pivot, [(paint, points, surface)] = parts['bell']
        self.assertEqual(pivot, [8, 6, -1])
        self.assertEqual(paint, 'iron drawing')
        self.assertEqual(surface[:2], (0, 1))
        self.assertEqual([p[0] for p in points], [(-6, -5, 10), (-2, -5, 10), (-6, -1, 10), (-2, -1, 10)])
        self.assertEqual(tuple(n * 2048 for n in points[1][2]), (131072.5, 262145.5))
        self.assertEqual(bytes(round(x * 255) for x in points[1][3]), (4278222976).to_bytes(4, 'little'))

    def test_reject_bad_names_and_empty_or_oversize_bodies(self):
        for name in ['../cabinet', 'village/../cabinet', '/tmp', 'village/a.b']:
            with self.assertRaises(model.Problem):
                model.command(SimpleNamespace(thing=name, state=1))
        for size in (0, 24001):
            with self.assertRaises(model.Problem):
                model.capture(io.StringIO(f'view body 0 {size} 0'))
