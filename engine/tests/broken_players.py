#!/usr/bin/env python3
"""No file of players ends the game: broken_players.py PROGRAM PACK ORIGINAL [--every 7] [--only WORD] [--jobs 4] [--keep FOLDER] [--one-picture-in 10] [--limit 1200]

Takes a good file of tests/players and breaks it in some thousand ways: cut off, empty, full of zeros, something else, and then every field of a player
and of a run once missing and once of another kind. With each the program starts, looks at the players, goes on with the run if there is one, and opens
the bag, the map and the pause. It has to end by itself, without an error of a script, and whatever it could not read lies beside the new file, also
that of an earlier start. All of it takes hours, --every 7 half an hour, and the first 66 alone (--first 66), which are whole files, four minutes.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. --keep has a folder for each file that is wrong.
A program with the sanitizers is slow where a processor draws the pictures: --one-picture-in N draws only some of them, --limit gives each file more time.
"""
import argparse
import base64
import copy
import json
import random
import re
import shutil
import subprocess
import sys
import tempfile
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory, last_words  # noqa: E402

GOOD = Path(__file__).resolve().parent / 'players/3.0.0-beta.1/bags'
STATES = [620, 720, 910, 1200, 1280, 1340, 1460, 1560, 1600]
# The title, down to the players and back, Continue, then the bag and its pages, the map and the pause
LATER = '930:1:934,1240:9:1246,1290:4:1294,1320:4:1324,1350:5:1354,1380:0:1386,1420:3:1426,1480:0:1486,1520:8:1526,1570:0:1576'
INPUT = '430:1:434,600:13:604,640:13:644,680:1:684,740:13:744,770:13:774,800:0:804,860:12:864,890:12:894,' + LATER
# The same where the game says first that it could not read the file, and then has no "Continue"
AFTER_THAT = '430:1:434,600:1:604,640:13:644,680:1:684,740:13:744,770:13:774,800:0:804,860:12:864,' + LATER
OTHER = {'gone': None, 'null': None, '0': 0, '-1': -1, '1e9': 1e9, 'a word': 'x', '[]': [], '{}': {}, 'half': 0.5}


def split(file):
    """The text before the players, their JSON as it is in the file, and the text behind it."""
    text = file.decode('latin-1')
    found = re.compile(r'data="([^"]*)"').search(text, text.index('[UserData]'))
    return text[:found.start(1)], zlib.decompress(base64.b64decode(found[1])), text[found.end(1):]


def join(before, body, after):
    return (before + base64.b64encode(zlib.compress(body)).decode() + after).encode('latin-1')


