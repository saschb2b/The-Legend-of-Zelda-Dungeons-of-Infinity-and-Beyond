#!/usr/bin/env python3
"""Run the tests of sound/ with all sounds of the game, which ffmpeg decodes as well.

  engine/tests/sound_compare.py BUILD REFERENCE [mixer] [files] [scenes] [threads] [speed]

BUILD is the build folder with the programs test_sound_*, REFERENCE the folder that docs/TESTS.md describes. The sounds, what
ffmpeg makes of them and the mixed scenes go to BUILD/sounds. The scenes are WAV files, for everybody who wants to listen.
"""
import io
import struct
import subprocess
import sys
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent.parent / 'tools'))
from gamefile import GameFile


def about(data):
    """What a sound file says about itself: ending, channels, rate, frames."""
    if data[:4] == b'RIFF':
        with wave.open(io.BytesIO(data)) as sound: return 'wav', sound.getnchannels(), sound.getframerate(), sound.getnframes()
    # The first packet of an Ogg Vorbis file tells the format, the position of the last page is the length.
    return 'ogg', *struct.unpack_from('<BI', data, 39), struct.unpack_from('<q', data, data.rfind(b'OggS') + 6)[0]


def decode(path, channels, frames):
    """What ffmpeg makes of a file. By itself it leaves out the last 128 frames of many Ogg files or adds up to a block. So it
    has to give everything, which begins with half of the first block that does not belong to the sound."""
    raw = subprocess.run(['nice', 'ffmpeg', '-v', 'error', '-nostdin', '-flags2', '+skip_manual', '-i', path, '-f', 'f32le',
                          '-c:a', 'pcm_f32le', '-'], stdout=subprocess.PIPE, check=True).stdout
    start, size = 4 * channels * (128 if path.suffix == '.ogg' else 0), 4 * channels * frames
    if len(raw) < start + size: raise ValueError(f'ffmpeg gives too little of {path}')
    return raw[start:start + size]


def write_sounds(reference, folder):
    """Writes every sound, what ffmpeg makes of it, and the list that the programs read."""
    folder.mkdir(parents=True, exist_ok=True)
    groups = [GameFile(reference / 'game' / name) for name in ('game.droid', 'audiogroup1.dat', 'audiogroup2.dat')]
    lines = []
    for number, sound in enumerate(groups[0].sounds()):
        group = groups[sound['group']]
        start, size = group.audio()[sound['data']]
        data = group.data[start:start + size]
        ending, channels, rate, frames = about(data)
        file, truth = folder / f'{number:03}_{sound["name"]}.{ending}', folder / f'{number:03}_{sound["name"]}.f32'
        if not truth.exists():
            file.write_bytes(data)
            truth.write_bytes(decode(file, channels, frames))
        lines.append(f'{sound["name"]} {file} {truth} {channels} {rate} {frames} {sound["volume"]:.6f} {sound["group"]}\n')
    (folder / 'list.txt').write_text(''.join(lines))
    print(len(lines), 'sounds')


def main():
    build, folder = Path(sys.argv[1]).resolve(), Path(sys.argv[1]).resolve() / 'sounds'
    write_sounds(Path(sys.argv[2]).resolve(), folder)
    failed = 0
    for part in sys.argv[3:] or ['mixer', 'files', 'scenes', 'threads', 'speed']:
        print(f'--- {part}', flush=True)
        given = {'mixer': [], 'scenes': [folder / 'list.txt', folder]}.get(part, [folder / 'list.txt'])
        failed += subprocess.run(['nice', build / f'test_sound_{part}', *given], timeout=1800).returncode != 0
    print(failed, 'programs failed')
    sys.exit(failed > 0)


if __name__ == '__main__':
    main()
