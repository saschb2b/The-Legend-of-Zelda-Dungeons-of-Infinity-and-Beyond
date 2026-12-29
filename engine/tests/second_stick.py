#!/usr/bin/env python3
"""Tests for left-stick 8-way steering/facing and right-stick sword striking.

second_stick.py PROGRAM PACK ORIGINAL [CASE...]
"""
import os
import re
import socket
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

LINK_UP, LINK_DOWN, LINK_LEFT, LINK_RIGHT = 1, 2, 3, 4
STATE_STANDING, STATE_WALKING, STATE_PUTDOWN, STATE_SWORD, STATE_SWORDSPIN = 1, 2, 7, 12, 13
CODE_RE = re.compile(r'^Together: code (\d+-\d+-\d+-\d+)')
SUM_RE = re.compile(r'^Together: step (\d+) sum ([0-9a-f]+) heroes (\d+)')
WAKE_PAD = '212:12:214'


def run_scene(program, pack, data, commands, args=(), steps=340, quality=0, size='640x480', ini_extra=''):
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        ini = f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="{int(quality > 0)}"\r\nHD2DQuality="{max(quality, 1)}"\r\n{ini_extra}'
        (root / 'options.ini').write_text(ini)
        (root / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
        cmd = [program, '--additions', pack, '--saves', str(root), '--hidden', '--mute', '--fast', '--strict',
               '--seed', '6', '--screen', size, '--steps', str(steps), *args, data]
        run = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=180)
        if run.returncode:
            raise AssertionError(f'exit {run.returncode}:\n' + run.stdout[-800:])
        return parse_stage(run.stdout), run.stdout


def parse_stage(stdout):
    out = {}
    for line in stdout.splitlines():
        if not (line.startswith('[stage] ') or line.startswith('[state] ')):
            continue
        body = line[8:]
        step_str, _, rest = body.partition(' ')
        if step_str.isdigit():
            out.setdefault(int(step_str), []).append(rest)
    return out


def parse_raw(entries, obj, field, hero=None):
    prefix = f'{obj} {field}' if hero is None else f'hero {hero}: {obj} {field}'
    for entry in entries:
        if entry == prefix:
            return ''
        if entry.startswith(prefix + ' '):
            return entry[len(prefix) + 1:].strip()
    raise AssertionError(f'missing "{prefix}" in {entries}')


def parse_get(entries, obj, field, hero=None):
    raw = parse_raw(entries, obj, field, hero)
    return float(raw.split()[0])


def base_room(room='4'):
    return [
        '1 day 5 10',
        '2 play 0',
        '16 floor 1',
        f'200 room {room}',
        '204 clear',
        '205 safe',
        '206 place 128 128',
        '207 face up',
    ]


def probe_link(step, *fields):
    return [f'{step} get oLink {f}' for f in fields]


def case_left_60_from_up(program, pack, data):
    cmds = base_room() + probe_link(248, 'vx', 'vy', 'Facing') + probe_link(256, 'State', 'Facing')
    sticks = '230:1:-1:242,242:0:0.866:260,242:1:-0.5:260'
    out, _ = run_scene(program, pack, data, cmds, ('--input', f'{WAKE_PAD},255:0:258', '--sticks', sticks), steps=265)
    assert parse_get(out[248], 'oLink', 'vx') > 0, f'expected vx > 0 at 248: {out[248]}'
    assert parse_get(out[248], 'oLink', 'vy') < 0, f'expected vy < 0 at 248: {out[248]}'
    assert parse_get(out[248], 'oLink', 'Facing') == LINK_RIGHT, f'expected Facing RIGHT at 248: {out[248]}'
    assert parse_get(out[256], 'oLink', 'State') == STATE_SWORD, f'expected State Sword at 256: {out[256]}'
    assert parse_get(out[256], 'oLink', 'Facing') == LINK_RIGHT, f'expected strike Facing RIGHT at 256: {out[256]}'


