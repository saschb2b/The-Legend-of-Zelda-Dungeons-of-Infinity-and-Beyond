#!/usr/bin/env python3
"""Offline pair. From a staged build with test_net_open_lobby, run under bwrap --unshare-net.
The parent lends connected loopback sockets to the games and never opens a shared port.
"""
import argparse
import contextlib
import os
from pathlib import Path
import re
import selectors
import socket
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402
import seen_texts  # noqa: E402


def commands(host, cut, fight, late):
    point = 1 if cut in ('sale', 'hard') else 2
    if host:
        point = -1 if cut == 'return' else 0
    rows = ['1 day 5 10', f'1 call NovaOpen_Fixture 0 1 {point}', '12 play 0', '160 floor 3', '390 safe',
            '400 rules hall', '420 rules fresh 0 0 up', '421 rules gear 0 0 -1 -1',
            '425 call NovaOpen_Coins', '460 call NovaOpen_Coins',
            '510 rules shop Potion 1 50', '511 rules hold up', '522 rules hold none',
            '524 rules hold A', '526 rules hold none', '570 rules hold A', '572 rules hold none',
            '750 rules hold right' if host else '750 rules hold left', '772 rules hold none',
            '785 rules hold B', '790 rules hold none']
    if fight:
        # Both games spawn the enemy at hall x=79 after the heroes walk apart.
        # Only the left-facing guest at x=95 can reach it.
        offset = -82 if host else -16
        rows.extend([f'780 rules probe oEnemy_Popo {offset} 0', '781 rules read oEnemy_Popo.Energy bag.Key',
                     '838 rules read oEnemy_Popo.Energy bag.Key'])
        if not host:
            rows.append('782 rules thing Key 0 0 1')
    if not host:
        rows.extend(['840 rules through 8 none', '866 rules hold none', '972 floor 4'])
    if host and late:
        rows.extend(['745 call NovaOpen_Admit', '2400 call NovaOpen_Tell'])
    if host and cut == 'return':
        rows.extend(['1040 call NovaOpen_Back', '1170 call NovaOpen_Part'])
    if not host:
        if cut == 'return':
            # Renderers can be several ticks apart. Observe the shared visit and the later exit separately.
            rows.extend(f'{tick} call NovaOpen_Tell' for tick in range(982, 1370, 5))
            rows.extend(['1400 call NovaOpen_Tell', '1440 call NovaOpen_Part'])
        else:
            rows.append('1240 call NovaOpen_Part')
    for tick in (415, 450, 495, 540, 575, 610, 700, 745, 760, 780, 792, 799, 820, 838, 855, 875, 890, 920, 963, 1110, 1200):
        # In a sale cut the host is already back on the notice when B is pressed.
        if host and cut == 'sale' and tick > 780:
            rows.append(f'{tick} state')
        else:
            rows.append(f'{tick} call NovaOpen_Tell')
    return '\n'.join(sorted(rows, key=lambda row: int(row.split()[0]))) + '\n'


def bind():
    line = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    line.bind(('127.0.0.1', 0))
    return line


def message(server, *, show=True):
    with selectors.DefaultSelector() as selector:
        selector.register(server.stdout, selectors.EVENT_READ)
        if not selector.select(timeout=180):
            raise RuntimeError('No membership notice from the trial')
        line = server.stdout.readline().decode().strip()
        if not line:
            raise RuntimeError('The test relay stopped')
        if show:
            print(line, flush=True)
        return line


def profile(folder):
    # Compare every save, including Users and any new files. Omit only the
    # script, its log and the pictures requested by the harness.
    def evidence(path):
        return path.parent == folder and (path.name in ('nova-stage.txt', 'output.txt') or
                                          re.fullmatch(r'shot_[0-9]+\.png', path.name))
    return {p.relative_to(folder): p.read_bytes() for p in folder.rglob('*') if p.is_file() and not evidence(p)}


