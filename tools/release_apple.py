"""Add the successful optional packages of a tag to its published release, in either order."""
import json
import plistlib
import re
import runpy
import sys
import tempfile
from pathlib import Path
from zipfile import ZipFile

import release
import systems
import trials
import workflows
from shared import Problem, ROOT, digest

sys.path.insert(0, str(ROOT / 'platforms'))
import build  # noqa: E402

PACKAGES = {'mac': ('macos', release.MAC, release.MAC_NOTE), 'iphone': ('ios', {release.IPA}, release.IOS_NOTE)}
CORE = release.REQUIRED - release.MAC - {release.IPA}

# Only validators in the trusted checkout of main. No code or path comes from a download or a tag.
CHECKS = {}
COMPANIONS = {}
for system in systems.HOMEBREW:
    validator = ROOT / 'platforms' / system / 'release.py'
    if validator.is_file():
        port = runpy.run_path(str(validator))
        PACKAGES[system] = (system, {port['ASSET']}, '')
        CHECKS[system] = port['check']
        if system == '3ds':
            COMPANIONS[system] = (port['CIA'], port['check_cia'])


def check_ipa(path, version):
    app = f'Payload/{build.TITLE}.app'
    with ZipFile(path) as archive:
        info = plistlib.loads(archive.read(f'{app}/Info.plist'))
        if (info['CFBundleIdentifier'] != build.PACKAGE or info['CFBundleShortVersionString'] != version
                or info['CFBundleVersion'] != str(build.one_number(version)) or info['CFBundleSupportedPlatforms'] != ['iPhoneOS']
                or not archive.getinfo(f'{app}/{build.TITLE}').file_size or archive.testzip()):
            raise Problem('The iPhone package is damaged or names another app or version.')


def package(run, job, folder, version, rules):
    artifact, names, _ = PACKAGES[job]
    where = workflows.fetched(folder / artifact, 'run', 'download', run, '--name', artifact)
    # Older tags have only the launcher ZIP. Never accept a standalone CIA without its matching ZIP.
    companion = COMPANIONS.get(job)
    extra = {companion[0]} if companion and (where / companion[0]).exists() else set()
    if {p.name for p in where.iterdir()} != names | extra | {'rules.txt'} or any(not p.is_file() or not p.stat().st_size for p in where.iterdir()):
        raise Problem(f'Incomplete or unexpected files in {artifact}.')
    if (where / 'rules.txt').read_bytes() != rules:
        raise Problem(f'{artifact} cannot play together with the other packages.')
    if job == 'mac':
        trials.check_mac_zip(where / trials.MAC_ZIP, version)
    elif job == 'iphone':
        check_ipa(where / release.IPA, version)
    else:
        primary = where / next(iter(names))
        CHECKS[job](primary, version)
        if extra:
            companion[1](where / companion[0], primary, version)
    return [where / name for name in sorted(names | extra)]


def assets(tag):
    data = json.loads(workflows.github('release', 'view', tag, '--json', 'assets,isDraft,body,tagName'))
    files = {f['name']: f['digest'] for f in data['assets'] if f['state'] == 'uploaded'}
    allowed = CORE.union({release.SUMS}, *(names for _, names, _ in PACKAGES.values()))
    allowed.update(name for name, _ in COMPANIONS.values())
    if data['tagName'] != tag or data['isDraft'] or not CORE <= files.keys() or files.keys() - allowed:
        raise Problem('Expected the published game files for this tag.')
    if not all(re.fullmatch('sha256:[0-9a-f]{64}', value or '') for value in files.values()):
        raise Problem('A published file has no checksum.')
    return files, data['body']


def update(tag, folder, packages):
    """Only the checksum list may be replaced. Resume after an interrupted upload."""
    files, body = assets(tag)
    expected = {p.name: 'sha256:' + digest(p) for p in packages}
    if any(name in files and files[name] != value for name, value in expected.items()):
        raise Problem('A download differs from the tag build.')
    missing = [p for p in packages if p.name not in files]
    if missing:
        workflows.github('release', 'upload', tag, *missing)
        files, body = assets(tag)
    if any(files.get(name) != value for name, value in expected.items()):
        raise Problem('An uploaded file is missing or damaged.')
    sums = folder / release.SUMS
    sums.write_text(''.join(f'{files[name][7:]}  {name}\n' for name in sorted(files.keys() - {release.SUMS})))
    checksum = 'sha256:' + digest(sums)
    if files.get(release.SUMS) != checksum:
        workflows.github('release', 'upload', tag, sums, '--clobber')
        if assets(tag)[0].get(release.SUMS) != checksum:
            raise Problem('The checksum list did not arrive intact.')
    words = body
    for _, names, note in PACKAGES.values():
        if note and names <= files.keys():
            words = re.sub(r'(?m)^' + re.escape(note) + r'\r?\n(?:\r?\n)?', '', words, count=1)
    if words != body:
        path = folder / 'notes.md'
        path.write_text(words, encoding='utf-8')
        workflows.github('release', 'edit', tag, '--notes-file', path)
    return bool(missing or words != body)


def add(tag, folder):
    if not re.fullmatch(r'v[0-9]+\.[0-9]+\.[0-9]+(?:-(?:beta|rc)\.[0-9]+)?', tag):
        raise Problem('Expected a version tag.')
    gh = workflows.github
    if tag not in gh('release', 'list', '--exclude-drafts', '--limit', 100, '--json', 'tagName', '--jq', '.[].tagName').splitlines():
        print('Waiting for publication. The release event checks again.')
        return
    sha = gh('api', f'repos/{{owner}}/{{repo}}/commits/{tag}', '--jq', '.sha')
    run = workflows.run_of('ci.yml', '--branch', tag, '--event', 'push', '--commit', sha, tries=1)
    if not run:
        raise Problem('No Checks run for this tag and commit.')
    number = run['databaseId']
    jobs = json.loads(gh('run', 'view', number, '--json', 'jobs'))['jobs']
    good = {job['name'] for job in jobs if job['conclusion'] == 'success'}
    if 'CI gate' not in good:
        raise Problem('The release checks have not passed.')
    files, _ = assets(tag)
    wanted = [job for job, (_, names, _) in PACKAGES.items() if job in good and
              (not names <= files.keys() or job in COMPANIONS and COMPANIONS[job][0] not in files)]
    if wanted:
        linux = workflows.fetched(folder / 'linux', 'run', 'download', number, '--name', 'linux')
        rules = (linux / 'rules.txt').read_bytes()
        if not re.fullmatch(rb'[0-9a-f]{8}\s*', rules) or files[build.NAME + '-Linux.AppImage'] != 'sha256:' + digest(linux / (build.NAME + '-Linux.AppImage')):
            raise Problem('The published game differs from this tag run.')
    changed, errors = False, []
    for job in wanted:
        try:
            packages = package(number, job, folder, tag[1:], rules)
        except Exception as error:
            errors.append(f'{job}: {error}')
            continue
        if update(tag, folder, packages):
            changed = True
    if not wanted and files.keys() - CORE - {release.SUMS}:
        changed = update(tag, folder, [])
    if changed:
        gh('workflow', 'run', 'pages.yml', '--ref', 'main')
    if errors:
        raise Problem('\n'.join(errors))


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as work:
        add(sys.argv[1], Path(work))
