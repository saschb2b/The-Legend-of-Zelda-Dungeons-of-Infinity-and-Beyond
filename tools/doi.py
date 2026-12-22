#!/usr/bin/env python3
"""Run the patched game on this PC, without a handheld or a window (docs/TESTING.md).

  tools/doi.py test --suite pause
  tools/doi.py shot options/display --screen 1920x1080
  tools/doi.py shot floor/3 --do "room boss; hold DOWN 40" --every 10
  tools/doi.py play kai --start castle --do "hold UP 60"
"""
import argparse
import fcntl
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / 'tests/device')]
import portable  # noqa: E402
import run_device  # noqa: E402
from installer import install  # noqa: E402
from platforms import gmrunner  # noqa: E402

BUILD = ROOT / '.build'
PLAYER = BUILD / 'gmrunner/gmrunner'
SOURCES = ('build.py', 'src', 'assets', 'tests/build', 'tests/device', 'tests/portable/tour.csx', 'tests/portable/tour.gml',
           'tools/stage.csx', 'tools/stage.gml')
ENGINE = ('platforms/build_runner.py', 'engine/CMakeLists.txt', 'engine/game', 'engine/src', 'engine/third_party')
SCREENS = ('1280x960', '1920x1080')  # Retroid Nova and Retroid Pocket Flip 2
# Named as the game's prompts name them.
PADS = {'B': 0, 'A': 1, 'X': 2, 'Y': 3, 'L': 4, 'R': 5, 'ZL': 6, 'ZR': 7, 'SELECT': 8, 'START': 9, 'LS': 10, 'RS': 11,
        'UP': 12, 'DOWN': 13, 'LEFT': 14, 'RIGHT': 15}
STAGING = ('floor', 'room', 'give', 'spawn')  # tools/stage.gml
# Route: its steps from power-on, and how its state line starts. steps() adds floor/1 to floor/13.
ROUTES = {
    'title': ('wait 30; press UP; wait 660', 'Room_Title'),
    'menu': ('press UP; wait 28; press A; wait 60', 'menu home'),
    'players': ('menu; press DOWN; press A; wait 30', 'menu players'),
    'setup': ('menu; press A; wait 30', 'menu setup'),
    'options/game': ('menu; press DOWN; press DOWN; press A; wait 30', 'menu options/Game'),
    'options/display': ('options/game; press R; wait 20', 'menu options/Display'),
    'options/audio': ('options/display; press R; wait 20', 'menu options/Audio'),
    'options/controls': ('options/audio; press R; wait 20', 'menu options/Controls'),
    'options/assist': ('options/controls; press R; wait 20', 'menu options/Assist'),
    'options/about': ('options/assist; press R; wait 20', 'menu options/About'),
    'field': ('setup; press A; wait 60', 'playing; floor 0'),
    'castle': ('field; set oLink.Castle_Entering=1; wait 180', 'playing; floor 1'),
    'pause': ('castle; press SELECT; wait 20', 'pause'),
    'inventory': ('castle; press START; wait 20', 'inventory'),
    'map': ('castle; press Y; wait 20', 'map'),
}


class Problem(Exception):
    """Something the caller can fix, told in a line or two."""


@dataclass
class Reply:
    text: str
    picture: Path | None = None
    failed: bool = False


@dataclass
class Plan:
    frames: int
    held: dict  # pad button: [[down, up], ...]
    stage: list
    sets: list
    shots: list


def steps(script):
    """Split a script and put each route's own steps in its place."""
    found = []
    for step in re.split(r'[;\n]', script):
        step = ' '.join(step.split())
        floor = re.fullmatch(r'floor/(\d+)', step)
        if floor:
            found += steps('castle' if floor[1] == '1' else f'field; floor {floor[1]}')
        elif step in ROUTES:
            found += steps(ROUTES[step][0])
        elif step:
            found.append(step)
    return found


