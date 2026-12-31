"""The Vita package contract. Only the SDK job can check the linked ARM program."""
import runpy
import shutil
import subprocess
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from platforms import build  # noqa: E402
from platforms.vita import package, release  # noqa: E402

VERSION = '3.2.1-beta.3'


def parameters(**entries):
    """The string fields of a small param.sfo, with distinct key and value offsets."""
    names, values, fields = bytearray(), bytearray(), bytearray()
    for key, text in entries.items():
        value = text.encode() + b'\0'
        fields.extend(struct.pack('<HHIII', len(names), 0x204, len(value), len(value), len(values)))
        names.extend(key.encode() + b'\0')
        values.extend(value)
    keys = 20 + len(fields)
    return struct.pack('<4s4I', b'\0PSF', 0x101, keys, keys + len(names), len(entries)) + fields + names + values


class VitaTests(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.work = Path(scratch.name)
        self.check = runpy.run_path(str(ROOT / 'platforms/vita/release.py'))['check']

    @unittest.skipUnless(sys.platform == 'linux' and shutil.which('c++') and shutil.which('pkg-config'), 'the Vita path test needs a Linux compiler')
    def test_files_after_reinstall_and_interrupted_save(self):
        if subprocess.run(['pkg-config', '--exists', 'sdl2']).returncode:
            self.skipTest('the Vita path test needs the SDL2 development files')
        flags = subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2'], text=True).split()
        # Compile just the file operations for the Vita and let the host supply the filesystem.
        subprocess.run(['c++', '-std=c++17', '-D__vita__', '-Iengine', '-ffunction-sections', '-Wl,--gc-sections',
                        'tests/platforms/vita_paths.cpp', 'engine/system/app_folder.cpp', 'engine/system/real_files.cpp',
                        'engine/system/platform.cpp', *flags, '-o', self.work / 'paths'], cwd=ROOT, check=True)
        subprocess.run([self.work / 'paths'], cwd=self.work, env={'RECOMPLAUNCHER': '', 'RECOMPLAUNCHER_DATA': ''}, check=True)

    def test_title_and_version(self):
        self.assertEqual(release.app_version(VERSION), '03.02')
        self.assertEqual(release.app_version('10.9.2'), '10.09')
        with self.assertRaises(ValueError):
            release.app_version('100.1.1')
        info = parameters(TITLE_ID=release.TITLE_ID, TITLE=release.TITLE)
        self.assertEqual(release.parameters(info)['TITLE_ID'], 'DOIB00001')
        with self.assertRaises(ValueError):
            release.parameters(info[:-1])

    def test_rejects_a_wrong_self_or_embedded_program(self):
        # The safe SELF from the pinned SDK has two offsets after the type at byte 48.
        header = bytearray(4096 + 56)
        header[:4] = b'SCE\0'
        struct.pack_into('<7Q', header, 16, 4096, 56, len(header), 0, 4, 128, 160)
        with self.assertRaisesRegex(ValueError, 'safe application'):
            release.executable(header, VERSION)
        struct.pack_into('<Q', header, 128, 0x2f00000000000002)
        with self.assertRaisesRegex(ValueError, 'little-endian ARM'):
            release.executable(header, VERSION)
        header[160:167] = b'\x7fELF\x01\x01\x01'
        struct.pack_into('<HH', header, 176, 0xfe04, 40)
        with self.assertRaisesRegex(ValueError, 'Missing'):
            release.executable(header, VERSION)
        with self.assertRaisesRegex(ValueError, 'safe application'):
            release.executable(header[:-1], VERSION)

    def test_download(self):
        # Exercise the actual packager with the checked-in pictures. The executable is deliberately invalid.
        (self.work / 'param.sfo').write_bytes(parameters(TITLE=release.TITLE, TITLE_ID=release.TITLE_ID, CONTENT_ID=release.CONTENT_ID,
                                                       CATEGORY='gd', APP_VER=release.app_version(VERSION)))
        (self.work / 'eboot.bin').write_bytes(b'no program')
        with patch.object(package, 'build'), patch.object(release, 'executable') as inspect:
            archive = package.package(self.work, VERSION, None, build.licenses('vita'), build.write_zip, self.work)
            inspect.assert_called_once_with(b'no program', VERSION)
        self.assertEqual(archive.name, release.ASSET)
        with self.assertRaisesRegex(ValueError, 'SELF'):
            self.check(archive, VERSION)
        with self.assertRaisesRegex(ValueError, 'version'):
            self.check(archive, '3.2.1-beta.4')
        with ZipFile(archive) as original:
            self.assertEqual(set(original.namelist()), release.FILES)
            files = {name: original.read(name) for name in original.namelist()}
        with ZipFile(archive, 'w') as changed:
            for name, data in files.items():
                changed.writestr(name, data + b'!' if name == 'eboot.bin' else data)
        with self.assertRaisesRegex(ValueError, 'manifest'):
            self.check(archive, VERSION)
        with ZipFile(archive, 'a') as changed:
            changed.writestr('savedata/Users', b'never ship saves')
        with self.assertRaisesRegex(ValueError, 'Unexpected files'):
            self.check(archive, VERSION)

    def test_the_sdk_only_sees_project_sources_and_its_work_folder(self):
        with patch.object(package.subprocess, 'run') as command:
            package.build(self.work, VERSION, None)
        args = command.call_args.args[0]
        self.assertTrue({'--network=none', '--pull=never', '--read-only', package.IMAGE} <= set(args))
        self.assertRegex(package.IMAGE, r'^vitasdk/vitasdk@sha256:[0-9a-f]{64}$')
        self.assertEqual([args[i + 1] for i, part in enumerate(args) if part == '-v'],
                         [f'{ROOT / name}:/source/{name}:ro' for name in ('engine', 'game', 'platforms/vita')] + [f'{self.work.resolve()}:/out'])
