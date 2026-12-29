"""Which files the short package check should compile."""
import contextlib
import io
import subprocess
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))

import package_checks


class PackageTests(unittest.TestCase):
    def test_header_read_after_windows_definitions_and_source_only_once(self):
        changed = ['engine/system/nearest.h', 'engine/view/storey_arcade.cpp']
        files = package_checks.sources(changed)
        self.assertIn('engine/system/platform.cpp', files)
        self.assertIn(changed[1], files)
        self.assertEqual(len(set(files)), len(files))

    def test_no_setup_for_tests_and_documents(self):
        with patch.object(package_checks.subprocess, 'check_output', return_value='engine/tests/view_frame.cpp\0engine/docs/VIEW.md\0'), \
                patch.object(package_checks, 'headers') as setup:
            self.assertEqual(0, package_checks.main('HEAD^', Path('build/scripts')))
            setup.assert_not_called()

    def test_a_failure_of_any_compiler_fails_all(self):
        for codes in ((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)):
            with self.subTest(codes=codes), patch.object(package_checks.subprocess, 'check_output', return_value='engine/main.cpp\0'), \
                    patch.object(package_checks, 'headers'), patch.object(package_checks, 'check', side_effect=[({'engine/main.cpp': c}, '') for c in codes]) as check:
                self.assertEqual(any(codes), package_checks.main('HEAD^', Path('build/scripts')))
                self.assertCountEqual([c.args[0] for c in check.call_args_list], ['linux', 'windows', 'web'])

    def test_setup_and_timeouts_warn_but_do_not_hide_an_earlier_failure(self):
        for code in (1, 0):
            output = io.StringIO()
            results = [({'engine/main.cpp': code}, 'time limit'), ({}, 'image unavailable'), ({'engine/main.cpp': 0}, '')]
            with patch.object(package_checks.subprocess, 'check_output', return_value='engine/main.cpp\0engine/system/platform.cpp\0'), \
                    patch.object(package_checks, 'headers'), patch.object(package_checks, 'check', side_effect=results), \
                    contextlib.redirect_stdout(output):
                self.assertEqual(code, package_checks.main('HEAD^', Path('build/scripts')))
            self.assertEqual(1, output.getvalue().count('::warning::'))
            self.assertIn('image unavailable', output.getvalue())
            self.assertIn('skipped: engine/system/platform.cpp', output.getvalue())

    def test_timeout_removes_only_its_container_and_keeps_complete_results(self):
        late = subprocess.TimeoutExpired(['docker'], 1, output=b'1 engine/main.cpp\x000 incomplete')
        with patch.object(package_checks.subprocess, 'run', side_effect=[late, None]) as run:
            results, reason = package_checks.check('linux', ['engine/main.cpp'], '.', Path('.'), 0)
        self.assertEqual({'engine/main.cpp': 1}, results)
        self.assertIn('time limit', reason)
        start, stop = [call.args[0] for call in run.call_args_list]
        self.assertEqual(['docker', 'rm', '-f', start[start.index('--name') + 1]], stop)

    def test_windows_headers_expose_the_display_api(self):
        for system in ('windows', 'linux'):
            with self.subTest(system=system), patch.object(package_checks.subprocess, 'run', return_value=subprocess.CompletedProcess([], 0, b'')) as run:
                package_checks.check(system, ['engine/system/hdr_display_windows.cpp'], '.', Path('.'), 0)
                self.assertEqual(system == 'windows', '-D_WIN32_WINNT=0x0A00' in ' '.join(run.call_args.args[0]))

    def test_failed_download_skips_all(self):
        output = io.StringIO()
        with patch.object(package_checks.subprocess, 'check_output', return_value='engine/main.cpp\0'), \
                patch.object(package_checks, 'headers', side_effect=subprocess.CalledProcessError(28, ['curl'])), \
                patch.object(package_checks, 'check') as check, contextlib.redirect_stdout(output):
            self.assertEqual(0, package_checks.main('HEAD^', Path('.')))
        check.assert_not_called()
        self.assertIn('::warning::SDL header setup failed', output.getvalue())