def compile_script(script):
    """Turn a script into frame numbers for the player and the staging object."""
    frame, held, stage, sets, shots = 0, {}, [], [], []

    def hold(buttons, length):
        for button in buttons.upper().split('+'):
            spans = held.setdefault(PADS[button], [])
            # Without a gap the button is still down. The player would release it again.
            if spans and spans[-1][1] == frame:
                spans[-1][1] += length
            else:
                spans.append([frame, frame + length])

    for step in steps(script):
        name, *args = step.split()
        try:
            if name == 'press':
                length = int(args[1]) if len(args) > 1 else 6
                hold(args[0], length)
                frame += length + 6
            elif name == 'hold':
                hold(args[0], int(args[1]))
                frame += int(args[1])
            elif name == 'mash':
                end = frame + int(args[1])
                while frame < end:
                    hold(args[0], 6)
                    frame += 12
            elif name == 'wait':
                frame += int(args[0])
            elif name == 'shot':
                shots.append(max(frame, 1))
            elif name == 'set':
                re.fullmatch(r'\w+\.\w+=-?[\d.]+', args[0])[0]
                sets.append(f'{args[0]}@{frame}')
            elif name in STAGING:
                stage.append(f'{frame} {name} {args[0]} {" ".join(args[1:])}')
                frame += 200 if name == 'floor' else 1  # down the stairs and into the room
            else:
                raise Problem(f'"{step}" is neither a route nor a step. Routes: {", ".join(ROUTES)}, floor/1 to floor/13. '
                              f'Steps: press, hold, mash, wait, shot, set, {", ".join(STAGING)}.')
        except (IndexError, KeyError, TypeError, ValueError):
            raise Problem(f'Cannot read "{step}". Examples: press A, hold UP+B 30, mash A 90, wait 60, set oLink.x=120, '
                          f'room boss, give hookshot, spawn oEnemy_Keese 48 0.') from None
    return Plan(max(frame, 1), held, stage, sets, shots)


def set_screen(game, width, height):
    """Give the game another screen. The player sizes its window from GEN8, then from the first room's view."""
    def integer(offset):
        return struct.unpack_from('<I', game, offset)[0]

    chunks, pos = {}, 8
    while pos < len(game):
        chunks[bytes(game[pos:pos + 4])] = pos + 8
        pos += 8 + integer(pos + 4)
    first_room = integer(chunks[b'ROOM'] + 4)
    first_view = integer(integer(first_room + 44) + 4)
    for offset in (chunks[b'GEN8'] + 60, first_view + 28):
        if struct.unpack_from('<2I', game, offset) != (1600, 900):
            raise ValueError('Unexpected window size in the game data')
        struct.pack_into('<2I', game, offset, width, height)


def compile_quietly(what, *command):
    started = time.monotonic()
    result = subprocess.run([sys.executable, *command], cwd=ROOT, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, errors='replace')
    if result.returncode:
        useful = [line for line in result.stdout.splitlines()
                  if line.strip() and not line.startswith(('[', '   at ', '--- End of stack', '  File ', '    '))]
        raise Problem(f'Building {what} failed:\n' + '\n'.join(useful[-12:]))
    return f'Built {what} in {time.monotonic() - started:.0f} s.'


