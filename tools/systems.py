#!/usr/bin/env python3
"""Which systems get their package in this run of GitHub's checks (.github/workflows/ci.yml, job `systems`).

GitHub gives us twenty machines at once, and the packages of all systems take more than an hour of them. A request builds each package whose own files it changes
and the Linux package for files shared by several systems. All of them are made for a release (the request from its branch release/... and its tag), every night
if `main` has moved since the last one, and whenever somebody starts the checks by hand: gh workflow run ci.yml --ref BRANCH

It tells the jobs after it `version`, `packages`, `starts`, `apple` and `xbox`, and leaves out what there is nothing to do for.
"""
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# Separate builds that can finish after the release. GitHub job IDs may not begin with a digit.
HOMEBREW = {'wiiu': 'wiiu', '3ds': 'n3ds', 'vita': 'vita'}
SHARED = ('platforms/build.py', 'platforms/__init__.py', 'platforms/docker/sdl2.sh', '.github/actions/', 'tests/platforms/start.py')
# The files that call for each package. `docker/SYSTEM.*` and `licenses/SYSTEM/` belong to it, too.
OWN = {
    '3ds': ('platforms/3ds/', 'tests/platforms/3ds.cpp', 'tests/platforms/3ds_surfaces.cpp', 'tests/platforms/test_3ds.py'),
    'android': ('platforms/apk/', 'engine/android/'),
    'handheld': ('platforms/handheld/',),
    'linux': ('platforms/linux/', 'platforms/recomplauncher.json', *SHARED),
    'switch': ('platforms/switch/',),
    'vita': ('platforms/vita/', 'engine/system/vita.cpp', 'engine/system/vita.h', 'tests/platforms/vita_paths.cpp'),
    'web': ('platforms/browser/', 'engine/sound/browser/', 'engine/sound/page.cpp', 'tests/platforms/browser_sound.mjs',
            'tests/platforms/speaker.mjs', 'tests/platforms/browser.mjs', 'tests/platforms/chrome.mjs', 'tests/platforms/original.sh'),
    'wiiu': ('platforms/wiiu/', 'tests/platforms/test_wiiu.py'),
    'windows': ('platforms/windows/', 'platforms/recomplauncher.json'),
    'xbox': ('engine/compiler/source.py', 'engine/system/download_xbox.cpp', 'engine/system/portmaster.h', 'tools/xbox.py', 'tools/xbox.ps1', 'docs/XBOX.txt'),
    'apple': ('platforms/macos/', 'platforms/recomplauncher.json', 'platforms/ios/', 'tests/platforms/simulator.py', 'engine/view/driver_trial.h'),
}
# Where a package is started. With `play` it also loads the original, plays into the first field and brings itself up to date.
MACHINES = {
    'handheld': {'machine': 'ubuntu-24.04-arm', 'play': True},
    'linux': {'machine': 'ubuntu-24.04', 'play': True},
    'web': {'machine': 'ubuntu-24.04'},
    'windows': {'machine': 'windows-2025'},
}


def of(names):
    """The systems whose package is made in another way when these files change."""
    return [system for system, own in OWN.items()
            if any(name.startswith((*own, f'platforms/docker/{system}.', f'platforms/licenses/{system}/')) or system == 'apple' and name.endswith('.mm') for name in names)]


def wanted(event, head, changed, moved):
    """The systems that this run is for. `head` is the branch of a request, `changed()` its files, `moved()` whether `main` is another than last night."""
    if event == 'pull_request' and not head.startswith('release/'):
        return of(changed())
    return [*OWN] if event != 'schedule' or moved() else []


def told(systems, version):
    """What the jobs after this one read."""
    packages = [system for system in systems if system not in ('apple', 'xbox', *HOMEBREW)]
    said = {'version': version, 'packages': json.dumps(packages), 'starts': json.dumps([{'target': system, **MACHINES[system]} for system in packages if system in MACHINES]),
            'apple': 'true' if 'apple' in systems else '', 'xbox': 'true' if 'xbox' in systems else ''}
    said.update({key: 'true' for system, key in HOMEBREW.items() if system in systems})
    return {name: value for name, value in said.items() if systems and value not in ('', '[]')}


def ask(*command):
    return subprocess.run([*map(str, command)], cwd=ROOT, stdout=subprocess.PIPE, text=True, check=True).stdout.splitlines()


def released(tag):
    """The version of a new tag, such as v3.0.0 or v3.0.0-beta.1."""
    number = tag.removeprefix('v')
    if subprocess.run(['git', 'merge-base', '--is-ancestor', 'HEAD', 'origin/main'], cwd=ROOT).returncode:
        sys.exit('::error::A release has to be on main')
    if not any(head in (ROOT / 'CHANGELOG.md').read_text(encoding='utf-8') for head in (f'## {number} (', f'## [{number}](')):
        sys.exit('::error::CHANGELOG.md does not know this version')
    return number


def main():
    about = os.environ
    version = released(about['GITHUB_REF_NAME']) if about['GITHUB_REF_TYPE'] == 'tag' else '0.0.0'
    last = lambda: ask('gh', 'run', 'list', '--workflow', 'ci.yml', '--event', 'schedule', '--status', 'success', '--limit', 1, '--json', 'headSha', '--jq', '.[].headSha')
    systems = wanted(about['GITHUB_EVENT_NAME'], about.get('GITHUB_HEAD_REF', ''), lambda: ask('git', 'diff', '--name-only', 'HEAD^'), lambda: last() != [about['GITHUB_SHA']])
    lines = [f'{name}={value}' for name, value in told(systems, version).items()]
    print('\n'.join(lines) or 'No package is needed here.')
    with open(about['GITHUB_OUTPUT'], 'a', encoding='utf-8') as out:
        out.writelines(line + '\n' for line in lines)


if __name__ == '__main__':
    main()
