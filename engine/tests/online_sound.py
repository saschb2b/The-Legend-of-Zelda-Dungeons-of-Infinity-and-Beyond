#!/usr/bin/env python3
"""Whether a guest who looks at another window hears the game again when he is back: online_sound.py --build DIR --game ORIGINAL

Behind another window the game is mute. In the first play the friend's adventure arrives while the guest is away, in the second one the friend goes meanwhile, and
the guest is in his own menu again. In the others nobody goes away: what has sounded without an end since before the guest came, the rain of the first night and a
waterfall, he hears as loud as his friend, and so does the catacombs' echo of a stroke. All programs run at their real pace, because --fast takes no step while it
waits for a friend. It takes half a minute."""
import argparse
import array
import os
import re
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'engine/tools'))
from scene import fill_memory  # noqa: E402

CODE = re.compile(r'Together: code (\d+-\d+-\d+-\d+)')
STEP = 48000 // 60 * 2  # values of the sound, two ears
HOST = '1 day 5 10\n2 play 0\n16 floor 1\n205 safe\n'
GUEST = '1 day 5 10\n2 menu\n'
# As if he had come through the door of that room, where the waterfall begins to be heard
FALLS = '1 day 5 10\n2 play 0\n60 floor 6\n120 safe\n200 room 0\n225 beside oWaterfall 8 70\n230 set oWaterfall SoundPaused 0\n231 set oWaterfall SoundPlaying 1\n'
RAINS = '1 day 5 10\n2 play 0\n'
STRIKES = '1 day 5 10\n2 play 0\n60 floor 4\n120 safe\n121 clear\n' + ''.join(f'{step} auto press B 4\n' for step in range(700, 1000, 60))


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as line:
        line.bind(('127.0.0.1', 0))
        return line.getsockname()[1]


def said(folder):
    return (folder / 'output').read_text(errors='replace')


def wait_for(what, folder, program, seconds=60):
    end = time.monotonic() + seconds
    while not (found := re.search(what, said(folder))):
        if program.poll() is not None or time.monotonic() > end:
            raise RuntimeError(f'"{what}" was never said:\n' + said(folder)[-1500:])
        time.sleep(0.02)
    return found


def begin(given, folder, wish, through, steps, stage, away='', listens=False):
    """One of the two. `away` is what BEYOND_TEST_MINIMIZE wants: the step in which another window comes to the front, and for how many seconds. Whoever only
    listens has no music."""
    folder.mkdir()
    (folder / 'nova-stage.txt').write_text(stage)
    (folder / 'options.ini').write_text('[Display]\nHD2D="0"\n' + '[Audio]\nMusicVol="0"\nSFXVol="1"\n' * listens)
    settings = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', LIBGL_ALWAYS_SOFTWARE='1', LP_NUM_THREADS='2')
    if away:
        settings['BEYOND_TEST_MINIMIZE'] = away
    call = [given.build / 'beyond', '--hidden', '--strict', '--screen', '640x480', '--seed', '2' if wish == 'invite' else '42', '--saves', folder,
            '--additions', given.build / 'stage/beyond.pack', '--input', '206:12:210', '--through', through, '--steps', steps, '--together', wish]
    if away or listens:
        call += ['--film', f'{steps - 2}:{steps - 1}', '-', '--film-sound', folder / 'sound']  # all of it since the program began
    with (folder / 'output').open('w') as output:
        return subprocess.Popen([*map(str, call), str(given.game)], stdout=subprocess.DEVNULL if away or listens else output, stderr=output, env=settings)