def build():
    """Compile the game and the player if a source changed since the last build."""
    def changed(target, sources):
        if not target.exists():
            return True
        files = [file for source in sources for file in [ROOT / source, *(ROOT / source).rglob('*')]
                 if file.is_file() and '__pycache__' not in file.parts]
        return target.stat().st_mtime < max(file.stat().st_mtime for file in files)

    notes = []
    BUILD.mkdir(exist_ok=True)
    with (BUILD / 'doi.lock').open('w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if changed(BUILD / 'stage.droid', SOURCES):
            notes.append(compile_quietly('the game', 'build.py', '--runtime-tests'))
        if changed(PLAYER, ENGINE):
            if not shutil.which('cmake'):
                raise Problem('The player needs CMake and SDL2 headers: apt install cmake libsdl2-dev')
            notes.append(compile_quietly('the player', '-m', 'platforms.build_runner'))
            PLAYER.touch()  # also when the change needed no new link
        if not (BUILD / 'assets').exists():
            with tempfile.TemporaryDirectory(dir=BUILD) as temporary, ZipFile(BUILD / 'original.port') as port:
                for name, entry in install.assets(port).items():
                    if name != 'game.droid':
                        portable.copy_member(port, entry, Path(temporary) / 'assets' / name)
                (Path(temporary) / 'assets').rename(BUILD / 'assets')
    return notes


def run(game, screen, saves, *options, timeout=600, player=None):
    """Run the player once and return its log. It draws offscreen, on the GPU or in software."""
    size = re.fullmatch(r'(\d{3,4})x(\d{3,4})', screen)
    if not size:
        raise Problem(f'A screen is WIDTHxHEIGHT, such as {SCREENS[0]}, not "{screen}".')
    data = bytearray(gmrunner.adapt((BUILD / game).read_bytes()))
    set_screen(data, int(size[1]), int(size[2]))
    with tempfile.TemporaryDirectory(dir=BUILD, prefix='run-') as temporary:
        folder = Path(temporary)
        for asset in (BUILD / 'assets').iterdir():
            (folder / asset.name).symlink_to(asset)
        (folder / 'data.win').write_bytes(data)
        (folder / 'gmrunner.ini').write_bytes(gmrunner.CONFIG)
        try:
            result = subprocess.run([player or PLAYER, '--fast', '--mute', '--save-dir', saves, *options, folder],
                                    env={**os.environ, 'SDL_VIDEODRIVER': 'offscreen', 'SDL_AUDIODRIVER': 'dummy'},
                                    stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                    text=True, errors='replace', timeout=timeout)
        except subprocess.TimeoutExpired:
            raise Problem(f'The game was still running after {timeout} s.') from None
    if result.returncode:
        raise Problem(f'The player stopped with code {result.returncode}:\n' + result.stdout[-800:])
    return result.stdout


def errors(log):
    """The game's own script errors, without a call our engine is known to lack."""
    found = [line for line in log.splitlines() if line.startswith('[gml] ') and 'extension_exists' not in line]
    return list(dict.fromkeys(line[6:] for line in found))


def draw(files, target, full):
    """Save one picture, or a sheet of several, small enough to look at."""
    try:
        from PIL import Image
    except ImportError:
        raise Problem('Pictures need Pillow: apt install python3-pil') from None
    images = [Image.open(file).convert('RGB') for file in files]
    if not full:
        images = [image.reduce(2 if len(images) == 1 else 4) for image in images]
    width, height = images[0].size
    columns = min(len(images), max(1, 1500 // width))
    sheet = Image.new('RGB', (columns * (width + 4) - 4, -(-len(images) // columns) * (height + 4) - 4), (0, 80, 0))
    for index, image in enumerate(images):
        sheet.paste(image, (index % columns * (width + 4), index // columns * (height + 4)))
    target.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(target)
    return target


def look(script, name, screen=SCREENS[0], seed=1, every=0, full=False, since=0):
    """Play a script from power-on. Answer with the last frame's state in words and a picture."""
    plan = compile_script(script)
    shots = {*plan.shots, *(range(max(since, 1), plan.frames, every) if every else ()), plan.frames}
    if len(shots) > 24:
        raise Problem(f'That makes {len(shots)} pictures. A sheet holds 24.')
    notes = build()
    with tempfile.TemporaryDirectory(dir=BUILD, prefix='look-') as temporary:
        folder = Path(temporary)
        (folder / 'nova-stage.txt').write_text('\n'.join([*plan.stage, f'{plan.frames - 1} state']) + '\n')
        presses = [f'{down}:PAD{pad}:down,{up}:PAD{pad}:up' for pad, spans in plan.held.items() for down, up in spans]
        log = run('stage.droid', screen, folder, '--seed', str(seed), '--frames', str(plan.frames),
                  '--input', ','.join(presses), *(option for change in plan.sets for option in ('--set', change)),
                  '--screenshot', ','.join(map(str, sorted(shots))), '--screenshot-dir', folder)
        replies = [(int(frame), text) for frame, text in re.findall(r'^\[stage\] (\d+) (.*)$', log, re.M)]
        refused = [text for _, text in replies if text.startswith('error: ')]
        if refused:
            raise Problem('\n'.join(refused))
        files = [folder / f'shot_{frame}.png' for frame in sorted(shots)]
        if not files[-1].exists():
            raise Problem('\n'.join([f'The game closed before frame {plan.frames}.', *errors(log)]))
        slug = re.sub(r'[^a-z0-9]+', '-', name.lower()).strip('-')[:60]
        picture = draw(files, BUILD / 'shots' / f'{slug}-{screen}.png', full)
    state = re.findall(r'^\[state\] \d+ (.*)$', log, re.M)
    wrong = ['error: ' + line for line in errors(log)]
    notes += [text for frame, text in replies if frame >= since] + wrong[:6]
    if len(shots) > 1:
        notes.append(f'Frames {", ".join(map(str, sorted(shots)))}, left to right.')
    notes.append(f'Frame {plan.frames}: {state[-1] if state else "changing rooms"}')
    return Reply('\n'.join(notes), picture, bool(wrong))


def shot(start, do='', **view):
    """A route or any other script, from power-on."""
    reply = look(f'{start}; {do}', f'{start} {do}', since=compile_script(start).frames if do else 0, **view)
    expected = ROUTES.get(start, ('', ''))[1]
    if not do and expected not in reply.text.splitlines()[-1]:
        reply.text += f'\nerror: the route {start} should end at "{expected}". Update its steps in tools/doi.py.'
        reply.failed = True
    return reply


def play(name, start='', do='', undo=False, screen='', seed=0, **view):
    """A game kept between calls as its script. Each call plays it again from power-on and adds to it."""
    if not re.fullmatch(r'[\w-]+', name):
        raise Problem('Name a game with letters, digits, - and _.')
    path = BUILD / 'play' / f'{name}.json'
    if start:
        game = {'screen': screen or SCREENS[0], 'seed': seed or 1, 'steps': [start]}
    elif path.exists():
        game = json.loads(path.read_text())
        game.update({key: value for key, value in (('screen', screen), ('seed', seed)) if value})
    else:
        raise Problem(f'There is no game called {name} yet. Give it a start, such as castle.')
    if undo and len(game['steps']) > 1:
        game['steps'].pop()
    since = compile_script(';'.join(game['steps'])).frames if do else 0
    if do:
        game['steps'].append(do)
    reply = look(';'.join(game['steps']), f'play {name}', game['screen'], game['seed'], since=since, **view)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(game, indent=2) + '\n')
    return reply


def suite(suites, screen):
    """Run the device suite once, in fresh saves."""
    results = BUILD / 'device-results' / f'player-{screen}'
    shutil.rmtree(results, ignore_errors=True)
    saves = results / 'saves'
    saves.mkdir(parents=True)
    if suites:
        (saves / 'nova-test-filter.txt').write_text('\n'.join(suites) + '\n')
    # It takes about 1,500 frames. The limit ends one that waits for something that never happens.
    log = run('runtime-tests.droid', screen, saves, '--seed', '1', '--frames', '10000', timeout=900)
    (results / 'game.log').write_text(log)
    path = saves / 'nova-test-report.json'
    report = json.loads(path.read_text()) if path.exists() else {}
    wrong = ['error: ' + line for line in errors(log)][:6]
    if not report.get('complete'):
        lines = [f'{screen}: the suite did not finish. See {results / "game.log"}', *wrong]
        return Reply('\n'.join(lines), failed=True)
    (results / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    (results / 'junit.xml').write_text(run_device.junit(report) + '\n')
    lines, passed = run_device.summarize(report)
    return Reply(f'{screen}: ' + '\n'.join(lines[len(report['suites']):] + wrong), failed=bool(wrong) or not passed)


def test(suites=(), screens=()):
    """Run the device suite in the player at each screen size."""
    notes = build()
    with ThreadPoolExecutor() as pool:
        replies = list(pool.map(lambda screen: suite(suites, screen), screens or SCREENS))
    return Reply('\n'.join(notes + [reply.text for reply in replies]), failed=any(reply.failed for reply in replies))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest='command', required=True)
    command = commands.add_parser('test', help='run the device suite')
    command.add_argument('--suite', action='append', default=[], dest='suites', metavar='WORD',
                         help='only suites whose name contains this; repeatable')
    command.add_argument('--screen', action='append', default=[], dest='screens', metavar='WxH',
                         help=f'repeatable; default {" and ".join(SCREENS)}')
    for name, summary in (('shot', 'picture one screen'), ('play', 'play a game step by step')):
        command = commands.add_parser(name, help=summary)
        if name == 'shot':
            command.add_argument('start', help='a route or a script. Routes: ' + ', '.join(ROUTES) + ', floor/1 to floor/13')
        else:
            command.add_argument('name')
            command.add_argument('--start', default='', help='begin again from this route or script')
            command.add_argument('--undo', action='store_true', help='take back the last --do')
        command.add_argument('--do', default='', help='steps, such as "press A; hold UP 30; wait 60"')
        command.add_argument('--screen', default=SCREENS[0] if name == 'shot' else '', metavar='WxH')
        command.add_argument('--seed', type=int, default=1 if name == 'shot' else 0)
        command.add_argument('--every', type=int, default=0, metavar='N', help='a sheet with a picture every N frames of --do')
        command.add_argument('--full', action='store_true', help='keep the picture at full size')
    options = vars(parser.parse_args())
    try:
        reply = {'test': test, 'shot': shot, 'play': play}[options.pop('command')](**options)
    except Problem as problem:
        sys.exit(str(problem))
    print(reply.text)
    if reply.picture:
        print(reply.picture)
    sys.exit(reply.failed)


if __name__ == '__main__':
    main()
