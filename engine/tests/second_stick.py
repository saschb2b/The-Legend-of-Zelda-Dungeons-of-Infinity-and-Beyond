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
    # Walking LEFT with left stick, pushing right stick UP strikes UP in the same step AND keeps walking LEFT during the stroke!
    cmds = (
        base_room()
        + probe_link(244, 'State', 'Facing', 'vx', 'x')
        + probe_link(245, 'State', 'Facing', 'vx', 'x')
        + probe_link(250, 'State', 'Facing', 'vx', 'vy', 'x')
        + probe_link(270, 'State', 'Facing', 'vx')
    )
    sticks = '230:0:-1:285,245:3:-1:249'
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', sticks), steps=290)
    assert parse_get(out[244], 'oLink', 'State') == STATE_WALKING and parse_get(out[244], 'oLink', 'Facing') == LINK_LEFT
    assert parse_get(out[245], 'oLink', 'State') == STATE_SWORD and parse_get(out[245], 'oLink', 'Facing') == LINK_UP, f'245: {out[245]}'
    assert parse_get(out[250], 'oLink', 'State') == STATE_SWORD and parse_get(out[250], 'oLink', 'vx') < 0 and parse_get(out[250], 'oLink', 'vy') == 0, f'must walk LEFT during stroke at 250: {out[250]}'
    assert parse_get(out[250], 'oLink', 'x') < parse_get(out[245], 'oLink', 'x') - 3, f'must have moved LEFT during stroke: 245={out[245]} 250={out[250]}'
    assert parse_get(out[270], 'oLink', 'State') == STATE_WALKING and parse_get(out[270], 'oLink', 'Facing') == LINK_LEFT and parse_get(out[270], 'oLink', 'vx') < 0


def case_right_held_repeats_and_pace(program, pack, data):
    # Held 100 steps (230..330) while walking LEFT (and holding Run!), then diagonal UP-LEFT, then letting go at 330:
    # - 5 or 6 strokes in 100 steps, all facing RIGHT, SwordCharge stays 0
    # - moves on in EVERY stroke at CarryingSpeed (1.25 straight, 1.25*13/20 = 0.8125 diagonal) both during and between strokes
    # - ignores Run while right stick is held
    # - after letting go at 330, next non-sword step faces LEFT and returns to full walk/run speed!
    cmds = (
        base_room()
        + ['208 give Sword 2', '225 place 200 160']
        + [cmd for s in range(230, 355) for cmd in probe_link(s, 'State', 'Facing', 'x', 'y', 'vx', 'vy', 'SwordCharge')]
    )
    # Left stick LEFT 230..290, then UP-LEFT 290..315, then LEFT 315..354; Run (A=1) held 230..354; Right stick RIGHT 230..330
    sticks = '230:0:-1:290,290:0:-0.707:315,290:1:-0.707:315,315:0:-1:354,230:2:1:330'
    out, _ = run_scene(program, pack, data, cmds, ('--input', f'{WAKE_PAD},230:1:354', '--sticks', sticks), steps=358)

    strokes = []
    in_stroke = False
    start_s = None
    for s in range(230, 330):
        st = parse_get(out[s], 'oLink', 'State')
        assert parse_get(out[s], 'oLink', 'SwordCharge') == 0, f'right stick must never charge at {s}: {out[s]}'
        assert parse_get(out[s], 'oLink', 'Facing') == LINK_RIGHT, f'must keep RIGHT while held at {s}: {out[s]}'
        if st == STATE_SWORD and not in_stroke:
            in_stroke = True
            start_s = s
        elif st != STATE_SWORD and in_stroke:
            strokes.append((start_s, s - 1))
            in_stroke = False
    if in_stroke:
        strokes.append((start_s, 329))

    assert 5 <= len(strokes) <= 6, f'expected 5 or 6 strokes in 100 steps, got {len(strokes)}: {strokes}'
    for a, b in strokes:
        x0, y0 = parse_get(out[a], 'oLink', 'x'), parse_get(out[a], 'oLink', 'y')
        x1, y1 = parse_get(out[b], 'oLink', 'x'), parse_get(out[b], 'oLink', 'y')
        assert (x1 < x0 - 1) or (y1 < y0 - 1), f'did not move during stroke {a}..{b}: ({x0},{y0})->({x1},{y1})'

    # Pace check: straight during stroke (235) and between strokes (first non-sword after stroke 0)
    assert abs(parse_get(out[235], 'oLink', 'vx') - (-1.25)) < 0.02, f'straight stroke pace must be CarryingSpeed (-1.25): {out[235]}'
    between = strokes[0][1] + 1
    assert parse_get(out[between], 'oLink', 'State') != STATE_SWORD
    assert abs(parse_get(out[between], 'oLink', 'vx') - (-1.25)) < 0.02, f'between-stroke pace must be CarryingSpeed (-1.25): {out[between]}'
    # Diagonal pace check (295..310): CarryingSpeed * 13 / 20 = 0.8125
    diag_steps = [s for s in range(295, 312) if abs(parse_get(out[s], 'oLink', 'vx') - (-1.25 * 13 / 20)) < 0.02 and abs(parse_get(out[s], 'oLink', 'vy') - (-1.25 * 13 / 20)) < 0.02]
    assert len(diag_steps) >= 10, f'diagonal pace must be CarryingSpeed*13/20 (-0.8125): { {s: out[s] for s in range(295, 305)} }'

    # After letting go at 330: as soon as non-sword resumes, faces LEFT and runs faster than CarryingSpeed!
    first_free = next(s for s in range(330, 354) if parse_get(out[s], 'oLink', 'State') != STATE_SWORD)
    assert parse_get(out[first_free], 'oLink', 'Facing') == LINK_LEFT, f'must face LEFT immediately on release at {first_free}: {out[first_free]}'
    assert parse_get(out[first_free], 'oLink', 'vx') < -1.45, f'must return to normal/run speed after release at {first_free}: {out[first_free]}'


