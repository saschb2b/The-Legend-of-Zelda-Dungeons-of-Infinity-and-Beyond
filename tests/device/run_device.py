import argparse
import hashlib
import io
import json
import re
import shlex
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import uuid
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
INSTALLER = ROOT / 'installer'
sys.path.insert(0, str(INSTALLER))
import install
from install import GAME_DIR, LAUNCHER, LEGACY_GAME_DIR


def remote(host, control, command, data=None):
    options = ['-S', str(control)] if control else []
    return subprocess.run(['ssh', *options, '-o', 'BatchMode=yes', host, command], input=data,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True, timeout=120).stdout


def installation(game, version=None):
    """A tar archive of a complete installation with this game file, as the installer writes it."""
    player = ROOT / '.build/portmaster' / install.PLAYER
    if not player.exists():
        raise SystemExit('Build the handheld player first: python3 -m platforms.portmaster.build')
    output = io.BytesIO()
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory) / 'installation'
        install.unpack(ROOT / '.build/port.zip', folder, Path(directory), version or '', lambda original: game)
        if not version:
            (folder / 'game/patch-version.txt').unlink()
        for source in (player, *(INSTALLER / name for name in ('controller.py', 'updater.py', 'install.py')),
                       ROOT / 'platforms/gmrunner.py'):
            shutil.copy(source, folder)
        (folder / 'savedata').mkdir()
        with tarfile.open(fileobj=output, mode='w') as archive:
            archive.add(folder, '.')
    return output.getvalue()


# Runs on the device. Its copy of the launcher starts the test installation without the updater.
WRITE_LAUNCHER = '''
text=LAUNCHER_TEXT
for old,new in [('python3 "$GAMEDIR/updater.py" serve --game-dir "$GAMEDIR" --parent "$$"','sleep 3600'),('GAMEDIR="/$directory/ports/zeldadoi-beyond"','GAMEDIR='+repr(STAGE))]:
 if text.count(old)!=1: raise RuntimeError('Unrecognised launcher boundary: '+old)
 text=text.replace(old,new)
launcher.write_text(text)
launcher.chmod(0o755)
'''


def summarize(report):
    """Returns the console summary lines and whether every test passed."""
    suites = report.get('suites', [])
    tests = [test for suite in suites for test in suite['tests']]
    failed = [(suite['name'], test) for suite in suites for test in suite['tests'] if not test['passed']]
    width = max((len(suite['name']) for suite in suites), default=0)
    lines = []
    for suite in suites:
        checks = int(sum(test['checks'] for test in suite['tests']))
        broken = sum(not test['passed'] for test in suite['tests'])
        status = 'FAIL' if broken else 'ok  '
        lines.append(f"{status} {suite['name']:<{width}}  {len(suite['tests']):>3} tests {checks:>5} checks")
    lines.append(f"{len(suites)} suites, {len(tests)} tests, {int(sum(test['checks'] for test in tests))} checks; "
                 f"{len(failed)} tests failed")
    for suite, test in failed:
        lines.append(f"FAIL {suite} > {test['name']}")
        lines.extend(f'     - {failure}' for failure in test['failures'])
    return lines, not failed


def junit(report):
    """Renders the report as JUnit XML for CI dashboards and test viewers."""
    from xml.etree import ElementTree as ET
    suites = report.get('suites', [])
    root = ET.Element('testsuites', name='device', tests=str(sum(len(s['tests']) for s in suites)),
                      failures=str(sum(not t['passed'] for s in suites for t in s['tests'])))
    for suite in suites:
        element = ET.SubElement(root, 'testsuite', name=suite['name'], tests=str(len(suite['tests'])),
                                failures=str(sum(not t['passed'] for t in suite['tests'])))
        for test in suite['tests']:
            case = ET.SubElement(element, 'testcase', classname=suite['name'], name=test['name'],
                                 assertions=str(int(test['checks'])))
            if not test['passed']:
                failure = ET.SubElement(case, 'failure', message=test['failures'][0] if test['failures'] else 'failed')
                failure.text = '\n'.join(test['failures'])
    return ET.tostring(root, encoding='unicode')