def menus(args, root, env, relay, service):
    # Same controller presses to open Online co-op, once without the trial socket.
    home = '60:13:63,68:13:71,76:13:79,84:1:87'
    select = ',104:13:107,112:13:115,140:1:'
    # The notice has no socket. Toggle company, read Privacy, press Confirm there and come back.
    # With a socket, hold the opening press past the input delay and leave without connecting.
    cases = [('ordinary', '', '90', 100),
             ('notice', ',172:13:175,180:15:183,210:2:213,235:1:238,250:0:253,290:0:293',
              '90,160,200,230,245,270,310', 315),
             ('decline', select + '184,190:13:193,200:1:203,220:0:223,248:1:251,280:0:283,310:0:313',
              '90,130,180,212,240,270,330', 340),
             ('trial', select + '143,172:1:175', '90,130,160,210,470', 480),
             ('team', select + '143,172:13:175,180:1:183,210:12:213,220:1:223', '90,160,200,248,470', 480)]
    for name, buttons, shots, steps in cases:
        folder = root / name
        folder.mkdir()
        (folder / 'options.ini').write_text(f'[Display]\nHD2D="{int(args.hd)}"\n')
        states = ''.join(f'{tick} state\n' for tick in shots.split(','))
        if name == 'notice':
            states = states.replace('160 state', '120 call NovaOpen_Notice\n160 state')
        if name in ('trial', 'team'):
            states += '470 call NovaOpen_Tell\n471 call NovaOpen_Part\n'
        (folder / 'nova-stage.txt').write_text('1 day 5 10\n2 menu\n' + states)
        after = name in ('decline', 'trial', 'team')
        with bind() as line, (folder / 'output.txt').open('w') as stream:
            line.connect(relay.getsockname())
            settings = env | {'HOME': str(folder), 'XDG_DATA_HOME': str(folder), 'XDG_CONFIG_HOME': str(folder)}
            settings.pop('BEYOND_OPEN_TRIAL_FD', None)
            if after:
                settings['BEYOND_OPEN_TRIAL_FD'] = str(line.fileno())
            call = [args.build / 'beyond', '--hidden', '--strict', '--fast', '--screen', args.size, '--seed', '6',
                    '--saves', folder, '--additions', args.build / 'stage/beyond.pack', '--together-test', '--through', 'loop',
                    '--input', home + buttons, '--texts', '--shots-to', folder,
                    '--shots', shots, '--steps', str(steps), args.original]
            subprocess.run(call, check=True, stdout=stream, stderr=subprocess.STDOUT, env=settings, timeout=90,
                           pass_fds=(line.fileno(),) if after else ())
        text = (folder / 'output.txt').read_text(errors='replace')
        assert '[state] 90 menu together choose off' in text, 'network choice from the title'

        rendered = seen_texts.lines(text)

        def screen(tick):
            return ' '.join(line.text for line in rendered if line.step == tick)

        choices = screen(90)
        assert 0 <= choices.find('Invite a friend') < choices.find('Join a friend'), 'Invite then Join'
        assert ('Find a game' in choices) == after, 'Find a game requires an available connection'
        if after:
            assert choices.index('Join a friend') < choices.index('Find a game'), 'public choice after Join'
            assert all(word in choices for word in ('Public', '32 players', 'No saves')), 'public, capacity and saves'
        assert '[stage] 2 the menu' in text and 'script error' not in text, 'title'
        assert all(page not in text for page in ('open-rows', 'open-team', 'open-host', 'open-empty')), 'extra question'
        if name == 'notice':
            for required in ('Play now', 'Privacy', 'Boss fights', 'Solo'):
                assert required in screen(160), 'public notice omits ' + required
            assert 'Epic' not in screen(160) and 'licenses/EULA.txt' not in screen(160), 'service details stay in Privacy'
            for tick in (230, 245):
                assert f'[state] {tick} menu together open-privacy off' in text, 'Confirm in Privacy must not play'
                for required in ('Epic Online Services', 'IP address', 'random device ID', 'player ID', 'saves',
                                 'temporary copy', 'take over', 'more data', 'licenses/EULA.txt'):
                    assert required in screen(tick), 'privacy details omit ' + required
            assert 'Up to 4 players' in screen(200) and 'Up to 4 players' in screen(270), 'Privacy keeps the setting'
            assert '[state] 310 menu together choose off' in text, 'Back from the public page'
        if name == 'decline':
            assert '[state] 180 menu together open-ask off' in text, 'holding Confirm must not join'
            assert 'Up to 4 players' in screen(212) and 'Solo' in screen(270), 'new visit resets boss fights'
            assert '[state] 240 menu together choose off' in text and '[state] 330 menu home' in text, 'Back twice'
            with selectors.DefaultSelector() as selector:
                selector.register(service.stdout, selectors.EVENT_READ)
                assert not selector.select(timeout=0), 'declining must not contact the service'
        if name in ('trial', 'team'):
            assert '[state] 160 menu together open-ask off' in text and 'Solo' in screen(160), 'solo by default'
            assert 'Epic Online Services' not in screen(160), 'local trial does not use Epic'
            assert '[state] 470 playing;' in text and message(service) == 'members 1 term 1', 'first player hosts'
            snapshot = next(line for line in text.splitlines() if line.startswith('[open] 470 '))
            fields = snapshot.split()[2:]
            state = dict(zip(fields[::2], fields[1::2]))
            assert state['host'] in ('1', 'true'), snapshot
            assert state['team'] in (('1', 'true') if name == 'team' else ('0', 'false')), snapshot
            assert message(service) == 'members 0 term 0', 'empty dungeon closes'
    ordinary = profile(root / 'ordinary')
    assert Path('Users') in ordinary and all(ordinary == profile(root / name) for name, *_ in cases), 'menu saves'
    print('Privacy, Back, held Confirm, automatic hosting, both boss choices and unchanged saves passed.')


