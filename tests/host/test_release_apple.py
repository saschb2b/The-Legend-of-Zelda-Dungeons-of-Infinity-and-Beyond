"""The tag run and release can finish in either order. The public files are the retry state."""
import hashlib
import io
import json
import plistlib
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

import release
import release_apple as apple
import shared
import trials
import workflows

from .test_release import VERSION, mac_zip


def phone(version=VERSION):
    data = io.BytesIO()
    app = f'Payload/{apple.build.TITLE}.app'
    with ZipFile(data, 'w') as archive:
        archive.writestr(app + '/Info.plist', plistlib.dumps({
            'CFBundleIdentifier': apple.build.PACKAGE, 'CFBundleShortVersionString': version,
            'CFBundleVersion': str(apple.build.one_number(version)), 'CFBundleSupportedPlatforms': ['iPhoneOS']}))
        archive.writestr(app + '/' + apple.build.TITLE, b'app')
    return data.getvalue()


class AppleFiles(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.tag = 'v' + VERSION
        self.public = {name: b'game' for name in apple.CORE}
        self.body = f'Game\n\n{release.MAC_NOTE}\n\n{release.IOS_NOTE}\n\nDetails.'
        self.built = {'CI gate'}
        self.rules = {key: b'aabbccdd\n' for key in ('macos', 'ios', 'linux')}
        self.ready = True
        self.writes = []
        self.products = {'macos': {trials.MAC_DMG: b'image', trials.MAC_ZIP: mac_zip()}, 'ios': {release.IPA: phone()},
                         'linux': {trials.NAME + '-Linux.AppImage': b'game'}}
        self.enterContext(patch.object(workflows, 'github', self.github))

    def github(self, *args):
        op = ' '.join(args[:2])
        if op == 'release list':
            return self.tag if self.ready else ''
        if args[0] == 'api':
            return 'commit'
        if op == 'run list':
            self.assertIn(self.tag, args)
            self.assertIn('commit', args)
            return '[{"databaseId": 15}]'
        if op == 'run view':
            return json.dumps({'jobs': [{'name': name, 'conclusion': 'success'} for name in self.built]})
        if op == 'release view':
            return json.dumps({'isDraft': False, 'tagName': self.tag, 'body': self.body, 'assets': [
                {'name': name, 'state': 'uploaded', 'digest': 'sha256:' + hashlib.sha256(data).hexdigest()} for name, data in self.public.items()]})
        if op == 'run download':
            self.assertEqual(args[2], 15)
            artifact, root = args[4], args[-1]
            root.mkdir()
            for name, data in self.products[artifact].items():
                (root / name).write_bytes(data)
            (root / 'rules.txt').write_bytes(self.rules[artifact])
            return ''
        self.writes.append(op)
        if op == 'release upload':
            for path in args[3:]:
                if path == '--clobber':
                    continue
                self.assertEqual('--clobber' in args, path.name == release.SUMS)
                if path.name != release.SUMS:
                    self.assertNotIn(path.name, self.public)
                self.public[path.name] = path.read_bytes()
        elif op == 'release edit':
            self.body = args[-1].read_text()
        elif op != 'workflow run':
            self.fail(op)
        return ''

    def check_sums(self):
        self.assertEqual(self.public[release.SUMS].decode(), ''.join(
            f'{hashlib.sha256(self.public[name]).hexdigest()}  {name}\n' for name in sorted(self.public.keys() - {release.SUMS})))

    def test_release_then_iphone_then_mac(self):
        apple.add(self.tag, self.root)
        self.assertFalse(self.writes)
        self.built.add('iphone')
        apple.add(self.tag, self.root)
        self.assertIn(release.MAC_NOTE, self.body)
        self.assertNotIn(release.IOS_NOTE, self.body)
        self.assertIn(release.IPA, self.public)
        self.check_sums()
        self.built.add('mac')
        apple.add(self.tag, self.root)
        self.assertEqual(self.body, 'Game\n\nDetails.')
        self.assertEqual(self.public.keys(), release.REQUIRED | {release.SUMS})
        self.assertEqual(self.writes.count('workflow run'), 2)
        self.check_sums()
        self.writes.clear()
        apple.add(self.tag, self.root)
        self.assertFalse(self.writes)

    def test_mac_before_release_and_partial_upload(self):
        self.ready = False
        self.built.add('mac')
        apple.add(self.tag, self.root)
        self.assertFalse(self.writes)
        self.ready = True
        self.public[trials.MAC_DMG] = b'image'
        apple.add(self.tag, self.root)
        self.assertIn(release.IOS_NOTE, self.body)
        self.assertNotIn(release.MAC_NOTE, self.body)
        self.check_sums()
        self.built.add('iphone')
        apple.add(self.tag, self.root)
        self.check_sums()
        self.assertEqual(self.body, 'Game\n\nDetails.')

    def test_wrong_rules_keep_only_that_download_out(self):
        self.rules['macos'] = b'12345678\n'
        self.built.update(('iphone', 'mac'))
        with self.assertRaisesRegex(shared.Problem, 'cannot play together'):
            apple.add(self.tag, self.root)
        self.assertIn(release.IPA, self.public)
        self.assertFalse(release.MAC & self.public.keys())
        self.check_sums()

    def test_refuse_another_build_and_conflicting_public_files(self):
        self.built.add('iphone')
        self.products['ios'][release.IPA] = phone('3.0.0')
        with self.assertRaisesRegex(shared.Problem, 'another app'):
            apple.add(self.tag, self.root)
        self.built = {'CI gate', 'mac'}
        self.public[trials.MAC_DMG] = b'other'
        with self.assertRaisesRegex(shared.Problem, 'differs'):
            apple.add(self.tag, self.root)
        self.assertFalse(self.writes)

    def with_homebrew(self):
        name = trials.NAME + '-WiiU.zip'
        self.products['wiiu'] = {name: b'game for Wii U'}
        self.rules['wiiu'] = self.rules['linux']

        def check(path, version):
            if version != VERSION or path.read_bytes() != b'game for Wii U':
                raise ValueError('Wrong Wii U game.')

        self.enterContext(patch.dict(apple.PACKAGES, {'wiiu': ('wiiu', {name}, '')}))
        self.enterContext(patch.dict(apple.CHECKS, {'wiiu': check}))
        self.built.add('wiiu')
        return name

    def test_homebrew_and_apple_share_the_checksum_list_in_either_order(self):
        name = self.with_homebrew()
        apple.add(self.tag, self.root)
        self.assertEqual(self.writes, ['release upload', 'release upload', 'workflow run'])
        self.assertIn(name, self.public)
        self.check_sums()
        self.built.add('mac')
        apple.add(self.tag, self.root)
        self.assertIn(name, self.public)
        self.assertTrue(release.MAC <= self.public.keys())
        self.check_sums()
        self.writes.clear()
        apple.add(self.tag, self.root)
        self.assertFalse(self.writes)
        del self.public[name]
        apple.add(self.tag, self.root)
        self.assertIn(name, self.public)
        self.check_sums()

    def test_3ds_installer_is_paired_with_the_validated_launcher_and_can_arrive_late(self):
        primary, = apple.PACKAGES['3ds'][1]
        extra, _ = apple.COMPANIONS['3ds']
        self.products['3ds'] = {primary: b'launcher'}
        self.rules['3ds'] = self.rules['linux']
        self.built.add('3ds')

        def verify(path, launcher, version):
            self.assertEqual((launcher.name, launcher.read_bytes(), version), (primary, b'launcher', VERSION))
            if path.read_bytes() != b'installer':
                raise ValueError('Wrong CIA')

        with patch.dict(apple.CHECKS, {'3ds': lambda path, _: self.assertEqual(path.read_bytes(), b'launcher')}), \
                patch.dict(apple.COMPANIONS, {'3ds': (extra, verify)}):
            apple.add(self.tag, self.root)
            self.assertIn(primary, self.public)
            self.assertNotIn(extra, self.public)
            self.writes.clear()
            self.products['3ds'][extra] = b'wrong'
            with self.assertRaisesRegex(shared.Problem, 'Wrong CIA'):
                apple.add(self.tag, self.root)
            self.assertFalse(self.writes)
            self.products['3ds'][extra] = b'installer'
            apple.add(self.tag, self.root)
            self.assertIn(extra, self.public)
            self.assertEqual(self.writes, ['release upload', 'release upload', 'workflow run'])
            self.check_sums()
            self.writes.clear()
            apple.add(self.tag, self.root)
            self.assertFalse(self.writes)

    def test_missing_or_damaged_homebrew_cannot_hold_up_apple(self):
        name = self.with_homebrew()
        self.built.add('iphone')
        self.products['wiiu'][name] = b'wrong game'
        with self.assertRaisesRegex(shared.Problem, 'Wrong Wii U'):
            apple.add(self.tag, self.root)
        self.assertIn(release.IPA, self.public)
        self.assertNotIn(name, self.public)
        self.check_sums()
        self.writes.clear()
        self.products['wiiu']['extra'] = b'no'
        with self.assertRaisesRegex(shared.Problem, 'unexpected files'):
            apple.add(self.tag, self.root)
        del self.products['wiiu']['extra']
        self.rules['wiiu'] = b'bad'
        with self.assertRaisesRegex(shared.Problem, 'cannot play together'):
            apple.add(self.tag, self.root)
        self.rules['wiiu'] = self.rules['linux']
        self.products['linux'][trials.NAME + '-Linux.AppImage'] = b'another release'
        with self.assertRaisesRegex(shared.Problem, 'differs from this tag'):
            apple.add(self.tag, self.root)
        self.assertFalse(self.writes)

    def test_repair_after_both_uploads(self):
        self.public.update(self.products['macos'])
        self.public.update(self.products['ios'])
        apple.add(self.tag, self.root)
        self.assertEqual(self.writes, ['release upload', 'release edit', 'workflow run'])
        self.check_sums()
