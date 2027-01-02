#!/usr/bin/env python3
"""Two programs play one adventure on this computer, and each of them shows its own hero (docs/PARTY.md). For looking at what either of them sees.

two_windows.py NAME --at 1:5 --shots 600,700    what both see after these steps, side by side
two_windows.py NAME --at 1:5 --film 600:960     a film of these steps

Everything goes to BUILD/scenes/NAME: shot_STEP.png, sheet.png with all of them, film.mp4, and in host/ and guest/ what each program has written.
Steps are those of the host. The friend comes in at step 361. From then on both programs carry out the same commands (--do, see scene.py), `as 1 COMMAND` in
the moment of the friend. `as 0 auto …` and `as 1 auto …` tell each of them what to do by himself. He presses his buttons in his own program, and they go over
the line like those of somebody who sits there. --input and --friend are the controllers of both. --lose N kills the guest's program soon after step N."""
import argparse
import re
import signal
import socket
import subprocess
import sys
import time
from pathlib import Path

import scene

LATER = 120  # the guest has taken so many steps less when both begin to play (Play::before_input in app/online.cpp)
CODE = re.compile(r'Together: code (\d+-\d+-\d+-\d+)')
SUM = re.compile(r'Together: step (\d+) sum ([0-9a-f]+)')


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as line:
        line.bind(('127.0.0.1', 0))
        return line.getsockname()[1]


def reads(texts, words):
    """Whether these words stand among the texts of a picture. Their first letter may be a larger one, which is drawn by itself"""
    return words in texts or {words[0], words[1:]} <= set(texts)


def earlier(buttons):
    return ','.join(':'.join(str(int(part) - LATER) if i != 1 else part for i, part in enumerate(press.split(':'))) for press in buttons.split(','))


