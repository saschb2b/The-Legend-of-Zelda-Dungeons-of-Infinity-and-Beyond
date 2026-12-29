#!/usr/bin/env python3
"""Starts a package of platforms/build.py on the system that it is for, as its player does after the download.

  python3 tests/platforms/start.py PACKAGE OUT [--version VERSION] [--epic] [--play] [--original FILE] [--saves FOLDER] [--old] [--update [NEXT ...]]
      [--online VERSION] [--force-hd]

OUT is a new folder for the program, the home of the player and pictures. Setup installs into the real place and is uninstalled in the end.
Without --play the program only says its version, on Linux both when the system opens the AppImage and when that has to unpack itself. With
--epic it also has to have everything for playing over the internet. It says so itself, and nobody signs in anywhere for that. With --play
the program loads the original from PortMaster, unless FILE is PortMaster's zeldadoi.zip, and plays into the first field, on to the next part
of the forest and back. With the saves in FOLDER, a folder savedata, it goes on with their adventure. An --old version only has to get that
far: what a newer one can do better is not asked of it. With --update the program then finds a higher version in its menu and replaces
itself, on Linux only, where it can be told to trust github.py. NEXT are the packages of these versions, one after the other, and PACKAGE is
the one from before them. Without one it is PACKAGE again as 99.0.0. With --online it looks at GitHub itself and has to become this VERSION.
Each of them has to keep the saves. No window appears. On a Mac both halves of the program have to start. --force-hd chooses Low on a Mac. On Windows the game keeps its files
in the real place for them. The folder in an AppImage is shown by a second process: the game has to play on without it, and to end well if
both are ended at once, as Steam does it. It also puts itself into the list of apps, goes along when it is moved, and takes itself out again.
desktop-file-validate and python3-gi, GNOME's reader, look at that if they are installed. A game that takes too long says in which functions
it is, on Linux if gdb is installed. If a thread of llvmpipe hangs in pthread_cond_broadcast, the walk starts once more.
"""
import argparse
import ctypes
import hashlib
import json
import os
import platform
import re
import shutil
import signal
import subprocess
import sys
import threading
import time
from pathlib import Path
from zipfile import ZipFile

if __package__:
    from .saves import lost
else:
    from saves import lost

NAME = 'Dungeons of Infinity and Beyond'
PROGRAMS = (NAME + '.exe', 'beyond.aarch64')  # in a ZIP
HERE = Path(__file__).resolve().parent
MAC = sys.platform == 'darwin'
# From the title into the forest, up its path until the picture has glided over several parts of it, and down again. The very first press leads there. With
# saves or options the others go through the menu
WALK = ['--fast', '--steps', '1300', '--input', '40:1:44,120:1:124,200:1:204,280:1:284,600:12:700,702:15:732,734:12:1000,1004:13:1296']
SHOTS = ['--screen', '640x480', '--shots', '35,110,190,270,599,720,800,880,960,1040,1120,1200,1299']
# GitHub's Macs have no graphics chip. Only the optional second check of a release switches HD-2D back on after the slow driver was found.
HURRY = [*(f'{step}:1:{step + 3}' for step in range(8, 72, 8)), '100:12:199']
SHORT_WALK = ['--fast', '--steps', '200', '--input', ','.join(HURRY)]
SHORT_SHOTS = ['--screen', '320x240', '--shots', '5,50,75,100,125,150,175,199']
# On the other systems a picture in High costs the software renderer over half a second. A hidden walk with counted steps skips the choice of quality.
LOW = '[Display]\r\nHD2D="1"\r\nHD2DQuality="1"\r\n'
# glibc fills what the game gives back and what it has not written yet, so nothing that it reads there by mistake looks right by accident
FILLED = {'MALLOC_PERTURB_': '165', 'GLIBC_TUNABLES': 'glibc.malloc.tcache_count=0'} if sys.platform == 'linux' else {}