def case_left_hysteresis_and_eight_ways(program, pack, data):
    cmds = (
        base_room()
        + probe_link(246, 'Facing')
        + probe_link(256, 'Facing')
        + probe_link(266, 'Facing')
        + ['270 place 128 160']
        + probe_link(281, 'vx', 'vy', 'Facing')
        + probe_link(296, 'vx', 'vy')
        + ['305 place 128 128', '306 face up']
        + probe_link(322, 'vx', 'vy', 'Facing')
    )
    sticks = ','.join([
        '230:1:-1:240',
        '240:0:0.743:250', '240:1:-0.669:250',
        '250:0:0.819:260', '250:1:-0.574:260',
        '260:0:0.669:270', '260:1:-0.743:270',
        '275:0:0.309:285', '275:1:-0.951:285',
        '290:0:0.25:300', '290:1:0.25:300',
    ])
    buttons = f'{WAKE_PAD},310:12:325,316:15:325'
    out, _ = run_scene(program, pack, data, cmds, ('--input', buttons, '--sticks', sticks), steps=330)
    assert parse_get(out[246], 'oLink', 'Facing') == LINK_UP, f'48 deg should keep UP: {out[246]}'
    assert parse_get(out[256], 'oLink', 'Facing') == LINK_RIGHT, f'55 deg should switch to RIGHT: {out[256]}'
    assert parse_get(out[266], 'oLink', 'Facing') == LINK_RIGHT, f'42 deg should keep RIGHT: {out[266]}'
    assert parse_get(out[281], 'oLink', 'vx') == 0 and parse_get(out[281], 'oLink', 'vy') < 0, f'18 deg must walk straight UP: {out[281]}'
    assert parse_get(out[296], 'oLink', 'vx') > 0 and parse_get(out[296], 'oLink', 'vy') > 0, f'(0.25,0.25) len>0.3 must walk diag: {out[296]}'
    assert parse_get(out[322], 'oLink', 'Facing') == LINK_UP, f'D-pad UP then UP+RIGHT must keep SNES UP: {out[322]}'


def case_right_walk_left_strike_up(program, pack, data):
    cmds = (
        base_room()
        + probe_link(244, 'State', 'Facing', 'vx')
        + probe_link(245, 'State', 'Facing')
        + probe_link(248, 'State', 'vx', 'vy')
        + probe_link(270, 'State', 'Facing', 'vx')
    )
    sticks = '230:0:-1:285,245:3:-1:249'
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', sticks), steps=290)
    assert parse_get(out[244], 'oLink', 'State') == STATE_WALKING and parse_get(out[244], 'oLink', 'Facing') == LINK_LEFT
    assert parse_get(out[245], 'oLink', 'State') == STATE_SWORD, f'must strike in same step 245: {out[245]}'
    assert parse_get(out[245], 'oLink', 'Facing') == LINK_UP, f'must face UP at 245: {out[245]}'
    assert parse_get(out[248], 'oLink', 'State') == STATE_SWORD and parse_get(out[248], 'oLink', 'vx') == 0 and parse_get(out[248], 'oLink', 'vy') == 0
    assert parse_get(out[270], 'oLink', 'State') == STATE_WALKING and parse_get(out[270], 'oLink', 'Facing') == LINK_LEFT and parse_get(out[270], 'oLink', 'vx') < 0


def case_right_rearm_and_roll(program, pack, data):
    cmds = (
        base_room()
        + ['208 give Sword 2']
        + probe_link(230, 'State', 'Facing')
        + probe_link(250, 'State', 'Facing', 'SwordCharge')
        + probe_link(255, 'State', 'Facing')
        + probe_link(276, 'State', 'Facing')
    )
    sticks = '230:3:-0.8:255,255:2:0.9:265,265:2:0.4:276,276:2:0.8:280'
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', sticks), steps=285)
    assert parse_get(out[230], 'oLink', 'State') == STATE_SWORD and parse_get(out[230], 'oLink', 'Facing') == LINK_UP, f'230: {out[230]}'
    assert parse_get(out[250], 'oLink', 'State') == STATE_STANDING and parse_get(out[250], 'oLink', 'SwordCharge') > 0, f'250: {out[250]}'
    assert parse_get(out[255], 'oLink', 'State') == STATE_SWORD and parse_get(out[255], 'oLink', 'Facing') == LINK_RIGHT, f'roll before charge must strike RIGHT: {out[255]}'
    assert parse_get(out[276], 'oLink', 'State') == STATE_SWORD and parse_get(out[276], 'oLink', 'Facing') == LINK_RIGHT, f're-arm below 0.5 must strike RIGHT: {out[276]}'


