"""beyond.py check: looks at what has changed in this checkout, runs what that needs, and says what is right, wrong or was left out.

What a change needs stands in one table, the section `checks` of docs/GUIDE.md."""
import contextlib
import fnmatch
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import clang
import guide
import rooms
import small_tests as small
from shared import BUILD, PLAYED, ROOT, Problem, alone_in, build, fingerprint, git, heavy, lock, note_down, original, shared, slot

OUT = BUILD / 'check'
GAME = ('engine', 'game', ':!*.md')  # what the program and its small tests are made of
DRIVERS = {'network': 'system_download', 'first_start': 'app_arrival', 'updates': 'app_updates', 'online': 'library_online'}
WITH_GAME = ('library_files', 'library_system', 'view_owners')  # tests that need the original game and no recordings
GITHUB = (('Clang 18', 'clang++', 'strict'), ('GCC 13', 'g++', 'strict-gcc'))  # the compilers of .github/workflows/ci.yml, each with its folder in build/


class LeftOut(Exception):
    """A check that cannot run here, with the reason."""


def base(given=None):
    """The commit with which the work of this checkout began: where it left origin/main, or the common branch of several agents, which
    `git config beyond.common NAME` names. Who has changed nothing since then stands on the common branch itself, and means all of its work."""
    names = [given] if given else ['origin/main', 'main', git('config', 'beyond.common')]
    found = [commit for name in names if name and (commit := git('merge-base', 'HEAD', name))]
    if not found:
        raise Problem(f'git knows no {given or "origin/main"} to compare with. Fetch it, or name another commit with --base.')
    found.sort(key=lambda commit: int(git('rev-list', '--count', commit)), reverse=True)
    return next((commit for commit in found if changed(commit)), found[0])


def behind(since):
    """What to say if origin/main has gone on since the commit with which something here is compared."""
    main, gone = git('rev-parse', '--verify', '--quiet', 'origin/main'), '0' * 40
    if main in ('', since) or git('merge-base', since, main) != since:
        return ''

    def states(*words):
        """(what is in a file, its name) of each line that git gives."""
        lines = (line.partition('\t') for line in git(*words, '--raw', '--no-abbrev', '--no-renames').splitlines())
        return [(state.split()[3], name) for state, _, name in lines]

    here, before = {*states('log', '--format=', '-m', 'HEAD')}, {*git('ls-tree', '-r', '--name-only', since).splitlines()}
    new = [name for state, name in states('diff', 'HEAD', main) if (name in before if state == gone else (state, name) not in here)]
    return (f'origin/main has gone on since then, to {git("log", "-1", "--format=%h %s", main)[:80]}. '
            + (f'New of it here: {", ".join(new[:3])}{f" and {len(new) - 3} more" if len(new) > 3 else ""}.' if new else
               'All of it has been here before. `git merge -s ours origin/main` tells git so, changes no file, and makes this comparison right.'))


def changed(since):
    """Every file that is not as it was in that commit, committed or not."""
    return sorted({*git('diff', '--name-only', since).splitlines(), *git('ls-files', '--others', '--exclude-standard').splitlines()})


def last(text, count=12):
    return [line.rstrip() for line in text.splitlines() if line.strip()][-count:]


# Every check gives back whether it is right, a line or more to show, and the text for its log.

def check_diff(since):
    done = subprocess.run(['git', '-C', str(ROOT), 'diff', '--check', since], capture_output=True, text=True)
    return done.returncode == 0, last(done.stdout), done.stdout


def check_clang(since):
    if not shutil.which('clang++'):
        raise LeftOut('there is no Clang on this PC (apt install clang). GitHub builds with it, and it refuses trifles that GCC lets pass. `strict` has it in Docker')
    count, wrong = clang.read(changed(git('merge-base', 'HEAD', 'origin/main') or since))
    own = changed(since or base())
    wrong = [line if any(name in own for name in re.findall(r'engine/[\w/]+\.\w+', line)) else f'{line} (nothing that this checkout has changed)' for line in wrong]
    return not wrong, wrong or [f'Clang takes what differs from origin/main, {count} files read now' if count else 'Clang has read what differs from origin/main, and took it'], '\n'.join(wrong)