def unpack(package, folder):
    """The program, after what its player does with the file."""
    folder.mkdir(parents=True)
    if package.suffix == '.exe':
        subprocess.run([package.resolve(), '/S'], check=True, timeout=300)
        return Path(os.environ['LOCALAPPDATA'], 'Programs', NAME, NAME + '.exe')
    if MAC and package.name.endswith('-macOS.zip'):
        subprocess.run(['ditto', '-x', '-k', package, folder], check=True)
        if (folder / 'recomplauncher.json').read_bytes() != (HERE.parents[1] / 'platforms/recomplauncher.json').read_bytes():
            raise SystemExit('The ZIP has a different launcher manifest.')
        return folder / f'{NAME}.app/Contents/MacOS' / NAME
    if package.suffix == '.dmg':
        image, app = folder / 'image', folder / f'{NAME}.app'
        image.mkdir()
        subprocess.run(['hdiutil', 'attach', '-nobrowse', '-mountpoint', image, package], check=True)
        print('In the image:', *sorted(file.name for file in image.iterdir()), sep='\n  ')
        subprocess.run(['ditto', image / app.name, app], check=True)
        subprocess.run(['hdiutil', 'detach', '-force', image], check=True)
        return app / 'Contents/MacOS' / NAME
    if package.suffix == '.AppImage':
        shutil.copyfile(package, folder / package.name)
        (folder / package.name).chmod(0o755)
        return folder / package.name
    with ZipFile(package) as archive:
        archive.extractall(folder)
    program = next(file for file in sorted(folder.rglob('*')) if file.name in PROGRAMS)
    program.chmod(0o755)  # the start script of a handheld does it, too
    return program


def uninstall(program, version):
    """Setup has told Windows about the game, and its uninstaller takes everything away but the saves."""
    import winreg
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, rf'Software\Microsoft\Windows\CurrentVersion\Uninstall\{NAME}') as entry:
        about = dict(winreg.EnumValue(entry, index)[:2] for index in range(winreg.QueryInfoKey(entry)[1]))
    print('Under Apps:', *(f'{name}: {value}' for name, value in about.items()), sep='\n  ')
    links = [Path(os.environ['APPDATA'], r'Microsoft\Windows\Start Menu\Programs', NAME + '.lnk'), Path(os.environ['USERPROFILE'], 'Desktop', NAME + '.lnk')]
    saves = Path(os.environ['APPDATA'], NAME, 'savedata')
    saves.mkdir(parents=True, exist_ok=True)
    if about['DisplayVersion'] != version or not all(link.is_file() for link in links):
        raise SystemExit(f'Something is missing: {version}, or one of {links}.')
    subprocess.run(about['QuietUninstallString'], check=True)
    until, left = time.monotonic() + 60, [program.parent, *links]
    while left and time.monotonic() < until:  # it goes on in a program of its own, because it deletes itself
        time.sleep(0.2)
        left = [place for place in left if place.exists()]
    if left or not saves.exists():
        raise SystemExit(f'These are left: {left}. The saves are {"still there" if saves.exists() else "gone"}.')
    print('Nothing is left but the saves.')


def hashes(folder):
    return {file.relative_to(folder): hashlib.sha256(file.read_bytes()).hexdigest() for file in folder.rglob('*') if file.is_file()}


def version_of(program, *before):
    return subprocess.run([*before, program, '--version'], stdout=subprocess.PIPE, text=True, check=True, timeout=120).stdout.strip()


def plays_online(program, *before):
    answer = subprocess.run([*before, program, '--online'], stdout=subprocess.PIPE, text=True, errors='replace', timeout=120).stdout
    print(answer.strip())
    if 'Online play is there.' not in answer.splitlines():
        raise SystemExit('This package cannot play over the internet.')


