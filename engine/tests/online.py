#!/usr/bin/env python3
"""Two copies of the game. The second arrives after the first has begun to play."""
import argparse
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import threading
import tempfile
import time

import online_moments as moments
import online_minimized as minimized
import online_pictures as pictures

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
CODE = re.compile(r'Together: code (\d+-\d+-\d+-\d+)')
SUM = re.compile(r'Together: step (\d+) sum ([0-9a-f]+) heroes (\d+) delay (\d+)')


class Line:
    """Drop both directions locally, without stopping either program's clock."""

    def __init__(self, through):
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.socket.bind(('127.0.0.1', 0))
        self.socket.settimeout(0.1)
        self.through = 'home:' + str(self.socket.getsockname()[1])
        self.host = ('127.0.0.1', 43876 if through == 'loop' else int(through.split(':')[1]))
        self.until = 0
        self.done = False
        self.thread = threading.Thread(target=self.forward)
        self.thread.start()

    def forward(self):
        guest = None
        while not self.done:
            try:
                data, peer = self.socket.recvfrom(2048)
            except socket.timeout:
                continue
            if time.monotonic() < self.until:
                continue
            if peer != self.host:
                guest = peer
            to = guest if peer == self.host else self.host
            if to:
                self.socket.sendto(data, to)

    def close(self):
        self.done = True
        self.thread.join()
        self.socket.close()


def prepare(folder, host, args):
    folder.mkdir(exist_ok=True)
    settings = '[Display]\nHD2D="0"\n'
    # In the two departures the host has the two different views. The guest always has the other one.
    if args.moment == moments.MOMENTS['bag'] and host == args.leave:
        settings = '[Display]\nHD2D="1"\nHD2DQuality="1"\n'
    if args.moment == moments.MOMENTS['companion'] and not host:
        settings += 'Companion="1"\n'
    if args.pictures:
        settings = '[Display]\n' + args.displays[0 if host else 1].options()
    if args.menu and args.through == 'epic':
        settings += '[Together]\nInternet="1"\n'
    (folder / 'options.ini').write_text(settings)
    if not host:
        (folder / 'records.ini').write_text('[Previous]\nScore="123"\n')
    stage = '1 day 5 10\n2 play 0\n16 floor 1\n205 safe\n' if host else ''
    if args.menu:
        wait = minimized.answer_delay(args.minimize)
        stage = ('1 day 5 10\n2 play 0\n205 safe\n326 state\n384 state\n'
                 f'{490+wait} state\n{520+wait} floor 1\n{760+wait} state\n{760+wait} as 1 state\n{815+wait} state\n{815+wait} as 1 state\n') if host else '1 day 5 10\n2 menu\n90 state\n140 state\n'
        if args.leave:
            # The guest resumes his own stage just after turning the wheels.
            stage += '1055 state\n1056 net tell\n' if host else ''.join(f'{at} state\n' for at in range(200, 501, 40))
    if args.moment:
        stage = moments.stage(args.moment, args.leave) if host else '1 day 5 10\n2 menu\n270 state\n350 state\n460 state\n'
    (folder / 'nova-stage.txt').write_text(stage)


def menu_buttons(host, code, wait=0):
    # Choose Invite in the pause menu and answer Yes to the knock, or Join in the main menu and turn the four wheels.
    if host:
        return ('282:8:285,302:13:305,310:13:313,318:13:321,354:1:357,'
                f'{389+wait}:13:{392+wait},{397+wait}:1:{400+wait},{775+wait}:14:{796+wait}'), 400 + wait
    buttons = ['60:13:63', '68:13:71', '76:13:79', '84:1:87', '104:13:107', '112:1:115']
    at = 150
    for wheel, thing in enumerate(map(int, code.split('-'))):
        change = (thing - wheel + 6) % 12 - 6
        for button in [12 if change < 0 else 13] * abs(change) + [15 if wheel < 3 else 1]:
            buttons.append(f'{at}:{button}:{at + 3}')
            at += 8
    # On the first floor the host walks left and the guest walks right.
    buttons.append(f'{at + 372}:15:{at + 393}')
    return ','.join(buttons), at