def case_right_flick_correction(program, pack, data):
    # Master sword + full hearts: spawns oSwordBeam and breaks oPot.
    # Place pots above (0, -24) and right (24, 0). First 2 samples UP (230, 231), then RIGHT (232..236).
    cmds = (
        base_room()
        + [
            '208 give Sword 5',
            '209 spawn oPot 0 -30',
            '210 spawn oPot 24 0',
        ]
        + probe_link(230, 'State', 'Facing')
        + probe_link(232, 'State', 'Facing')
        + ['234 get oSwordBeam vx', '234 get oSwordBeam vy']
        + ['248 get oPot x']
        # Second stroke at 270: 3 samples UP (270, 271, 272), then RIGHT at 273 -> side must stay fixed at UP!
        + probe_link(274, 'State', 'Facing')
        + ['290 get oPot x']
    )
    sticks = '230:3:-1:232,232:2:1:236,270:3:-1:273,273:2:1:278'
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', sticks), steps=295)
    assert parse_get(out[230], 'oLink', 'State') == STATE_SWORD and parse_get(out[230], 'oLink', 'Facing') == LINK_UP, f'230: {out[230]}'
    assert parse_get(out[232], 'oLink', 'State') == STATE_SWORD and parse_get(out[232], 'oLink', 'Facing') == LINK_RIGHT, f'flick sample 2 must turn RIGHT: {out[232]}'
    assert parse_get(out[234], 'oSwordBeam', 'vx') > 0 and parse_get(out[234], 'oSwordBeam', 'vy') == 0, f'beam must go RIGHT: {out[234]}'
    pots_after_first = parse_raw(out[248], 'oPot', 'x').split()
    assert len(pots_after_first) == 1, f'only the right pot should break (1 pot left): {out[248]}'
    assert parse_get(out[274], 'oLink', 'State') == STATE_SWORD and parse_get(out[274], 'oLink', 'Facing') == LINK_UP, f'after 3 steps side must stay UP: {out[274]}'
    pots_after_second = parse_raw(out[290], 'oPot', 'x').split()
    assert len(pots_after_second) == 0, f'second UP stroke should break the top pot (0 left): {out[290]}'


def case_right_charge_and_spin(program, pack, data):
    cmds = (
        base_room()
        + ['208 give Sword 2']
        + probe_link(230, 'State', 'Facing')
        + probe_link(260, 'State', 'Facing', 'vx', 'SwordCharge')
        + probe_link(304, 'State', 'Facing', 'SwordCharge')
        + probe_link(310, 'State', 'Facing')
    )
    sticks = '230:2:1:300,250:0:-1:275,300:3:1:310'
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', sticks), steps=320)
    assert parse_get(out[230], 'oLink', 'State') == STATE_SWORD and parse_get(out[230], 'oLink', 'Facing') == LINK_RIGHT, f'230: {out[230]}'
    assert parse_get(out[260], 'oLink', 'State') == STATE_WALKING and parse_get(out[260], 'oLink', 'Facing') == LINK_RIGHT, f'260: {out[260]}'
    assert parse_get(out[260], 'oLink', 'vx') < 0 and parse_get(out[260], 'oLink', 'SwordCharge') > 0, f'260 charge: {out[260]}'
    assert parse_get(out[304], 'oLink', 'State') == STATE_STANDING and parse_get(out[304], 'oLink', 'Facing') == LINK_RIGHT and parse_get(out[304], 'oLink', 'SwordCharge') >= 0.95, f'304: {out[304]}'
    assert parse_get(out[310], 'oLink', 'State') == STATE_SWORDSPIN, f'release after charge must spin: {out[310]}'


def case_right_click_opens_status(program, pack, data):
    cmds = (
        base_room()
        + ['220 call NovaSides_Open 0', '239 get global Users']
        + ['240 get global Users'] + probe_link(240, 'State')
        + probe_link(241, 'State')
        + probe_link(245, 'State')
        + probe_link(250, 'State')
        + probe_link(251, 'State', 'Facing')
    )
    out, _ = run_scene(program, pack, data, cmds, ('--input', f'{WAKE_PAD},240:11:244', '--sticks', '240:2:1:255'), steps=260)
    before_users = parse_raw(out[239], 'global', 'Users')
    after_users = parse_raw(out[240], 'global', 'Users')
    assert before_users != after_users, f'click must toggle Status pref: before={before_users} after={after_users}'
    for step in (240, 241, 245, 250):
        assert parse_get(out[step], 'oLink', 'State') != STATE_SWORD, f'must not strike at step {step} (within 10 of click): {out[step]}'
    assert parse_get(out[251], 'oLink', 'State') == STATE_SWORD and parse_get(out[251], 'oLink', 'Facing') == LINK_RIGHT, f'must strike on step 251 (11th after click): {out[251]}'