def play(given, work, steps, away, stays):
    """How loud the guest hears it in the last second, and in the first one"""
    work.mkdir()
    host_folder, guest_folder, through, programs = work / 'host', work / 'guest', f'home:{free_port()}', []
    try:
        programs.append(begin(given, host_folder, 'invite', through, 60000, HOST))  # until the guest is through, however busy this computer is
        code = wait_for(CODE, host_folder, programs[0])[1]
        programs.append(begin(given, guest_folder, 'join:' + code, through, steps, GUEST, away))
        if stays:  # The host needs two seconds to say yes, so the guest is away before anything arrives.
            programs[0].send_signal(signal.SIGSTOP)
        wait_for('Window: minimized', guest_folder, programs[1])
        time.sleep(2)
        if stays:
            programs[0].send_signal(signal.SIGCONT)
        else:
            programs[0].kill()
        if programs[1].wait(timeout=90):
            raise RuntimeError(f'The guest ended with {programs[1].returncode}:\n' + said(guest_folder)[-1500:])
        for what in ('Together: received', 'Window: restored', *([] if stays else ['Together: back home'])):
            if what not in said(guest_folder):
                raise RuntimeError(f'"{what}" is missing:\n' + said(guest_folder)[-1500:])
        heard = array.array('h', (guest_folder / 'sound').read_bytes())
        return max(map(abs, heard[-60 * STEP:])), max(map(abs, heard[:240 * STEP]))
    finally:
        for program in programs:
            if program.poll() is None:
                program.send_signal(signal.SIGCONT)
                program.kill()
                program.wait()


def lasts(heard):
    """How loud the last second is: the middle of all values, so that thunder does not count"""
    values = sorted(map(abs, heard[-60 * STEP:]))
    return values[len(values) // 2]


def comes_back(heard):
    """How loud it is a quarter of a second after a stroke of the sword, which is louder than all the rest: the middle one of all strokes"""
    loud = [max(map(abs, heard[at:at + 3 * STEP])) for at in range(0, len(heard) - 3 * STEP, 3 * STEP)]
    after = sorted(max(loud[n + 4:n + 8]) for n in range(1, len(loud) - 8) if loud[n] > 15000 >= loud[n - 1])
    return after[len(after) // 2] if after else 0


def listen(given, work, stage, measure):
    """How the guest hears it, and how the host does"""
    work.mkdir()
    folders, through, programs = (work / 'guest', work / 'host'), f'home:{free_port()}', []
    try:
        programs.append(begin(given, folders[1], 'invite', through, 1500, stage, listens=True))
        code = wait_for(CODE, folders[1], programs[0])[1]
        programs.append(begin(given, folders[0], 'join:' + code, through, 700, GUEST, listens=True))
        for program, folder in zip(reversed(programs), folders):
            if program.wait(timeout=90):
                raise RuntimeError(f'{folder.name} ended with {program.returncode}:\n' + said(folder)[-1500:])
        if 'Together: received' not in said(folders[0]):
            raise RuntimeError('The guest has never got the game:\n' + said(folders[0])[-1500:])
        return tuple(measure(array.array('h', (folder / 'sound').read_bytes())) for folder in folders)
    finally:
        for program in programs:
            if program.poll() is None:
                program.kill()
                program.wait()


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--game', type=Path, default=os.environ.get('BEYOND_ORIGINAL', ROOT.parent / 'data'))
    given = parser.parse_args()
    plays = {'the game arrives meanwhile': (900, '241:6', True), 'the friend goes meanwhile': (1100, '400:18', False), 'it rains in the first night': (RAINS, lasts),
             'a waterfall': (FALLS, lasts), 'the echo of a stroke in the catacombs': (STRIKES, comes_back)}
    results = {}
    with tempfile.TemporaryDirectory(prefix='beyond-sound-') as work:
        def one(name, number):
            try:
                results[name] = (listen if callable(plays[name][-1]) else play)(given, Path(work, str(number)), *plays[name])
            except (RuntimeError, subprocess.TimeoutExpired) as error:
                results[name] = error
        threads = [threading.Thread(target=one, args=(name, number)) for number, name in enumerate(plays)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
    wrong = 0
    for name in plays:
        result = results[name]
        if callable(plays[name][-1]):
            is_same = isinstance(result, tuple) and 0.5 < result[0] / max(result[1], 1) < 2
            wrong += not is_same
            print(f'{name}: ' + (f'{"heard" if is_same else "WRONG"} by both, {result[0]} here and {result[1]} at the friend' if isinstance(result, tuple) else f'{result}'))
            continue
        is_heard = isinstance(result, tuple) and result[0] > 0 and result[1] > 0
        wrong += not is_heard
        print(f'{name}: ' + (f'{"heard" if is_heard else "SILENT"} when he is back, {result[0]} at the loudest, {result[1]} before' if isinstance(result, tuple) else f'{result}'))
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