def pace(name, log):
    # Both processes draw every frame with --measure. Compare 342 inter-step
    # intervals in the occupied hall, including the shop, movement and sword.
    segment = log.split('[open] 495 ', 1)[1].split('[open] 838 ', 1)[0]
    ticks = [float(t) for t in re.findall(r'(?m)^\[open-clock\] ([0-9.]+)$', segment)]
    assert len(ticks) == 343, (name, 'step count', len(ticks))
    spans = sorted(1000 * (b - a) for a, b in zip(ticks, ticks[1:]))
    print(f'{name} hall, {len(spans)} intervals, median {spans[len(spans)//2]:.2f} ms, '
          f'p95 {spans[95*len(spans)//100]:.2f} ms, {sum(t <= 33 for t in spans)} within 33 ms')


def run(args):
    if {name for _, name in socket.if_nameindex()} != {'lo'} or os.environ.get('DO_NOT_TRACK') != '1':
        raise SystemExit('Use the isolated network namespace and DO_NOT_TRACK=1')
    root = Path(tempfile.mkdtemp(prefix='open-pair-', dir=args.build))
    print('Evidence', root, flush=True)
    env = dict(os.environ, SDL_AUDIODRIVER='dummy', SDL_VIDEODRIVER='offscreen', LIBGL_ALWAYS_SOFTWARE='1', LP_NUM_THREADS='1',
               MESA_SHADER_CACHE_DIR=str(args.build.resolve() / 'open-shaders'))
    with contextlib.ExitStack() as stack:
        relay = stack.enter_context(bind())
        service = stack.enter_context(subprocess.Popen(
            [args.build / 'test_net_open_lobby', str(relay.fileno()), '6'], pass_fds=(relay.fileno(),),
            stdout=subprocess.PIPE, bufsize=0, env=env))
        stack.callback(service.terminate)
        if args.menu:
            menus(args, root, env, relay, service)
            return
        # A player starts from an existing menu. Include that profile in the byte comparison on return.
        initial = root / 'initial'
        initial.mkdir()
        (initial / 'nova-stage.txt').write_text('1 day 5 10\n2 menu\n')
        with (initial / 'output.txt').open('w') as stream:
            subprocess.run([args.build / 'beyond', '--hidden', '--strict', '--fast', '--screen', args.size,
                            '--seed', '6', '--saves', initial, '--additions', args.build / 'stage/beyond.pack',
                            '--together-test', '--through', 'loop', '--steps', '12', args.original], env=env | {
                                'HOME': str(initial), 'XDG_DATA_HOME': str(initial), 'XDG_CONFIG_HOME': str(initial)},
                           stdout=stream, stderr=subprocess.STDOUT, check=True, timeout=90)
        games, lines, profiles = [], [], {}
        for name in ('host', 'guest'):
            host = name == 'host'
            folder = root / name
            folder.mkdir()
            line = stack.enter_context(bind())
            line.connect(relay.getsockname())
            lines.append(line)
            (folder / 'options.ini').write_text(f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="{int(args.hd)}"\r\nHD2DQuality="{int(args.hd)}"\r\n')
            (folder / 'records.ini').write_text('[Previous]\nScore="123"\n')
            for item in ('Users', 'nova-menu.ini'):
                (folder / item).write_bytes((initial / item).read_bytes())
            profiles[folder] = profile(folder)
            (folder / 'nova-stage.txt').write_text(commands(host, args.cut, args.fight, args.late))
            output = stack.enter_context((folder / 'output.txt').open('w'))
            call = [args.build / 'beyond', '--hidden', '--strict', '--screen', args.size,
                    '--seed', '6' if host else '42', '--saves', folder, '--additions', args.build / 'stage/beyond.pack',
                    '--together-test', '--through', 'loop', *(['--time', '--every-picture'] if args.measure else []),
                    '--shots', '418,540,776,794,876,1200', '--shots-to', folder,
                    '--steps', '2550' if host and args.late else '1470' if not host and args.cut == 'return' else '1270', args.original]
            game = stack.enter_context(subprocess.Popen(call, stdout=output, stderr=subprocess.STDOUT,
                pass_fds=(line.fileno(),), env=env | {'BEYOND_OPEN_TRIAL_FD': str(line.fileno()),
                    'HOME': str(folder), 'XDG_DATA_HOME': str(folder), 'XDG_CONFIG_HOME': str(folder)}))
            stack.callback(game.terminate)
            games.append(game)
            assert message(service) == ('members 1 term 1' if host else 'members 2 term 1')
            if host and args.late:
                assert message(service) == 'founder paid', 'host purchase before late arrival'
        if args.crowd:
            bots = [stack.enter_context(bind()) for _ in range(30)]
            for line in bots:
                line.connect(relay.getsockname())
            sockets = [line.fileno() for line in bots]
            group = stack.enter_context(subprocess.Popen(
                [args.build / 'test_net_open_guests', *map(str, args.crowd), *map(str, sockets)],
                pass_fds=sockets, env=env))
            stack.callback(group.terminate)
            for count in range(3, 33):
                assert message(service, show=count in (4, 8, 16, 32)) == f'members {count} term 1'
            last = stack.enter_context(bind())
            last.connect(relay.getsockname())
            last.settimeout(3)
            last.send(struct.pack('<II', 0, 0))
            assert last.recv(16) == struct.pack('<II', 4, 0), '33rd arrival must be refused'
        point = 'sale' if args.cut in ('sale', 'hard') else 'door'
        assert message(service) == f'cut {point}', 'missed in-game event'
        if args.cut == 'hard':
            # The service sees membership lost after the old endpoint stops. No game code
            # receives a quit event or sends a final checkpoint in this case.
            games[0].kill()
            games[0].wait(timeout=10)
            lines[0].send(struct.pack('<II', 3, 0))
        else:
            lines[0].send(struct.pack('<II', 7, 0))
        for game in games:
            if game.wait(timeout=180) != 0 and not (args.cut == 'hard' and game is games[0]):
                raise RuntimeError('The staged game stopped early')
        if args.crowd:
            assert group.wait(timeout=10) == 0, 'all native guests must see the new host'
        for _ in range(40):
            if message(service, show=False) == 'members 0 term 0':
                break
        else:
            raise RuntimeError('The last departure did not close the row')
        # The next founder receives a new run under the same name.
        with bind() as next_run:
            next_run.connect(relay.getsockname())
            next_run.settimeout(3)
            next_run.send(struct.pack('<II', 0, 256))
            assert struct.unpack_from('<IIII', next_run.recv(128)) == (1, 1, 7, 1), 'no fresh dungeon'
            next_run.send(struct.pack('<II', 3, 0))
            assert message(service) == 'members 1 term 1' and message(service) == 'members 0 term 0'
        for folder in (root / 'host', root / 'guest'):
            assert profile(folder) == profiles[folder], 'profile changed'
            log = (folder / 'output.txt').read_text(errors='replace')
            wrong = re.findall(r'(?m)^.*(?:script error|\[stage\] \d+ error).*$', log)
            assert not wrong, wrong[:3]
            if args.cut != 'hard' or folder.name != 'host':
                assert all((folder / f'shot_{tick}.png').is_file() for tick in (418, 540, 776, 794, 876, 1200)), 'pictures'
        proof = []
        for name in ('host', 'guest'):
            log = (root / name / 'output.txt').read_text(errors='replace')
            if name == 'host' and args.cut in ('door', 'sale'):
                final = 780 if args.cut == 'sale' else 2400 if args.late else 1200
                if args.cut == 'sale':
                    assert '[state] 1200 menu together choose off' in log, 'Back from the notice'
                assert f'[open-ended] {final}' in log, 'former host must return to the online menu'
            if args.measure and not (name == 'host' and args.cut == 'hard'):
                pace(name, log)
            snapshots = {}
            for line in log.splitlines():
                if not line.startswith('[open] '):
                    continue
                _, tick, *cells = line.split()
                snapshots[int(tick)] = {key: int(value == 'true') if value in ('true', 'false') else int(value)
                                        for key, value in zip(cells[::2], cells[1::2])}
            proof.append(snapshots)
        first, guest = proof
        for game in proof:
            assert game[495]['purse'] == 60 and game[495]['deliveries'] == 1, 'drop replay'
        expected = 32 if args.crowd else 2
        assert guest[495]['members'] == expected and guest[495]['nearby'] == expected - 1, 'no late join'
        assert guest[745]['deliveries'] == 2 and guest[745]['purse'] == 10 and guest[745]['potions'] == 1, 'shop delivery'
        assert guest[745]['x'] != guest[780]['x'] and any(guest[n]['sword'] for n in (792, 799)), 'input'
        assert guest[838]['room'] != guest[963]['room'] and any(guest[n]['travel'] for n in (855, 875, 890)), 'door'
        survivor = guest[1400 if args.cut == 'return' else 1200]
        assert survivor['state'] == survivor['host'] == survivor['members'] == 1, 'survivor'
        assert survivor['purse'] == 10 and survivor['potions'] == 1, 'receipt replay after transfer'
        assert survivor['term'] == 2 and survivor['floor'] == 4, 'takeover or stairs'
        if args.fight:
            def read(name, tick):
                text = (root / name / 'output.txt').read_text(errors='replace')
                meter = re.search(rf'(?m)^\[r\] {tick} (\S+) (\S+)', text)
                assert meter, f'missing enemy and key state on {name}'
                return tuple(map(float, meter.groups()))
            start = read('guest', 781)
            hit, keys = read('guest', 838)
            assert start == (1000, 0) and hit < 1000 and keys == 1, 'guest strike and route key'
            assert read('host', 838) == (hit, keys), 'guest hit and key must reach the idle host'
            print(f'Both games saw energy {hit} and one shared key.')
        if args.cut == 'return':
            assert not first[1110]['host'] and first[1110]['term'] == 2 and first[1110]['members'] == 2, 'old host returned'
            assert first[1110]['purse'] == 10 and first[1110]['potions'] == 1, 'personal progress after reconnect'
            assert any(row['state'] == row['host'] == 1 and row['term'] == row['members'] == 2 and
                       not row['nearby'] and row['floor'] == 4 and row['floor'] != first[1110]['floor']
                       for row in guest.values()), 'two occupied floors after the handoff'
        if args.cut == 'door':
            assert first[745]['purse'] == 10 and first[745]['potions'] == 1, 'personal stock'
            if args.late:
                assert first[745]['members'] == 1 and guest[745]['remote'] == first[820]['x'], 'late join after sale'
            else:
                assert any(frame['remote'] == guest[780]['x'] for frame in first.values()), 'guest movement did not reach host'
        print('Two staged games, one drop each, one purchase, movement, sword, door, floor and one survivor passed.')


if __name__ == '__main__':
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=Path('build'))
    parser.add_argument('--original', type=Path, default=os.environ.get('BEYOND_ORIGINAL'))
    parser.add_argument('--cut', choices=['door', 'sale', 'hard', 'return'], default='door')
    parser.add_argument('--late', action='store_true', help='start a second game after the founder has bought the potion')
    parser.add_argument('--hd', action='store_true')
    parser.add_argument('--measure', action='store_true', help='draw and time every frame')
    parser.add_argument('--crowd', nargs=3, type=int, metavar=('ROOM', 'X', 'Y'), help='30 native guests around the two games')
    parser.add_argument('--size', default='640x480')
    parser.add_argument('--fight', action='store_true', help='check enemy damage and a route key from the guest')
    parser.add_argument('--menu', action='store_true', help='compare the normal screen and local opt-in')
    args = parser.parse_args()
    if args.original is None:
        parser.error('Run with the project tool or supply --original')
    if args.fight and args.cut not in ('door', 'return'):
        parser.error('The host must stay through the fight. Use --cut door or --cut return.')
    if args.late and (args.cut != 'door' or args.measure or args.fight or args.crowd or args.menu):
        parser.error('Use --late alone for the second game joining after a completed sale.')
    run(args)
