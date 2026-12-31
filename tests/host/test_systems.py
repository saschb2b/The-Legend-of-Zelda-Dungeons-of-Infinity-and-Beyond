"""Which packages a run of GitHub's checks makes (tools/systems.py)."""
import json
import re
import subprocess
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))
import systems  # noqa: E402
from platforms import build  # noqa: E402


class SystemsTests(unittest.TestCase):
    def test_a_request_makes_what_it_changes_and_no_more(self):
        for files, found in ((['engine/view/room.cpp', 'game/scripts/NovaHUD.gml', 'README.md'], []), (['platforms/browser/page.js'], ['web']),
                             (['engine/sound/browser/speaker.cpp'], ['web']), (['platforms/browser/sound.js', 'platforms/browser/speaker.js'], ['web']),
                             (['platforms/docker/windows.Dockerfile', 'platforms/apk/make.sh'], ['android', 'windows']), (['platforms/licenses/switch/zlib.txt'], ['switch']),
                             (['engine/system/screen_ios.mm'], ['apple']), (['tests/platforms/test_packages.py', 'platforms/site.py'], []), (['platforms/build.py'], ['linux']),
                             (['engine/system/download_xbox.cpp'], ['xbox']), (['engine/system/portmaster.h'], ['xbox']), (['tools/xbox.ps1'], ['xbox']),
                             (['tests/platforms/3ds_surfaces.cpp'], ['3ds']),
                             (['engine/view/driver_trial.h'], ['apple']), (['platforms/recomplauncher.json'], ['linux', 'windows', 'apple'])):
            with self.subTest(files=files):
                self.assertEqual(systems.wanted('pull_request', 'things/pots', lambda: files, None), found)

    def test_shared_files_add_linux_and_keep_each_system_changed_with_them(self):
        for shared in systems.SHARED:
            with self.subTest(shared=shared):
                self.assertEqual(systems.of([shared]), ['linux'])
                self.assertEqual(systems.of([shared, 'platforms/windows/setup.nsi']), ['linux', 'windows'])

    def test_a_release_the_night_and_a_hand_make_all(self):
        self.assertEqual(systems.wanted('pull_request', 'release/3.0.0-beta.8', None, None), [*systems.OWN])
        self.assertEqual(systems.wanted('push', '', None, None), [*systems.OWN])  # only that of a new tag gets here
        self.assertEqual(systems.wanted('workflow_dispatch', '', None, None), [*systems.OWN])
        self.assertEqual(systems.wanted('schedule', '', None, lambda: True), [*systems.OWN])
        self.assertEqual(systems.wanted('schedule', '', None, lambda: False), [])  # nothing has come since last night

    def test_what_the_jobs_after_it_read(self):
        self.assertEqual(systems.told([], '0.0.0'), {})
        self.assertEqual(systems.told(['apple'], '0.0.0'), {'version': '0.0.0', 'apple': 'true'})
        self.assertEqual(systems.told(['xbox'], '3.1.2'), {'version': '3.1.2', 'xbox': 'true'})
        self.assertEqual(systems.told(['android'], '0.0.0'), {'version': '0.0.0', 'packages': '["android"]'})  # GitHub has no phone to start it on
        said = systems.told([*systems.OWN], '3.0.0')
        self.assertEqual({*json.loads(said['packages'])}, {*build.TARGETS} - {'macos', 'ios', *systems.HOMEBREW})
        self.assertEqual(json.loads(said['starts'])[1], {'target': 'linux', 'machine': 'ubuntu-24.04', 'play': True})
        asked = re.findall(r'needs\.systems\.outputs\.(\w+)', (ROOT / '.github/workflows/ci.yml').read_text(encoding='utf-8'))
        self.assertEqual({*asked}, {*said, 'xbox_rules'})  # the Linux reference comes from its own step

    def test_homebrew_has_its_own_jobs(self):
        for system, key in systems.HOMEBREW.items():
            self.assertEqual(systems.told([system], '0.0.0'), {'version': '0.0.0', key: 'true'})
            if system in systems.OWN:
                self.assertIn(system, build.TARGETS)
                self.assertTrue((ROOT / 'platforms' / system / 'release.py').is_file())

    def test_each_optional_build_can_add_its_own_download_on_a_tag(self):
        workflow = (ROOT / '.github/workflows/ci.yml').read_text(encoding='utf-8')
        for system, job in {'mac': 'mac', 'iphone': 'iphone', **systems.HOMEBREW}.items():
            with self.subTest(system=system):
                if system in systems.HOMEBREW:
                    self.assertEqual(systems.of([f'platforms/{system}/release.py']), [system])
                self.assertEqual(workflow.count(f"  add-{system}:\n    needs: {job}\n    if: github.event_name == 'push' && github.ref_type == 'tag'\n"), 1)

    def test_every_file_of_a_package_has_its_systems(self):
        """A new folder in platforms/ whose package nobody makes before the night would go unseen."""
        others = ('platforms/site.py', 'platforms/serve.py', 'platforms/icons.py', 'platforms/sign.svg', 'platforms/recomplauncher.json', 'platforms/licenses/')  # the website, the pictures and the lists
        files = subprocess.run(['git', '-c', 'core.quotepath=off', 'ls-files', 'platforms'], cwd=ROOT, stdout=subprocess.PIPE, text=True, check=True).stdout.splitlines()
        self.assertGreater(len(files), 40)
        self.assertEqual([name for name in files if not systems.of([name]) and not name.startswith(others)], [])
        gone = [own for system in systems.OWN.values() for own in (*system, *systems.SHARED) if not (ROOT / own).exists()]
        self.assertEqual(gone, [])

    def test_a_release_is_on_main_and_in_the_list_of_changes(self):
        with patch.object(systems.subprocess, 'run') as run:
            run.return_value.returncode = 1
            with self.assertRaisesRegex(SystemExit, 'has to be on main'):
                systems.released('v3.0.0-beta.7')
            run.return_value.returncode = 0
            self.assertEqual(systems.released('v3.0.0-beta.7'), '3.0.0-beta.7')
            with self.assertRaisesRegex(SystemExit, 'does not know this version'):
                systems.released('v3.0.0-beta.999')


if __name__ == '__main__':
    unittest.main()
