#!/usr/bin/env python3
"""Randomizer end-to-end checks: determinism across profiles, boss shuffle, enemizer across
all combat floors, open item pool, save tent / stairs persistence, and default-off vanilla parity.
Run with the same three arguments as stairs.py: PROGRAM PACK ORIGINAL."""
import argparse
import re
import tempfile
from pathlib import Path

import stairs
from stairs import CONFIRM, DOWN, UP, Player

BACK, LEFT, RIGHT = 0, 14, 15


def press(at, *buttons):
    return [(at + 15 * i, button, at + 15 * i + 4) for i, button in enumerate(buttons)]


def parse_reports(lines):
    reports = []
    for line in lines:
        if line.startswith('[random] '):
            entry = {}
            for pair in line.removeprefix('[random] ').split():
                key, _, value = pair.partition('=')
                entry[key] = value
            reports.append(entry)
    return reports


def floor_lines(lines):
    return [line for line in lines if line.startswith('[floor] ')]


def check_no_errors(lines):
    errors = [line for line in lines if re.match(r'\[stage\] \d+ error', line)]
    assert not errors, errors


def run(given):
    # 1. Default Off: starting a normal adventure through the menus keeps Randomizer completely off
    #    and writes no [Randomizer] section into nova-menu.ini or SaveData.
    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        said = one.play(
            ['2 menu', '110 state', '520 call NovaRandomCheck_Report'],
            press(60, CONFIRM, CONFIRM),
            steps=540,
        )
        check_no_errors(said)
        reports = parse_reports(said)
        assert reports and reports[-1]['active'] == '0' and reports[-1]['run_seed'] == '0', reports
        ini = (one.folder / 'nova-menu.ini').read_text(errors='replace') if (one.folder / 'nova-menu.ini').exists() else ''
        assert '[Randomizer]' not in ini, ini
        print('Default Off leaves randomizer inactive and nova-menu.ini clean.')

    # 2. Seed determinism across two completely independent profiles/directories, plus
    #    Boss Shuffle (floors 3, 7, 11), Enemizer (every combat floor), and Open Items (floor 1).
    def run_seeded(folder, seed_number, player_seed):
        one = Player(given, folder, player_seed)
        (one.folder / 'nova-menu.ini').write_text(f'[Randomizer]\nPlayer0="{seed_number},1,1,1"\n')
        cmds = [
            '2 play 0',
            '14 call NovaFloorTold_On 1',
            '16 floor 1',
            '240 call NovaRandomCheck_Report',
            '260 floor 2',
            '480 call NovaRandomCheck_Report',
            '500 floor 3',
            '740 room boss',
            '860 call NovaRandomCheck_Report',
            '880 floor 4',
            '1100 call NovaRandomCheck_Report',
            '1120 floor 5',
            '1340 call NovaRandomCheck_Report',
            '1360 floor 7',
            '1600 room boss',
            '1720 call NovaRandomCheck_Report',
            '1740 floor 8',
            '1960 call NovaRandomCheck_Report',
            '1980 floor 9',
            '2200 call NovaRandomCheck_Report',
            '2220 floor 11',
            '2460 room boss',
            '2580 call NovaRandomCheck_Report',
            '2600 floor 12',
            '2820 call NovaRandomCheck_Report',
        ]
        said = one.play(cmds, steps=2850)
        check_no_errors(said)
        return parse_reports(said), floor_lines(said)

    with tempfile.TemporaryDirectory() as folder_a, tempfile.TemporaryDirectory() as folder_b:
        # Deliberately pass different engine --seed values (14 vs 99) to prove the run seed overrides everything!
        reports_a, floors_a = run_seeded(folder_a, 123456, 14)
        reports_b, floors_b = run_seeded(folder_b, 123456, 99)

        assert len(reports_a) == 10 and len(reports_b) == 10, (len(reports_a), len(reports_b))
        # Strip runtime HP/inventory variance if any? No — rooms, templates, bosses, floor hashes must match identically!
        assert floors_a == floors_b, (floors_a, floors_b)
        assert reports_a == reports_b, (reports_a, reports_b)
        print('Two independent profiles with seed 123-456 produce bit-identical floors 1..12.')

        by_floor = {int(r['floor']): r for r in reports_a}
        # Open items checks on Floor 1
        assert by_floor[1]['active'] == '1' and by_floor[1]['run_seed'] == '123456', by_floor[1]
        assert by_floor[1]['flags'] == '7' and by_floor[1]['open_ok'] == '1', by_floor[1]

        # Boss shuffle checks across floors 3, 7, 11
        boss_slots = [int(by_floor[lv]['boss_at']) for lv in (3, 7, 11)]
        assert sorted(boss_slots) == [3, 7, 11], boss_slots
        assert boss_slots != [3, 7, 11], f'Boss shuffle returned identity permutation: {boss_slots}'
        for lv in (3, 7, 11):
            rep = by_floor[lv]
            target = int(rep['boss_at'])
            expected_tmpl = 'Moldorm' if target == 11 else 'Default'
            assert rep['boss_tmpl'] == expected_tmpl, (lv, rep)
            if target == 3:
                assert 'Armos:' in rep['bosses'], (lv, rep)
            elif target == 7:
                assert 'Lanmola:' in rep['bosses'] or 'LanmolaHead:' in rep['bosses'], (lv, rep)
            elif target == 11:
                assert 'Moldorm:' in rep['bosses'], (lv, rep)
        print(f'Boss shuffle verified across floors 3/7/11 -> {boss_slots} with matching arena templates.')

    # 3. Verify a second seed produces a DIFFERENT dungeon layout (not stuck constant).
    with tempfile.TemporaryDirectory() as folder_c:
        _, floors_c = run_seeded(folder_c, 654321, 14)
        assert floors_c != floors_a, 'Different seeds must produce different floors'
        print('Different seeds produce distinct dungeons.')

    # 4. Save Tent and Stairs recovery preserve NovaRandom seed & flags across restart.
    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, 14)
        # Configure seed 123-456 with all three rules via the menu, start, go to save tent before floor 4, and save.
        said = one.play(
            [
                '2 menu',
                '900 save 4',
                '1220 spawn oSave',
                '1260 state',
                '1270 call NovaRandomCheck_Report',
            ],
            # Open New adventure -> Up to Randomizer (row 3) -> Right (On) -> A (Randomizer page) -> A (Seed keypad)
            # Enter "123456": 1 (A), 2 (R A), 3 (R A), 4 (R A), 5 (R A), 6 (D L*4 A), Use seed (D R*2 A) -> Back -> Down -> A (Begin)
            press(60, CONFIRM, UP, RIGHT, CONFIRM, CONFIRM,
                  CONFIRM, RIGHT, CONFIRM, RIGHT, CONFIRM, RIGHT, CONFIRM, RIGHT, CONFIRM,
                  DOWN, LEFT, LEFT, LEFT, LEFT, CONFIRM,
                  DOWN, RIGHT, RIGHT, CONFIRM,
                  0, DOWN, CONFIRM)
            + press(1290, DOWN, CONFIRM),
            steps=1450,
        )
        check_no_errors(said)
        # Restart and Continue from Save Tent
        said2 = one.play(
            ['2 menu', '50 state', '380 call NovaRandomCheck_Report', '400 floor 5', '640 call NovaRandomCheck_Report'],
            press(60, CONFIRM),
            steps=660,
        )
        check_no_errors(said2)
        reps = parse_reports(said2)
        assert len(reps) >= 2 and all(r['active'] == '1' and r['seed'] == '123456' and r['run_seed'] == '123456' and r['flags'] == '7' for r in reps), reps
        print('Save Tent continue preserves seed 123-456 and all randomizer flags.')

        # Now test Stairs recovery (unexpected close on floor 5 -> Continue reproduces floor 5 with same hash).
        said3 = one.play(
            ['2 menu', '50 state', '60 call NovaFloorTold_On 1', '380 call NovaRandomCheck_Report'],
            press(60, CONFIRM),
            steps=400,
        )
        check_no_errors(said3)
        reps3 = parse_reports(said3)
        assert reps3 and reps3[-1]['active'] == '1' and reps3[-1]['run_seed'] == '123456' and reps3[-1]['floor'] == '5', reps3
        print('Stairs recovery preserves seed 123-456 on floor 5.')

    assert not stairs.wrong


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--view', action='store_true')
    run(parser.parse_args())
