"""Desktop OBS files in disposable profiles. Run with tools/beyond.py run python3 -B engine/tests/stream_overlay.py."""
from base64 import b64decode
import json
import os
from pathlib import Path
import tempfile

from custom_files import ROOT, fill_memory, start

FIELDS = 'floor location path challenges attempt deepest bosses best'.split()


def play(home, commands, steps=225):
    log = start(home, ROOT / 'build', Path(os.environ['BEYOND_ORIGINAL']), commands, steps)
    assert 'error:' not in log, log[-1000:]


def snapshot(folder):
    values = [(folder / (name + '.txt')).read_text() for name in FIELDS]
    data = (folder / 'run.js').read_text()
    assert data.startswith('show(') and data.endswith(');')
    assert [b64decode(word).decode() for word in json.loads(data[5:-2])] == values
    return dict(zip(FIELDS, values))


def check(home):
    folder = home / 'Custom/OBS'
    castle = '2 play 0\n16 floor 1'
    play(home, castle)
    assert not folder.exists()
    print('Off by default. No OBS directory.')
    settings = home / 'savedata/options.ini'
    settings.write_text('[Preferences]\nStreamOverlay="1"\n')
    play(home, castle)
    assert (folder / 'overlay.html').is_file(), 'No local OBS page'
    first = snapshot(folder)
    assert first['location'] == 'Hyrule Castle' and first['floor'] == 'Floor 1', first
    assert first['attempt'] == 'Attempt 1' and first['deepest'] == 'Deepest floor 1', first
    assert first['path'] == "Hero's Path" and not first['challenges'] and not first['best'], first
    print('First adventure. Floor, place, path and session counts agree in both sources.')

    play(home, '2 play 0\n16 floor 4\n211 quit\n340 play 0\n365 floor 1', 570)
    again = snapshot(folder)
    assert again['attempt'] == 'Attempt 2' and again['deepest'] == 'Deepest floor 4' and again['floor'] == 'Floor 1', again
    print('A new adventure counts again and keeps the deepest floor.')
    play(home, castle + '\n211 quit', 300)
    assert not any(snapshot(folder).values())
    print('The title clears all eight sources.')

    play(home, castle + '\n190 call NovaOption_Set stream 0')
    assert not any(snapshot(folder).values())
    play(home, castle)
    assert not any(snapshot(folder).values())
    print('Switching off clears the sources and stays off on the next launch.')
    play(home, '''2 play 0
12 set global Users.0.Name PRIVATENAME
12 set global Challenges.0 1
12 set global Challenges.1 1
16 floor 9
180 set oHUD BossesDefeated 2
180 set global Users.0.Stats.6 2812010000
182 call NovaOption_Set stream 1''')
    live = snapshot(folder)
    assert live == dict(floor='Floor 9', location='Water Temple', path='Custom', challenges='No map\nNo food',
                        attempt='Attempt 1', deepest='Deepest floor 9', bosses='Bosses 2', best='Best time 46:52.01'), live
    assert not any(b'PRIVATENAME' in file.read_bytes() for file in folder.iterdir())
    print('Switching on mid-run shows the challenges, bosses and record without the name.')
    play(home, castle + '\n175 set global Users.0.Stats.6 2812010000\n180 set global NovaExplorer 1')
    explore = snapshot(folder)
    assert explore['path'] == "Explorer's Path" and not explore['best'], explore
    print('Explorer skips the one-life record.')


if __name__ == '__main__':
    fill_memory()
    with tempfile.TemporaryDirectory(dir=ROOT / 'build') as name:
        check(Path(name))
