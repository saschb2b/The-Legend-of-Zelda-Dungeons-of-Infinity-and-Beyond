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


if __name__ == '__main__':
    fill_memory()
    with tempfile.TemporaryDirectory(dir=ROOT / 'build') as name:
        check(Path(name))
