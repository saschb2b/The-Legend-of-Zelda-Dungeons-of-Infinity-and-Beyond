"""The packages of a trial: what is in them, and that one leaves the game alone that is installed beside it."""
import stat
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

from platforms import build
from tests.platforms.test_handheld import Device

PROGRAM = '#!/bin/sh\necho "$PWD: $0 $* $SDL_GAMECONTROLLERCONFIG on $(printenv CFW_NAME)"\n'


def trial(make, folder, program=PROGRAM):
    (folder / 'program').write_text(program)
    with patch('builtins.print'):
        return make('0.1.0', folder / 'program', folder / 'trial', trial=True)


class HandheldTests(Device):
    def test_a_trial_starts_beside_the_game_and_leaves_it_alone(self):
        self.copy_installer()
        self.install()
        (self.game / 'savedata/Users').write_bytes(b'saves of the game')
        before = {path: path.read_bytes() for path in self.ports.rglob('*') if path.is_file()}
        package = trial(build.handheld, self.root)
        with ZipFile(package) as archive:
            names = archive.namelist()
            archive.extractall(self.ports)
        self.assertEqual((package.name, names), ('Beyond-Trial-Handheld.zip', [
            'Beyond Trial.sh', 'beyond-trial/beyond.aarch64', 'beyond-trial/savedata/', 'beyond-trial/LICENSE.txt']))
        output = self.start(self.ports / 'Beyond Trial.sh')
        self.assertIn(f'{self.ports}/beyond-trial: ./beyond.aarch64 --time number,name,a:b0,b:b1,x:b2,platform:Linux, on Test\nfinished\n', output)
        self.assertEqual({path: path.read_bytes() for path in before}, before)

    def test_only_the_names_differ_from_the_launcher_of_the_game(self):
        self.assertNotIn('zeldadoi', build.trial_launcher().replace("the updater of versions", ''))


class PackageTests(unittest.TestCase):
    def test_the_pcs(self):
        for make, system, ending in ((build.linux, 'Linux', ''), (build.windows, 'Windows', '.exe')):
            with self.subTest(system), tempfile.TemporaryDirectory() as folder:
                package = trial(make, Path(folder))
                self.assertEqual(package.name, f'Beyond-Trial-{system}.zip')
                with ZipFile(package) as archive:
                    program = archive.getinfo('Beyond Trial/Beyond Trial' + ending)
                    # With savedata/ beside it the program keeps everything in this folder.
                    self.assertEqual(archive.namelist(), [program.filename, 'Beyond Trial/savedata/', 'Beyond Trial/LICENSE.txt'])
                    self.assertTrue(program.external_attr >> 16 & stat.S_IXUSR)
                    self.assertEqual(archive.read('Beyond Trial/LICENSE.txt').decode(), build.licenses(system.lower()))

    def test_the_same_files_give_the_same_package(self):
        for make in (build.handheld, build.linux, build.windows):
            with tempfile.TemporaryDirectory() as one, tempfile.TemporaryDirectory() as two:
                self.assertEqual(trial(make, Path(one)).read_bytes(), trial(make, Path(two)).read_bytes())


if __name__ == '__main__':
    unittest.main()
