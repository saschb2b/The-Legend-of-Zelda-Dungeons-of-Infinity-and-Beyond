"""What the tools behind beyond.py share: where things lie, the original game, places for heavy work, and one played game.

All checkouts (git worktrees) of a clone share one folder, .build/shared of the main one: the original game, the slots that keep a
shared PC usable, a cache of the compiler, and the program as it was before a change. BEYOND_SHARED names another folder."""
import collections
import contextlib
import fcntl
import functools
import hashlib
import itertools
import json
import os
import queue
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
# How much heavy work may run on this PC at the same time: the places of each line in which one waits. They follow the number of processors. Something long
# never has all places for games, and something short does not wait behind it.
GAMES, BUILDERS = (max((os.cpu_count() or 4) * part // 16, least) for part, least in ((10, 2), (5, 1)))
BUILDS = [f'build{number}' for number in range(1, BUILDERS + 1)]
LINES = {
    'short': [f'game{number}' for number in range(GAMES, GAMES // 4, -1)], 'long': [f'game{number}' for number in range(1, GAMES // 2 + 1)],
    'build': BUILDS, 'work': ('work1', 'work2'), 'phone': ('phone1',),
    # what everybody waits for
    'first': ['first1', 'first2', *(f'game{number}' for number in range(GAMES, 0, -1))], 'first-build': ('first-build', *BUILDS),
}
ROWS, KEEPS = max(len(LINES['short']) * 2 // 3, 2), 600  # games of one long check beside each other, and the seconds after which a row lines up again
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


def near(path):
    """The name of a file from here, if that is shorter"""
    return min(str(path), os.path.relpath(path), key=len)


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
def lock(name, places=(), folder=None, turns=False):
    """Waits for one of these places, or for the only one if none are named. Everybody on this PC takes the same ones, also from other checkouts. Who comes
    first is served first. With `turns` only one of a checkout stands in the line at a time, and what else it has started waits behind that: a single
    picture does not wait behind twenty of somebody else."""
    reason = 'this checkout is being built already' if folder else f'others on this PC use every place of the line "{name}"'
    folder = folder or shared() / 'slots'
    folder.mkdir(parents=True, exist_ok=True)
    files = [folder / place for place in places or [f'{name}1']]
    since, served = time.monotonic(), threading.Event()
    with open(folder / f'{name}-of-{ROOT.name}', 'w') if turns else contextlib.nullcontext() as turn, open(folder / f'{name}-queue', 'w') as line:
        def tell():
            late = 10
            while not served.wait(late):
                say(f'waits, because {reason}. In the queue: {sum(map(queue_of, filter(None, (turn, line)))) + 1}', 120, reason)
                late = 120

        threading.Thread(target=tell, daemon=True).start()
        try:
            for one in filter(None, (turn, line)):
                fcntl.flock(one, fcntl.LOCK_EX)
            while not (taken := free_place(files)):
                time.sleep(0.05)  # the first of every other line looks as often
        finally:
            served.set()
        fcntl.flock(line, fcntl.LOCK_UN)
        if turn:
            time.sleep(0.2)  # whoever sleeps in the line wakes up first, then the next one of this checkout gets in
    if time.monotonic() - since > 10 and threading.current_thread() is threading.main_thread():  # not for every one of many games
        print(f'goes on, after {time.monotonic() - since:.0f} s', file=sys.stderr, flush=True)
    with taken:
        yield


def has_room():
    """Whether there is memory for something heavy, if this system tells. If it runs short, whole programs are ended."""
    try:
        memory = dict(re.findall(r'(\w+): +(\d+)', Path('/proc/meminfo').read_text()))
    except OSError:
        return True
    return int(memory['MemAvailable']) > min(5 << 20, int(memory['MemTotal']) // 5)


MINE = threading.local()


def has_place():
    """Whether this thread works in a place already, or all of this program does, because what has started it stands in one."""
    return bool(os.environ.get('HAS_PLACE')) or getattr(MINE, 'place', False)


@contextlib.contextmanager
def slot(kind='short'):
    """A place in one of LINES. What is done in it does not wait again. FIRST=1 has some more places. It is for what everybody waits for, like a repair of
    the common branch."""
    if has_place():
        yield
        return
    if os.environ.get('FIRST'):
        kind = {'build': 'first-build', 'short': 'first', 'long': 'first'}.get(kind, kind)
    with lock(kind, LINES[kind], turns=True):
        late = time.monotonic() + 120  # it has the place already, and others wait for that
        while not has_room() and time.monotonic() < late:
            say('waits, because memory is short', 120)
            time.sleep(1)
        MINE.place = True
        try:
            yield
        finally:
            MINE.place = False


@contextlib.contextmanager
def alone_in(folder):
    """One build at a time in the folder of a checkout. Whoever wants to build and to test in one place takes this first: nobody keeps a place while
    somebody else is in the folder. In it one is alone already."""
    if getattr(MINE, 'folder', None) == folder:
        yield
        return
    with lock('folder', folder=folder):
        MINE.folder = folder
        try:
            yield
        finally:
            MINE.folder = None


def everywhere(work, jobs):
    """Many short games, in rows that keep their places for some minutes: on a busy PC one waits for a place much longer than a game takes. Who has a place
    already is one of the rows. Gives back in their order what comes of the jobs. Once a minute it says how far it is."""
    left, told, results, wrong = collections.deque(enumerate(jobs)), queue.SimpleQueue(), {}, None
    total, to_come, rows, guard = len(left), len(left), collections.Counter(), threading.Lock()

    def rest():
        with contextlib.suppress(IndexError):
            while True:
                yield left.popleft()

    def one(number, job):
        try:
            told.put((number, work(job), None))
        except BaseException as problem:
            told.put((number, None, problem))

    def row():
        try:
            with slot():
                with guard:
                    rows.update(waits=-1, plays=1)
                line_up()
                late = time.monotonic() + KEEPS
                for number, job in rest():
                    one(number, job)
                    if time.monotonic() >= late:
                        break
            with guard:
                rows.update(plays=-1)
            line_up()
        except OSError as problem:  # there are no places here
            told.put((None, None, problem))

    def line_up():
        """One row waits at a time. What else this checkout has started gets its turn between two of them."""
        with guard:
            if not left or rows['waits'] or rows['plays'] >= ROWS:
                return
            rows.update(waits=1)
        threading.Thread(target=row, daemon=True).start()  # one that still waits when all is done does so until this program ends

    if has_place():
        rows.update(plays=1)
    if not os.environ.get('HAS_PLACE'):
        line_up()
    while to_come:
        for number, job in itertools.islice(rest(), has_place()):
            one(number, job)
        number, results[number], problem = told.get()
        to_come -= number is not None
        if problem:
            wrong = wrong or problem
            to_come -= sum(1 for _ in rest())  # nobody begins with the others any more
        elif to_come:
            say(f'{total - to_come} of {total} are done', 60, 'everywhere')
    if wrong:
        raise wrong
    return [results[number] for number in range(total)]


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


PLAYED = ('engine', 'game', ':!*.md', ':!engine/tests', ':!engine/catalogue')  # what the game that one plays is made of


def fingerprint(folders, tree=ROOT):
    """A number that changes when a file in these folders does."""
    whole = hashlib.sha256()
    for name in sorted(git('ls-files', '--cached', '--others', '--exclude-standard', '--', *folders, tree=tree).splitlines()):
        path = tree / name
        whole.update(name.encode() + b'\0' + (path.read_bytes() if path.is_file() else b'gone') + b'\0')
    return whole.hexdigest()


def note_down(path, contents):
    """Writes a file that somebody may be reading, a text or bytes. Whoever does gets the old one or the new one, never half of it."""
    new = path.with_name(f'{path.name}-{os.getpid()}-{threading.get_ident()}')
    new.write_bytes(contents.encode() if isinstance(contents, str) else contents)
    new.replace(path)


def mark_of(path):
    """Size and time of a file. A note that says them, too, is about this very file. Whoever brings the note alone, from another PC for example, brings nothing."""
    there = path.stat() if path.exists() else None
    return f'{there.st_size} {there.st_mtime_ns}' if there else ''


def build(targets=(), jobs=3, tree=ROOT):
    """Brings the program of a checkout up to date, with the staging object in it. If nothing has changed since the last time that takes no
    place from others."""
    targets, program, notes = targets or ['beyond'], tree / 'build/beyond', tree / 'build/built.json'

    def state():
        return {target: fingerprint(PLAYED if target == 'beyond' else ('engine', 'game', ':!*.md'), tree) for target in targets}

    def built():
        told = json.loads(notes.read_text()) if notes.exists() else {}
        return told if told.pop('program', '') == mark_of(program) else {}

    def is_done():
        return program.exists() and built().items() >= state().items()
    if is_done():
        return
    needs('cmake', 'ninja', 'c++', why='Building the engine')
    data = original()
    # It has the same share of the processors as a game. With less of them it would only keep its place for longer.
    command = ['nice', '-n', '2', sys.executable, '-B', str(tree / 'engine/tools/scene.py'), '--build', '--jobs', str(jobs)]
    if (data / 'game.droid').is_file():
        command += ['--original', str(data / 'game.droid')]
    for target in targets:
        command += ['--target', target]
    free = targets == ['build.ninja']  # to prepare a build takes some seconds, and one waits many minutes for a place. scene.py lets nobody into a folder in use
    with contextlib.nullcontext() if free else alone_in(tree / 'build'):
        if is_done():  # by whoever was first
            return
        with contextlib.nullcontext() if free else slot('build'):
            now, before = state(), built()  # it may have changed while this has waited
            if 'all' in targets:
                now['beyond'] = fingerprint(PLAYED, tree)  # the game is one of them
            say(f'builds {" ".join(targets)}, the log is {tree / "build/build.txt"}')
            done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        if done.returncode:
            raise Problem(f'The build failed, see {tree / "build/build.txt"}\n{done.stdout.strip()[-6000:]}')
        note_down(notes, json.dumps((built() or before) | now | {'program': mark_of(program)}))


def heavy(command, limit=900, capture=False, kind='short', **settings):
    """Runs something that takes much of the PC in a free place, for at most so many seconds."""
    environment = dict(os.environ, BEYOND_ORIGINAL=str(original()), HAS_PLACE='1', **settings.pop('environment', {}))
    pipes = {'stdout': subprocess.PIPE, 'stderr': subprocess.STDOUT, 'text': True, 'errors': 'replace'} if capture else {}
    with slot(kind):
        return subprocess.run(['timeout', str(limit), 'nice', '-n', '19' if kind == 'work' else '2', *map(str, command)], env=environment, **pipes, **settings)


def played(folder, commands, steps, quality=3, seed=6, size='1280x960', shots=(), more=(), tree=ROOT):
    """Plays a staged game without a window. FOLDER is emptied first. It gets the saves, the pictures shot_STEP.png and log.txt."""
    from scene import NEEDS_EVERY_PICTURE, fill_memory, options
    fill_memory()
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