def main():
    parser = argparse.ArgumentParser(description='Run instrumented game events in a disposable device installation.')
    parser.add_argument('host', help='SSH destination with key or existing control-socket authentication')
    parser.add_argument('--control-path', type=Path)
    parser.add_argument('--game', type=Path, default=ROOT / '.build/runtime-tests.droid')
    parser.add_argument('--ports-dir', default='/storage/roms/ports')
    parser.add_argument('--capture', action='store_true', help='Capture inventory and Status hints after the assertions.')
    parser.add_argument('--capture-arcade', action='store_true', help='Capture the village arcade and pub machines.')
    parser.add_argument('--capture-context', action='store_true', help='Capture contextual gameplay hints with controller and keyboard mappings.')
    parser.add_argument('--capture-updates', action='store_true', help='Capture only the updater screens during regression tests.')
    parser.add_argument('--capture-profiles', action='store_true', help='Capture empty and saved profiles with controller and keyboard prompts.')
    parser.add_argument('--report-dir', type=Path, default=ROOT / '.build/device-results')
    parser.add_argument('--patch-version', help='Bundle this version with the test game, as the installer does, for screenshots.')
    parser.add_argument('--suite', action='append', default=[], help='Run only suites whose name contains this word; repeatable. Navigation suites always run.')
    args = parser.parse_args()
    game_bytes = args.game.read_bytes()
    game_digest = hashlib.sha256(game_bytes).hexdigest()
    request = lambda command, data=None: remote(args.host, args.control_path, command, data)
    token = uuid.uuid4().hex[:12]
    stage = f'/storage/.cache/doi-harness-{token}'
    launcher = f'{args.ports_dir}/DOI Harness {token}.sh'
    source = f'{args.ports_dir}/{GAME_DIR}'
    # A device still on the 4:3 edition keeps the runtime in the legacy folder; tests only read from it.
    if not request(f'test -d {shlex.quote(source)} && echo found || true').strip():
        source = f'{args.ports_dir}/{LEGACY_GAME_DIR}'
    args.report_dir.mkdir(parents=True, exist_ok=True)
    report = None
    created = False
    captures = set()
    try:
        setup = '''import hashlib,json,pathlib,urllib.request
source=pathlib.Path(SOURCE)
running=json.load(urllib.request.urlopen('http://127.0.0.1:1234/runningGame',timeout=5))
if running.get('msg') != 'NO GAME RUNNING': raise RuntimeError('Close the running game before testing.')
print(json.dumps({str(p.relative_to(source)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (source/'savedata').rglob('*') if p.is_file()}))
'''
        staging = '''import pathlib
stage=pathlib.Path(STAGE)
launcher=pathlib.Path(LAUNCHER)
if FILTER: (stage/'savedata'/'nova-test-filter.txt').write_text('\\n'.join(FILTER)+'\\n')
for enabled,name in [(CAPTURE_ARCADE,'nova-arcade-capture-enabled.txt'),(CAPTURE_CONTEXT,'nova-context-capture-enabled.txt'),(CAPTURE,'nova-capture-enabled.txt'),(CAPTURE_UPDATES,'nova-update-capture-enabled.txt'),(CAPTURE_PROFILES,'nova-profile-capture-enabled.txt')]:
 if enabled: (stage/'savedata'/name).touch()
''' + WRITE_LAUNCHER
        constants = f'FILTER={args.suite!r}\nCAPTURE_ARCADE={args.capture_arcade!r}\nCAPTURE_CONTEXT={args.capture_context!r}\nCAPTURE={args.capture!r}\nCAPTURE_UPDATES={args.capture_updates!r}\nCAPTURE_PROFILES={args.capture_profiles!r}\nSOURCE={source!r}\nSTAGE={stage!r}\nLAUNCHER={launcher!r}\nLAUNCHER_TEXT={(INSTALLER / LAUNCHER).read_text()!r}\n'
        before = json.loads(request('python3 -', (constants + setup).encode()))
        created = True
        request(f'mkdir -p {shlex.quote(stage)} && tar -xf - -C {shlex.quote(stage)}', installation(game_bytes, args.patch_version))
        request('python3 -', (constants + staging).encode())
        launch_code = f'''import urllib.request,time
urllib.request.urlopen('http://127.0.0.1:1234/reloadgames',timeout=5).read()
time.sleep(2)
r=urllib.request.Request('http://127.0.0.1:1234/launch',data={launcher.encode()!r},headers={{'Content-Type':'text/plain'}})
print(urllib.request.urlopen(r,timeout=10).read().decode())
'''
        print(request('python3 -', launch_code.encode()).decode().strip(), flush=True)
        deadline = time.monotonic() + 180
        while time.monotonic() < deadline:
            data = request(f'cat {shlex.quote(stage + "/savedata/nova-test-report.json")} 2>/dev/null || true')
            if data:
                try:
                    report = json.loads(data)
                    report['game_sha256'] = game_digest
                    (args.report_dir / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
                except json.JSONDecodeError:
                    continue
                if report.get('complete'):
                    break
                capture = report.get('capture', '')
                if (args.capture or args.capture_updates or args.capture_profiles or args.capture_context or args.capture_arcade) and capture and capture not in captures:
                    if not re.fullmatch(r'(inventory|status|updates|profiles|map|context|arcade|options|pause)-[a-z]+', capture):
                        raise RuntimeError('Invalid screenshot name in test report.')
                    path = stage + '/' + capture + '.png'
                    request('source /etc/profile; grim ' + shlex.quote(path))
                    (args.report_dir / (capture + '.png')).write_bytes(request('cat ' + shlex.quote(path)))
                    if capture.startswith(('profiles-', 'updates-', 'arcade-', 'options-', 'pause-')):
                        for sample in range(2):
                            request('source /etc/profile; grim ' + shlex.quote(path))
                            (args.report_dir / f'{capture}-sample{sample + 2}.png').write_bytes(request('cat ' + shlex.quote(path)))
                    captures.add(capture)
                    request('touch ' + shlex.quote(stage + '/savedata/nova-capture-done.txt'))
                    # Large screenshots over a slow link can outlast the fixed limit; each capture shows progress.
                    deadline = max(deadline, time.monotonic() + 60)
            error = request(f'grep -A5 "^\\[gml\\] error" {shlex.quote(stage + "/log.txt")} 2>/dev/null || true')
            if error:
                raise RuntimeError('Game runner failed: ' + error.decode(errors='replace'))
            time.sleep(2)
        if not report or not report.get('complete'):
            raise RuntimeError('No complete runtime report within 180 seconds.')
        if args.capture_context:
            frames = request('python3 -', f'''import io,pathlib,sys,zipfile
output=io.BytesIO()
with zipfile.ZipFile(output,'w') as archive:
 for path in sorted(pathlib.Path({stage + '/savedata'!r}).glob('nova-context-motion-*.png')):
  archive.write(path,path.name)
sys.stdout.buffer.write(output.getvalue())
'''.encode())
            with ZipFile(io.BytesIO(frames)) as archive:
                expected = [f'nova-context-motion-{frame:03}.png' for frame in range(96)]
                if sorted(archive.namelist()) != expected:
                    raise RuntimeError('Context animation capture is incomplete.')
                for name in expected:
                    (args.report_dir / name).write_bytes(archive.read(name))
        (args.report_dir / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
        (args.report_dir / 'junit.xml').write_text(junit(report) + '\n')
        lines, passed = summarize(report)
        print('\n'.join(lines), flush=True)
        if not passed:
            raise RuntimeError('Runtime regression suite failed.')
    finally:
        if created:
            cleanup = '''import hashlib,json,os,pathlib,shutil,signal,time,urllib.request
source=pathlib.Path(SOURCE)
stage=pathlib.Path(STAGE)
for p in pathlib.Path('/proc').iterdir():
 if not p.name.isdigit(): continue
 try:
  if (p/'cwd').resolve()==stage and b'beyond.aarch64' in (p/'cmdline').read_bytes(): os.kill(int(p.name),signal.SIGTERM)
 except (OSError,ProcessLookupError): pass
time.sleep(2)
saves={str(p.relative_to(source)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (source/'savedata').rglob('*') if p.is_file()}
print(json.dumps({'saves':saves,'log':(stage/'log.txt').read_text(errors='replace') if (stage/'log.txt').exists() else ''}))
pathlib.Path(LAUNCHER).unlink(missing_ok=True)
if stage.exists(): shutil.rmtree(stage)
urllib.request.urlopen('http://127.0.0.1:1234/reloadgames',timeout=5).read()
'''
            result = json.loads(request('python3 -', (constants + cleanup).encode()))
            (args.report_dir / 'game.log').write_text(result['log'])
            if result['saves'] != before:
                raise RuntimeError('Production saves changed during testing.')
            print('Disposable installation removed; production saves unchanged.', flush=True)


if __name__ == '__main__':
    main()
