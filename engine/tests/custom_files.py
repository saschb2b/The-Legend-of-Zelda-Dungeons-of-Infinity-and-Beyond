"""Player files in a disposable copy. Run through tools/beyond.py run python3 engine/tests/custom_files.py."""
import argparse
from base64 import b64encode
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import wave

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'engine/tools'))
from scene import fill_memory  # noqa: E402

SHEET = ROOT / 'game/pictures/sLinkCharacter_Link_Xmas.png'
PALETTE = ROOT / 'game/pictures/sPalette_Link_Xmas.png'


def start(home, build, data, commands, steps=205):
    saves = home / 'savedata'
    saves.mkdir(exist_ok=True)
    (saves / 'nova-stage.txt').write_text(commands + '\n')
    program = [build / 'beyond', '--additions', build / 'stage/beyond.pack', '--saves', saves, '--hidden', '--fast', '--strict',
               '--seed', '6', '--screen', '640x480', '--steps', str(steps), data]
    ran = subprocess.run(program, env=dict(os.environ, DO_NOT_TRACK='1'), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         text=True, errors='replace', timeout=90)
    if ran.returncode:
        raise RuntimeError(ran.stdout[-2000:])
    return ran.stdout


def third(log, name):
    return re.search(r'global LinkCharacter' + name + r' \[ (.+?) \]', log)[1].split(',')[2]


def fixtures(home):
    """The game's own winter outfit, one for the third slot and one for the end of the carousel. A short test pulse."""
    for name in ('Monkey', ''):
        folder = home / 'Custom/Characters' / name
        (folder / 'Pal').mkdir(exist_ok=True, parents=True)
        shutil.copyfile(SHEET, folder / 'Juniper.png')
        shutil.copyfile(PALETTE, folder / 'Pal/Juniper.png')
    place = home / 'Custom/Music/Castle'
    place.mkdir(exist_ok=True, parents=True)
    with wave.open(str(place / 'A.wav'), 'wb') as sound:
        sound.setparams((1, 2, 48000, 0, 'NONE', 'not compressed'))
        sound.writeframes((bytes((0, 5, 0, 251)) + bytes(3196)) * 30)


def characters(home, build, data):
    def play():
        log = start(home, build, data, '2 play 2\n3 get global LinkCharacterSpr\n4 get global LinkCharacterPal\n16 floor 1\n196 state')
        assert '[state] 196 playing' in log, log[-500:]
        return third(log, 'Spr'), third(log, 'Pal')

    original = play()
    old = home / 'data/Characters/3'
    (old / 'Pal').mkdir(parents=True)
    shutil.copyfile(SHEET, old / 'hero.png')
    shutil.copyfile(PALETTE, old / 'Pal/colours.png')
    look = play()
    assert all(v.startswith('ref sprite ') and v != original[i] for i, v in enumerate(look)), (original, look)
    print('The original third character folder supplies both pictures.')
    (old / 'hero.png').write_bytes(b'broken')
    assert play() == original
    print('A damaged sheet keeps the original character and palette.')


def read(log, step, field):
    start_of_line = f'[stage] {step} {field} '
    result = next((line[len(start_of_line):] for line in log.splitlines() if line.startswith(start_of_line)), None)
    assert result is not None, (step, field, log[-500:])
    return result


def music(home, build, data):
    fixtures(home)
    folder = home / 'Custom/Music'
    first = folder / 'Castle/A.wav'
    shutil.copyfile(first, folder / 'Castle/B.WAV')
    (folder / 'Basement').mkdir()
    shutil.copyfile(first, folder / 'Basement/C.wav')
    # One built-in cue serves these three places. The first has a pair, the second has its own, the third has none.
    log = start(home, build, data, """2 play 2
16 floor 1
175 get oMusic NovaPlace
176 get oMusic NovaSong
177 get global NovaCustom
182 floor 2
315 get oMusic NovaPlace
316 get oMusic NovaSong
322 floor 3
456 get oMusic NovaPlace
457 get oMusic NovaSong
462 floor 1
600 get global NovaCustom
601 get oMusic NovaSong
602 state""", 610)
    assert all((folder / place).is_dir() for place in ('Forest', 'Village', 'Pub', 'Everywhere', 'Boss'))
    assert [read(log, n, 'oMusic NovaPlace') for n in (175, 315, 456)] == ['Castle', 'Basement', '']
    assert [read(log, n, 'oMusic NovaSong') for n in (176, 316, 457, 601)] == ['1', '1', '0', '1']
    assert 'next_song : { Castle : 1' in read(log, 177, 'global NovaCustom')
    assert 'next_song : { Castle : 0' in read(log, 600, 'global NovaCustom')
    assert '[state] 602 playing' in log
    print('Three places with one built-in cue. Two different playlists, the original and the next song on return.')

    shutil.copyfile(first, folder / 'Everywhere/E.wav')
    (folder / 'Prison/broken.wav').write_bytes(b'broken')
    # Use the same cues as the fade tests in NovaSongsTry. Neither a boss nor a short cue may take the fallback.
    log = start(home, build, data, """2 play 0
16 floor 3
165 get oMusic NovaSong
166 get global NovaCustom
170 call NovaSongs_Begin 19
179 get oMusic NovaSong
185 call NovaSongs_Begin 20
194 get oMusic NovaSong
200 call NovaSongs_Begin 21
209 get oMusic NovaSong
215 call NovaSongs_Begin 16
224 get oMusic NovaSong""", 230)
    assert read(log, 165, 'oMusic NovaSong') == '1'
    assert 'next_song : { Everywhere : 0' in read(log, 166, 'global NovaCustom')
    assert all(read(log, step, 'oMusic NovaSong') == '0' for step in (179, 194, 209, 224))
    print('A broken track falls back to Everywhere. Bosses, the last hallway and a short cue keep their music.')


