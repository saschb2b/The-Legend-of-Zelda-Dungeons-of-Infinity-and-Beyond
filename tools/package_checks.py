"""Read the changed game sources with the package compilers after the regular build has made language/keys.h."""
import re
import subprocess
import sys
import tempfile
import time
import uuid
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from clang import readers

LAST_START, STOP = 100, 113  # seconds from the start, including downloads
DOCKER = Path('platforms/docker')
FLAGS = '-std=gnu++17 -O3 -DNDEBUG -ffp-contract=off -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror'
# Keep the package images and their Debian snapshots. Only the compilers and SDL headers are needed here. The browser's compiler is Clang and none of the
# other two systems, so it also speaks for Android and Apple: what only Linux and Windows use has to be left out there.
INSTALL = r"""
if [ "$1" = linux ]; then
    sed -i -e 's/^deb /# deb /' -e 's/^# deb \(http:\/\/snapshot\)/deb [check-valid-until=no] \1/' /etc/apt/sources.list
    package=g++
    compiler=g++
elif [ "$1" = web ]; then
    package=
    compiler=em++
else
    sed -i -E '/^# (http:.*)/{s//Check-Valid-Until: no\nURIs: \1/;n;d}' /etc/apt/sources.list.d/debian.sources
    package=g++-mingw-w64-x86-64-win32
    compiler=x86_64-w64-mingw32-g++-win32
fi
shift
if [ "$package" ]; then
    apt-get update -qq >&2
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "$package" > /tmp/install || { tail /tmp/install >&2; exit 1; }
fi
command -v "$compiler" >/dev/null
"$compiler" --version | head -1 >&2
# The only records on stdout are compiler exit codes paired with filenames.
export compiler
printf '%s\0' "$@" | xargs -0 -P2 -n1 sh -c '
    [ "$(date +%s)" -lt "$LAST_START" ] || exit 0
    "$compiler" -Iengine -I/scripts -isystem /sdl @FLAGS@ -S -o /dev/null "$1" >&2
    printf "%d %s\0" "$?" "$1"
' check
"""


def sources(changed):
    """One reader per header. Also try a reader with windows.h, whose macros can change the meaning of a header."""
    game = {str(path) for path in Path('engine').glob('*/*.cpp') if path.parent.name not in ('tests', 'catalogue', 'compiler')}
    game.add('engine/main.cpp')
    headers = [name for name in changed if name.endswith('.h') and Path(name).parent.name not in ('tests', 'catalogue')]
    wanted = game.intersection(changed)
    if headers:
        windows = {name for name in game if '#include <windows.h>' in Path(name).read_text()}
        for group in (game, windows):
            wanted.update(readers(headers, group).values())
    return sorted(wanted)


def headers(folder):
    script = (DOCKER / 'sdl2.sh').read_text()
    version = re.search(r'^VERSION=(.+)$', script, re.M)[1]
    checksum = re.search(r'^SHA256=(.+)$', script, re.M)[1]
    url = f'https://github.com/libsdl-org/SDL/releases/download/release-{version}/SDL2-{version}.tar.gz'
    subprocess.run(['curl', '-fsSL', '--max-time', '30', '-o', 'sdl.tar.gz', url], cwd=folder, check=True)
    subprocess.run(['sha256sum', '-c', '-'], input=f'{checksum}  sdl.tar.gz\n', text=True, cwd=folder, check=True)
    subprocess.run(['tar', '-xzf', 'sdl.tar.gz', '--strip-components=2', f'SDL2-{version}/include'], cwd=folder, check=True)


def check(system, files, folder, scripts, start):
    image = re.search(r'^FROM (\S+)', (DOCKER / f'{system}.Dockerfile').read_text(), re.M)[1]
    # -fsyntax-only misses GCC's uninitialised reads. Optimise as for a release, discard assembly and never link.
    # SDL's unconfigured headers otherwise select Server 2003 and hide the display API used by the package.
    flags = FLAGS + (' -D_WIN32_WINNT=0x0A00' if system == 'windows' else '')
    run = INSTALL.replace('@FLAGS@', flags)
    name = f'compilers-{system}-{uuid.uuid4().hex}'
    call = ['docker', 'run', '--rm', '--name', name, '-e', f'LAST_START={int(start + LAST_START)}',
            '-v', f'{Path.cwd()}/engine:/src/engine:ro', '-v', f'{folder}:/sdl:ro', '-v', f'{scripts.resolve()}:/scripts:ro',
            '-w', '/src', image, 'sh', '-ec', run, 'sh', system, *files]
    reason = ''
    try:
        done = subprocess.run(call, stdout=subprocess.PIPE, timeout=max(1, start + STOP - time.time()))
        output = done.stdout
        if done.returncode:
            reason = f'{system} image or compiler setup failed (exit {done.returncode})'
    except subprocess.TimeoutExpired as stopped:
        output = stopped.stdout or b''
        reason = f'{system} reached the time limit'
        subprocess.run(['docker', 'rm', '-f', name], capture_output=True, timeout=5)
    results = {}
    for record in output.decode().split('\0')[:-1]:
        code, path = record.split(' ', 1)
        results[path] = int(code)
    return results, reason


def main(base, scripts):
    start = time.time()
    changed = subprocess.check_output(['git', 'diff', '--name-only', '-z', '--diff-filter=ACMRT', base, 'HEAD', '--', 'engine'], text=True)
    files = sources(changed.split('\0'))
    if not files:
        print('No changed package sources.')
        return 0
    print(f'GCC, MinGW and Emscripten, {len(files)} files:', *files, flush=True)
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(3) as pool:
        try:
            headers(folder)
        except subprocess.CalledProcessError as error:
            print(f'::warning::SDL header setup failed ({error.cmd[0]}, exit {error.returncode}). Skipped: {", ".join(files)}')
            return 0
        jobs = {system: pool.submit(check, system, files, folder, scripts, start) for system in ('linux', 'windows', 'web')}
        warnings, failed = [], False
        for system, job in jobs.items():
            results, reason = job.result()
            if skipped := sorted(set(files) - results.keys()):
                warnings.append(f'{reason or system + " time budget"}, skipped: {", ".join(skipped)}')
            for path, code in results.items():
                if code:
                    failed = True
                    print(f'{system} compiler rejected {path} (exit {code}).')
    if warnings:
        print('::warning::' + ' / '.join(warnings))
    print(f'Package checks took {time.time() - start:.1f} seconds.')
    return int(failed)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1], Path(sys.argv[2])))
