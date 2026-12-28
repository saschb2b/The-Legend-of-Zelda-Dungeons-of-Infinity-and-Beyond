#!/usr/bin/env python3
"""What stands on the screen is what the game has drawn: on_screen.py PROGRAM PACK ORIGINAL

A driver may give the game a window that changes every colour on its way in, and then the player sees another game than all our pictures show
(system/window_curve.h). So here the game plays in a real window, on the screen of an X server that nobody sees, and that screen has to hold one of the pictures
that the same game draws without a window, to the last bit. It gets an ordinary window, one that bends what is drawn, the same with a context that is lost on the
way, and a normal OpenGL. That needs Linux with Xvfb. PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import os
import signal
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from PIL import Image, ImageChops, ImageStat

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory, options  # noqa: E402

WIDTH, HEIGHT = 640, 480
LOOK, LAST = 200, 320  # the step after which somebody looks at the screen, and the last one that may be there by then
WINDOWS = {  # BEYOND_OPENGL and more words for the program
    'an ordinary window': ('', []),
    'a window that bends': ('srgb', []),
    'the same after a lost context': ('srgb', ['--lose', '100']),
    'a normal OpenGL': ('normal', []),
}


def call(folder, *more):
    """The game in the village, in the flat view, where every step has one picture"""
    folder.mkdir()
    (folder / 'nova-stage.txt').write_text(f'2 play 0\n{LOOK} here\n')
    (folder / 'options.ini').write_text(options(0, 0))
    program, pack, original = sys.argv[1:4]
    return [program, '--additions', pack, '--saves', str(folder), '--seed', '6', '--screen', f'{WIDTH}x{HEIGHT}', *more, original]


def drawn(folder):
    """All pictures that can be on the screen by then"""
    steps = ','.join(str(step) for step in range(LOOK, LAST + 1))
    subprocess.run(call(folder, '--hidden', '--fast', '--steps', str(LAST + 1), '--shots', steps, '--shots-to', str(folder)), check=True, stdout=subprocess.DEVNULL,
                   env=dict(os.environ, LIBGL_ALWAYS_SOFTWARE='1'), timeout=300)
    return [Image.open(path).convert('RGB') for path in sorted(folder.glob('*.png'))]


def screen_of(folder):
    """The X server keeps its screen in a file (XWD): a head, a list of colours, the pixels"""
    file = (folder / 'Xvfb_screen0').read_bytes()
    head = struct.unpack('>25I', file[:100])
    return Image.frombytes('RGB', (WIDTH, HEIGHT), file[head[0] + 12 * head[19]:], 'raw', 'BGRX', head[12])


def seen(folder, display, kind, more):
    """The screen while the game plays on it"""
    said = folder / 'said.txt'
    words = call(folder / 'saves', '--steps', '2000', *more)
    with said.open('wb') as out:
        game = subprocess.Popen(words, stdin=subprocess.DEVNULL, stdout=out, stderr=out,
                                env=dict(os.environ, LIBGL_ALWAYS_SOFTWARE='1', SDL_VIDEODRIVER='x11', DISPLAY=display, BEYOND_OPENGL=kind, DO_NOT_TRACK='1'))
    try:
        end = time.monotonic() + 60
        while f'[stage] {LOOK} ' not in said.read_text(errors='replace'):
            if game.poll() is not None or time.monotonic() > end:
                raise SystemExit(f'the game did not come so far: {said.read_text(errors="replace")[-800:]}')
            time.sleep(0.005)
        time.sleep(0.2)
        game.send_signal(signal.SIGSTOP)  # nobody draws while the screen is read
        time.sleep(0.2)
        return screen_of(folder.parent)
    finally:
        game.kill()
        game.wait()


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    fill_memory()
    wrong = 0
    with tempfile.TemporaryDirectory() as place:
        folder = Path(place)
        right = drawn(folder / 'drawn')
        ear, mouth = os.pipe()
        server = subprocess.Popen(['Xvfb', '-displayfd', str(mouth), '-screen', '0', f'{WIDTH}x{HEIGHT}x24', '-fbdir', place, '-nolisten', 'tcp'], pass_fds=[mouth],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(mouth)
        try:
            display = ':' + os.read(ear, 20).decode().strip()
            for number, (name, (kind, more)) in enumerate(WINDOWS.items()):
                one = folder / str(number)
                one.mkdir()
                screen = seen(one, display, kind, more)
                is_there = any(ImageChops.difference(screen, picture).getbbox() is None for picture in right)
                light = [sum(ImageStat.Stat(picture).mean) / 3 for picture in (screen, right[0])]
                print(f'{"ok" if is_there else "BAD":4}{name}: a mean light of {light[0]:.0f} on the screen, {light[1]:.0f} is right', flush=True)
                wrong += not is_there
        finally:
            server.kill()
            server.wait()
    return wrong != 0


if __name__ == '__main__':
    sys.exit(main())
