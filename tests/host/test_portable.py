"""Portable commands, with a temporary checkout and no uploads."""
import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))

import beyond
import changes
import fresh
import request
import rooms
import shared


class PortableTests(unittest.TestCase):
    def test_driver_names_build_the_programs_they_use(self):
        names = ['network', 'first_start', 'updates', 'online', 'view_owners 6']
        alone, game, other = changes.tests_there(names)
        self.assertEqual([], other)
        self.assertEqual(['view_owners'], game)
        self.assertCountEqual(changes.targets_for(alone + game), ['test_system_download', 'test_app_arrival', 'test_app_updates',
                                                                'test_library_online', 'test_view_owners'])

    def test_doors_leave_the_random_part_intact(self):
        route, delay = rooms.crossings(1, 4)
        self.assertEqual(4, sum(' leave ' in word for word in route))
        self.assertEqual('660 safe 0', route[-1])
        self.assertEqual(([], 0), rooms.crossings(0, 4))
        self.assertEqual(([], 0), rooms.crossings(1, 0))
        for first, later in zip(rooms.random_buttons(1, 800).split(','), rooms.random_buttons(1, 800 + delay, delay).split(','), strict=True):
            at, key, end = map(int, first.split(':'))
            self.assertEqual(f'{at + delay}:{key}:{end + delay}', later)

    def test_hold_keeps_the_old_stamp_honest(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(fresh, 'ROOT', Path(folder)), patch.object(fresh, 'git', return_value='branch'), \
                patch.object(fresh, 'common', return_value=('main', 'hash')), patch.object(fresh, 'missing', return_value=[(1, 'other')]), \
                patch.object(fresh.time, 'time', return_value=0), contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(0, beyond.main(['fresh', 'hold', '18:00', 'same picture']))
            self.assertEqual(1, fresh.main('stamp'))
            with self.assertRaisesRegex(shared.Problem, 'same picture'):
                fresh.main('merge')
            self.assertEqual(0, fresh.main('free'))
            self.assertFalse((Path(folder) / 'build/fresh-hold').exists())

    def test_ready_checks_the_commit_and_the_public_description(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(request, 'BUILD', Path(folder)), contextlib.redirect_stdout(io.StringIO()):
            (Path(folder) / 'request.md').write_text('checked')
            info = dict(number=4, title='title', headRefOid='abc', isCrossRepository=False, labels=[], isDraft=True, url='url')
            replies = ['title', '', '', 'area/name', '', 'abc', json.dumps([info])]
            with patch.object(request, 'call', side_effect=[*replies, 'old']) as call:
                with self.assertRaisesRegex(shared.Problem, 'description differs'):
                    request.main('ready')
                self.assertNotIn('ready', call.call_args.args)
            with patch.object(request, 'call', side_effect=[*replies, 'checked', 'ok', '', '']) as call:
                self.assertEqual(0, request.main('ready'))
                self.assertEqual(('gh', 'pr', 'merge', '4', '--auto', '--merge', '--match-head-commit', 'abc'), call.call_args.args)

    def test_private_details_stop_before_a_push(self):
        with patch.object(request, 'call', return_value=''):
            with self.assertRaisesRegex(shared.Problem, 'private details'):
                request.look('title', str(Path('/home') / 'somebody' / 'file'))