def start(args, folder, request, through, first_start=False):
    host = request == 'invite'
    if args.small:
        with (folder / 'output').open('w') as stream:
            return subprocess.Popen([args.build / 'test_library_online', through, request], stdout=stream, stderr=subprocess.STDOUT)
    # Leave a few steps for the last sum to reach the other player.
    steps = args.steps + (361 if host else 240) + 10
    buttons = '206:12:210,315:15:345,450:12:480,580:0:583' if host else '206:12:210,250:0:255,270:14:310,350:13:389,485:0:488'
    if args.menu:
        buttons, end = menu_buttons(host, request.removeprefix('join:'), minimized.answer_delay(args.minimize))
        steps = end + args.steps + 12
    if args.pictures and not first_start:
        buttons = buttons.rsplit(',', 1)[0]  # stay together
        if not host:
            # Turn through the guest's looks and confirm before the first picture.
            buttons += ''.join(f',{end + offset}:{button}:{end + offset + 3}' for offset, button in ((32, 5), (42, 5), (52, 5), (64, 1)))
        steps = end + (900 if host else 1560)
        (folder / 'nova-stage.txt').write_text(pictures.stage(host, end))
    if args.leave and args.menu and host and not args.pictures:
        # Dismiss the notice and close the pause page after the guest leaves.
        buttons += ',935:0:938,954:0:957'
    if args.moment:
        # Choose the controller before joining. Once home, acknowledge a lost host with B.
        buttons = moments.buttons(args.moment) if host else ('60:14:63' if args.leave else '60:14:63,910:0:913')
        if not host and args.moment == moments.MOMENTS['help']:
            buttons += ',600:1:606'
        steps = (args.moment.invite if host else 240) + 1090
    if args.leave and not host and not args.moment and not args.pictures:
        # Open the guest's pause page, choose Leave, then confirm.
        at = (end if args.menu else 240) + 420
        for offset, button in ((0, 8), (24, 13), (36, 1), (64, 13), (76, 1)):
            buttons += f',{at + offset}:{button}:{at + offset + 3}'
    if first_start:
        steps = 4
    seed = '6' if args.moment else '2'
    size = args.displays[0 if host else 1].size if args.pictures else '640x480'
    if args.moment == moments.MOMENTS['bag']:
        size = '320x240'
    command = [args.build / 'beyond', '--hidden', '--strict', '--screen', size, '--seed', seed if host else '42',
               '--saves', folder, '--additions', args.build / 'stage/beyond.pack', '--input', buttons,
               '--steps', str(steps)]
    if through != 'default':
        command += ['--through', through]
    if not args.menu and not (host and args.moment) and args.minimize != 'alone':
        command += ['--together', request]
    if args.moment == moments.MOMENTS['bag'] and host == args.leave:
        command += ['--every-picture', '--every', '6']
    if args.pictures and not first_start:
        command += pictures.shots(args, host, end)
    command.append('--fast')
    if args.resync and not host:
        command += ['--set', 'oLink.x=12345@359']
    if args.online and through == 'epic':
        command += ['--online', args.online]
    command.append(args.game)
    settings = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', LIBGL_ALWAYS_SOFTWARE='1')
    if args.moment == moments.MOMENTS['companion'] and not host:
        settings['BEYOND_TEST_COMPANION'] = '1'
        # Equip the hookshot, open the bomb bag, use one, drop the rest, raise the map and put it back.
        command[1:1] = ['--every-picture', '--every', '4', '--fingers',
                        '392:421:191:395,475:420:363:478,491:421:191:494,510:420:450:513,600:508:450:603,680:165:225:683,755:165:225:758']
    if args.minimize and not first_start:
        minimized.setup(args.minimize, host, end if args.menu else 240, folder, settings, command)
    if args.moment in (moments.MOMENTS['tent'], moments.MOMENTS['heart']):
        settings['BEYOND_CAN_QUIT'] = '1' if host else '0'
    if args.pictures:
        settings.setdefault('LP_NUM_THREADS', '3')
    if through == 'epic':
        # The two logins need different device IDs even on one computer.
        home = folder.with_name(folder.name + '-device')
        home.mkdir()
        settings.update(HOME=str(home), XDG_DATA_HOME=str(home))
    with (folder / 'output').open('w') as stream:
        return subprocess.Popen(command, stdout=stream, stderr=subprocess.STDOUT, env=settings)


