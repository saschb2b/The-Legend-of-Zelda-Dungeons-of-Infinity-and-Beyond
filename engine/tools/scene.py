#!/usr/bin/env python3
"""Plays a scene of the game without a window and takes pictures of it. For looking at what one has changed.

scene.py --build                          stages a copy of game/ (stage.py) and builds the program with it
scene.py --build build/checks --checks    one that looks for wrong memory and other mistakes while it plays, and is some times slower
scene.py NAME --at 6:1 --shots 240,300    a new adventure, floor 6, room 1, pictures after these steps
scene.py NAME --film 240:360              a film of these steps
scene.py NAME --again                     the same scene as last time, with today's program, beside the old pictures
scene.py NAME --kinds …                   beside every picture another one that says what everything on it is (kinds.py)
scene.py NAME --language fr …             in this language of the game, in that of a file as some/fr.po, or in xx, the made-up one (translations.py)

Everything goes to BUILD/scenes/NAME: shot_STEP.png and kinds_STEP.png, sheet.png with all of them, pair.png after --again, film.mp4, log.txt.
Commands (--do "STEP COMMAND", see tools/stage/Create_0.gml):
  floor N, save N, room N|boss|start|exit, rooms [OBJECT], place X Y [LEVEL], near X Y [LEAST] (on free floor beside it), find OBJECT, here, walls, stuck (whether anything holds him up where he stands), hints,
  beside OBJECT [DX DY], keep (the maps of his room), things (all that is in it, for tools/bodies.py),
  face up|down|left|right, give ITEM [INDEX [AMOUNT]], equip ITEM, use ITEM, spawn OBJECT [DX DY [NAME NUMBER]],
  doors [STATUS], leave [STEPS [blocked]] (through a door, after so many before it, with something solid behind him), block RIGHT BELOW (something solid of 16 pixels, so far from him), dress a|b|large|column|light|off|curtain… (things on every wall),
  tiles LEFT TOP COLUMNS ROWS,
  clear, safe (Link keeps his hearts), bare (no status display), day MONTH DAY [HOUR MINUTE] (its season), call FUNCTION VALUES…, let OBJECT FUNCTION VALUES…, set global|OBJECT NAME NUMBER,
  set OBJECT:NAME=VALUE … (the one of several that has it), set OBJECT alarm.N STEPS, get OBJECT NAME, state, seen (all in the flat picture, for tools/tell.py),
  dice NUMBER (from now on chance is that of this number), chance (a number by chance: two runs that say the same here have drawn the same ones before),
  hold FILE (the game stands still until somebody has written it), as HERO COMMAND … (0 to 3: in the moment of that one of several heroes), quit (back to the title)
  auto ORDER … (somebody walks, fights and opens things with the buttons: walk X Y, door WHERE, fight, chest, play STEPS …, see tools/stage/scripts/NovaBot.gml)
Buttons (--input DOWN:BUTTON:UP,…): 0 B sword, 1 A confirm, 2 X item, 3 Y map, 9 START, 12 up, 13 down, 14 left, 15 right,
16 the controller is switched off."""
import argparse
import contextlib
import ctypes
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

try:
    import fcntl
except ImportError:  # Windows
    fcntl = None

ROOT = Path(__file__).resolve().parents[2]
# The program leaves out the pictures that nobody sees. It ends with this code if one that is wanted needs an earlier one after all (docs/SYSTEM.md).
NEEDS_EVERY_PICTURE = 4


