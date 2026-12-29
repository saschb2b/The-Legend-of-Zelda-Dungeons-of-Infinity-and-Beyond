#!/usr/bin/env python3
"""On Linux with Mesa: prelude.py PROGRAM PORT PACK [--sdr] [--failures].

Use the staging build, as in first_rooms.py. Only our own children are stopped.
The timeout test takes the full 40 seconds. No game files, saves or cache are changed outside the temporary home.
"""

import argparse
import os
from pathlib import Path
import re
import signal
import subprocess
import tempfile
import time

import first_rooms


def disturb(task, pack, how):
    # Wait until the parent has the pack in memory. A child still needs the file.
    children = Path(f'/proc/{task.pid}/task/{task.pid}/children')
    until = time.monotonic() + 10
    while time.monotonic() < until and task.poll() is None:
        for pid in children.read_text().split():
            try:
                words = Path(f'/proc/{pid}/cmdline').read_bytes().split(b'\0')
            except FileNotFoundError:
                continue
            if words[1:2] != [b'--prepare-shaders']:
                continue
            if how == 'missing':
                pack.unlink()
            else:
                os.kill(int(pid), signal.SIGSTOP if how == 'stopped' else signal.SIGKILL)
            return
        time.sleep(0.001)
    raise RuntimeError('No shader child to stop')


def ways(text, bright):
    # A framebuffer standing for the window (4) has the format of a half float (2) or an ordinary surface (3).
    # Children can begin a line at the same time as another one ends.
    return {line.replace('Draw way 4 ', 'Draw way 2 ' if bright else 'Draw way 3 ')
            for line in text.replace('Draw way ', '\nDraw way ').splitlines() if line.startswith('Draw way ')}


def check(args, home):
    (home / 'zeldadoi.port').symlink_to(args.port.resolve())
    saves, pack = home / 'saves', home / 'with spaces.pack'
    saves.mkdir()
    mark = home / 'prepared-shaders.txt'
    env = dict(os.environ, BEYOND_TEST_PRELUDE='1', BEYOND_DRAW_WAYS='1', BEYOND_TITLE_SHADERS='0', BEYOND_OPENGL='es',
               DO_NOT_TRACK='1', BEYOND_RELEASES='none', BEYOND_STATISTICS='none', SDL_VIDEODRIVER='offscreen',
               SDL_AUDIODRIVER='dummy', MESA_SHADER_CACHE_DIR=str(home / 'cache'))
    command = [args.program, '--data', home, '--saves', saves, '--additions', pack, '--hidden', '--mute',
               '--seed', '6', '--screen', '960x540', '--every-picture', '--time']
    if not args.sdr:
        command += ['--hdr', '260:410']

    def launch(how, settings, extra):
        if not pack.exists():
            pack.symlink_to(args.pack.resolve())
        (saves / 'options.ini').write_text(settings)
        with (home / 'out').open('wb') as stream, subprocess.Popen(command + extra, env=env, stdout=stream, stderr=-2) as task:
            try:
                if how in ('killed', 'missing', 'stopped'):
                    disturb(task, pack, how)
                code = task.wait(timeout=240)
            finally:
                if task.poll() is None:
                    task.kill()
        log = (home / 'log.txt').read_text(errors='replace')
        if code or 'Now at Title:' not in log:
            raise RuntimeError(f'{how}: exit {code}, {log[-500:]}')
        print(how, *[line for line in log.splitlines() if line.startswith('Prelude:')], sep='\n', flush=True)
        return log

    settings = first_rooms.SETTINGS
    if args.sdr:
        settings = settings.replace('HDR="1"', 'HDR="0"')
    short = ['--steps', '60']
    if args.failures:
        bad = subprocess.run([args.program, '--prepare-shaders', '9999', '4', '4', '0', '960', '540', args.pack],
                             env=env, capture_output=True, timeout=2)
        assert bad.returncode and not bad.stdout and not bad.stderr
        # A Radeon display alone is not enough. With the test override off, Mesa must stop before choosing a quality.
        reader, writer = os.pipe()
        with os.fdopen(reader, 'rb') as answer, os.fdopen(writer, 'wb') as pipe:
            other = subprocess.run([args.program, '--prepare-shaders', str(writer), '4', '0', '0', '960', '540', args.pack],
                                   env=dict(env, BEYOND_TEST_PRELUDE='0'), pass_fds=(writer,), capture_output=True, timeout=10)
            pipe.close()
            assert other.returncode and answer.read() == bytes([0])
        for how in ('killed', 'missing', 'stopped'):
            log = launch(how, settings, short)
            assert 'leaving it to the game' in log and mark.exists()
            assert ('time is up' in log) == (how == 'stopped')
            assert 'already tried on an earlier start' in launch('retry', settings, short)
            mark.unlink()
        assert 'Prelude:' not in launch('flat', settings.replace('HD2D="1"', 'HD2D="0"'), short)
        automatic = settings.replace('HD2DQuality="4"\n', '')
        previous = automatic.replace('HD2D="1"', 'HD2D="1"\nHD2DMeasured="2 3 2 0 0 2"')
        env['BEYOND_TEST_PRELUDE_MB'] = '3035'
        assert 'only 3035 MB available' in launch('short of memory', previous, short) and not mark.exists()
        env['BEYOND_TEST_PRELUDE_MB'] = '3036'
        log = launch('previous measurement', previous, short)
        assert 'previous measurement gives quality 2' in log and log.count('programs in quality 2') == 2
        del env['BEYOND_TEST_PRELUDE_MB']
        for reason, line in [('way', '2 3 2 0 0 1'), ('scale', '2 4 2 0 0 2')]:
            mark.unlink()
            log = launch('changed ' + reason, previous.replace('2 3 2 0 0 2', line), short)
            chosen = re.findall(r'programs in quality (\d)', log)
            assert 'previous measurement' not in log and len(chosen) >= 2 and len(set(chosen)) == 1 and mark.exists()

    route, buttons = first_rooms.after_loading(first_rooms.flight(), first_rooms.whole_game.BUTTONS, 1200)
    stage = saves / 'nova-stage.txt'
    stage.write_text(route)
    log = launch('flight', settings, ['--input', buttons])
    assert ' seconds, prepared' in log and mark.exists() and 'Now at The forest:' in log and 'Now at Floor 1,' in log
    out = (home / 'out').read_text(errors='replace')
    assert '[state] 5990 playing; floor 1 room 2 ' in out
    made = ways(out.split(' seconds, prepared')[0], not args.sdr)
    seen = ways(log, not args.sdr)
    print(f'{len(made)} prepared, {len(seen)} seen up to the second room, {len(seen - made)} missing')
    assert len(seen) > 100 and not seen - made, sorted(seen - made)
    stage.unlink()
    assert 'already tried on an earlier start' in launch('second start', settings, short)


if __name__ == '__main__':
    first_rooms.fill_memory()
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('program', 'port', 'pack'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--sdr', action='store_true')
    parser.add_argument('--failures', action='store_true')
    with tempfile.TemporaryDirectory() as folder:
        check(parser.parse_args(), Path(folder))