def case_right_rearm_and_roll(program, pack, data):
    # 230: strike UP (ends at step 243).
    # 244 (very next step, BEFORE 3-step pause!): roll RIGHT (> 55 deg) -> strikes RIGHT immediately WITHOUT pause!
    # 260..274: release below 0.5 (re-arms), push RIGHT at 275 -> strikes RIGHT.
    cmds = (
        base_room()
        + ['208 give Sword 2']
        + [cmd for s in (230, 243, 244, 245, 275) for cmd in probe_link(s, 'State', 'Facing', 'SwordCharge')]
    )
    sticks = '230:3:-0.8:244,244:2:0.9:260,260:2:0.4:275,275:2:0.8:280'
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', sticks), steps=285)
    assert parse_get(out[230], 'oLink', 'State') == STATE_SWORD and parse_get(out[230], 'oLink', 'Facing') == LINK_UP, f'230: {out[230]}'
    rolled_now = any(parse_get(out[s], 'oLink', 'State') == STATE_SWORD and parse_get(out[s], 'oLink', 'Facing') == LINK_RIGHT for s in (244, 245))
    assert rolled_now, f'rolling past 55 deg must strike immediately without pause: 244={out[244]} 245={out[245]}'
    assert parse_get(out[275], 'oLink', 'State') == STATE_SWORD and parse_get(out[275], 'oLink', 'Facing') == LINK_RIGHT, f're-arm below 0.5 must strike RIGHT: {out[275]}'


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