def case_right_holding_pot(program, pack, data):
    cmds = (
        base_room()
        + ['210 spawn oPot 0 -16', '212 face up']
        + probe_link(232, 'State', 'Facing', 'ItemHolding')
        + probe_link(240, 'State', 'Facing', 'ItemHolding')
        + probe_link(242, 'State', 'Facing', 'ItemHolding')
    )
    out, _ = run_scene(program, pack, data, cmds, ('--input', '215:1:219', '--sticks', '240:2:1:246'), steps=250)
    holding = parse_raw(out[232], 'oLink', 'ItemHolding')
    assert holding != '-4' and 'instance' in holding, f'expected to hold pot at 232: {out[232]}'
    for step in (240, 242):
        assert parse_get(out[step], 'oLink', 'State') not in (STATE_SWORD, STATE_PUTDOWN), f'pot in hands must not strike or put down: {out[step]}'
        assert parse_raw(out[step], 'oLink', 'ItemHolding') == holding, f'pot must stay in hands: {out[step]}'
        assert parse_get(out[step], 'oLink', 'Facing') == LINK_UP, f'facing must not change while holding pot: {out[step]}'


def case_right_holding_bomb_no_putdown(program, pack, data):
    cmds = (
        base_room()
        + ['210 give Bombs 0 5', '211 equip Bombs', '212 face up']
        + probe_link(236, 'State', 'ItemHolding')
        + probe_link(242, 'State', 'ItemHolding')
        + probe_link(244, 'State', 'ItemHolding')
    )
    out, _ = run_scene(program, pack, data, cmds, ('--input', '215:2:219,220:1:224', '--sticks', '242:2:1:248'), steps=252)
    holding = parse_raw(out[236], 'oLink', 'ItemHolding')
    assert holding != '-4' and 'instance' in holding, f'expected to hold bomb at 236: {out[236]}'
    for step in (242, 244):
        assert parse_get(out[step], 'oLink', 'State') not in (STATE_SWORD, STATE_PUTDOWN), f'stick must never put bomb down: {out[step]}'
        assert parse_raw(out[step], 'oLink', 'ItemHolding') == holding, f'bomb must stay in hands: {out[step]}'


def case_behind_link_unchanged(program, pack, data):
    cmds = (
        base_room()
        + ['210 set global NovaCamera 1']
        + ['319 get global NovaThirdTurn']
        + probe_link(325, 'State')
        + ['340 get global NovaThirdTurn']
        + probe_link(340, 'State')
    )
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', '320:2:1:345'), steps=350, quality=1)
    before = parse_get(out[319], 'global', 'NovaThirdTurn')
    after = parse_get(out[340], 'global', 'NovaThirdTurn')
    assert before != after, f'right stick behind Link must turn camera: before={before} after={after}'
    assert parse_get(out[325], 'oLink', 'State') != STATE_SWORD and parse_get(out[340], 'oLink', 'State') != STATE_SWORD


def case_option_off_and_small_pad(program, pack, data):
    cmds = (
        base_room()
        + probe_link(235, 'State', 'Facing')
        + probe_link(238, 'State', 'Facing')
    )
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', '235:2:1:242'), steps=245, ini_extra='[Controls]\r\nRightStick="1"\r\n')
    assert parse_get(out[235], 'oLink', 'State') != STATE_SWORD and parse_get(out[235], 'oLink', 'Facing') == LINK_UP
    assert parse_get(out[238], 'oLink', 'State') != STATE_SWORD and parse_get(out[238], 'oLink', 'Facing') == LINK_UP

    # Open Pause -> Options -> Controls and wrap up from row 0: on 2-stick pad row 4 (right_stick), on SNES row 3 (button_pictures)
    open_controls = '220:8:224,235:13:239,245:1:249,260:5:264,270:5:274,280:5:284,295:12:299'
    out_pad, _ = run_scene(program, pack, data, base_room() + ['310 state'], ('--input', open_controls), steps=315)
    assert any('Controls row 4' in line for line in out_pad[310]), f'2-stick pad should have row 4 (right_stick): {out_pad[310]}'
    out_snes, _ = run_scene(program, pack, data, base_room() + ['310 state'], ('--controller', 'snes', '--input', open_controls), steps=315)
    assert any('Controls row 3' in line for line in out_snes[310]), f'SNES pad should hide right_stick (last row 3): {out_snes[310]}'