def as_on_a_screen(program):
    """Hidden, the game leaves out the pictures that nobody saves, unless it is told not to. Versions up to 3.0.0-beta.3 draw them all and do not know the word."""
    word = '--every-picture'
    return [word] * (word in subprocess.run([program, '--help'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=120).stdout)


def shorter(text):
    """What the first thread does, out of what `sample` or gdb say about all of them. `sample` looks at a program for three seconds, and here are
    the calls that took most of these, and the functions in which all threads were most often."""
    if not MAC:
        return text.partition('\nThread 1 ')[2].partition('\n\n')[0].splitlines()[1:]
    calls, deepest = [], -1
    for line in text.partition('\nCall graph:\n')[2].splitlines():
        depth = re.match('[ +!:|]*', line).end()
        if depth <= deepest:
            break
        calls.append(line[depth:].partition('  [')[0])
        deepest = depth
    return calls + text.partition('\nSort by top of stack')[2].partition('\n\n')[0].splitlines()[1:12]


def where(game, seconds, out):
    """What a game does that is not ready yet, for the log. A file has the same about all of its threads."""
    file = out / f'after-{seconds}-s.txt'
    look = ['sample', str(game.pid), '3', '-file', file] if MAC else ['gdb', '-nx', '-batch', '-p', str(game.pid), '-ex', 'thread apply all -ascending backtrace']
    if game.poll() is not None or not shutil.which(look[0]):
        return
    for before in ((), ('sudo', '-n')):  # not every Mac lets us look into a program
        try:
            with open(os.devnull if MAC else file, 'w') as text:
                if subprocess.run([*before, *look], stdout=text, stderr=None if MAC else text, timeout=100).returncode == 0:
                    break
        except subprocess.TimeoutExpired:
            print(look[0], 'takes too long.')
    if file.exists():
        text = file.read_text(errors='replace')
        print(f'After {seconds} s the game is here:', *(shorter(text) or text.splitlines()[:80]), sep='\n  ')
        return text


def llvmpipe_hang(trace):
    """Only a broadcast on the stack of a named llvmpipe worker counts. Other threads can be waiting normally."""
    worker = False
    for line in trace.splitlines():
        if line.startswith('Thread '):
            worker = re.search(r'"llvmpipe(?:-\d+)?"', line)
        elif worker and re.match(r'#\d+\s+(?:0x[0-9a-fA-F]+\s+in\s+)?(?:__GI_)?_*pthread_cond_broadcast\b', line):
            return True
    return False


def end(game, how='KILL'):
    """Also what it has started: an AppImage that has unpacked itself waits beside the game."""
    if os.name == 'nt':
        game.kill()
    elif game.returncode is None:
        os.killpg(game.pid, getattr(signal, 'SIG' + how))


def beside(game, program):
    """The process that shows the folder in an AppImage. It runs the file itself, the game a program that lies in the folder."""
    found = []
    for process in Path('/proc').glob('[0-9]*/exe') if program.suffix == '.AppImage' else ():
        try:
            if os.readlink(process) == str(program) and int(process.parent.name) != game.pid:
                found.append(int(process.parent.name))
        except OSError:  # it has ended, or belongs to somebody else
            pass
    return found


def run(start, options, limit, out, retry=True):
    """Plays until the game ends, for at most `limit` seconds. Returns its exit code, None if it did not end by itself."""
    trace = None
    began = time.time()
    with (out / 'log.txt').open('w') as log:
        game = subprocess.Popen(**start | {'args': [*start['args'], *options, '--shots-to', out], 'stderr': log})
    try:
        code = game.wait(limit)
    except subprocess.TimeoutExpired:
        code = None
        trace = where(game, limit, out)
        end(game, 'TERM')  # if it is only slow, it still says how slow
        try:
            game.wait(60)
        except subprocess.TimeoutExpired:
            end(game)
            game.wait()
    print((out / 'log.txt').read_text(errors='replace'))
    pictures = sorted((int(file.stem[5:]), file.stat().st_mtime - began) for file in out.glob('shot_*.png'))
    print('Pictures:', ', '.join(f'step {step} after {seconds:.1f} s' for step, seconds in pictures))
    if retry and sys.platform == 'linux' and trace and llvmpipe_hang(trace):
        print('A thread of llvmpipe hung in pthread_cond_broadcast. Starting the same program once more.')
        for file in (out / 'log.txt', out / f'after-{limit}-s.txt', *out.glob('shot_*.png')):
            if file.exists():
                file.rename(out / ('first-' + file.name))
        return run(start, options, limit, out, retry=False)
    return code


def data_of(program, home):
    """Where the game keeps its files. Up to 3.0.0-beta.1 the folder on a PC had a shorter name."""
    if MAC and os.environ.get('RECOMPLAUNCHER_DATA'):
        return Path(os.environ['RECOMPLAUNCHER_DATA'])
    if program.name == 'beyond.aarch64':
        return program.parent
    name = 'beyond' if version_of(program) == '3.0.0-beta.1' else NAME if MAC or os.name == 'nt' else NAME.lower().replace(' ', '-')
    return (Path(os.environ['APPDATA']) if os.name == 'nt' else home / ('Library/Application Support' if MAC else '.local/share')) / name


def play(program, out, original, saves, old, epic=False, force_hd=False):
    """The first start ends when the original is there. The second one goes through title and menu, and the last picture shows where to."""
    home = out / 'home'
    data = data_of(program, home)
    if data.exists() and data != program.parent:
        raise SystemExit(f'{data} is there already, and the game in it would change.')
    (data / 'savedata').mkdir(parents=True)
    if original:
        shutil.copy(original, data / 'zeldadoi.zip')
    if saves:
        shutil.copytree(saves, data / 'savedata', dirs_exist_ok=True)
    settings = data / 'savedata/options.ini'
    if MAC and not saves:
        settings.write_text(LOW + 'HD2DSlow="2"\r\n' if force_hd else '')
    elif not MAC and 'CI' in os.environ:
        settings.write_text(LOW)
    before = hashes(data / 'savedata')
    # The program finds its folder as a player's does, in this home, and is told that this is meant (docs/TESTING.md). A version that does not know the word
    # gives it to the one that it becomes.
    start = {'args': [program, '--mute', *as_on_a_screen(program), *(['--data', data] if data == program.parent else [])], 'stdout': subprocess.DEVNULL,
             'env': {**FILLED, **os.environ, 'BEYOND_AS_PLAYER': '1', 'DO_NOT_TRACK': '1', 'HOME': str(home), 'XDG_DATA_HOME': str(home / '.local/share'),
                     'USERPROFILE': str(home), 'CFFIXED_USER_HOME': str(home)}}
    if os.name != 'nt':
        start['start_new_session'] = True
    if sys.platform == 'linux':  # otherwise gdb would have to be the one that starts the game
        start['preexec_fn'] = lambda: ctypes.CDLL(None).prctl(0x59616d61, ctypes.c_ulong(-1))  # PR_SET_PTRACER, PR_SET_PTRACER_ANY
    first, began = subprocess.Popen(**start | {'args': [*start['args'], '--hidden'], 'stderr': subprocess.DEVNULL}), time.monotonic()
    while not (data / 'zeldadoi.port').exists():
        if first.poll() is not None or time.monotonic() - began > 600:
            where(first, 600, out)
            end(first)
            raise SystemExit('The original did not arrive.\n' + (data / 'log.txt').read_text(errors='replace'))
        time.sleep(0.2)
    print(f'The original is there after {time.monotonic() - began:.0f} s.')
    end(first)
    first.wait()
    until = time.monotonic() + 30
    while beside(first, program):  # the folder goes with the game, however that ends
        if time.monotonic() > until:
            raise SystemExit('The folder of the AppImage is still there.')
        time.sleep(0.1)
    if before.items() - hashes(data / 'savedata').items():
        raise SystemExit('The first start has changed the saves.')
    # The original is in place. Give the usual Mac walk the settings of 3.0.0, which measured the chip but never tried the driver.
    upgrade = MAC and not saves and not old and not force_hd and 'CI' in os.environ
    if upgrade:
        settings.write_text('[Display]\r\nHD2D="1"\r\nHD2DMeasured="1 2 1 0 0 2"\r\n')
    limit = 2700 if force_hd else 120 if upgrade else 600
    code = run(start, ['--hidden', *(SHORT_WALK + SHORT_SHOTS if MAC else WALK + SHOTS)], limit, out)
    if code != 0:
        raise SystemExit('The game did not end.' if code is None else f'The game ended with {code}.')
    if MAC and os.environ.get('RECOMPLAUNCHER_DATA'):
        if not (data / 'cache').is_dir() or (data / 'savedata/shaders.bin').exists():
            raise SystemExit('The app did not keep its caches in the launcher cache folder.')
    if upgrade:
        log = (data / 'log.txt').read_text(errors='replace')
        first = re.search(r'its first picture after ([0-9.]+) s', log)
        print(*(line for line in log.splitlines() if 'First drawings:' in line or 'The start:' in line), sep='\n')
        choices = settings.read_text()
        if 'First drawings:' not in log or 'HD2D="0"' not in choices or 'HD2DSlow="2.000000"' not in choices:
            raise SystemExit('Expected the driver test to switch the earlier choice to flat.\n' + log)
        if not first or float(first[1]) >= 60:
            raise SystemExit('Expected the first flat picture in under a minute.\n' + log)
    places = [line.split(':')[0].strip() for line in (out / 'log.txt').read_text(errors='replace').splitlines() if 'pictures a second' in line]
    if len(set(places)) < 2 or (upgrade and 'The forest' not in places):
        raise SystemExit(f'The game did not get beyond {places}.')
    if program.suffix == '.AppImage' and not old:
        lose_folder(program, data, start, out, epic)
        be_listed(program, data, start['env'])
    compare(saves, data)
    return start


def lose_folder(program, data, start, out, epic):
    """Steam ends the game and what shows its folder at the same moment, and so does a computer that shuts down. Whenever that is, the game has
    to end well. And if only the folder is gone, the game goes on without it, also with Epic's library, which it loads later than itself."""
    log, forest = data / 'log.txt', out / 'shot_599.png'

    def said(words):
        return log.exists() and words in log.read_text(errors='replace')

    def begin(until, what, *options, **more):
        """The game and the process of its folder, as soon as there is something."""
        for file in (log, *out.glob('shot_*.png')):
            file.unlink(missing_ok=True)
        game = subprocess.Popen(**start | {'args': [*start['args'], '--hidden', *options, '--shots-to', out], 'stderr': subprocess.DEVNULL, 'env': start['env'] | more})
        late = time.monotonic() + 300
        while not until():
            if game.poll() is not None or time.monotonic() > late:
                end(game)
                raise SystemExit(f'The game does not get to {what}.\n' + log.read_text(errors='replace'))
            time.sleep(0.01)
        folder = beside(game, program)
        if len(folder) != 1:
            raise SystemExit(f'These processes show the folder of the AppImage: {folder}')
        return game, folder[0]

    def finish(game, what):
        code = game.wait(600)
        print(f'{what} the game ends with {code}.')
        if code != 0 or said('crashed') or not said('The program ends.'):
            raise SystemExit(log.read_text(errors='replace'))

    for until, what, *options in ((lambda: said(NAME), 'its first words'), (lambda: said('The start: '), 'its first picture'), (forest.exists, 'the forest', *WALK, *SHOTS)):
        game, folder = begin(until, what, *options)
        os.kill(folder, signal.SIGTERM)
        os.kill(game.pid, signal.SIGTERM)
        finish(game, f'With its folder, after {what},')
    for more in ({}, {'BEYOND_TEST_ONLINE_PAGES': '1'})[:1 + epic]:  # with that it loads the library at its start and reads all of it at its end, without a network
        game, folder = begin((out / 'shot_35.png').exists, 'its title', *WALK, *SHOTS, **more)
        place = Path(os.readlink(f'/proc/{game.pid}/exe')).parent
        os.kill(folder, signal.SIGKILL)
        finish(game, 'After a walk without its folder' + ", but with Epic's library," * bool(more))
        if more and not said('Online pages read.'):
            raise SystemExit("Epic's library is gone with the folder.\n" + log.read_text(errors='replace'))
        subprocess.run(['fusermount3', '-u', '-z', place], check=True)  # nobody else does that for a process that was killed
        place.rmdir()


# What GNOME's own reader says of an entry: its name, its picture, and what it would start. Nothing if it would not show it
READER = '''
import json, sys
from gi.repository import Gio, GLib
try:
    app = Gio.DesktopAppInfo.new_from_filename(sys.argv[1])
    print(json.dumps([app.get_name(), app.get_icon().to_string(), GLib.shell_parse_argv(app.get_commandline())[1], app.should_show()]))
except TypeError:
    print('[]')
'''


def be_listed(program, data, env):
    """The list of apps of a desktop has the AppImage after its first start, as long as the player wants that. Here somebody opens it without any
    option, in the home of the test."""
    entry, picture = (data.parent / place for place in ('applications/io.github.saschb2b.beyond.desktop', 'icons/hicolor/256x256/apps/io.github.saschb2b.beyond.png'))
    log, options = data / 'log.txt', data / 'savedata/options.ini'
    python = next((python for python in (sys.executable, '/usr/bin/python3') if subprocess.run([python, '-c', 'import gi'], stderr=subprocess.DEVNULL).returncode == 0), None)

    def read(what, program):
        """The files, after others have looked at them."""
        if shutil.which('desktop-file-validate'):
            subprocess.run(['desktop-file-validate', entry], check=True)
        if python:
            said = json.loads(subprocess.run([python, '-W', 'ignore', '-c', READER, entry], env=env, stdout=subprocess.PIPE, text=True, check=True).stdout)
            if said != ([NAME, str(picture), [str(program)], True] if program else []):
                raise SystemExit(f'{what}, GNOME reads {said} in the list of apps.')
        return [(file.read_bytes(), file.stat().st_mtime_ns) for file in (entry, picture)]

    def open_it(what, listed):
        log.unlink()
        game = subprocess.Popen([program], env={**env, 'SDL_VIDEODRIVER': 'offscreen', 'SDL_AUDIODRIVER': 'dummy'}, stderr=subprocess.DEVNULL, start_new_session=True)
        late = time.monotonic() + 300
        while not (log.exists() and 'The start: ' in log.read_text(errors='replace')):
            if game.poll() is not None or time.monotonic() > late:
                end(game)
                raise SystemExit(f'{what}, the game does not begin.')
            time.sleep(0.05)
        game.terminate()  # At its end it waits for what it does with the list
        code = game.wait(100)
        if code != 0 or (entry.exists(), picture.exists()) != (listed, listed):
            raise SystemExit(f'{what}, the list of apps is wrong. The game ended with {code}:\n' + log.read_text(errors='replace'))

    if entry.parent.exists() or picture.exists():
        raise SystemExit('A start with options has put something into the list of apps.')
    open_it('After the first start', True)
    first = read('After the first start', program)
    open_it('After the second start', True)
    if read('After the second start', program) != first:
        raise SystemExit('The second start has changed the entry in the list of apps.')
    old, program = program, program.parent / 'My "games" & $more' / 'It\'s \\ the ü `game`.AppImage'
    program.parent.mkdir()
    old.rename(program)
    read('When the file is gone', None)
    open_it('When the file was moved', True)
    read('When the file was moved', program)
    before = options.read_text() if options.exists() else ''
    options.write_text('[Preferences]\r\nAppList="0"\r\n' + before)
    for what in ('When the player does not want it', 'Still'):
        open_it(what, False)
    options.write_text(before)
    program.rename(old)
    program.parent.rmdir()
    print('The list of apps has the game when it should' + ('.' if python else ', but there is no python3-gi to read it as GNOME does.'))


def compare(saves, data):
    missing = lost(saves, data / 'savedata') if saves else []
    if missing:
        raise SystemExit('The saves have changed.\n' + '\n'.join(missing))


def one_byte_more(package, out):
    """A higher version for a test: this package again, and its program has one byte more."""
    newer = out / package.name
    if package.suffix == '.AppImage':
        newer.write_bytes(package.read_bytes() + b'\0')
        return newer
    with ZipFile(package) as old, ZipFile(newer, 'w') as new:
        for entry in old.infolist():
            new.writestr(entry, old.read(entry) + (b'\0' if Path(entry.filename).name in PROGRAMS else b''))
    return newer


def offer(package, out, version):
    """A release with this package on a GitHub of our own, github.py. Gives back its program, its version, that GitHub, and what the game has to know to ask it."""
    shutil.rmtree(out / 'next', ignore_errors=True)
    newer = unpack(package, out / 'next')
    version = version or version_of(newer)
    release = out / 'releases' / version
    release.mkdir(parents=True)
    shutil.copy(package, release)
    trust = out / 'certificates/authority.pem'
    github = subprocess.Popen([sys.executable, HERE / 'github.py', out / 'releases', '-', trust.parent, '8443'])
    while not (trust.parent / 'server.pem').exists():
        time.sleep(0.1)
    return newer, version, github, {'BEYOND_RELEASES': 'https://localhost:8443/repositories/1377115680/releases', 'CURL_CA_BUNDLE': str(trust)}


def update(program, package, out, start, version=None):
    """What a player presses: "Updates" in the main menu, and "Install", again and again until the list is there, because nobody knows how slow
    this computer is. The new program starts by itself with the same options. If it is the old one with one byte more, it would find itself.
    That is why github.py is gone then. Without a package it is GitHub itself that has this version."""
    newer, version, github, asked = offer(package, out, version) if package else (None, version, None, {})
    presses = ['40:1:44', '80:2:84', *(f'{step}:1:{step + 4}' for step in range(150, 36000, 50))]
    game = subprocess.Popen(**start | {  # The picture is only there if it takes too long, and shows what the page says then
        'args': [*start['args'], '--hidden', '--screen', '320x240', '--steps', '36000', '--input', ','.join(presses), '--shots', '700', '--shots-to', out],
        'stderr': subprocess.PIPE, 'text': True, 'env': start['env'] | asked})
    limit = threading.Timer(600, lambda: (where(game, 600, out), end(game)))
    limit.start()
    starts, plays = 0, False
    for line in game.stderr:
        print(line, end='', flush=True)
        starts += line.startswith(NAME)
        if starts == 2:
            if github:
                github.kill()
            plays = line.startswith('The start: ')
        if plays:
            break
    limit.cancel()
    end(game)
    if github:
        github.kill()
    if not plays or (program.read_bytes() != newer.read_bytes() if newer else version_of(program) != version):
        raise SystemExit(f'The program did not become {version}.')
    print(f'The program has become {version} and started again.')


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('package', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--version')
    parser.add_argument('--epic', action='store_true')
    parser.add_argument('--play', action='store_true')
    parser.add_argument('--force-hd', action='store_true')
    parser.add_argument('--original', type=Path)
    parser.add_argument('--saves', type=Path)
    parser.add_argument('--old', action='store_true')
    parser.add_argument('--update', nargs='*', type=Path)
    parser.add_argument('--online', metavar='VERSION')
    args = parser.parse_args()
    sys.stdout.reconfigure(line_buffering=True)
    out = args.out.resolve()
    out.mkdir(parents=True)
    program = unpack(args.package, out / 'package')
    if MAC:
        subprocess.run(['codesign', '--verify', '--strict', '--verbose', program.parents[2]], check=True)
    others = [['arch', '-x86_64']] if MAC and platform.machine() == 'arm64' else [['env', 'APPIMAGE_EXTRACT_AND_RUN=1']] if program.suffix == '.AppImage' else []
    for way in ([], *others):
        said = version_of(program, *way)
        print(' '.join([*way, program.name, 'is', said]))
        if args.version and said != args.version:
            raise SystemExit(f'It should be {args.version}.')
        if args.epic:
            plays_online(program, *way)
    if args.play or args.update is not None or args.online:
        start = play(program, out, args.original, args.saves, bool(args.old or args.update or args.online), args.epic, args.force_hd)
    if args.update == []:
        update(program, one_byte_more(args.package, out), out, start, '99.0.0')
    for package in args.update or ():
        update(program, package, out, start)
        compare(args.saves, data_of(program, out / 'home'))
    if args.online:
        update(program, None, out, start, args.online)
        compare(args.saves, data_of(program, out / 'home'))
    if args.package.suffix == '.exe':
        uninstall(program, said)


if __name__ == '__main__':
    main()