def case_b_unchanged_and_no_stick_charge(program, pack, data):
    # B button (0) stays bit for bit as on the SNES: stands still during stroke, holds to charge, touching right stick
    # while charging or charged does NOT lose the charge, releasing B spins!
    cmds = (
        base_room()
        + ['208 give Sword 2']
        + probe_link(230, 'State', 'Facing', 'x')
        + probe_link(236, 'State', 'vx', 'x')
        + probe_link(260, 'State', 'Facing', 'SwordCharge')
        + probe_link(304, 'State', 'Facing', 'SwordCharge')
        + probe_link(310, 'State', 'Facing')
    )
    # Walk LEFT throughout (225..315); press & hold B (0) 230..310; push right stick UP while charging (255..265) and while charged (298..306)!
    out, _ = run_scene(
        program, pack, data, cmds,
        ('--input', f'{WAKE_PAD},230:0:310', '--sticks', '225:0:-1:315,255:3:-1:265,298:3:-1:306'),
        steps=320,
    )
    assert parse_get(out[230], 'oLink', 'State') == STATE_SWORD and parse_get(out[230], 'oLink', 'Facing') == LINK_LEFT, f'B stroke at 230: {out[230]}'
    assert parse_get(out[236], 'oLink', 'State') == STATE_SWORD and parse_get(out[236], 'oLink', 'vx') == 0, f'B stroke must stand still: {out[236]}'
    assert parse_get(out[260], 'oLink', 'SwordCharge') > 0 and parse_get(out[260], 'oLink', 'Facing') == LINK_LEFT, f'touching right stick must not interrupt B charge: {out[260]}'
    assert parse_get(out[304], 'oLink', 'SwordCharge') >= 0.95 and parse_get(out[304], 'oLink', 'Facing') == LINK_LEFT, f'touching right stick must not lose full B charge: {out[304]}'
    assert parse_get(out[310], 'oLink', 'State') == STATE_SWORDSPIN, f'releasing B after charge must spin: {out[310]}'


def case_right_click_opens_status(program, pack, data):
    cmds = (
        base_room()
        + ['220 call NovaSides_Open 0', '239 get global Users']
        + ['240 get global Users']
        + [cmd for s in (240, 241, 245, 250, 251, 255, 262, 290, 291) for cmd in probe_link(s, 'State', 'Facing')]
    )
    # 240: click R3 while leaning RIGHT continuously 240..258 -> opens Status, NO stroke at 240..250 AND still NO stroke at 251..255 (click used up push!)
    # 258..262: release below 0.5, push fresh at 262 -> strikes RIGHT (finishes around 274).
    # 280: click R3 with stick centered; 290 (10th after click) stays muted; fresh push at 291 (11th after click) strikes LEFT!
    out, _ = run_scene(
        program, pack, data, cmds,
        ('--input', f'{WAKE_PAD},240:11:244,280:11:284', '--sticks', '240:2:1:258,262:2:1:264,291:2:-1:295'),
        steps=298,
    )
    before_users = parse_raw(out[239], 'global', 'Users')
    after_users = parse_raw(out[240], 'global', 'Users')
    assert before_users != after_users, f'click must toggle Status pref: before={before_users} after={after_users}'
    for step in (240, 241, 245, 250, 251, 255):
        assert parse_get(out[step], 'oLink', 'State') != STATE_SWORD, f'must not strike at step {step}: {out[step]}'
    assert parse_get(out[262], 'oLink', 'State') == STATE_SWORD and parse_get(out[262], 'oLink', 'Facing') == LINK_RIGHT, f'fresh push after release must strike RIGHT at 262: {out[262]}'
    assert parse_get(out[290], 'oLink', 'State') != STATE_SWORD, f'290 (10th after click at 280) must stay muted: {out[290]}'
    assert parse_get(out[291], 'oLink', 'State') == STATE_SWORD and parse_get(out[291], 'oLink', 'Facing') == LINK_LEFT, f'fresh push at 291 (11th after click) must strike LEFT: {out[291]}'