def whole_files(good):
    """Name and content of files that are broken as a whole."""
    before, body, after = split(good)
    text, body = good.decode('latin-1'), body.rstrip(b'\0')
    for part in (0, 1, 10, len(good) // 10, len(good) // 3, len(good) // 2, len(good) * 9 // 10, len(good) - 40, len(good) - 2, len(good) - 1):
        yield f'cut at {part}', good[:part]
    yield from (('gone', None), ('zeros', bytes(len(good))), ('noise', random.Random(1).randbytes(3000)), ('a word', b'hello'), ('a list', b'[1,2,3]'))
    yield 'no players', text[:text.index('[UserData]')].encode()
    yield 'no scores', text.replace('[AHS]', '[XYZ]').encode('latin-1')
    yield 'players twice', (text + text[text.index('[UserData]'):]).encode('latin-1')
    yield 'no content', re.sub(r'data="[^"]*"', 'data=""', text).encode('latin-1')
    yield 'no base64', re.sub(r'data="[^"]*"', 'data="%%%%"', text).encode('latin-1')
    yield 'other bytes', re.sub(r'(data="[^"]{60})[^"]{40}', r'\1' + 'A' * 40, text).encode('latin-1')
    yield 'half of the content', re.sub(r'(data="[^"]{900})[^"]*', r'\1', text).encode('latin-1')
    for content in (body[:len(body) // 2], body[:-1], b'', body[:700] + b'\0' + body[700:], b'5', b'"x"', b'null', b'{}', b'[]', b'[1,2,3]', b'[null,null]', b'[{},{},{},{},{}]',
                    body.replace(b'Link', b'L\xff\xfek'), body.replace(b'"BossesDefeated": 0.0', b'"BossesDefeated": NaN')):
        yield f'content {content[:24]} of {len(content)}', join(before, content + b'\0', after)
    yield 'no zero at the end', join(before, body, after)


def places(value, path=()):
    """The way to every field. Of the many alike things in a list only the first, one in the middle and the last."""
    if path:
        yield path
    if isinstance(value, dict):
        for name, inner in value.items():
            yield from places(inner, (*path, name))
    elif isinstance(value, list) and value:
        for index in sorted({0, len(value) // 2, len(value) - 1}):
            yield from places(value[index], (*path, index))


def wrong_fields(good):
    before, body, after = split(good)
    users = json.JSONDecoder().raw_decode(body.decode())[0]
    yield 'two players', join(before, json.dumps(users[:2]).encode() + b'\0', after)
    yield 'nine players', join(before, json.dumps(users + users[:4]).encode() + b'\0', after)
    yield 'one is nothing', join(before, json.dumps([users[0], None, *users[2:]]).encode() + b'\0', after)
    yield 'one is a list', join(before, json.dumps([users[0], [], *users[2:]]).encode() + b'\0', after)
    for path in places(users[0]):
        if path[0].startswith('InputProfile') and len(path) > 3 and path[1] not in ('up', 'nova_back'):
            continue
        for name, other in OTHER.items():
            made = copy.deepcopy(users)
            at = made[0]
            for step in path[:-1]:
                at = at[step]
            if name == 'gone':
                del at[path[-1]]
            else:
                at[path[-1]] = other
            yield '.'.join(map(str, path)) + f' is {name}', join(before, json.dumps(made).encode() + b'\0', after)


def play(given, file, folder, buttons=INPUT):
    """What went wrong with this file, or nothing."""
    folder.mkdir(parents=True)
    if file is not None:
        (folder / 'Users').write_bytes(file)
    earlier, kept = folder / 'Users_Unreadable', folder / 'Users_Unreadable_2'
    earlier.write_text('of an earlier start')
    (folder / 'nova-stage.txt').write_text(''.join(f'{step} state\n' for step in STATES))
    (folder / 'options.ini').write_text('[Display]\r\nHD2D="0"\r\n')
    done = subprocess.run(['timeout', str(given.limit), given.program, '--additions', given.pack, '--saves', folder, '--hidden', *given.pictures, '--fast', '--strict',
                           '--seed', '1', '--screen', '320x240', '--steps', str(STATES[-1] + 2), '--input', buttons, given.original],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    if buttons == INPUT and f'[state] {STATES[0]} menu message' in done.stdout:
        shutil.rmtree(folder)
        return play(given, file, folder, AFTER_THAT)
    (folder / 'log.txt').write_text(done.stdout)
    if done.returncode or done.stdout.count('[state]') < len(STATES):
        lines = done.stdout.splitlines()
        errors = [line[:200] for line in lines if line.startswith('error')]
        return f'ended with {done.returncode}, ' + '\n    '.join(errors[:1] or last_words(lines, 1) or ['silent'])
    if earlier.read_bytes() != b'of an earlier start' or (kept.exists() and kept.read_bytes() != file):
        return 'a file that it could not read is gone'
    return ''


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program', type=Path)
    parser.add_argument('pack', type=Path)
    parser.add_argument('original', type=Path)
    parser.add_argument('--every', type=int, default=1)
    parser.add_argument('--first', type=int)
    parser.add_argument('--only', default='')
    parser.add_argument('--jobs', type=int, default=1, help='games at once')
    parser.add_argument('--keep', type=Path)
    parser.add_argument('--one-picture-in', type=int, help='the graphics chip draws one of so many pictures, and not all')
    parser.add_argument('--limit', type=int, default=300, help='seconds for a file')
    given = parser.parse_args()
    given.pictures = ['--one-picture-in', str(given.one_picture_in)] if given.one_picture_in else ['--every-picture']
    good = GOOD.read_bytes()
    files = [('the good one', good), *whole_files(good), *wrong_fields(good)]
    files = [file for file in files if given.only in file[0]][:given.first][::given.every]
    wrong = 0
    with tempfile.TemporaryDirectory() as place, ThreadPoolExecutor(given.jobs) as pool:
        folders = [Path(place) / str(number) for number in range(len(files))]
        for (name, _), folder, mistake in zip(files, folders, pool.map(lambda file, folder: play(given, file[1], folder), files, folders)):
            if mistake:
                wrong += 1
                print(f'{name}: {mistake}', flush=True)
                if given.keep:
                    shutil.copytree(folder, given.keep / folder.name, dirs_exist_ok=True)
            shutil.rmtree(folder)
    print(f'{len(files)} files, {wrong} wrong')
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
