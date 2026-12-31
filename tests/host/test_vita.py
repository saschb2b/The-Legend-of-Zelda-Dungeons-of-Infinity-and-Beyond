"""The Vita package contract. Only the SDK job can check the linked ARM program."""
import runpy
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

    def test_title_and_version(self):
        self.assertEqual(release.app_version(VERSION), '03.02')
        self.assertEqual(release.app_version('10.9.2'), '10.09')
        with self.assertRaises(ValueError):
            release.app_version('100.1.1')
        info = parameters(TITLE_ID=release.TITLE_ID, TITLE=release.TITLE)
        self.assertEqual(release.parameters(info)['TITLE_ID'], 'DOIB00001')
        with self.assertRaises(ValueError):
            release.parameters(info[:-1])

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