def case_right_must_rest_first(program, pack, data):
    # Right stick stuck at (-1, -1) from step 0 through 419 (200+ steps in gameplay, e.g., mis-mapped trigger on a cheap controller):
    # never strikes. Once it rests below 0.5 (420..424), pushing RIGHT at 425 strikes normally.
    cmds = (
        base_room()
        + [cmd for s in range(210, 420, 5) for cmd in probe_link(s, 'State', 'SwordCharge')]
        + probe_link(425, 'State', 'Facing')
    )
    out, _ = run_scene(
        program, pack, data, cmds,
        ('--input', WAKE_PAD, '--sticks', '0:2:-1:420,0:3:-1:420,425:2:1:430'),
        steps=435,
    )
    for s in range(210, 420, 5):
        assert parse_get(out[s], 'oLink', 'State') != STATE_SWORD, f'stuck stick at -1/-1 struck at {s}: {out[s]}'
        assert parse_get(out[s], 'oLink', 'SwordCharge') == 0, f'stuck stick at -1/-1 charged at {s}: {out[s]}'
    assert parse_get(out[425], 'oLink', 'State') == STATE_SWORD and parse_get(out[425], 'oLink', 'Facing') == LINK_RIGHT, f'after resting below 0.5 must strike RIGHT at 425: {out[425]}'


