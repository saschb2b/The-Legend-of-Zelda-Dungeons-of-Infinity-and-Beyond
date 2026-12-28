"""The saves of a browser: engine/tests/system_database.mjs plays through what its database can do to them. node runs it."""
import shutil
import subprocess
import unittest
from pathlib import Path

TEST = Path(__file__).resolve().parents[2] / 'engine/tests/system_database.mjs'


class BrowserSaves(unittest.TestCase):
    @unittest.skipUnless(shutil.which('node'), 'node is not here')
    def test_database(self):
        done = subprocess.run(['node', TEST], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=60)
        self.assertEqual(done.returncode, 0, done.stdout)


if __name__ == '__main__':
    unittest.main()