def run(args, work):
    timeout = 18 if args.small else 300 if args.pictures else 120
    host, guest = work / 'host', work / 'guest'
    prepare(host, True, args)
    prepare(guest, False, args)

    def files():
        return {p.relative_to(guest): p.read_bytes() for p in guest.rglob('*') if p.is_file() and p.name != 'output'
                and not (args.menu and p.name == 'nova-menu.ini')}  # the guest keeps the chosen code before joining

    if args.pictures:
        args.frames = {}
    if args.menu:
        # A first visit to the main menu creates the player's profile before anybody joins.
        with start(args, guest, 'join:0-1-2-3', 'loop', first_start=True) as first:
            try:
                if first.wait(timeout=90) or not (guest / 'Users').is_file():
                    raise RuntimeError('No guest profile')
            finally:
                if first.poll() is None:
                    first.kill()
    before = files()
    processes = []
    line = Line(args.through) if args.silence else None
    killed = None
    try:
        processes.append(start(args, host, 'invite', args.through))
        deadline = time.monotonic() + timeout
        if args.minimize == 'alone':
            if processes[0].wait(timeout=timeout):
                raise RuntimeError('The lone player could not go on')
            return minimized.check('alone', host)
        wait = {'invite': 'Window: minimized', 'after': 'Window: restored'}.get(args.minimize, '')
        while not (code := CODE.search(text := (host / 'output').read_text(errors='replace'))) or wait not in text:
            if processes[0].poll() is not None or time.monotonic() >= deadline:
                raise RuntimeError('No invitation')
            time.sleep(0.03)
        processes.append(start(args, guest, 'join:' + code[1], line.through if line else args.through))
        if line or args.kill:
            deadline = time.monotonic() + timeout
            interrupt = 480 if args.pictures else 600 if args.moment else 120
            while not all(f'Together: step {interrupt} sum' in (folder / 'output').read_text(errors='replace') for folder in (host, guest)):
                if any(p.poll() is not None for p in processes) or time.monotonic() > deadline:
                    raise RuntimeError('No game to interrupt')
                time.sleep(0.01)
            if line:
                line.until = time.monotonic() + args.silence
            else:
                killed = processes[0 if args.kill == 'host' else 1]
                killed.kill()
        for process in processes:
            if process.wait(timeout=timeout) and process is not killed:
                raise RuntimeError(f'{process.args[0]} returned {process.returncode}')
        if args.minimize:
            minimized.check(args.minimize, guest if minimized.on_guest(args.minimize) else host)
        after = files()
        if args.pictures:
            # The guest has since begun his own adventure and can save again.
            pictures.check(args, (host / 'output').read_text(errors='replace'), (guest / 'output').read_text(errors='replace'))
        elif before != after:
            changed = [str(name) for name in before.keys() | after.keys() if before.get(name) != after.get(name)]
            raise RuntimeError(f"The guest's files changed: {changed}")
        lost = args.kill or args.silence >= 10 or args.leave
        games = []
        for folder in (host, guest):
            out = (folder / 'output').read_text(errors='replace')
            if args.through == 'epic' and os.environ.get('BEYOND_TEST_ONLINE_RELAY') == '1' and 'Internet connection relayed' not in out:
                raise RuntimeError('No relay on ' + folder.name)
            if args.moment:
                if args.moment == moments.MOMENTS['explorer']:
                    for marker in ('[state] 889 playing;', '[stage] 890 hero 1: playing;'):
                        if not any(line.startswith(marker) and 'hearts 4/4' in line for line in out.splitlines()):
                            raise RuntimeError(f'Missed the shared retry on {folder.name}: {marker}')
                    if folder == host and (out.count('Together: sending ') != 2 or not (host / 'room-0').is_file()):
                        raise RuntimeError('The host did not send the room again')
                if args.moment == moments.MOMENTS['companion']:
                    moments.check_companion(out)
                if args.moment == moments.MOMENTS['help']:
                    moments.check_help(out)
                if args.moment == moments.MOMENTS['fairy'] and '[stage] 350 oFairy_Health WaitForSoundEnd\n' not in out:
                    raise RuntimeError('Still waiting for the fairy on ' + folder.name)
                if args.moment == moments.MOMENTS['tent'] and '[state] 455 saved row 0;' not in out:
                    raise RuntimeError('Still pointing to Quit in the tent on ' + folder.name)
                if args.moment == moments.MOMENTS['heart'] and '[state] 858 over row 1 ' not in out:
                    raise RuntimeError('Up missed the last answer after Game Over on ' + folder.name)
                if folder == host:
                    moments.verify(args.moment, out, args.leave)
                elif ' menu home row ' not in out.split('Together: back home')[-1]:
                    raise RuntimeError('The guest did not reach the main menu')
            if args.menu and not lost and 'took the stairs to floor 1' not in out:
                raise RuntimeError('No stairs on ' + folder.name)
            if args.menu and not lost and args.steps >= 480:
                wait = minimized.answer_delay(args.minimize)
                positions = re.findall(rf'^\[(?:state|stage)\] (?:{760+wait}|{815+wait}) .*?Link at (-?\d+),', out, re.M)
                if len(positions) != 4 or int(positions[2]) >= int(positions[0]) or int(positions[3]) <= int(positions[1]):
                    raise RuntimeError(f'The heroes did not walk apart on {folder.name}: {positions}')
            if args.silence and 'Together: silent' not in out:
                raise RuntimeError('No notice of silence on ' + folder.name)
            if lost and folder.name != args.kill:
                marker = 'Together: back home' if folder == guest else 'Together: playing on'
                if marker not in out:
                    raise RuntimeError('No recovery on ' + folder.name)
            if args.menu and args.leave and not args.pictures:
                if folder == host:
                    if '[state] 1055 playing; floor 1 ' not in out or 'Together: heroes 1,' not in out:
                        raise RuntimeError('The host did not play on alone')
                elif ' menu home row ' not in out.split('Together: back home')[-1]:
                    raise RuntimeError('The guest did not reach the main menu')
            if args.resync:
                marker = 'Together: sending ' if folder == host else 'Together: received '
                if out.count(marker) != 2:
                    raise RuntimeError('Expected one replacement game')
                first, out = out.rsplit(marker, 1)
                if folder == host and 'step 120 differs,' not in first:
                    raise RuntimeError('The host missed the difference')
            if ' differs,' in out:
                raise RuntimeError('The games parted')
            if len(SUM.findall(out)) != len(set(n for n, _, _, _ in SUM.findall(out))):
                raise RuntimeError('Started over instead of staying together')
            games.append({int(n): (s, heroes) for n, s, heroes, delay in SUM.findall(out)})
        end = 660 if args.pictures else 600 if args.moment else 420 if args.leave else 120 if lost else args.steps - (120 if args.resync else 0)
        common = list(range(60, end + 1, 60))
        if not common or not all(n in games[0] and games[0][n] == games[1].get(n) for n in common):
            raise RuntimeError('Too few matching steps')
        if args.moment == moments.MOMENTS['bag']:
            moments.check_bag((host / 'output').read_text(errors='replace'), (guest / 'output').read_text(errors='replace'), args.leave)
        if args.moment in (moments.MOMENTS['heart'], moments.MOMENTS['victory']):
            if any(games[0][n][1] != '1' for n in common):
                raise RuntimeError('The second hero interrupted the ending')
        elif games[0][common[-1]][1] != '2':
            raise RuntimeError('The second hero did not come')
        print(args.through, len(common), 'matching sums, last', common[-1], games[0][common[-1]])
    except Exception:
        for folder in (host, guest):
            if (folder / 'output').exists():
                print(folder.name, (folder / 'output').read_text(errors='replace')[-3600:])
        raise
    finally:
        if line:
            line.close()
        for process in processes:
            if process.poll() is None:
                process.terminate()
            process.wait()