def check_python(since):
    whole = (ROOT / 'platforms').is_dir()  # older checkouts of those who write the engine leave them out. `git sparse-checkout disable` brings them
    done = subprocess.run([sys.executable, '-m', 'unittest', 'discover' if whole else 'tests.host.test_harness'], cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    lines = last(done.stdout, 25) if done.returncode else last(done.stdout, 2)[:1]
    return done.returncode == 0, lines + ([] if whole else ['only those of the documents and tools, because this checkout has no platforms/']), done.stdout


def check_shell(since):
    scripts = [name for name in git('ls-files', '*.sh').splitlines() if (ROOT / name).is_file()]
    wrong = [line for name in scripts for line in subprocess.run(['bash', '-n', name], cwd=ROOT, capture_output=True, text=True).stderr.splitlines()]
    return not wrong, wrong[:20] or [f'{len(scripts)} scripts'], '\n'.join(wrong)


def check_build(since):
    build()
    return True, [], (BUILD / 'build.txt').read_text(errors='replace')


def tests_there(names=()):
    """The tests whose names begin so: those that need nothing, those that need the original game, and the others, which need the recordings,
    the network or a floor to be named."""
    alone, every = [*small.programs(), *small.SCRIPTS, *small.WITH_BUILD, 'online'], [path.stem for path in (ROOT / 'engine/tests').glob('*.cpp')]
    begins = lambda name: not names or any(name.startswith(word.partition(" ")[0]) for word in names)
    return [sorted(filter(begins, group)) for group in (alone, WITH_GAME, {*every} - {*alone, *WITH_GAME})]


def targets_for(names):
    programs = {DRIVERS.get(name, name) for name in names}
    return sorted(f'test_{name}' for name in programs if (ROOT / f'engine/tests/{name}.cpp').is_file())


def small_ones(targets):
    """Those of these targets of CMake that are small tests and need nothing. The others need words of their own."""
    return [name for name in tests_there()[0] if f'test_{name}' in targets]


def small_tests(names=()):
    """The small tests of the engine, and those that need only the original game. Gives back whether all are right, and what they said."""
    alone, chosen, _ = tests_there(names)
    reference = BUILD / 'tests/reference'
    if chosen:
        shutil.rmtree(reference, ignore_errors=True)
        reference.mkdir(parents=True)
        for link in ('game', 'original'):
            (reference / link).symlink_to(original())
    # Keep the caller's prefixes and explicit room lists. The full name asks for every room.
    small_names = [word for word in names if any(name.startswith(word.partition(' ')[0]) for name in (*alone, 'view_owners'))]
    done = None
    if alone or 'view_owners' in chosen:
        done = heavy([sys.executable, ROOT / 'engine/tools/small_tests.py', BUILD, *small_names, '--game', reference], limit=1800, capture=True)
    right, text = done is None or done.returncode == 0, done.stdout if done else ''
    for name in chosen:
        if name == 'view_owners':
            continue
        folder = BUILD / 'tests' / name
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        done = heavy([BUILD / f'test_{name}', reference, folder], capture=True, environment={'SDL_VIDEODRIVER': 'offscreen', 'SDL_AUDIODRIVER': 'dummy'})
        right &= done.returncode == 0
        text += f'{"BAD" if done.returncode else "ok":4}{name:24}{last(done.stdout, 1)[0]}\n' + ('  ' + '\n  '.join(last(done.stdout, 40)) + '\n' if done.returncode else '')
    return right, text


def check_tests(since):
    build(['all'])
    right, text = small_tests()
    return right, ['all small tests are right'] if right else last(text, 40), text


def check_names(since):
    done = heavy([sys.executable, '-B', ROOT / 'engine/tests/native_together.py'], capture=True)
    return done.returncode == 0, last(done.stdout, 12) if done.returncode else ['no name in a script is in the way of another'], done.stdout


def check_strict(since, targets=()):
    """Everything and all small tests, or only these targets of CMake. Those that are small tests run, too."""
    if not shutil.which('docker') or subprocess.run(['docker', 'info'], capture_output=True).returncode:
        raise LeftOut('no Docker here. GitHub builds with Clang 18 and GCC 13, which refuse things that other compilers take')
    file = ROOT / 'tools/strict.Dockerfile'
    made = subprocess.run(['docker', 'build', '--quiet', '-t', 'doi-strict', '-'], stdin=file.open(), capture_output=True, text=True)
    if made.returncode:
        raise LeftOut('the image of tools/strict.Dockerfile cannot be made: ' + ' '.join(last(made.stderr, 2)))
    cache, wrong, said = shared() / 'strict-cache', [], ''
    names = small_ones(targets)
    for name, compiler, folder in GITHUB:
        out = BUILD / folder
        for place in (out, cache):
            place.mkdir(parents=True, exist_ok=True)
        # When this process ends, whatever ends it, the pipe does too. Then everything in the container is killed, or it would go on by itself.
        script = (f'exec 3<&0; (cat <&3 > /dev/null; kill -9 -1) & cmake -S engine -B /work -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER={compiler} -DCMAKE_CXX_COMPILER_LAUNCHER=ccache '
                  f'-DCMAKE_C_COMPILER_LAUNCHER=ccache && ninja -C /work -j4 -k 0 {" ".join(targets)}'
                  + (f' && python3 -B engine/tools/small_tests.py /work {" ".join(names)}' if names or not targets else ''))
        ours, here = os.pipe()
        with lock('folder', folder=out), slot('build'), open(here, 'w'), open(ours) as pipe:
            done = subprocess.run(['timeout', '3600', 'docker', 'run', '--rm', '--interactive', '--cpus', '4', '--memory', '5g', '--user', f'{os.getuid()}:{os.getgid()}',
                                   '-e', 'HOME=/tmp', '-e', 'CCACHE_DIR=/cache', '-e', 'CCACHE_MAXSIZE=5G', '-e', 'CCACHE_NOHASHDIR=1',
                                   '-v', f'{ROOT}:/src:ro', '-v', f'{out}:/work', '-v', f'{cache}:/cache', '-w', '/src', 'doi-strict', 'bash', '-c', script],
                                  stdin=pipe, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        said += f'{name}\n{done.stdout}\n'
        if done.returncode:
            lines = sorted({line.replace('/src/', '') for line in done.stdout.splitlines() if re.search(r'\berror: |^BAD', line)})
            wrong += [f'{name}: {line}' for line in lines[:20] or last(done.stdout)]
    return not wrong, wrong or ['both compilers of GitHub take everything'], said


def check_same(since):
    count, wrong = rooms.same(())
    return not wrong, wrong[:6] or [f'{count} games, also with fingers on a phone, and the view changes none of them'], '\n'.join(wrong)


def check_twice(since):
    count, wrong = rooms.twice()
    return not wrong, wrong[:6] or [f'{count} pictures, each of them the same when it is taken again'], '\n'.join(wrong)


def check_cost(since):
    from before import program
    told, above, more = rooms.cost((), older=program(since))
    return not above, above or [f'below {", ".join(map(str, rooms.LIMITS.values()))} reads in the title and on the floors 0, 1, 6 and 10', *more], '\n'.join(told)


def check_tour(since):
    done = heavy([sys.executable, ROOT / 'engine/tools/tour.py'], limit=7200, capture=True, kind='long')  # a quarter of an hour alone, an hour among others
    return done.returncode == 0, last(done.stdout, 30 if done.returncode else 1), done.stdout


def check_rules(since):
    count, wrong = rooms.rules()
    done = heavy([sys.executable, '-B', ROOT / 'engine/tests/rules.py', BUILD / 'beyond', BUILD / 'stage/beyond.pack', original()], capture=True)
    *broken, total = done.stdout.splitlines() or ['']
    wrong += broken if done.returncode == 0 or broken else [f'engine/tests/rules.py: {total}']
    return not wrong, wrong[:20] or [f'{count} rules of the interface, 0 wrong', f'{total.split(",")[0]} of the game, 0 broken'], '\n'.join(wrong)


def check_gallery(since):
    import tell
    import world
    from before import program
    told, older = rooms.gallery((), kinds=True), program(since)
    wrong = rooms.unfinished(told)
    if wrong:
        return False, wrong, '\n'.join(told)
    areas, pictures, wrong = world.make(older, BUILD / 'gallery')
    seen, places = tell.make(BUILD / 'world/rooms', older / 'build/world/rooms')
    look = ['look at', *map(str, pictures), *(line for line in areas if line.endswith((world.FURTHER, world.NEW)) or 'changed' in line), *seen, *map(str, places)]
    return not wrong, wrong or look, '\n'.join(told + areas + seen)


def check_cases(since):
    places = [Path(place) for place in (os.environ.get('BEYOND_REFERENCE'), ROOT / '.build/reference', shared().parent / 'own-reference') if place]
    place = next((place for place in places if (place / 'cases').is_dir()), None)
    if not place:
        raise LeftOut('the recordings of GameMaker\'s player are not here (engine/docs/TESTS.md)')
    command = [sys.executable, ROOT / 'engine/tools/check.py', '--reference', place, '--program', BUILD / 'beyond', '--with=--interpret', '--keep', OUT / 'cases',
               '--jobs', '4', 'language', 'lists', 'probe', 'trace', 'tour', 'walk']
    done = heavy(command, limit=3600, capture=True, kind='long', environment={'SDL_VIDEODRIVER': 'offscreen', 'SDL_AUDIODRIVER': 'dummy'})
    return done.returncode == 0, last(done.stdout, 30 if done.returncode else 1), done.stdout


# In the order in which they are told, with the folders that they depend on. Those that play and those that play for long begin when the program is built, beside
# each other and beside its tests. Each of these kinds has one place for all of it, and so has a build with its tests.
CHECKS = {
    'diff': (check_diff, ('.',)), 'clang': (check_clang, ('engine',)), 'python': (check_python, ('.',)), 'shell': (check_shell, ('*.sh',)), 'build': (check_build, GAME),
    'names': (check_names, PLAYED), 'tests': (check_tests, GAME), 'strict': (check_strict, GAME), 'same': (check_same, PLAYED), 'twice': (check_twice, PLAYED), 'cost': (check_cost, GAME), 'tour': (check_tour, PLAYED),
    'rules': (check_rules, GAME), 'gallery': (check_gallery, PLAYED), 'cases': (check_cases, GAME),
}
FIRST, BUILDING, LONG = ('diff', 'clang', 'python', 'shell'), ('build', 'tests', 'strict'), ('tour', 'gallery', 'cases')


def needed(files):
    """What the table of the guide says about these files: names of checks, and what somebody has to look at."""
    names, looks = {'diff', 'python'} if files else set(), []
    for patterns, wanted, look in guide.checks():
        if any(fnmatch.fnmatch(name, pattern) for name in files for pattern in patterns):
            names.update(wanted)
            if look and look not in looks:
                looks.append(look)
    return [name for name in CHECKS if name in names], looks


def left_to_github(names):
    """What takes long and GitHub does all the same is not done on a PC that several share. Gives back the others, and what to say."""
    if 'strict' not in names or not git('config', 'beyond.common'):
        return names, []
    return [name for name in names if name != 'strict'], ['`strict` is left out: several work on this PC, and GitHub builds with GCC for the request and with both compilers on `main`. `check strict` does it here.']


def noted():
    """The checks that were right, each with the number of the files that it saw"""
    notes = OUT / 'done.json'
    return json.loads(notes.read_text()) if notes.exists() else {}


def unseen(since):
    """The checks that the changes since then need, and that were not right on exactly these files"""
    names, known = left_to_github(needed(changed(since))[0])[0], noted()
    now = {folders: fingerprint(folders) for folders in {CHECKS[name][1] for name in names}}
    return [name for name in names if known.get(name) != now[CHECKS[name][1]]]


def run(names, since, again):
    """Runs these checks. True if none is wrong. What was right and has not changed since then is not done once more."""
    OUT.mkdir(parents=True, exist_ok=True)
    done, speak = {}, threading.Lock()

    def tell(name, verdict, seconds, lines):
        with speak:
            print(f'{verdict:9} {name:8} {seconds:5.0f} s  ' + '\n             '.join(lines), flush=True)

    def was_right(name):
        return not again and noted().get(name) == fingerprint(CHECKS[name][1])

    def one(name):
        check, folders = CHECKS[name]
        now, start = fingerprint(folders), time.monotonic()
        if was_right(name):
            done[name] = 'right'
            return tell(name, 'right', 0, ['nothing has changed since it was right'])
        try:
            if done.get('build', 'right') != 'right' and folders in (GAME, PLAYED):
                raise LeftOut('the build failed')
            right, lines, log = check(since)
        except (LeftOut, Problem) as reason:
            right, lines, log = None if isinstance(reason, LeftOut) else False, str(reason).splitlines(), str(reason)
        (OUT / f'{name}.txt').write_text(log)
        done[name] = 'left out' if right is None else 'right' if right else 'wrong'
        same = right and fingerprint(folders) == now
        with speak:  # read again, because another `check` may run beside this one
            note_down(OUT / 'done.json', json.dumps({**noted(), name: now if same else ''}))
        tell(name, done[name], time.monotonic() - start, lines)

    for name in FIRST:
        if name in names:
            one(name)
    others, built = [name for name in names if name not in FIRST], threading.Event()
    if 'build' not in others:
        built.set()

    def play(line, names):
        """All of these in one place, for which one waits much longer on a busy PC than for a check"""
        built.wait()
        new = [name for name in names if not was_right(name)]
        for name in names:
            if name not in new:
                one(name)
        if {'cost', 'gallery'} & {*new} and done.get('build', 'right') == 'right':  # they compare. Nothing is built in the place of a game
            from before import program
            with contextlib.suppress(Problem):  # which they tell themselves
                program(since)
        with slot(line) if new else contextlib.nullcontext():
            for name in new:
                one(name)

    def build_all(names):
        """The program and its tests in one place, then `strict`, which takes one itself for each of its compilers: nobody waits for more of somebody else."""
        ours = [name for name in names if name != 'strict']
        is_new = not all(map(was_right, ours))
        try:
            with alone_in(BUILD) if is_new else contextlib.nullcontext(), slot('build') if is_new else contextlib.nullcontext():
                for name in ours:
                    one(name)
                    built.set()
        finally:
            built.set()  # or nobody else would ever begin
        if 'strict' in names:
            one('strict')

    with ThreadPoolExecutor(3) as pool:
        lanes = [pool.submit(play, 'short', [name for name in others if name not in BUILDING + LONG]), pool.submit(play, 'long', [name for name in others if name in LONG]),
                 pool.submit(build_all, [name for name in others if name in BUILDING])]
        for lane in lanes:
            lane.result()
    return done


def main(names, since=None, again=False, everything=False):
    since = base(since)
    files = changed(since)
    wanted, looks = needed(files)
    wanted, said = left_to_github(wanted)
    if names or everything:
        wanted, said, looks = [name for name in CHECKS if name in names or everything], [], []
    print(f'{len(files)} files changed since {git("log", "-1", "--format=%h %s", since)[:80]}', *filter(None, [behind(since)]), *said, sep='\n')
    if not wanted:
        print('That needs no check.' if files else 'If the work has been merged already, name the commit before it with --base.')
        return 0
    if os.environ.get('HAS_PLACE'):
        print('All of this keeps the place in which it was started. Without one it takes a place for a build with its tests and gives it back.')
    print('runs', *wanted, flush=True)
    done = run(wanted, since, again)
    wrong, left = [[name for name in wanted if done.get(name) == verdict] for verdict in ('wrong', 'left out')]
    print(f'{len(wanted) - len(wrong) - len(left)} right' + (f', wrong: {", ".join(wrong)}' if wrong else '') + (f', left out: {", ".join(left)}' if left else '')
          + '. Logs in build/check')
    if looks:
        print('No program sees this, look yourself:', *looks, sep='\n  ')
    return 1 if wrong else 0
