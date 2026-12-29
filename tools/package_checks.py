"""Read the changed game sources with the package compilers after the regular build has made language/keys.h."""
import re
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from clang import readers

DOCKER = Path('platforms/docker')
FLAGS = '-std=gnu++17 -O3 -DNDEBUG -ffp-contract=off -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror'
# Keep the package images and their Debian snapshots. Only the compilers and SDL headers are needed here.
INSTALL = r"""
if [ "$1" = linux ]; then
    sed -i -e 's/^deb /# deb /' -e 's/^# deb \(http:\/\/snapshot\)/deb [check-valid-until=no] \1/' /etc/apt/sources.list
    package=g++
    compiler=g++
else
    sed -i -E '/^# (http:.*)/{s//Check-Valid-Until: no\nURIs: \1/;n;d}' /etc/apt/sources.list.d/debian.sources
    package=g++-mingw-w64-x86-64-win32
    compiler=x86_64-w64-mingw32-g++-win32
fi
shift
apt-get update -qq
DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "$package" > /tmp/install || { tail /tmp/install; exit 1; }
"$compiler" --version | head -1
printf '%s\0' "$@" | xargs -0 -P2 -n1 "$compiler" -Iengine -I/scripts -isystem /sdl @FLAGS@ -S -o /dev/null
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
    subprocess.run(['curl', '-fsSL', '-o', 'sdl.tar.gz', url], cwd=folder, check=True)
    subprocess.run(['sha256sum', '-c', '-'], input=f'{checksum}  sdl.tar.gz\n', text=True, cwd=folder, check=True)
    subprocess.run(['tar', '-xzf', 'sdl.tar.gz', '--strip-components=2', f'SDL2-{version}/include'], cwd=folder, check=True)


def check(system, files, folder, scripts):
    image = re.search(r'^FROM (\S+)', (DOCKER / f'{system}.Dockerfile').read_text(), re.M)[1]
    # -fsyntax-only misses GCC's uninitialised reads. Optimise as for a release, discard assembly and never link.
    run = INSTALL.replace('@FLAGS@', FLAGS)
    return subprocess.run(['docker', 'run', '--rm', '-v', f'{Path.cwd()}/engine:/src/engine:ro', '-v', f'{folder}:/sdl:ro',
                           '-v', f'{scripts.resolve()}:/scripts:ro', '-w', '/src', image, 'sh', '-ec', run, 'sh', system, *files]).returncode


def main(base, scripts):
    start = time.monotonic()
    changed = subprocess.check_output(['git', 'diff', '--name-only', '-z', '--diff-filter=ACMRT', base, 'HEAD', '--', 'engine'], text=True)
    files = sources(changed.split('\0'))
    if not files:
        print('No changed package sources.')
        return 0
    print(f'GCC and MinGW, {len(files)} files:', *files, flush=True)
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(2) as pool:
        headers(folder)
        jobs = [pool.submit(check, system, files, folder, scripts) for system in ('linux', 'windows')]
        codes = [job.result() for job in jobs]
    print(f'Package checks took {time.monotonic() - start:.1f} seconds.')
    return int(any(codes))


if __name__ == '__main__':
    sys.exit(main(sys.argv[1], Path(sys.argv[2])))