def case_couch_two_heroes(program, pack, data):
    cmds = (
        base_room()
        + [
            '275 as 0 get oLink State', '275 as 0 get oLink Facing',
            '275 as 1 get oLink State', '275 as 1 get oLink Facing',
            '300 as 0 get oLink State', '300 as 0 get oLink Facing',
            '300 as 1 get oLink State', '300 as 1 get oLink Facing',
        ]
    )
    args = (
        '--input', WAKE_PAD,
        '--sticks', '265:0:-1:305,275:3:-1:279',
        '--second', '230:1:236',
        '--second-sticks', '265:0:1:305,275:3:1:279',
    )
    out, _ = run_scene(program, pack, data, cmds, args, steps=310)
    assert parse_get(out[275], 'oLink', 'State', 0) == STATE_SWORD and parse_get(out[275], 'oLink', 'Facing', 0) == LINK_UP, f'hero 0 strike: {out[275]}'
    assert parse_get(out[275], 'oLink', 'State', 1) == STATE_SWORD and parse_get(out[275], 'oLink', 'Facing', 1) == LINK_DOWN, f'hero 1 strike: {out[275]}'
    assert parse_get(out[300], 'oLink', 'State', 0) == STATE_WALKING and parse_get(out[300], 'oLink', 'Facing', 0) == LINK_LEFT, f'hero 0 walk on: {out[300]}'
    assert parse_get(out[300], 'oLink', 'State', 1) == STATE_WALKING and parse_get(out[300], 'oLink', 'Facing', 1) == LINK_RIGHT, f'hero 1 walk on: {out[300]}'


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