def case_right_roll_quiet_border(program, pack, data):
    # Held at 45 +/- 4 degrees (41 deg and 49 deg alternating every 2 steps for 100 steps):
    # must strike repeatedly ONLY to the initial side (UP), never flipping to RIGHT, and never charging.
    cmds = (
        base_room()
        + ['208 give Sword 2']
        + [cmd for s in range(230, 330) for cmd in probe_link(s, 'State', 'Facing', 'SwordCharge')]
    )
    pushes = []
    for s in range(230, 330, 2):
        # 41 deg: (0.656, -0.755), 49 deg: (0.755, -0.656)
        if ((s - 230) // 2) % 2 == 0:
            pushes += [f'{s}:2:0.656:{s + 2}', f'{s}:3:-0.755:{s + 2}']
        else:
            pushes += [f'{s}:2:0.755:{s + 2}', f'{s}:3:-0.656:{s + 2}']
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', ','.join(pushes)), steps=335)
    entries = 0
    prev = 0
    for s in range(230, 330):
        st = parse_get(out[s], 'oLink', 'State')
        assert parse_get(out[s], 'oLink', 'Facing') == LINK_UP, f'wobbling 45 +/- 4 deg flipped side at {s}: {out[s]}'
        assert parse_get(out[s], 'oLink', 'SwordCharge') == 0, f'right stick charged at {s}: {out[s]}'
        if st == STATE_SWORD and prev != STATE_SWORD:
            entries += 1
        prev = st
    assert 5 <= entries <= 6, f'expected 5-6 strokes to UP in 100 steps (not rapid roll-strikes), got {entries}'


def case_right_stops_at_doors_and_edges(program, pack, data):
    # A stroke begun one step before a door, a passage and the room's edge, in all four directions, on two floors (1 and 6):
    # Link stands still during the stroke, never leaves the room without a transition and never ends up in a wall.
    checks = [
        # (floor, room, px, py, left_axis, left_val, desc)
        # Floor 1: dungeon doors in all four directions + inside Top door passage
        (1, 0, 128, 54, 1, -1, 'f1_door_up'),
        (1, 0, 184, 214, 1, 1, 'f1_door_down'),
        (1, 0, 208, 128, 0, 1, 'f1_door_right'),
        (1, 1, 48, 128, 0, -1, 'f1_door_left'),
        (1, 0, 128, 42, 1, -1, 'f1_passage_up'),
        # Floor 6 (Village): open room edges in all four directions + house door
        (6, 0, 495, 256, 0, 1, 'f6_edge_right'),
        (6, 1, 17, 256, 0, -1, 'f6_edge_left'),
        (6, 0, 256, 29, 1, -1, 'f6_edge_up'),
        (6, 0, 256, 483, 1, 1, 'f6_edge_down'),
        (6, 0, 296, 150, 1, -1, 'f6_house_door_up'),
    ]
    for floor, room, px, py, axis, val, desc in checks:
        cmds = [
            '1 day 5 10', '2 play 0', f'60 floor {floor}', f'200 room {room}', '204 clear', '205 safe',
            f'220 place {px} {py}',
            *probe_link(229, 'x', 'y', 'RoomIndex'),
            *probe_link(230, 'State', 'x', 'y', 'vx', 'vy', 'RoomIndex'),
            *probe_link(236, 'State', 'x', 'y', 'vx', 'vy', 'RoomIndex'),
            *probe_link(242, 'State', 'x', 'y', 'RoomIndex'),
            '242 get oCamera RoomTransition',
        ]
        # Left stick pushes straight toward the door/edge during 230..244 while right stick strikes at 230..235!
        sticks = f'230:{axis}:{val}:244,230:2:1:235'
        out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', sticks), steps=248)
        x0, y0, r0 = parse_get(out[229], 'oLink', 'x'), parse_get(out[229], 'oLink', 'y'), parse_get(out[229], 'oLink', 'RoomIndex')
        assert parse_get(out[230], 'oLink', 'State') == STATE_SWORD, f'{desc}: did not strike at 230: {out[230]}'
        assert parse_get(out[236], 'oLink', 'vx') == 0 and parse_get(out[236], 'oLink', 'vy') == 0, f'{desc}: walked into door/edge at 236: {out[236]}'
        assert parse_get(out[242], 'oLink', 'x') == x0 and parse_get(out[242], 'oLink', 'y') == y0, f'{desc}: moved from ({x0},{y0}) to ({out[242]})'
        assert parse_get(out[242], 'oLink', 'RoomIndex') == r0, f'{desc}: changed room during stroke: {out[242]}'
        assert parse_get(out[242], 'oCamera', 'RoomTransition') == 0, f'{desc}: triggered room transition during stroke: {out[242]}'


def case_right_master_beam_one_at_a_time(program, pack, data):
    # Master Sword + full hearts + holding right stick for 50 steps: walks on, strikes repeatedly, at most 1 oSwordBeam at once.
    cmds = (
        base_room()
        + ['208 give Sword 5', '220 place 180 140']
        + [f'{s} get oSwordBeam x' for s in range(230, 285)]
        + [cmd for s in (232, 260, 280) for cmd in probe_link(s, 'x', 'State')]
    )
    cmds.sort(key=lambda c: int(c.split()[0]))
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', '230:0:-1:285,230:2:1:285'), steps=288)
    saw_beam = False
    for s in range(230, 285):
        beams = parse_raw(out[s], 'oSwordBeam', 'x').split()
        assert len(beams) <= 1, f'more than 1 oSwordBeam at step {s}: {beams}'
        if beams:
            saw_beam = True
    assert saw_beam, 'expected at least one Master Sword beam'
    assert parse_get(out[280], 'oLink', 'x') < parse_get(out[232], 'oLink', 'x') - 30, f'expected walking left while beaming: 232={out[232]} 280={out[280]}'


def case_right_without_sword(program, pack, data):
    cmds = (
        base_room()
        + ['208 call Inventory_DeleteItemClass 44']
        + probe_link(230, 'State', 'Facing')
        + probe_link(233, 'State', 'Facing')
    )
    out, _ = run_scene(program, pack, data, cmds, ('--input', WAKE_PAD, '--sticks', '230:2:1:238'), steps=242)
    for step in (230, 233):
        assert parse_get(out[step], 'oLink', 'State') != STATE_SWORD, f'without sword must not strike at {step}: {out[step]}'
        assert parse_get(out[step], 'oLink', 'Facing') == LINK_UP, f'without sword must not turn at {step}: {out[step]}'


def case_right_after_small_game(program, pack, data):
    # Enter the Table of Ice (oNovaPlay) in village arcade (6:7), verify oNovaIce is active, then press B to leave while right stick is pushed past 0.7:
    # leaving oNovaPlay must mute right-stick strikes for 10 steps and require resting below 0.5 first.
    cmds = [
        '1 day 5 10',
        '2 play 0',
        '60 floor 6',
        '300 room 7',
        '304 clear',
        '305 safe',
        '310 place 211 280',
        '312 face right',
        '340 get oNovaIce Winner',
        '365 get oNovaIce Winner',
        *[cmd for s in range(365, 420, 2) for cmd in probe_link(s, 'State')],
        '430 get oLink State',
        '430 get oLink Facing',
    ]
    # 320: A enters oNovaIce; 355: B leaves oNovaIce while right stick is held RIGHT from 350..415;
    # 415..428: rest below 0.5; 430: fresh push LEFT -> strikes LEFT!
    out, _ = run_scene(
        program, pack, data, cmds,
        ('--input', '308:12:310,320:1:324,355:0:359', '--sticks', '350:2:1:415,430:2:-1:434'),
        steps=438,
    )
    assert parse_raw(out[340], 'oNovaIce', 'Winner') != '', f'expected oNovaIce active at 340: {out[340]}'
    for s in range(365, 420, 2):
        assert parse_get(out[s], 'oLink', 'State') != STATE_SWORD, f'lingering right stick after oNovaPlay must not strike at {s}: {out[s]}'
    assert parse_get(out[430], 'oLink', 'State') == STATE_SWORD and parse_get(out[430], 'oLink', 'Facing') == LINK_LEFT, f'after resting below 0.5 must strike LEFT at 430: {out[430]}'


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
            + ['215 net invite', '216 net direct', '910 as 0 place 180 140']
            + [f'{s} as 1 get oLink State' for s in range(350, 900, 4)]
            + [cmd for s in range(400, 950, 4) for cmd in (f'{s} as 1 get oLink Facing', f'{s} as 1 get oLink vx', f'{s} as 1 get oLink vy')]
            + [cmd for s in range(920, 985, 2) for cmd in (f'{s} as 0 get oLink State', f'{s} as 0 get oLink Facing', f'{s} as 0 get oLink x')]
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
        # Host walks LEFT while holding right stick UP for 60 steps (920..980): multiple walk-strikes over the wire!
        host = start('host', host_dir, ['--through', f'home:{port}', '--input', WAKE_PAD, '--sticks', '920:0:-1:980,920:3:-1:980'], max_steps=1000)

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
        struck_up = [s for s in range(920, 985, 2) if s in out and parse_get(out[s], 'oLink', 'State', 0) == STATE_SWORD and parse_get(out[s], 'oLink', 'Facing', 0) == LINK_UP]
        assert len(struck_up) >= 10, f'host right stick did not strike UP repeatedly while walking over wire: {struck_up}'
        x_start = parse_get(out[920], 'oLink', 'x', 0)
        x_end = parse_get(out[978], 'oLink', 'x', 0)
        assert x_end < x_start - 30, f'host did not walk LEFT while striking over wire: start={x_start} end={x_end}'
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
    'right_held_repeats_and_pace': case_right_held_repeats_and_pace,
    'right_rearm_and_roll': case_right_rearm_and_roll,
    'right_flick_correction': case_right_flick_correction,
    'b_unchanged_and_no_stick_charge': case_b_unchanged_and_no_stick_charge,
    'right_click_opens_status': case_right_click_opens_status,
    'right_must_rest_first': case_right_must_rest_first,
    'right_roll_quiet_border': case_right_roll_quiet_border,
    'right_stops_at_doors_and_edges': case_right_stops_at_doors_and_edges,
    'right_master_beam_one_at_a_time': case_right_master_beam_one_at_a_time,
    'right_without_sword': case_right_without_sword,
    'right_after_small_game': case_right_after_small_game,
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
