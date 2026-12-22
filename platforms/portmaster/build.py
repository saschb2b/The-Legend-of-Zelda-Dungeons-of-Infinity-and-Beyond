"""Build the player for ROCKNIX and other PortMaster handhelds, an arm64 Linux program."""
import os
import re
import struct
import subprocess
from pathlib import Path

from platforms.build_runner import BUILD, ENGINE

IMAGE = 'doi-beyond-portmaster'
PLAYER = BUILD / 'portmaster/beyond.aarch64'
# Every PortMaster firmware has these. ArkOS has the oldest glibc, 2.30.
LIBRARIES = {'libc.so.6', 'libm.so.6', 'libdl.so.2', 'libpthread.so.0', 'librt.so.1', 'libSDL2-2.0.so.0',
             'ld-linux-aarch64.so.1'}
GLIBC = 30


def verify(binary):
    """Refuse a program that some handheld could not start."""
    if binary[:6] != b'\x7fELF\x02\x01' or binary[18:20] != b'\xb7\x00':
        raise ValueError('The handheld player is not an arm64 Linux program.')
    table, size, count = *struct.unpack_from('<Q', binary, 32), *struct.unpack_from('<2H', binary, 54)
    segments = [struct.unpack_from('<2I6Q', binary, table + size * index) for index in range(count)]
    start, length = next((offset, file) for kind, _, offset, _, _, file, *_ in segments if kind == 2)
    dynamic = list(struct.iter_unpack('<qQ', binary[start:start + length]))
    address = next(value for tag, value in dynamic if tag == 5)
    strings = next(address - virtual + offset for kind, _, offset, virtual, _, file, *_ in segments
                   if kind == 1 and virtual <= address < virtual + file)
    names = {binary[strings + value:binary.index(b'\0', strings + value)].decode() for tag, value in dynamic if tag == 1}
    if not names <= LIBRARIES:
        raise ValueError(f'Handhelds may lack {", ".join(sorted(names - LIBRARIES))}.')
    glibc = max(int(minor) for minor in re.findall(rb'\0GLIBC_2\.(\d+)', binary))
    if glibc > GLIBC:
        raise ValueError(f'The handheld player needs glibc 2.{glibc}. Some handhelds have 2.{GLIBC}.')
    return binary


def build(player=PLAYER):
    player.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(['docker', 'build', '--platform', 'linux/amd64', '-t', IMAGE, Path(__file__).parent], check=True)
    script = ('cmake -S /engine -B /out/build -DCMAKE_TOOLCHAIN_FILE=/aarch64.cmake -DCMAKE_BUILD_TYPE=Release '
              '-DGMR_TARGET=handheld -DCMAKE_DISABLE_FIND_PACKAGE_BZip2=ON -DCMAKE_DISABLE_FIND_PACKAGE_SDL2=ON && '
              f'cmake --build /out/build --target gmrunner -- -j{os.cpu_count()} && '
              f'aarch64-linux-gnu-strip -o /out/{player.name} /out/build/gmrunner')
    subprocess.run(['docker', 'run', '--rm', '--platform', 'linux/amd64', '--user', f'{os.getuid()}:{os.getgid()}',
                    '-v', f'{ENGINE}:/engine:ro', '-v', f'{player.parent}:/out', IMAGE, 'nice', 'sh', '-c', script], check=True)
    verify(player.read_bytes())
    print(f'Built {player}, {player.stat().st_size / 2 ** 20:.1f} MiB.')


if __name__ == '__main__':
    build()
