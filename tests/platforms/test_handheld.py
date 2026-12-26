"""The port for handhelds: what PortMaster asks of one, and that its start script brings the game up. handheld.sh tries it with PortMaster itself."""
import hashlib
import json
import os
import re
import stat
import struct
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

from platforms import build

HERE, SCRIPT, FOLDER = build.HERE / 'handheld', build.TITLE + '.sh', build.PORT
PROGRAM = '#!/bin/sh\necho "$PWD: $0 $*, $SDL_GAMECONTROLLERCONFIG on $(printenv CFW_NAME)"\n'


def package(folder):
    """The package of a release, with a program that only says how it was started."""
    (folder / 'program').write_text(PROGRAM)
    with patch('builtins.print'):
        return build.handheld('3.0.0', folder / 'program', folder)


def size_of(picture):
    """Width and height of a JPEG."""
    data, at = picture.read_bytes(), 2
    while data[at + 1] not in (0xC0, 0xC1, 0xC2):
        at += 2 + struct.unpack_from('>H', data, at + 2)[0]
    return struct.unpack_from('>HH', data, at + 5)[::-1]


class PortTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.about = json.loads((HERE / 'port.json').read_text())

    def test_it_lies_in_the_zip_as_portmaster_installs_it(self):
        with ZipFile(package(self.root)) as archive:
            names = archive.namelist()
            starts = [entry.filename for entry in archive.infolist() if entry.external_attr >> 16 & stat.S_IXUSR]
        self.assertEqual(self.about['items'], [SCRIPT, FOLDER])
        self.assertEqual({name.split('/')[0] for name in names}, {SCRIPT, FOLDER})
        self.assertEqual({name.removeprefix(FOLDER + '/') for name in names if name.count('/') == 1},
                         {'beyond.aarch64', 'port.json', 'gameinfo.xml', 'cover.jpg', 'screenshot.jpg', FOLDER + '.md'})
        self.assertEqual(starts, [SCRIPT, FOLDER + '/beyond.aarch64'])

    def test_its_name_and_description(self):
        self.assertRegex(FOLDER, r'^[a-z0-9][a-z0-9._]*$')
        self.assertEqual((self.about['version'], self.about['name']), (4, FOLDER + '.zip'))
        about = self.about['attr']
        self.assertEqual((about['title'], about['arch'], about['runtime']), (build.TITLE, ['aarch64'], []))
        self.assertLessEqual(set(about['genres']), {'action', 'adventure', 'rpg'})  # three of those that PortMaster knows
        entry = ET.parse(HERE / 'gameinfo.xml').find('game')
        self.assertEqual([entry.findtext(name) for name in ('path', 'name', 'image')], [f'./{SCRIPT}', build.TITLE, f'./{FOLDER}/cover.jpg'])

    def test_its_pictures_have_the_size_that_portmaster_takes(self):
        for name in ('cover.jpg', 'screenshot.jpg'):
            self.assertEqual(size_of(HERE / name), (640, 480), name)
            self.assertLessEqual((HERE / name).stat().st_size, 100_000, name)

    def test_everybody_whose_work_is_in_it_has_a_licence_there(self):
        with ZipFile(package(self.root)) as archive:
            texts = {name.split('/')[-1]: archive.read(name).decode() for name in archive.namelist() if '/licenses/' in name}
        self.assertTrue(all(re.fullmatch(r'LICENSE\.[a-z0-9_-]+\.txt', name) for name in texts), texts.keys())
        self.assertNotIn('LICENSE.sdl2.txt', texts)
        whole = '\n'.join(texts.values())
        for file in (build.ROOT / 'LICENSE', *(file for file in (build.HERE / 'licenses').glob('*.txt') if file.stem != 'sdl2')):
            self.assertIn(file.read_text(), whole)

    def test_the_same_files_give_the_same_package(self):
        with tempfile.TemporaryDirectory() as other:
            self.assertEqual(package(self.root).read_bytes(), package(Path(other)).read_bytes())

    def start(self, controllers):
        """What the script and the program write on a device for which PortMaster gives this list of controllers."""
        ports, control = self.root / 'roms/ports', self.root / 'my data/PortMaster'
        control.mkdir(parents=True)
        (control / 'control.txt').write_text(
            f'directory="{str(self.root / "roms")[1:]}"\nCFW_NAME=Test\nESUDO=\nGPTOKEYB="echo helper"\nget_controls() {{ sdl_controllerconfig="{controllers}"; }}\n'
            'pm_platform_helper() { echo "prepares $1"; }\npm_finish() { echo finished; }\n')
        (control / 'mod_Test.txt').write_text('echo "with its changes"\n')
        with ZipFile(package(self.root)) as archive:
            archive.extractall(ports)  # and no file can be started then, as on most devices
        subprocess.run(['bash', ports / SCRIPT], check=True, timeout=60, stdout=subprocess.PIPE,
                       env={**os.environ, 'XDG_DATA_HOME': str(self.root / 'my data')})
        return ports / FOLDER, (ports / FOLDER / 'start.txt').read_text().splitlines()

    def test_the_script_starts_the_game_in_its_folder(self):
        folder, said = self.start('a controller')
        self.assertEqual(sorted(said), sorted(['helper beyond.aarch64', f'prepares {folder}/beyond.aarch64',
                                               f'{folder}: ./beyond.aarch64 --data {folder}, a controller on Test', 'finished']))

    def test_it_starts_on_a_device_that_portmaster_does_not_know(self):
        folder, said = self.start('$(printf %0200000d)')
        self.assertIn(f'{folder}: ./beyond.aarch64 --data {folder},  on Test', said)

    def test_the_script_is_the_one_that_players_have(self):
        """The game brings itself up to date and only replaces the program. So every version has to run with the script of the first one."""
        self.assertEqual(hashlib.sha256((HERE / SCRIPT).read_bytes()).hexdigest(),
                         '427924cbc911889fc953d2079bee0afd6e8b1ac658962626adaa864d82865ea8')


if __name__ == '__main__':
    unittest.main()
