"""What the tools behind beyond.py share: where things lie, the original game, places for heavy work, and one played game.

All checkouts (git worktrees) of a clone share one folder, .build/shared of the main one: the original game, the slots that keep a
shared PC usable, a cache of the compiler, and the program as it was before a change. BEYOND_SHARED names another folder."""
import contextlib
import fcntl
import functools
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
import urllib.request
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build'
sys.path[:0] = [folder for folder in (str(ROOT), str(ROOT / 'engine/tools')) if folder not in sys.path]
# How much heavy work of a kind may run on this PC at the same time. Games follow the number of processors, builds and people need the rest.
SLOTS = {'build': 3, 'game': max((os.cpu_count() or 4) * 3 // 8, 2), 'phone': 1, 'first': 2}
# PortMaster's package, which has the original game in it, and its checksum
PACKAGE = 'https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip'
CHECKSUM = 'cf13009f3f8f5578a17ca4a45de051ea1315280037f01434c187ebc9d9e91353'


class Problem(Exception):
    """Something that the caller can put right, told in a line or two."""


def git(*words, tree=ROOT):
    """What git answers, or nothing if it cannot."""
    done = subprocess.run(['git', '-C', str(tree), *map(str, words)], capture_output=True, text=True)
    return done.stdout.strip() if done.returncode == 0 else ''


@functools.cache
def shared():
    if os.environ.get('BEYOND_SHARED'):
        return Path(os.environ['BEYOND_SHARED']).resolve()
    common = Path(git('rev-parse', '--path-format=absolute', '--git-common-dir') or ROOT / '.git')
    return (common.parent if common.name == '.git' else ROOT) / '.build/shared'


TOLD = {}


def say(line, again=float('inf'), about=None):
    """To whoever waits for a tool. The same line, or another about the same, comes once, or once more after so many seconds."""
    now, about = time.monotonic(), about or line
    if about not in TOLD or now - TOLD[about] >= again:
        TOLD[about] = now
        print(line, file=sys.stderr, flush=True)


def free_place(files):
    for path in files:
        file = open(path, 'w')
        try:
            fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
            return file
        except OSError:
            file.close()
    return None


def queue_of(file):
    """How many wait for the lock of this file, if this system tells."""
    try:
        return sum('->' in line and f':{os.fstat(file.fileno()).st_ino} ' in line for line in Path('/proc/locks').read_text().splitlines())
    except OSError:
        return 0


@contextlib.contextmanager
def lock(name, places=1, folder=None, first=False):
    """Waits for one of so many places, or with `first` for one of a few more. Everybody on this PC takes the same ones, also from other checkouts.
    Who comes first is served first."""
    folder = folder or shared() / 'slots'
    folder.mkdir(parents=True, exist_ok=True)
    files = [folder / f'{one}{number}' for one, count in (('first', SLOTS['first'] * first), (name, places)) for number in range(1, count + 1)]
    reason = 'this checkout is being built already' if name == 'folder' else f'others on this PC use every place for "{name}"'
    since, served = time.monotonic(), threading.Event()
    with open(folder / f'{"first" if first else name}-queue', 'w') as queue:
        def tell():
            late = 10
            while not served.wait(late):
                say(f'waits, because {reason}. In the queue: {queue_of(queue) + 1}', 120, reason)
                late = 120

        threading.Thread(target=tell, daemon=True).start()
        try:
            fcntl.flock(queue, fcntl.LOCK_EX)
            while not (taken := free_place(files)):
                # Other tools draw for the same places, twice a second each. The first in this queue draws for all who stand behind it, too.
                time.sleep(0.5 / (1 + queue_of(queue)))
        finally:
            served.set()
    if time.monotonic() - since > 10 and threading.current_thread() is threading.main_thread():  # not for every one of many games
        print(f'goes on, after {time.monotonic() - since:.0f} s', file=sys.stderr, flush=True)
    with taken:
        yield


def has_room():
    """Whether there is memory for something heavy, if this system tells. If it runs short, whole programs are ended."""
    try:
        memory = dict(re.findall(r'(\w+): +(\d+)', Path('/proc/meminfo').read_text()))
        short = int(re.search(r'some avg10=(\d+)', Path('/proc/pressure/memory').read_text())[1])
    except OSError:
        return True
    return int(memory['MemAvailable']) > min(5 << 20, int(memory['MemTotal']) // 5) and short < 20


@contextlib.contextmanager
def slot(kind):
    """A place for a build, a game or the emulator of a phone. Nothing waits for new work inside of one. FIRST=1 has two places more for games. It is
    for what everybody waits for, like a repair of the common branch."""
    with lock(kind, SLOTS[kind], first=kind == 'game' and bool(os.environ.get('FIRST'))):
        late = time.monotonic() + 600
        while not has_room() and time.monotonic() < late:
            say('waits, because memory is short', 120)
            time.sleep(1)
        yield


def needs(*programs, why):
    missing = [name for name in programs if not shutil.which(name)]
    if missing:
        raise Problem(f'{why} needs {", ".join(missing)}, which this PC does not have. On Debian and Ubuntu: '
                      'apt install cmake ninja-build g++ ccache libsdl2-dev libegl-dev libgles-dev ffmpeg python3-pil')


def digest(path):
    with open(path, 'rb') as file:
        return hashlib.file_digest(file, 'sha256').hexdigest()


def download(address, path, checksum):
    """This file, loaded unless it lies there already. One with another checksum is refused, and if it has just come it does not stay."""
    if path.exists():
        if digest(path) != checksum:
            raise Problem(f'{path} is damaged. Delete it, then it is loaded again.')
        return path
    path.parent.mkdir(parents=True, exist_ok=True)
    part = path.with_suffix('.part')
    try:
        with urllib.request.urlopen(address, timeout=60) as answer, part.open('wb') as out:
            shutil.copyfileobj(answer, out)
        if digest(part) != checksum:
            raise Problem(f'{address} did not arrive whole. Try again.')
        part.replace(path)
    except OSError as error:
        raise Problem(f'{address} cannot be loaded: {error}') from None
    finally:
        part.unlink(missing_ok=True)
    return path


def original():
    """The folder with the original game, zeldadoi.port. It comes from PortMaster once for all checkouts and is checked."""
    if os.environ.get('BEYOND_ORIGINAL'):
        folder = Path(os.environ['BEYOND_ORIGINAL']).resolve()
        if not (folder / 'zeldadoi.port').is_file():
            raise Problem(f'BEYOND_ORIGINAL is {folder}, where there is no zeldadoi.port.')
        return folder
    folder = shared() / 'original'
    if (folder / 'zeldadoi.port').is_file() and (folder / 'game.droid').is_file():
        return folder
    with lock('original'):
        if (folder / 'zeldadoi.port').is_file() and (folder / 'game.droid').is_file():
            return folder  # somebody else has fetched it in the meantime
        print('fetches the original game from PortMaster, 46 MB, once', file=sys.stderr, flush=True)
        package = download(PACKAGE, shared().parent / 'port.zip', CHECKSUM)
        folder.mkdir(parents=True, exist_ok=True)
        part = folder / 'zeldadoi.part'
        with ZipFile(package) as archive, archive.open('zeldadoi/zeldadoi.port') as inside, part.open('wb') as out:
            shutil.copyfileobj(inside, out)
        with ZipFile(part) as archive:
            (folder / 'game.droid').write_bytes(archive.read('assets/game.droid'))
        part.replace(folder / 'zeldadoi.port')
    return folder


def fingerprint(folders, tree=ROOT):
    """A number that changes when a file in these folders does."""
    whole = hashlib.sha256()
    for name in sorted(git('ls-files', '--cached', '--others', '--exclude-standard', '--', *folders, tree=tree).splitlines()):
        path = tree / name
        whole.update(name.encode() + b'\0' + (path.read_bytes() if path.is_file() else b'gone') + b'\0')
    return whole.hexdigest()


def build(targets=(), jobs=3, tree=ROOT):
    """Brings the program of a checkout up to date, with the staging object in it. If nothing has changed since the last time that takes no
    place from others."""
    targets, notes = targets or ['beyond'], tree / 'build/built.json'
    now = {target: fingerprint(('engine', 'game', ':!*.md', *([':!engine/tests'] if target == 'beyond' else [])), tree) for target in targets}
    built = json.loads(notes.read_text()) if notes.exists() else {}
    if all(built.get(target) == now[target] for target in targets) and (tree / 'build/beyond').exists():
        return
    needs('cmake', 'ninja', 'c++', why='Building the engine')
    data = original()
    command = [sys.executable, '-B', str(tree / 'engine/tools/scene.py'), '--build', '--jobs', str(jobs)]
    if (data / 'game.droid').is_file():
        command += ['--original', str(data / 'game.droid')]
    for target in targets:
        command += ['--target', target]
    with lock('folder', folder=tree / 'build'), slot('build'):  # two builds in one folder would disturb each other
        say(f'builds {" ".join(targets)}, the log is {tree / "build/build.txt"}')
        done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    if done.returncode:
        raise Problem(f'The build failed, see {tree / "build/build.txt"}\n{done.stdout.strip()[-6000:]}')
    notes.write_text(json.dumps(built | now))


def heavy(command, limit=900, capture=False, kind='game', **settings):
    """Runs something that takes much of the PC in a free place, for at most so many seconds."""
    environment = dict(os.environ, BEYOND_ORIGINAL=str(original()), **settings.pop('environment', {}))
    pipes = {'stdout': subprocess.PIPE, 'stderr': subprocess.STDOUT, 'text': True, 'errors': 'replace'} if capture else {}
    with slot(kind):
        return subprocess.run(['timeout', str(limit), 'nice', *map(str, command)], env=environment, **pipes, **settings)


def played(folder, commands, steps, quality=3, seed=6, size='1280x960', shots=(), more=(), tree=ROOT):
    """Plays a staged game without a window. FOLDER is emptied first. It gets the saves, the pictures shot_STEP.png and log.txt."""
    from scene import NEEDS_EVERY_PICTURE, options
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    commands = sorted(commands, key=lambda command: int(command.split()[0]))
    (folder / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    (folder / 'options.ini').write_text(options(quality, 5))
    call = [tree / 'build/beyond', '--additions', tree / 'build/stage/beyond.pack', '--saves', folder, '--hidden', '--fast', '--seed', seed,
            '--screen', size, '--steps', steps, *more]
    if shots:
        call += ['--shots', ','.join(map(str, shots)), '--shots-to', folder]
    done = heavy([*call, original()], limit=300, capture=True)
    if done.returncode == NEEDS_EVERY_PICTURE and '--every-picture' not in more:
        return played(folder, commands, steps, quality, seed, size, shots, (*more, '--every-picture'), tree)
    (folder / 'log.txt').write_text(done.stdout)
    return done


def start_of(floor):
    """The commands that begin a new adventure on a floor. The village is 6, the night before the castle 0."""
    return ['2 play 0'] + ([f'16 floor {floor}'] if floor else [])
