"""SD card files and the identity checks for the optional Aroma download. No console or original game needed."""
import gzip
import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

from platforms import build
from platforms.wiiu import release

VERSION = '3.0.0-beta.3'


class WiiU(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.program = self.root / 'beyond.wuhb'
        self.program.write_bytes(b'not a Wii U program')
        self.zip = self.root / release.ASSET

    def test_build_uses_wut_and_the_flat_game(self):
        with patch.object(build, 'compile', return_value=self.program) as compile_game, patch.object(release, 'check') as validate:
            self.assertEqual(build.wiiu(VERSION, out=self.root), self.zip)
        args, keywords = compile_game.call_args
        self.assertEqual(args[:2], ('wiiu', VERSION))
        for option in (build.PACK_INSIDE, '-DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/WiiU.cmake', '-DBEYOND_SDL_FLAT=ON', '-DBEYOND_OFFLINE=ON'):
            self.assertIn(option, args)
        self.assertEqual(keywords['result'], 'beyond.wuhb')
        self.assertIn('--target beyond_wuhb', keywords['after'])
        validate.assert_called_once_with(self.zip, VERSION)
        with ZipFile(self.zip) as package:
            folder = 'wiiu/apps/dungeons-of-infinity-and-beyond/'
            self.assertEqual(set(package.namelist()), {folder + file for file in ('beyond.wuhb', 'LICENSE.txt', 'README.txt')})
            self.assertIn(b'wut Authors', package.read(folder + 'LICENSE.txt'))
            self.assertIn(b'zeldadoi.zip', package.read(folder + 'README.txt'))
            self.assertEqual(package.read(folder + 'beyond.wuhb'), self.program.read_bytes())

    def test_no_player_files_or_desktop_program(self):
        self.program.write_bytes(b'\x7fELF' + bytes(200))
        with self.assertRaisesRegex(ValueError, 'bad WUHB'):
            build.wiiu(VERSION, self.program, self.root)
        with ZipFile(self.zip, 'a') as package:
            package.writestr(release.FOLDER + 'savedata/Users', b'')
        with self.assertRaisesRegex(ValueError, 'SD layout'):
            release.check(self.zip, VERSION)

    def test_bad_program_or_menu_is_refused(self):
        title = 'Dungeons of Infinity and Beyond'
        menu = f'[menu]\nlongname={title} {VERSION}\nshortname={title}\nauthor=Dungeons of Infinity\n'
        icon = bytearray(18 + 128 * 128 * 4 + 26)
        struct.pack_into('<HHB', icon, 12, 128, 128, 32)
        files = {'meta/meta.ini': menu.encode(), 'meta/iconTex.tga.gz': gzip.compress(icon), 'code/root.rpx': b'\x7fELF\x02\x01'}
        with patch.object(release, 'wuhb', return_value=files):
            with self.assertRaisesRegex(ValueError, 'expected Wii U PowerPC'):
                build.wiiu(VERSION, self.program, self.root)
            with self.assertRaisesRegex(ValueError, 'version'):
                release.check(self.zip, '3.0.0')
            files['meta/iconTex.tga.gz'] = gzip.compress(b'no icon')
            with self.assertRaisesRegex(ValueError, 'compressed data'):
                release.check(self.zip, VERSION)
