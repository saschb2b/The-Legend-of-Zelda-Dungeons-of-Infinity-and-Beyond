"""Lets the Clang of this PC read what has changed in the engine. GitHub builds with Clang, and it refuses trifles that GCC lets pass: a name
that hides another one, a constant that nobody uses, an int where a size_t is due. It makes nothing, so it takes seconds, and what was
right once is remembered for all checkouts of this PC. `beyond.py strict` asks the very compiler of GitHub, for everything."""
import hashlib
import json
import re
import shlex
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from hidden import hidden
from shared import BUILD, ROOT, build, shared

ENGINE = ROOT / 'engine'


def commands():
    """How each file of the engine is compiled in build/: {its path from the top of the repository: (folder, words of the command)}."""
    told = subprocess.run(['ninja', '-C', str(BUILD), '-t', 'compdb'], capture_output=True, text=True).stdout
    found = {}
    for unit in json.loads(told or '[]'):
        path = (Path(unit['directory']) / unit['file']).resolve()
        if path.suffix == '.cpp' and path.is_relative_to(ENGINE):
            found.setdefault(str(path.relative_to(ROOT)), (unit['directory'], shlex.split(unit['command'])))
    return found


def flags(words):
    """What of a command says how to read a file: everything but the compiler, the file and where the results go."""
    kept, skip = [], False
    compiler = next(at for at, word in enumerate(words) if re.search(r'(^|/)(c\+\+|g\+\+|clang\+\+)[-\d]*$', word))
    for word in words[compiler + 1:]:
        if skip:
            skip = False
        elif word in ('-o', '-MF', '-MT'):
            skip = True
        elif word not in ('-c', '-MD') and not word.endswith('.cpp'):
            kept.append(word)
    return kept


def readers(headers, sources):
    """For every header a source file that reads it: its own one, or the nearest that includes it."""
    includes = {}
    for path in (path for ending in ('h', 'cpp') for path in sorted(ENGINE.rglob(f'*.{ending}'))):
        for name in re.findall(r'^#include "(.+)"', path.read_text(encoding='utf-8', errors='replace'), re.M):
            includes.setdefault(f'engine/{name}', []).append(str(path.relative_to(ROOT)))
    found = {}
    for header in headers:
        ways, seen = [header], set()
        if header[:-1] + 'cpp' in sources:
            ways = [header[:-1] + 'cpp']
        while ways and header not in found:
            name = ways.pop(0)
            if name in sources:
                found[header] = name
            elif name not in seen:
                seen.add(name)
                ways += includes.get(name, [])
    return found


def read(files):
    """Reads these files of the engine. Gives back how many were read now, and what is wrong with them, a line each."""
    files = [name for name in files if name.startswith('engine/') and name.endswith(('.h', '.cpp')) and (ROOT / name).is_file()]
    known = commands() if (BUILD / 'build.ninja').exists() else {}
    if any(name.endswith('.cpp') and name not in known for name in files):
        build(['build.ninja'])  # it has not heard of a new file yet. This makes nothing
        known = commands()
    wanted = {name: [] for name in files if name in known}
    for header, source in readers([name for name in files if name.endswith('.h')], known).items():
        wanted.setdefault(source, []).append(header)
    memory = shared() / 'clang'
    memory.mkdir(parents=True, exist_ok=True)
    version = subprocess.run(['clang++', '--version'], capture_output=True, text=True).stdout

    def one(source):
        folder, words = known[source]
        words = flags(words)
        own = {source, source[:-3] + 'h', *wanted[source]}
        text = ''.join((ROOT / name).read_text(encoding='utf-8', errors='replace') for name in sorted(own) if (ROOT / name).is_file())
        mark = memory / hashlib.sha256('\0'.join([version, ' '.join(words).replace(str(ROOT), ''), source, text]).encode()).hexdigest()[:32]
        if mark.exists():
            return None
        done = subprocess.run(['nice', 'clang++', '-fsyntax-only', '-fno-color-diagnostics', *words, str(ROOT / source)], cwd=folder, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True, errors='replace')
        if done.returncode == 0:
            mark.touch()
            return []
        return [line.replace(f'{ROOT}/', '') for line in done.stdout.splitlines() if ' error: ' in line] or [f'{source}: {done.stdout[-600:]}']

    with ThreadPoolExecutor(4) as pool:
        told = [lines for lines in pool.map(one, sorted(wanted)) if lines is not None]
    return len(told), sorted({*hidden(ENGINE), *(line for lines in told for line in lines)})
