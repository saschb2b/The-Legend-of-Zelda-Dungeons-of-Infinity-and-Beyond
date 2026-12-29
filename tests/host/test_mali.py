"""The optional shader counter never requires the driver for the normal checks."""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))

import beyond
import mali


class MaliTests(unittest.TestCase):
    def test_missing_driver_gives_one_instruction_and_does_not_build(self):
        message = io.StringIO()
        with tempfile.TemporaryDirectory() as folder, patch.object(mali, 'OUT', Path(folder)), patch.object(mali, 'make') as build, \
                contextlib.redirect_stdout(message):
            self.assertEqual(0, beyond.main(['mali', '1']))
            build.assert_not_called()
        self.assertEqual(1, len(message.getvalue().splitlines()))
        self.assertIn('python3 tools/beyond.py mali --setup', message.getvalue())

    def test_counts_corners_and_pixels_and_reports_peak(self):
        pictures = {1: [('water', 1, 200000, 100000, 40, 20)], 2: [('water', 1, 1000000, 0, 140, 0)]}
        message = io.StringIO()
        with contextlib.redirect_stdout(message):
            result = mali.report('1:2', pictures, {'mean': 60, 'most': 80, 'parts': {'water': 60}}, True)
        self.assertEqual({'mean': 75, 'most': 140, 'parts': {'water': 75}}, result)
        self.assertIn('over 130', message.getvalue())
        self.assertIn('before 60.0', message.getvalue())

    def test_the_frame_test_still_has_every_measurement_point(self):
        import subprocess
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder) / 'draws.cpp'
            subprocess.run([sys.executable, '-B', mali.SOURCE / 'draws.py', target], cwd=mali.ROOT, check=True)
            self.assertIn('draws_file', target.read_text())

    def test_counts_loaded_pixels_by_tile_without_full_clear(self):
        pictures = {1: [('water', 1, 100000, 0, 10, 0)]}
        passes = {1: [
            {'target': 2, 'width': 1056, 'height': 1056, 'cleared': 1, 'first': 'clear', 'box': [0, 0, 1056, 1056], 'shaders': ['tiles']},
            {'target': 3, 'width': 100, 'height': 100, 'cleared': 0, 'first': 'clear(clip)', 'box': [5, 5, 20, 20], 'shaders': ['tiles']},
            {'target': 0, 'width': 640, 'height': 480, 'cleared': 0, 'first': 'draw', 'box': [0, 0, 640, 480], 'shaders': ['enlarged']},
        ]}
        message = io.StringIO()
        with contextlib.redirect_stdout(message):
            result = mali.report('1:2', pictures, None, False, passes)
        self.assertEqual(1024, result['loaded'])
        self.assertIn('loaded: 1024 pixels', message.getvalue())