def start(given, folder, wish, through, steps):
    """One of the two, and what makes a film of its pictures"""
    late = 0 if wish == 'invite' else LATER
    saves = folder / 'saves'
    saves.mkdir(parents=True)
    commands = [f"2 play {getattr(given, 'hero', 0)}"]
    if not late:
        floor, _, room = given.at.partition(':')
        commands += [f'16 floor {floor}'] + ([f'200 room {room}'] if room else []) + given.do + (['1 bare'] if given.bare else [])
    commands.sort(key=lambda command: int(command.split()[0]))
    (saves / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    options = scene.options(given.quality, 5).replace('Vol="0"', 'Vol="1"' if given.sound else 'Vol="0"')
    (saves / 'options.ini').write_text(options + getattr(given, 'settings', ''))
    call = ['timeout', str(given.limit), 'nice', given.program, '--additions', given.build / 'stage/beyond.pack', '--saves', saves, '--hidden', '--fast', '--strict', '--every-picture',
            '--seed', str(given.seed), '--screen', given.size, '--steps', str(steps[-1] - late + 2), '--together', wish, '--through', through, *given.more]
    buttons = given.input if not late else earlier(given.friend) if given.friend else ''
    call += ['--input', buttons] if buttons else []
    if not given.film:
        call += ['--shots', ','.join(str(step - late) for step in steps), '--shots-to', folder]
        with (folder / 'log.txt').open('w') as log:
            return [subprocess.Popen([*map(str, call), str(given.data)], stdout=log, stderr=log)]
    call += ['--film', f'{steps[0] - late}:{steps[-1] - late}', '-'] + (['--film-sound', folder / 'film.pcm'] if given.sound and not late else [])
    make = ['nice', 'ffmpeg', '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pixel_format', 'rgba', '-video_size', given.size, '-framerate', '60', '-i', '-',
            '-c:v', 'libx264rgb', '-qp', '0', '-preset', 'ultrafast', '-threads', '2', str(folder / 'film.mkv')]
    with (folder / 'log.txt').open('w') as log:
        game = subprocess.Popen([*map(str, call), str(given.data)], stdout=subprocess.PIPE, stderr=log)
    maker = subprocess.Popen(make, stdin=game.stdout)
    game.stdout.close()
    return [game, maker]


def play(given, folder, guest=None):
    first, last = map(int, given.film.split(':')) if given.film else (0, 0)
    steps = list(range(first, last)) if given.film else sorted(map(int, given.shots.split(',')))
    if steps[0] <= 361:
        sys.exit('The friend comes in at step 361')
    through = f'home:{free_port()}'
    log = folder / 'host/log.txt'
    running = []
    try:
        running += start(given, folder / 'host', 'invite', through, steps)
        until = time.monotonic() + given.limit
        while not (code := CODE.search(log.read_text(errors='replace'))):
            if running[0].poll() is not None or time.monotonic() > until:
                sys.exit('Nobody has invited\n' + log.read_text(errors='replace')[-2000:])
            time.sleep(0.05)
        running += start(guest or given, folder / 'guest', 'join:' + code[1], through, steps)
        while given.lose and running[-1].poll() is None:
            told = SUM.findall((folder / 'guest/log.txt').read_text(errors='replace'))
            if told and int(told[-1][0]) + 361 >= given.lose:
                running[-1].kill()
            time.sleep(0.02)
        codes = [process.wait() for process in running]
    finally:
        for process in running:
            if process.poll() is None:
                process.terminate()
    told = [(folder / name / 'log.txt').read_text(errors='replace') for name in ('host', 'guest')]
    sums = [dict(SUM.findall(text)) for text in told]
    both = [step for step in sums[0] if step in sums[1]]
    print(f'exit {codes}, {sum(sums[0][step] == sums[1][step] for step in both)} of {len(both)} sums are the same')
    for name, text in zip(('host', 'guest'), told):
        lines = [line for line in text.splitlines() if not line.startswith(('Input:', '[press]', 'Together: step'))]
        print('\n'.join(f'{name}: {line[:240]}' for line in lines[-given.lines:]))
    return max(codes)


def show(given, folder):
    if given.film:
        sound = folder / 'host/film.pcm'
        heard = ['-ss', f'{int(given.film.split(":")[0]) / 60:.4f}', '-f', 's16le', '-ar', '48000', '-ac', '2', '-i', str(sound)] if sound.exists() else []
        subprocess.run(['nice', 'ffmpeg', '-loglevel', 'error', '-y', '-i', str(folder / 'host/film.mkv'), '-i', str(folder / 'guest/film.mkv'), *heard, '-filter_complex',
                        '[0]pad=iw+8:ih:0:0:black[left];[left][1]hstack,scale=out_color_matrix=bt709:out_range=tv,format=yuv420p[both]', '-map', '[both]',
                        *(['-map', '2:a', '-shortest', '-c:a', 'aac', '-b:a', '192k'] if heard else []), '-r', '60', '-c:v', 'libx264', '-crf', '16', '-preset', 'veryfast', '-threads', '4',
                        '-colorspace', 'bt709', '-color_primaries', 'bt709', '-color_trc', 'bt709', '-movflags', '+faststart', str(folder / 'film.mp4')], check=True)
        for name in ('host', 'guest'):
            (folder / name / 'film.mkv').unlink()
        sound.unlink(missing_ok=True)
        print(folder / 'film.mp4')
        return
    pictures = []
    for step in sorted(map(int, given.shots.split(','))):
        pair = [folder / f'host/shot_{step}.png', folder / f'guest/shot_{step - LATER}.png']
        pair = [picture for picture in pair if picture.exists()]
        if pair:
            pictures.append(folder / f'shot_{step}.png')
            scene.sheet(pair, 2, int(given.size.split('x')[0]), pictures[-1])
    if pictures:
        scene.sheet(pictures, given.across, 1920 // given.across, folder / 'sheet.png')


def main():
    scene.fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('name')
    parser.add_argument('--at', default='1', help='FLOOR or FLOOR:ROOM')
    parser.add_argument('--do', action='append', default=[])
    parser.add_argument('--input', default='', help='DOWN:BUTTON:UP,… of the host')
    parser.add_argument('--friend', default='', help='the same of the guest')
    parser.add_argument('--lose', type=int, default=0, help='kill the guest after this step')
    parser.add_argument('--shots', default='')
    parser.add_argument('--film', default='', help='FROM:TO')
    parser.add_argument('--sound', action='store_true', help='with what the host hears')
    parser.add_argument('--seed', type=int, default=6)
    parser.add_argument('--quality', type=int, default=3, help='0 flat view, 1 smallest, 2 light, 3 full, 4 best')
    parser.add_argument('--size', default='960x720', help='of each window')
    parser.add_argument('--bare', action='store_true', help='without the status display')
    parser.add_argument('--across', type=int, default=1, help='so many pairs beside each other on the sheet')
    parser.add_argument('--lines', type=int, default=8, help='of each log that are shown')
    parser.add_argument('--limit', type=int, default=300, help='seconds')
    parser.add_argument('--build', type=Path, default=scene.ROOT / 'build')
    parser.add_argument('--program', type=Path)
    parser.add_argument('--data', type=Path, default=scene.os.environ.get('BEYOND_ORIGINAL'), help='the folder with the original game')
    parser.add_argument('more', nargs='*', help='options for both programs, after --')
    signal.signal(signal.SIGTERM, lambda *_: sys.exit('It took too long'))  # so that both programs end, too
    words = sys.argv[1:]
    here = words.index('--') if '--' in words else len(words)
    given = parser.parse_args(words[:here])
    given.more += words[here + 1:]
    if not given.data:
        parser.error('--data or BEYOND_ORIGINAL has to name the folder with the original game')
    if not given.shots and not given.film:
        parser.error('--shots or --film has to say which steps')
    given.build = given.build.resolve()
    given.program = given.program or given.build / 'beyond'
    folder = given.build / 'scenes' / given.name
    scene.shutil.rmtree(folder, ignore_errors=True)
    code = play(given, folder)
    show(given, folder)
    return code


if __name__ == '__main__':
    sys.exit(main())