def reload_and_share(home, build, data):
    fixtures(home)
    (home / 'Custom/Characters/Bad.png').write_bytes(b'broken')
    (home / 'Custom/Music/Castle/Bad.ogg').write_bytes(b'broken')
    (home / 'savedata').mkdir(exist_ok=True)
    (home / 'savedata/options.ini').write_text('[Display]\nHD2D="0"\n')
    log = start(home, build, data, """2 menu
87 call NovaCustom_Reload 1
88 get global NovaCustom
89 get global LinkCharacterSpr
90 call NovaCustom_Reload 1
91 get global NovaCustom
92 get global LinkCharacterSpr""", 140)
    for step in (88, 91):
        result = read(log, step, 'global NovaCustom')
        assert 'pictures : 2, skipped : 2, songs : 1' in result, result
        assert 'filename : "Juniper.png"' in result
        assert 'Bad.' not in result
    print('Two consecutive reloads find both pictures and one song and skip both damaged files.')

    log = start(home, build, data, """2 play 2
16 floor 1
166 get global LinkCharacterSpr
167 call NovaCustom_Invite
168 get global LinkCharacterSpr
169 get global NovaCustom
180 state""")
    before, after = [read(log, step, 'global LinkCharacterSpr').split(',') for step in (166, 168)]
    assert len(before) == len(after) + 1 and before[2] != after[2]
    packed = read(log, 169, 'global NovaCustom')
    assert 'Juniper' not in packed and 'sheets : [  ]' in packed
    assert '[state] 180 playing' in log
    print('The third hero and the extra slot return to the original lineup before sharing a game.')

    (home / 'savedata/options.ini').write_text('[Custom]\nMusic="0"\nCharacters="0"\n')
    log = start(home, build, data, '2 play 2\n16 floor 1\n166 get global LinkCharacterSpr\n167 get oMusic NovaSong')
    assert read(log, 166, 'global LinkCharacterSpr').split(',') == after
    assert read(log, 167, 'oMusic NovaSong') == '0'
    print('The local switches leave the original pictures and music in place.')


def online_choice(home, build, data):
    fixtures(home)
    looks = home / 'Custom/Characters'
    settings = home / 'savedata/options.ini'

    def scan():
        log = start(home, build, data, """2 play 0
16 floor 1
166 get global NovaCustom
167 call NovaCustom_Invite
168 get global NovaCustom""", 180)
        packed = read(log, 168, 'global NovaCustom')
        assert 'online : 0, outfit : -1' in packed and 'Juniper' not in packed and 'sheets : [  ]' in packed
        return read(log, 166, 'global NovaCustom')

    assert 'online : 0, outfit : -1' in scan()
    settings.write_text('[Custom]\nOnline="1"\n')
    assert 'online : 1, outfit : -1' in scan()

    # Choose the extra, even though a replacement in the Monkey folder has the same name.
    name = b64encode(b'Characters/Juniper.png').decode()
    share = f'[Custom]\nOnline="1"\nOutfit="{name}"\n'
    settings.write_text(share)
    chosen = int(re.search(r'outfit : (\d+)', scan())[1])
    assert chosen >= 9
    shutil.copyfile(SHEET, looks / 'Almond.png')
    assert f'outfit : {chosen + 1},' in scan()
    (looks / 'Juniper.png').unlink()
    assert 'online : 1, outfit : -1' in scan() and name not in settings.read_text()
    shutil.copyfile(SHEET, looks / 'Juniper.png')
    assert 'online : 1, outfit : -1' in scan()

    settings.write_text(share + 'Characters="0"\n')
    assert 'online : 1, outfit : -1' in scan() and name not in settings.read_text()
    settings.write_text(share.replace('Online="1"', 'Online="0"'))
    assert 'online : 0, outfit : -1' in scan() and name not in settings.read_text()
    print('Online outfits start off. Reordering keeps the chosen file. Removal or either switch clears it.')


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--data', type=Path, default=os.environ.get('BEYOND_ORIGINAL'), required=not os.environ.get('BEYOND_ORIGINAL'))
    args = parser.parse_args()
    for check in (characters, music, reload_and_share, online_choice):
        with tempfile.TemporaryDirectory(dir=args.build) as folder:
            check(Path(folder), args.build, args.data)


if __name__ == '__main__':
    main()
