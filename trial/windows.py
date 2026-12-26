"""An iPad whose apps are in windows: the app as it is, and one that lets the system change its size.

  python trial/windows.py APP OUT
"""
import mmap
import plistlib
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, 'tests/platforms')
import simulator as s  # noqa: E402

app, out = Path(sys.argv[1]), Path(sys.argv[2]).resolve()
name = next(name for name in s.devices(None) if name.startswith('iPad'))
number, system = s.devices([name])[name]
pad = s.Phone(name, number, out)


def desk(*lines):
    done = subprocess.run(['osascript', *(word for line in lines for word in ('-e', line))], text=True, capture_output=True, timeout=180)
    return (done.stdout + done.stderr).strip()


def there():
    """What the iPad shows, as the Mac's helpers for blind people see it: role, words, place and size on the Mac's desktop."""
    return desk('set all to ""', 'tell application "System Events" to tell process "Simulator"', 'repeat with one in (entire contents of window 1)', 'try',
                'set {x, y} to position of one', 'set {w, h} to size of one',
                'set all to all & (role of one) & "|" & (description of one) & "|" & (name of one) & "|" & x & "," & y & "," & w & "," & h & linefeed',
                'end try', 'end repeat', 'end tell', 'return all')


def look(what):
    time.sleep(6)
    pad.picture(what)
    subprocess.run(['screencapture', '-x', out / f'{what}-desktop.png'])
    seen = there()
    (out / f'{what}.txt').write_text(seen)
    return seen


def tap(words, seen):
    for line in seen.splitlines():
        parts = line.split('|')
        if len(parts) == 4 and words.lower() in (parts[1] + parts[2]).lower():
            x, y, w, h = map(int, parts[3].replace(' ', '').split(','))
            print('tap', line, subprocess.run(['cliclick', f'c:{x + w // 2},{y + h // 2}'], text=True, capture_output=True), flush=True)
            return True
    print('not there:', words, flush=True)
    return False


def start(*words):
    s.simctl('launch', number, s.PACKAGE, '--mute', *s.FAST, *words, env={**s.os.environ, 'SIMCTL_CHILD_DO_NOT_TRACK': '1', 'SIMCTL_CHILD_SDL_JOYSTICK_MFI': '0'})


pad.begin(app)
pad.open(*s.FAST)
pad.wait('the original', (pad.folder / 'zeldadoi.port').exists, 600, 'first')
pad.wait('the title', lambda: 'The start: ' in pad.log(), 300, 'title')
s.simctl('terminate', number, s.PACKAGE)
print(s.simctl('spawn', number, 'defaults', 'export', 'com.apple.springboard', '-', check=False), flush=True)
root = next(Path(one['runtimeRoot']) for one in s.json.loads(s.simctl('list', 'runtimes', '--json'))['runtimes'] if one['identifier'].endswith(system))
names = set()
for file in root.glob('System/Library/Caches/com.apple.dyld/dyld_sim_shared_cache_arm64*'):
    with open(file, 'rb') as data, mmap.mmap(data.fileno(), 0, access=mmap.ACCESS_READ) as bytes_:
        names |= set(re.findall(rb'\bSB[A-Za-z]{0,40}(?:Windowing|Chamois|MultitaskingMode)[A-Za-z]{0,40}', bytes_))
print(sorted(one.decode() for one in names), flush=True)

subprocess.run(['open', '-a', 'Simulator', '--args', '-CurrentDeviceUDID', number])
time.sleep(20)
desk('tell application "Simulator" to activate')
s.simctl('launch', number, 'com.apple.Preferences')
seen = look('settings')
if tap('Multitasking', seen):
    seen = look('settings-multitasking')
    if tap('Windowed', seen):
        look('settings-windowed')
        print(s.simctl('spawn', number, 'defaults', 'export', 'com.apple.springboard', '-', check=False), flush=True)

free = out.parent / 'free' / app.name  # may get any size
shutil.copytree(app, free, symlinks=True)
about = plistlib.loads((free / 'Info.plist').read_bytes())
del about['UIRequiresFullScreen']
(free / 'Info.plist').write_bytes(plistlib.dumps(about))
subprocess.run(['codesign', '--force', '--sign', '-', free], check=True)
for kind, one in (('whole', app), ('free', free)):
    s.simctl('install', number, one)
    start()
    time.sleep(50)
    seen = look(f'{kind}-1')
    frame = next((line.split('|')[3] for line in seen.splitlines() if 'iOSContentGroup' in line), None)
    print('the display:', frame, flush=True)
    if frame:
        x, y, w, h = map(int, frame.replace(' ', '').split(','))
        subprocess.run(['cliclick', '-e', '200', f'dd:{x + w - 4},{y + h - 4}', f'dm:{x + w * 2 // 3},{y + h * 2 // 3}', f'dm:{x + w // 2},{y + h // 2}',
                        f'du:{x + w // 2},{y + h // 2}'])
        time.sleep(20)
        look(f'{kind}-2')
    (out / f'log-{kind}.txt').write_text(pad.log())
    s.simctl('terminate', number, s.PACKAGE, check=False)
print(pad.log(), flush=True)