def case_wire_two_heroes(program, pack, data):
    port = free_port()
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        host_dir, guest_dir = root / 'host', root / 'guest'
        host_dir.mkdir()
        guest_dir.mkdir()
        # Host has RightStick=0 (Sword), Guest has RightStick=1 (Nothing)!
        base_ini = '[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\nHD2DQuality="1"\r\n[Preferences]\r\nLanguage="en"\r\n'
        (host_dir / 'options.ini').write_text(base_ini + '[Controls]\r\nRightStick="0"\r\n')
        (guest_dir / 'options.ini').write_text(base_ini + '[Controls]\r\nRightStick="1"\r\n')

        host_cmds = (
            base_room()
            + ['215 net invite', '216 net direct']
            + [f'{s} as 1 get oLink State' for s in range(350, 900, 4)]
            + [cmd for s in range(400, 950, 4) for cmd in (f'{s} as 1 get oLink Facing', f'{s} as 1 get oLink vx', f'{s} as 1 get oLink vy')]
            + [cmd for s in range(960, 972) for cmd in (f'{s} as 0 get oLink State', f'{s} as 0 get oLink Facing')]
        )
        host_cmds.sort(key=lambda c: int(c.split()[0]))
        (host_dir / 'nova-stage.txt').write_text('\n'.join(host_cmds) + '\n')
        (guest_dir / 'nova-stage.txt').write_text('1 day 5 10\n')

        def start(name, save_dir, extra, max_steps=1000):
            home = root / f'{name}_home'
            home.mkdir()
            call = [program, '--additions', pack, '--saves', str(save_dir), '--hidden', '--mute', '--fast', '--strict', '--seed', '6',
                    '--screen', '320x240', '--steps', str(max_steps), *extra, data]
            env = {**{k: v for k, v in os.environ.items() if k != 'XDG_CACHE_HOME'}, 'HOME': str(home), 'XDG_DATA_HOME': str(home / '.local/share')}
            return subprocess.Popen(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=env)

        host_lines, guest_lines = [], []
        host = start('host', host_dir, ['--through', f'home:{port}', '--input', WAKE_PAD, '--sticks', '960:3:-1:966'], max_steps=1000)

        def pump(proc, bag):
            for line in proc.stdout:
                bag.append(line.rstrip('\n'))

        t_host = threading.Thread(target=pump, args=(host, host_lines), daemon=True)
        t_host.start()

        code = None
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline and code is None:
            for line in list(host_lines):
                m = CODE_RE.match(line)
                if m:
                    code = m.group(1)
                    break
            if host.poll() is not None:
                break
            time.sleep(0.05)
        if not code:
            host.kill()
            raise AssertionError('host never printed invite code:\n' + '\n'.join(host_lines[-20:]))

        # Guest connects well before step 400: 400..460 right stick (RightStick=1 on guest -> ignored),
        # 480..500 left stick UP, 500..550 left stick 60 deg -> diag UP-RIGHT + Facing RIGHT.
        guest = start('guest', guest_dir, [
            '--through', f'home:{port}', '--together', f'join:{code}',
            '--input', '9:12:12',
            '--sticks', '400:2:1:460,480:1:-1:500,500:0:0.866:550,500:1:-0.5:550',
        ], max_steps=1000)
        t_guest = threading.Thread(target=pump, args=(guest, guest_lines), daemon=True)
        t_guest.start()

        try:
            host.wait(timeout=60)
            guest.wait(timeout=60)
        finally:
            for p in (host, guest):
                if p.poll() is None:
                    p.kill()
            t_host.join(2)
            t_guest.join(2)

        assert host.returncode == 0, 'host failed:\n' + '\n'.join(host_lines[-25:])
        assert guest.returncode == 0, 'guest failed:\n' + '\n'.join(guest_lines[-25:])
        assert not any('differs' in l for l in host_lines + guest_lines), 'wire desync detected!'

        host_sums = {int(m.group(1)): (m.group(2), int(m.group(3))) for l in host_lines if (m := SUM_RE.match(l))}
        guest_sums = {int(m.group(1)): (m.group(2), int(m.group(3))) for l in guest_lines if (m := SUM_RE.match(l))}
        shared = sorted(set(host_sums) & set(guest_sums))
        assert shared and any(host_sums[s][1] == 2 for s in shared), f'guest never joined with matching sums: {shared}\nhost: {host_lines[-10:]}\nguest: {guest_lines[-10:]}'
        for s in shared:
            assert host_sums[s] == guest_sums[s], f'sum mismatch at step {s}: host={host_sums[s]} guest={guest_sums[s]}'

        out = parse_stage('\n'.join(host_lines))
        struck_up = any(
            parse_get(out[s], 'oLink', 'State', 0) == STATE_SWORD and parse_get(out[s], 'oLink', 'Facing', 0) == LINK_UP
            for s in range(960, 972) if s in out
        )
        assert struck_up, f'host right stick did not strike UP over wire: { {s: out.get(s) for s in range(960, 972)} }'
        for s in range(350, 900, 4):
            assert parse_get(out[s], 'oLink', 'State', 1) != STATE_SWORD, f'guest with option off struck at {s}: {out[s]}'
        faced_up = any(parse_get(out[s], 'oLink', 'Facing', 1) == LINK_UP for s in range(400, 950, 4) if s in out)
        diag_right = any(
            parse_get(out[s], 'oLink', 'Facing', 1) == LINK_RIGHT and parse_get(out[s], 'oLink', 'vx', 1) > 0 and parse_get(out[s], 'oLink', 'vy', 1) < 0
            for s in range(400, 950, 4) if s in out
        )
        assert faced_up, f'guest left stick UP never registered: { {s: out.get(s) for s in range(400, 950, 40)} }'
        assert diag_right, f'guest left stick 60 deg never faced RIGHT + diag UP-RIGHT: { {s: out.get(s) for s in range(400, 950, 40)} }'


CASES = {
    'left_60_from_up': case_left_60_from_up,
    'left_hysteresis_and_eight_ways': case_left_hysteresis_and_eight_ways,
    'right_walk_left_strike_up': case_right_walk_left_strike_up,
    'right_rearm_and_roll': case_right_rearm_and_roll,
    'right_flick_correction': case_right_flick_correction,
    'right_charge_and_spin': case_right_charge_and_spin,
    'right_click_opens_status': case_right_click_opens_status,
    'right_holding_pot': case_right_holding_pot,
    'right_holding_bomb_no_putdown': case_right_holding_bomb_no_putdown,
    'behind_link_unchanged': case_behind_link_unchanged,
    'option_off_and_small_pad': case_option_off_and_small_pad,
    'couch_two_heroes': case_couch_two_heroes,
    'wire_two_heroes': case_wire_two_heroes,
}


def main():
    fill_memory()
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    program, pack, data, *wanted = sys.argv[1:]
    names = wanted or list(CASES)
    failed = 0
    for name in names:
        try:
            CASES[name](program, pack, data)
            print(f'{name}: good', flush=True)
        except Exception as exc:
            print(f'{name}: WRONG {exc}', flush=True)
            failed += 1
    print(f'{len(names) - failed} good, {failed} wrong')
    return bool(failed)


if __name__ == '__main__':
    raise SystemExit(main())
