"""An iPad of the Simulator that somebody turns, twice to the left and back again.

  python trial/pad.py APP OUT
"""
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
pad.begin(app)
pad.open(*s.FAST)
pad.wait('the original', (pad.folder / 'zeldadoi.port').exists, 600, 'first')
pad.wait('the title', lambda: 'The start: ' in pad.log(), 300, 'title')
s.simctl('terminate', pad.number, s.PACKAGE)
subprocess.run(['open', '-a', 'Simulator', '--args', '-CurrentDeviceUDID', number])
time.sleep(20)
# without SDL_IOS_ORIENTATIONS, as a player has it
s.simctl('launch', number, s.PACKAGE, '--mute', *s.FAST, env={**s.os.environ, 'SIMCTL_CHILD_DO_NOT_TRACK': '1', 'SIMCTL_CHILD_SDL_JOYSTICK_MFI': '0'})
time.sleep(60)
pad.picture('turn-0')
for n, way in enumerate(('Left', 'Left', 'Right', 'Right'), 1):
    item = f'click menu item "Rotate {way}" of menu 1 of menu bar item "Device" of menu bar 1'
    subprocess.run(['osascript', '-e', 'tell application "Simulator" to activate', '-e', 'delay 2',
                    '-e', f'tell application "System Events" to tell process "Simulator" to {item}'])
    time.sleep(40)
    pad.picture(f'turn-{n}')
    subprocess.run(['screencapture', '-x', out / f'turn-{n}-desktop.png'])
print(pad.log(), flush=True)
