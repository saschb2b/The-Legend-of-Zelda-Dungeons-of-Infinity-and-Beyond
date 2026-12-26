"""The walk through the forest with the colours of the ground's kinds, on an iPhone of the Simulator.

  python trial/holes.py APP OUT
"""
import sys
from pathlib import Path

sys.path.insert(0, 'tests/platforms')
import simulator as s  # noqa: E402

app, out = Path(sys.argv[1]), Path(sys.argv[2]).resolve()
name, (number, system) = next(iter(s.devices([]).items()))
phone = s.Phone(name, number, out)
phone.begin(app)
phone.open(*s.FAST)
phone.wait('the original', (phone.folder / 'zeldadoi.port').exists, 600, 'first')
s.simctl('terminate', phone.number, s.PACKAGE)
for name, quality, words in (('kinds', 1, ['--kinds']), ('medium', 2, [])):
    (phone.folder / 'savedata/options.ini').write_text(s.LOW.replace('Quality="1"', f'Quality="{quality}"'))
    shots = phone.out / name
    shots.mkdir()
    phone.open(*s.WALK, '--shots', '799,849,899,949,999', '--shots-to', shots, *words, way=s.ACROSS)
    phone.wait(name, lambda: not phone.runs(), 420, name)
    (phone.out / f'log-{name}.txt').write_text(phone.log())
