"""Which files the short package check should compile."""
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

    def test_a_failure_of_either_compiler_fails_the_pair(self):
        for codes in ((0, 0), (1, 0), (0, 1)):
            with self.subTest(codes=codes), patch.object(package_checks.subprocess, 'check_output', return_value='engine/main.cpp\0'), \
                    patch.object(package_checks, 'headers'), patch.object(package_checks, 'check', side_effect=codes) as check:
                self.assertEqual(any(codes), package_checks.main('HEAD^', Path('build/scripts')))
                self.assertCountEqual([c.args[0] for c in check.call_args_list], ['linux', 'windows'])