def every_picture(program):
    """For tests that look for crashes and mistakes in the picture itself: the word that lets this program draw also what nobody saves (docs/TESTS.md).
    An older one always does and does not know it."""
    told = subprocess.run([str(program), '--help'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace').stdout
    return ['--every-picture'] if '--every-picture' in told else []


# With these glibc fills what a program gives back, and what it has got and not written yet, so nothing that it reads there by mistake looks right by
# accident (docs/TESTS.md). Small pieces go through quick lists where that does not happen, so it has to do without them. A program that was built with
# --checks fills its memory by itself. It says how it came to a mistake, and nothing of the few bytes that Mesa never gives back.
FILLED = {'MALLOC_PERTURB_': '165', 'GLIBC_TUNABLES': 'glibc.malloc.tcache_count=0',
          'ASAN_OPTIONS': 'detect_leaks=0:handle_abort=1:max_malloc_fill_size=1073741824', 'UBSAN_OPTIONS': 'print_stacktrace=1'}


def fill_memory():
    """For every program that is started from here on"""
    for name, value in FILLED.items():
        os.environ.setdefault(name, value)


def let_gdb_in():
    """In a program before it starts: every process of the same user may look into it, not only its ancestors."""
    ctypes.CDLL(None).prctl(0x59616d61, ctypes.c_ulong(-1), 0, 0, 0)  # PR_SET_PTRACER, PR_SET_PTRACER_ANY


LETS_GDB_IN = {'preexec_fn': let_gdb_in} if sys.platform == 'linux' else {}  # for Popen


def where(process):
    """In which functions a program is that was started with these, the innermost first, if gdb is installed"""
    told = subprocess.run(['gdb', '-batch', '-p', str(process.pid), '-ex', 'bt'], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True, errors='replace').stdout.splitlines() if shutil.which('gdb') else []
    return [line[:200] for line in told if line.startswith('#')][:12] or ['? (gdb could not tell)']


def memory_of(process):
    """How many MB a program that is still running has now, with what the system has put into the swap. 0 if it has just ended, or where there is no /proc"""
    try:
        sizes = dict(line.split(':', 1) for line in Path(f'/proc/{process.pid}/status').read_text().splitlines())
        return (int(sizes['VmRSS'].split()[0]) + int(sizes.get('VmSwap', '0 kB').split()[0])) // 1024
    except (OSError, KeyError):
        return 0


def last_words(lines, count=8):
    """The last lines of a program that has ended badly, or all that the sanitizers have reported"""
    first = next((i for i, line in enumerate(lines) if 'ERROR: AddressSanitizer' in line or ': runtime error: ' in line), None)
    if first is None:
        return [line[:200] for line in lines[-count:]]
    last = next((i for i in range(first, len(lines)) if lines[i].startswith('Shadow bytes')), len(lines))  # numbers that only help who knows them
    return [line[:300] for line in lines[max(first - 3, 0):min(last, first + 80)]]


def options(quality, blur):
    return f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="{0 if quality == 0 else 1}"\r\nHD2DQuality="{max(quality, 0)}"\r\nHD2DBlur="{blur}"\r\n'


def forget_blind(out):
    """The cache of compiled files can give one back without the list of its headers. It would stay as it is when they change, and a program made
    of such parts crashes at random."""
    known = subprocess.run(['ninja', '-C', str(out), '-t', 'deps'], stdout=subprocess.PIPE, text=True).stdout
    blind = [out / line.split(':')[0] for line in known.splitlines() if ': #deps 0,' in line]
    for part in blind:
        part.unlink(missing_ok=True)
    return len(blind)


@contextlib.contextmanager
def alone(out):
    """One build at a time in a folder. Two at once leave a wrong record in ninja's list of headers. It stops reading there from then on, so it
    forgets most of the list and compiles nearly everything again each time. Such a list goes, and the next build makes a whole one."""
    out.mkdir(parents=True, exist_ok=True)
    with (out / 'build.lock').open('w') as lock:
        if fcntl:
            fcntl.flock(lock, fcntl.LOCK_EX)
        try:
            yield
        finally:
            if 'premature end of file' in (out / 'build.txt').read_text(errors='replace'):
                (out / '.ninja_deps').unlink(missing_ok=True)


def build(given):
    with alone(given.build):
        build_alone(given)


def build_alone(given):
    out = given.build
    stage = [sys.executable, str(ROOT / 'engine/tools/stage.py'), str(ROOT / 'game'), str(out / 'stage')]
    subprocess.run(stage + (['--original', str(given.original)] if given.original else []), check=True)
    more = ['-DCMAKE_CXX_COMPILER_LAUNCHER=ccache', '-DCMAKE_C_COMPILER_LAUNCHER=ccache'] if shutil.which('ccache') else []
    more += ['-DBEYOND_CHECKS=ON'] if given.checks else []
    environment = dict(os.environ, CCACHE_BASEDIR=str(ROOT.parent), CCACHE_NOHASHDIR='1')
    log = out / 'build.txt'
    with log.open('w') as text:
        made = subprocess.run(['cmake', '-S', str(ROOT / 'engine'), '-B', str(out), '-G', 'Ninja', f'-DBEYOND_SCRIPTS={out / "stage/game"}', *more], stdout=text, stderr=text)
        call = ['nice', 'ninja', '-C', str(out), f'-j{given.jobs}', *given.target]
        if not made.returncode:
            made = subprocess.run(call, stdout=text, stderr=text, env=environment)
        if not made.returncode and forget_blind(out):
            made = subprocess.run(call, stdout=text, stderr=text, env=environment | {'CCACHE_RECACHE': '1'})
    if made.returncode:
        lines = log.read_text(errors='replace').splitlines()
        sys.exit('\n'.join([line[:300] for line in lines if 'error' in line or 'mistake' in line][:30] or lines[-20:]))
    print('built')


def sheet(pictures, across, width, out):
    from PIL import Image
    images = [Image.open(picture).convert('RGB') for picture in pictures]
    across = min(across, len(images))
    images = [image.resize((width, round(image.height * width / image.width)), Image.LANCZOS) if width != image.width else image for image in images]
    high = max(image.height for image in images)
    whole = Image.new('RGB', (across * (width + 6) - 6, -(-len(images) // across) * (high + 6) - 6), (90, 0, 90))
    for i, image in enumerate(images):
        whole.paste(image, (i % across * (width + 6), i // across * (high + 6)))
    whole.save(out)
    print(out)


def cut(picture, crop):
    from PIL import Image
    x, y, w, h, factor = (list(map(int, crop.split(':'))) + [1])[:5]
    image = Image.open(picture).convert('RGB').crop((x, y, x + w, y + h)).resize((w * factor, h * factor), Image.NEAREST)
    out = picture.with_name(picture.stem + '_cut.png')
    image.save(out)
    return out


def film(call, size, every, folder):
    """Runs the program and makes a film of the pictures that it writes. Gives the exit code and what the program said."""
    make = ['nice', 'ffmpeg', '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pixel_format', 'rgba', '-video_size', size, '-framerate', f'60/{every}', '-i', '-',
            '-vf', 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p', '-r', '60', '-c:v', 'libx264', '-crf', '16', '-preset', 'veryfast', '-threads', '2',
            '-colorspace', 'bt709', '-color_primaries', 'bt709', '-color_trc', 'bt709', str(folder / 'film.mp4')]
    with tempfile.TemporaryFile() as log:
        with subprocess.Popen(call, stdout=subprocess.PIPE, stderr=log) as game:
            made = subprocess.run(make, stdin=game.stdout)
            game.stdout.close()
        if made.returncode:
            sys.exit('ffmpeg could not make the film')
        log.seek(0)
        return game.returncode, log.read().decode(errors='replace')


def add_sound(folder, first):
    """What was heard from step `first` on, to the film that begins with it. That is longer than its steps where the view lingers."""
    silent = (folder / 'film.mp4').rename(folder / 'silent.mp4')
    subprocess.run(['nice', 'ffmpeg', '-loglevel', 'error', '-y', '-i', str(silent), '-ss', f'{first / 60:.4f}', '-f', 's16le', '-ar', '48000', '-ac', '2',
                    '-i', str(folder / 'film.pcm'), '-shortest', '-c:v', 'copy', '-c:a', 'aac', '-b:a', '192k', '-movflags', '+faststart', str(folder / 'film.mp4')], check=True)
    silent.unlink()
    (folder / 'film.pcm').unlink()


def speaks(language, saves):
    """The options with which the program speaks this language: fr is one that the game has, some/fr.po a file, that then lies beside the saves as that of a
    translator does, and xx the made-up one"""
    if language == 'xx' or language.endswith('.po'):
        (saves / 'texts').mkdir(exist_ok=True)
        if language == 'xx':
            import po
            import translations
            po.write(translations.made_up(po.english(ROOT / 'game/text/en')), saves / 'texts/xx.po')
        else:
            shutil.copy(language, saves / 'texts')
    return ['--language', Path(language).stem]


def play(given, folder):
    commands = [f'2 play {given.character}'] if not given.raw else []
    if given.at:
        place, _, room = given.at.partition(':')
        commands += [f'16 {"save" if place.startswith("s") else "floor"} {place.lstrip("s")}'] + ([f'200 room {room}'] if room else [])
    commands += given.do
    first, last, every = (list(map(int, given.film.split(':'))) + [1])[:3] if given.film else (0, 0, 1)
    shots = list(range(first, last, every)) if given.film else [int(step) for step in given.shots.split(',') if step]
    if given.bare:
        commands += ['1 bare']
    commands.sort(key=lambda command: int(command.split()[0]))
    saves = folder / 'saves'
    shutil.rmtree(folder, ignore_errors=True)
    saves.mkdir(parents=True)
    if given.saves:
        shutil.copytree(given.saves, saves, dirs_exist_ok=True)
    (saves / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    settings = saves / 'options.ini'
    if not settings.exists():
        settings.write_text(options(given.quality, given.blur))
    is_heard = given.film and given.sound
    if is_heard:
        settings.write_text(re.sub(r'(MusicVol|SFXVol)="[^"]*"', r'\1="1"', settings.read_text()))
    steps = given.steps or max([*shots, *(int(command.split()[0]) for command in commands)]) + 2
    call = [str(given.program), '--additions', str(given.additions or given.build / 'stage/beyond.pack'), '--saves', str(saves), '--hidden', '--fast', '--strict',
            '--seed', str(given.seed), '--screen', given.size, '--steps', str(steps), *given.more]
    if given.language:
        call += speaks(given.language, saves)
    if given.input:
        call += ['--input', given.input]
    few = shots[::max(1, -(-len(shots) // 12))] if given.film else shots  # a film has a sheet with some of its pictures beside it
    if few:
        call += ['--shots', ','.join(map(str, few)), '--shots-to', str(folder)] + (['--kinds'] if given.kinds else [])
    start = time.monotonic()
    call = ['timeout', str(given.limit), 'nice', *call]
    if shots and given.film:
        track = ['--film-sound', str(folder / 'film.pcm')] if is_heard else []
        code, text = film([*call, *track, '--film', f'{first}:{shots[-1]}:{every}', '-', str(given.data)], given.size, every, folder)
        if is_heard and code == 0:
            add_sound(folder, first)
    else:
        done = subprocess.run([*call, str(given.data)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        code, text = done.returncode, done.stdout
    if code == NEEDS_EVERY_PICTURE and '--every-picture' not in given.more:
        print('once more, with every picture')
        given.more = [*given.more, '--every-picture']
        return play(given, folder)
    (folder / 'log.txt').write_text(text)
    told = [line for line in text.splitlines() if not line.startswith('Input:')]
    print('\n'.join(told[-given.lines:]))
    print(f'exit {code}, {steps} steps in {time.monotonic() - start:.1f} s')
    pictures = [folder / f'{name}_{step}.png' for step in few for name in ('shot', 'kinds')]
    pictures = [picture for picture in pictures if picture.exists()]
    if few and not pictures:
        print('It has saved no picture')
    if given.film and pictures:
        print(folder / 'film.mp4')
        sheet(pictures, 4, 480, folder / 'sheet.png')
    elif pictures:
        if given.crop:
            pictures = [cut(picture, given.crop) for picture in pictures]
        from PIL import Image
        wide = Image.open(pictures[0]).width
        across = given.across or (1 if len(pictures) == 1 else 2 if len(pictures) < 5 else 4 if given.kinds else 3)
        sheet(pictures, across, min(wide, given.width or 1920 // across), folder / 'sheet.png')
    return code


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('name', nargs='?')
    parser.add_argument('--build', nargs='?', const=ROOT / 'build', type=Path, help='the build folder, build/ if left out')
    parser.add_argument('--checks', action='store_true', help='with the sanitizers. Give it a build folder of its own')
    parser.add_argument('--target', action='append', default=[])
    parser.add_argument('--jobs', type=int, default=3)
    parser.add_argument('--at', default='', help='FLOOR or FLOOR:ROOM, where ROOM is a number, boss, start or exit. sFLOOR for the save room before the floors 4, 6, 8, 10 and 12')
    parser.add_argument('--do', action='append', default=[])
    parser.add_argument('--input', default='')
    parser.add_argument('--shots', default='')
    parser.add_argument('--film', default='', help='FROM:TO or FROM:TO:EVERY')
    parser.add_argument('--sound', action='store_true', help='with what is heard in the film')
    parser.add_argument('--steps', type=int, default=0)
    parser.add_argument('--seed', type=int, default=6)
    parser.add_argument('--character', type=int, default=0, help='0 to 8')
    parser.add_argument('--quality', type=int, default=3, help='0 flat view, 1 smallest, 2 light, 3 full, 4 best, -1 automatic')
    parser.add_argument('--blur', type=int, default=5)
    parser.add_argument('--size', default='1280x960')
    parser.add_argument('--bare', action='store_true', help='without the status display')
    parser.add_argument('--raw', action='store_true', help='start with the title')
    parser.add_argument('--kinds', action='store_true', help='also what everything on the pictures is')
    parser.add_argument('--saves', type=Path, help='begin with a copy of these saves')
    parser.add_argument('--language', default='', metavar='CODE|FILE')
    parser.add_argument('--crop', default='', help='X:Y:WIDTH:HEIGHT[:FACTOR] of every picture for the sheet')
    parser.add_argument('--across', type=int, default=0)
    parser.add_argument('--width', type=int, default=0, help='of one picture on the sheet')
    parser.add_argument('--again', action='store_true')
    parser.add_argument('--lines', type=int, default=25, help='of the log that are shown')
    parser.add_argument('--limit', type=int, default=300, help='seconds')
    parser.add_argument('--program', type=Path)
    parser.add_argument('--additions', type=Path, help='a platform pack of the staged game')
    parser.add_argument('--data', type=Path, default=os.environ.get('BEYOND_ORIGINAL'), help='the folder with the original game')
    parser.add_argument('--original', type=Path, help='its game file, to check the additions against')
    parser.add_argument('more', nargs='*', help='options for the program, after --')
    words = sys.argv[1:]
    here = words.index('--') if '--' in words else len(words)  # by hand, because Python 3.12 takes no more words after an option
    given = parser.parse_args(words[:here])
    given.more += words[here + 1:]
    building = given.build is not None
    given.build = (given.build or ROOT / 'build').resolve()
    given.target = given.target or ['beyond']
    given.program = given.program or given.build / 'beyond'
    if building:
        build(given)
    if not given.name:
        return 0
    if not given.data:
        parser.error('--data or BEYOND_ORIGINAL has to name the folder with the original game')
    folder = given.build / 'scenes' / given.name
    if given.again:
        last = json.loads((folder / 'scene.json').read_text())
        before = folder.with_name(given.name + '_before')
        shutil.rmtree(before, ignore_errors=True)
        folder.rename(before)
        for key, value in last.items():
            setattr(given, key, value)
    keep = {key: getattr(given, key) for key in ('at', 'do', 'input', 'shots', 'film', 'sound', 'steps', 'seed', 'character', 'quality', 'blur', 'size', 'bare', 'raw', 'kinds', 'crop', 'across', 'width', 'language', 'more')}
    if not {'--time', '--benchmark'} & {*given.more}:  # it makes the program an eighth slower
        fill_memory()
    code = play(given, folder)
    (folder / 'scene.json').write_text(json.dumps(keep))
    if given.again and (before / 'sheet.png').exists() and (folder / 'sheet.png').exists():
        sheet([before / 'sheet.png', folder / 'sheet.png'], 2, 960, folder / 'pair.png')
    return code


if __name__ == '__main__':
    sys.exit(main())