if __name__ == '__main__':
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pictures', action='store_true', help='compare the two windows through a door, going home and playing alone')
    parser.add_argument('--pair', choices=pictures.PAIRS, help='one pair of windows for --pictures')
    parser.add_argument('--small', action='store_true', help='use a small room without the original game on loop and home')
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--game', type=Path, default=os.environ.get('BEYOND_ORIGINAL', ROOT.parent / 'data'))
    parser.add_argument('--through', default='loop', help='default for the regular menu, loop, home:PORT or epic')
    parser.add_argument('--online', type=Path)
    parser.add_argument('--moment', choices=moments.MOMENTS, help='invite at a particular point in the game and play 600 steps')
    parser.add_argument('--menu', action='store_true', help='invite and join on the pages with a controller, then take the stairs')
    fault = parser.add_mutually_exclusive_group()
    fault.add_argument('--minimize', choices=['invite', 'after', 'joining', 'host', 'guest', 'alone'], help='hide a window for 30 seconds')
    fault.add_argument('--silence', type=int, default=0, help='drop UDP both ways for this many seconds')
    fault.add_argument('--leave', action='store_true', help='leave from the guest’s pause menu')
    fault.add_argument('--kill', choices=['host', 'guest'], help='stop one process without saying goodbye')
    fault.add_argument('--resync', action='store_true', help='move the guest’s hero after two seconds to force a new copy')
    parser.add_argument('--steps', type=int, default=660)
    options = parser.parse_args()
    if options.through == 'default' and (not options.menu or options.silence):
        parser.error('Use default with --menu and without --silence')
    if options.through == 'home':
        options.through = 'home:43877'
    if options.silence and options.through == 'epic':
        parser.error('The UDP line is for loop and home')
    if options.minimize:
        if options.small or options.moment or options.pictures:
            parser.error('Minimising uses its own walk')
        options.menu = options.minimize != 'alone'
        options.steps = 60 * minimized.SECONDS + 480
    if options.pair and not options.pictures:
        parser.error('--pair needs --pictures')
    if options.pictures:
        if options.small or options.moment or options.resync or options.kill or options.silence >= 30:
            parser.error('Pictures use the menus and a guest departure')
        options.menu = options.leave = True
        for name, options.displays in pictures.PAIRS.items():
            if options.pair and name != options.pair:
                continue
            print(name, flush=True)
            options.pictures = options.build / 'online-pictures' / name
            with tempfile.TemporaryDirectory(dir=options.build) as tmp:
                run(options, Path(tmp))
        sys.exit(0)
    if options.small:
        if options.moment or options.menu or options.leave or options.resync or options.kill or options.silence:
            parser.error('The small room has a fixed walk')
        options.steps = 600
        for options.through in ('loop', 'home:43877'):
            with tempfile.TemporaryDirectory(dir=options.build) as tmp:
                run(options, Path(tmp))
        sys.exit(0)
    if options.moment:
        if options.menu or not (options.leave or options.kill == 'host'):
            parser.error('Choose --leave or --kill host with --moment, without --menu')
        options.moment = moments.MOMENTS[options.moment]
    if options.menu and options.leave and options.steps < 660:
        parser.error('Allow at least 660 steps for the guest to leave and the host to play on')
    if options.menu and options.resync:
        parser.error('The forced difference needs a fixed step of arrival')
    with tempfile.TemporaryDirectory(dir=options.build) as tmp:
        run(options, Path(tmp))
