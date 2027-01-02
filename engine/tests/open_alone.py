#!/usr/bin/env python3
"""One public game alone in an open dungeon, offline. From a staged build with test_net_open_lobby, run under bwrap --unshare-net.
Every trial has a relay of its own on the loopback, and all begin the same run. Without a name all of them play, side by side.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

TRIALS = {}


def trial(one):
    """Whoever adds one writes it where it fits. There is no list of them in which two requests meet"""
    TRIALS[one.__name__] = one
    return one


BEGIN = ['1 day 5 10', '1 call NovaOpen_Fixture 0 1 0', '12 play 0']


def play(args, root, name, rows, steps, seed=42):
    """What one game says that does `rows`, and no script of it may fail"""
    folder = root / name
    folder.mkdir()
    (folder / 'nova-stage.txt').write_text('\n'.join(sorted(BEGIN + rows, key=lambda row: int(row.split()[0]))) + '\n')
    (folder / 'options.ini').write_text('[Audio]\nMusicVol="0"\nSFXVol="0"\n[Display]\nHD2D="0"\nHD2DQuality="0"\n')
    env = dict(os.environ, SDL_AUDIODRIVER='dummy', SDL_VIDEODRIVER='offscreen', LIBGL_ALWAYS_SOFTWARE='1', LP_NUM_THREADS='1',
               MESA_SHADER_CACHE_DIR=str(args.build.resolve() / 'open-shaders'), HOME=str(folder), XDG_DATA_HOME=str(folder), XDG_CONFIG_HOME=str(folder))
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as relay, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as line:
        relay.bind(('127.0.0.1', 0))
        line.bind(('127.0.0.1', 0))
        line.connect(relay.getsockname())
        service = subprocess.Popen([args.build / 'test_net_open_lobby', str(relay.fileno()), '6'], pass_fds=(relay.fileno(),),
                                   stdout=subprocess.DEVNULL, env=env)
        try:
            with (folder / 'output.txt').open('w') as output:
                subprocess.run([args.build / 'beyond', '--hidden', '--strict', '--fast', '--screen', '640x480', '--seed', str(seed), '--saves', folder,
                                '--additions', args.build / 'stage/beyond.pack', '--together-test', '--through', 'loop', '--steps', str(steps),
                                args.original], stdout=output, stderr=subprocess.STDOUT, env=env | {'BEYOND_OPEN_TRIAL_FD': str(line.fileno())},
                               pass_fds=(line.fileno(),), check=True, timeout=400)
        finally:
            service.terminate()
            service.wait()
    said = (folder / 'output.txt').read_text(errors='replace')
    wrong = re.findall(r'(?m)^.*(?:script error|\[stage\] \d+ error).*$', said)
    assert not wrong, (name, wrong[:3])
    return said


@trial
def floors(args, root):
    """Two players of one run go through all floors, one of them with a full bag and from the last floor to the first. Both get the same ones"""
    gear = ['20 give Sword 2', '21 give Lamp 0', '22 give Bow 0', '23 give Pendant 2', '24 give Shield 1']

    def walk(name, order, more):
        rows = ['14 call NovaFloorTold_On 2', *more, *(f'{60 + 220 * i} floor {floor}' for i, floor in enumerate(order))]
        made, things = {}, []
        for line in play(args, root, name, rows, 60 + 220 * len(order)).splitlines():
            if line.startswith('[thing] ') and ' ShopItem=1' not in line:
                # Some look at Link while the floor is made, and he comes from elsewhere. The numbers of scripts and grids say how many came before
                things.append(re.sub(r' (?:Dir|vx|vy|WaypointScript|DB_Script\w*)=\S+', '', line[8:]))
            elif found := re.match(r'\[floor\] (\d+): (\d+ rooms \w+), (\d+ things) \w+, (dice \w+)', line):
                made[int(found[1])] = [*found.groups()[1:], *sorted(things)]
                things = []
        return made

    with ThreadPoolExecutor(2) as pool:
        first, second = pool.submit(walk, 'down', range(1, 14), []), pool.submit(walk, 'up', range(13, 0, -1), gear)
        first, second = first.result(), second.result()
    assert set(first) == set(second) == set(range(14)), sorted(first)
    for floor in first:
        other = [(a, b) for a, b in zip(first[floor], second[floor]) if a != b]
        assert not other, f'floor {floor}: {other[0][0][:200]} | {other[0][1][:200]}'
    return f'{len(first)} floors, {sum(len(made) - 3 for made in first.values())} things besides the wares, the same for both'


def seen(said):
    """{step: what "rules sees" told}, {step: his rupees and potions}"""
    return ({int(step): words.split() for step, words in re.findall(r'(?m)^\[w\] (\d+) (.+)$', said)},
            {int(step): (int(rupees), int(potions)) for step, rupees, potions in re.findall(r'(?m)^\[open\] (\d+) .* purse (\d+) potions (\d+) ', said)})


@trial
def shop(args, root):
    """Yes to a potion, and before the late answer he waits, speaks to the shop again or leaves. He gets his potion, and after it every chest still opens"""
    hall = ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '421 rules gear 0 0 -1 -1', '422 call NovaOpen_Coins', '460 call NovaOpen_Late 90',
            '461 rules sees oItem_Treasure.image_index #oDialogueBox oLink.RoomIndex', '545 call NovaOpen_Tell', '790 call NovaOpen_Tell',
            '480 rules shop Potion 1 50', '481 rules hold up', '492 rules hold none', '494 rules hold A', '496 rules hold none',
            '540 rules hold A', '542 rules hold none']
    chest = ['800 rules fresh 0 0 up', '802 spawn oItem_Treasure 0 -10', '803 set oItem_Treasure ContentsObj 20', '820 rules hold A', '823 rules hold none']
    ways = {'waits': [], 'again': ['565 rules hold A', '567 rules hold none', '612 rules hold B', '614 rules hold none'], 'leaves': ['565 rules through 8 none']}
    with ThreadPoolExecutor(3) as pool:
        ends = dict(zip(ways, pool.map(lambda way: seen(play(args, root, f'shop-{way}', hall + ways[way] + chest, 1000)), ways)))
    for way, (row, has) in ends.items():
        assert has[545] == (60, 0), (way, 'he pays or gets it before the answer', has)
        assert has[790] == (10, 1), (way, 'no potion, or not for 50', has)
        assert float(row[990][0]) == 1, (way, 'the chest stays shut')
    assert any(row[1] == '1' for step, row in ends['again'][0].items() if 567 < step < 640), 'he did not speak to the shop again'
    assert ends['leaves'][0][790][2] != ends['leaves'][0][545][2], 'he did not leave'
    return 'a potion for 50 rupees and a chest after it, also if he speaks to the shop again or leaves before the answer'


@trial
def foes(args, root):
    """Five fall within a moment, and every answer takes half a second longer. The host hears of the three that one swing strikes at once, and of each of the five, so nobody else still
    meets one of them"""
    said = play(args, root, 'foes', ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '421 rules gear 0 0 -1 -1', '430 call NovaOpen_Foes oEnemy_Popo', '440 call NovaOpen_Late 30',
                                     '450 call NovaOpen_Strike', '460 call NovaOpen_Wounds', '490 call NovaOpen_Wounds', '900 call NovaOpen_Wounds'], 920)
    told = {int(step): words.split() for step, words in re.findall(r'(?m)^\[wounds\] (\d+) (.+)$', said)}
    assert [word[0] for word in told[460]] == ['1'] * 4 + ['0'], ('only the ice is gone at once', told[460])
    assert told[490][:3] == ['0:8'] * 3, ('the host hears of one after the other', told[490])
    assert told[900] == ['0:8'] * 5, told[900]
    return 'three by a sword, one by fire and one as ice: each with all of its energy'


@trial
def leaves(args, root):
    """Link takes a pile of rupees, beats all five who live here, takes another pile and walks out, and he has no answer yet. What he has done still counts: he gets both piles, and the
    host knows the room as cleared"""
    said = play(args, root, 'leaves', ['160 floor 3', '165 safe 1', '400 room 6', '425 call NovaOpen_Late 60', '430 call NovaOpen_Coins', '440 call NovaOpen_Beat', '445 call NovaOpen_Coins 6',
                                       '460 room 10', '900 call NovaOpen_Tell', '910 call NovaOpen_Look 6'], 920)
    assert seen(said)[1][900][0] == 120, ('not both piles', seen(said)[1][900])
    assert re.search(r'(?m)^\[look\] 910 1$', said), ('nobody else knows that the room is cleared', re.findall(r'(?m)^\[look\].*$', said))
    return 'two piles of rupees and a cleared room, though he was gone before the first answer'


@trial
def mace(args, root):
    """Five soldiers with a mace, and one of them is hit a little. They stay until Link has beaten them, and then the room counts as cleared"""
    said = play(args, root, 'mace', ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '421 rules gear 0 0 -1 -1', '430 call NovaOpen_Foes oEnemy_Soldier_Mace',
                                     '450 call NovaOpen_Scratch', '600 call NovaOpen_Wounds', '610 call NovaOpen_Strike', '900 call NovaOpen_Wounds'], 920)
    told = {int(step): words.split() for step, words in re.findall(r'(?m)^\[wounds\] (\d+) (.+)$', said)}
    assert [word[0] for word in told[600]] == ['1'] * 5, ('gone after one blow', told[600])
    assert told[900] == ['0:8'] * 5, told[900]
    return 'five soldiers with a mace stay until they are beaten'


@trial
def echo(args, root):
    """Link takes 8/7 hearts from an enemy, and the host counts a little more, in 1/256 hearts. The enemy flies back once and feels nothing when this returns, as nobody else has struck. Three more
    hearts of somebody else throw it back again. And what is dead for the others by so little falls here as well"""
    rows = ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '421 rules gear 0 0 -1 -1', '424 rules sees oEnemy_Popo.KnockBackTime', '430 call NovaOpen_Foes oEnemy_Popo']
    ways = {'strikes': ['450 call NovaOpen_Scratch 8 7', '500 call NovaOpen_Ally 3', '590 call NovaOpen_Energy'],
            'falls': ['450 call NovaOpen_Scratch 101755 25600', '500 call NovaOpen_Scratch 101755 25600', '590 call NovaOpen_Energy']}
    with ThreadPoolExecutor(2) as pool:
        ends = dict(zip(ways, pool.map(lambda way: play(args, root, f'echo-{way}', [*rows, *ways[way]], 600), ways)))
    left = {way: re.findall(r'(?m)^\[energy\] 590 (.+)$', said)[0].split() for way, said in ends.items()}
    time = [float(row[0]) for step, row in sorted(seen(ends['strikes'])[0].items()) if step >= 440]
    flies = [440 + i for i in range(1, len(time)) if time[i] > 0 and time[i] >= time[i - 1]]  # otherwise it counts down
    assert len(flies) == 2 and flies[0] < 455 and 500 < flies[1] < 515, ('one blow of Link and one of somebody else', flies)
    assert left == {'strikes': ['3.86', '5', '5', '5', '5'], 'falls': ['-', '8', '8', '8', '8']}, left
    return 'whoever strikes, an enemy flies back once for each blow'


@trial
def hidden(args, root):
    """Five of every kind that lies in the ground or cannot be seen. Link strikes the first one, and somebody else each of them: whoever is out feels it at once, the second as soon as
    it comes out. With the last blow all five fall, wherever they are. They do not count for a cleared room, so it is cleared long before"""
    def one(kind):
        said = play(args, root, f'hidden-{kind}', ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '421 rules gear 0 0 -1 -1', f'430 call NovaOpen_Foes oEnemy_{kind} 1',
                                                   '432 call NovaOpen_Scratch', '440 call NovaOpen_Ally 3', '446 call NovaOpen_Energy', '447 call NovaOpen_Rise',
                                                   '449 call NovaOpen_Energy', '480 call NovaOpen_Ally 8', '560 call NovaOpen_Wounds', '900 call NovaOpen_Energy'], 920)
        return [line.split()[2:] for line in re.findall(r'(?m)^\[(?:energy|wounds)\] .+$', said)]

    kinds = ('Zol', 'Wizzrobe', 'Leever', 'Geldman')
    with ThreadPoolExecutor(4) as pool:
        for kind, (first, out, known, end) in zip(kinds, pool.map(one, kinds)):
            assert end == ['-'] * 5, (kind, 'still there after a blow that fells all five', end)
            assert first == ['4', '8', '8', '8', '8'] and out == ['4', '5', '8', '8', '8'], (kind, first, out)
            assert known == ['0:8'] * 5, (kind, known)
    return 'Zols, Wizzrobes, Leevers and Geldmen feel what somebody else does to them'


@trial
def again(args, root):
    """Two players have beaten everybody in a room, and after a minute they come back. Its enemies are there again, each time at other places, but never close to Link. Both games have the
    same names for them, or nobody's blow would reach the other game. They keep them when the players go out and in. A third one has beaten only two and left the others to them. He meets
    as many as they do"""
    def rows(beat):
        return ['160 floor 3', '165 safe 1', '400 room 6', '420 call NovaOpen_Names', *beat, '600 room 10', '610 call NovaOpen_Minute', '620 room 6',
                '626 call NovaOpen_Names', '670 room 10', '690 room 6', '720 call NovaOpen_Names']

    all_of_them, two_of_them = ['430 call NovaOpen_Beat'], ['430 call NovaOpen_Beat 2', '604 call NovaOpen_Elsewhere 6']
    with ThreadPoolExecutor(3) as pool:
        told = [re.findall(r'(?m)^\[names\] (\d+) (\d+) ?(.*)$', said) for said in
                pool.map(lambda seed, beat: play(args, root, f'again-{seed}', rows(beat), 740, seed), (42, 6, 9), (all_of_them, all_of_them, two_of_them))]
    one, two, three = ({int(step): names.split() for step, _, names in lines} for lines in told)
    assert len(one[420]) == 5 and one[420] == two[420], ('the first pack', one[420], two[420])
    assert len(one[626]) >= 3 and all(name.startswith('2:') for name in one[626] + two[626]), ('nobody came back', one[626], two[626])
    assert all(int(far) > 70 for lines in told[:2] for step, far, _ in lines if step == '626'), ('too close to Link', told)
    assert one[626] == two[626], ('other names in the other game', one[626], two[626])
    assert one[626] == three[626], ('others for somebody who had left some of them', one[626], three[626])
    assert one[720] == one[626] and two[720] == two[626], ('other names after they went out and in', one[720], two[720])
    return f'{len(one[626])} enemies who came back have the same names for two players, and somebody who had beaten only two meets all of them, too'


@trial
def shut(args, root):
    """A room with a single door. It shuts behind whoever comes in until the enemies are beaten. Somebody else beats them before Link comes, while he walks in, while the door shuts
    or once it is shut. Each time he gets out again"""
    rows = ['160 floor 3', '165 safe 1', '400 room 7', '420 rules sees oLink.RoomIndex', '440 call NovaOpen_Through 27', '700 rules hold down', '880 rules hold none']
    ways = {'before': 410, 'comes': 510, 'shuts': 530, 'later': 600}  # the door shuts from step 528 to 534
    with ThreadPoolExecutor(4) as pool:
        ends = dict(zip(ways, pool.map(lambda way: seen(play(args, root, f'shut-{way}', [*rows, f'{ways[way]} call NovaOpen_Elsewhere 27'], 900))[0], ways)))
    for way, row in ends.items():
        assert float(row[690][0]) == 27 and float(row[890][0]) == 7, (way, 'the door stays shut, or he did not come in', row[690], row[890])
    return 'the only door of a room lets him out again, whenever somebody else has beaten its enemies'


@trial
def ahead(args, root):
    """Link goes through a door. While the next room comes into view it is as the others have left it: as at the start, empty, or one enemy less. Or all are back after a minute, and none of
    them stands where he comes in. Nobody falls, flies back or comes out of a cloud before his eyes"""
    ways = {'first': (440, []), 'cleared': (440, ['410 call NovaOpen_Elsewhere 6']), 'raid': (440, ['410 call NovaOpen_Raid 6']),
            'again': (700, ['405 room 6', '420 call NovaOpen_Beat', '660 room 20', '670 call NovaOpen_Minute'])}

    def goes(way):
        start, rows = ways[way]
        said = play(args, root, f'ahead-{way}', ['160 floor 3', '165 safe 1', '400 room 20', *rows, f'{start} call NovaOpen_Through 6',
                                                 *(f'{step} call NovaOpen_Peek 6' for step in range(start + 10, start + 110, 2))], start + 120)
        return [[int(number) for number in line.split()] for line in re.findall(r'(?m)^\[peek\] (.+)$', said)]

    with ThreadPoolExecutor(4) as pool:
        peeks = dict(zip(ways, pool.map(goes, ways)))
    wanted = peeks['first'][-1][2]
    for way, foes in {'first': wanted, 'cleared': 0, 'raid': wanted - 1, 'again': wanted}.items():
        travels = [peek for peek in peeks[way] if peek[1]]
        seen_so = [peek for peek in peeks[way] if peek[0] >= travels[0][0] + 8]
        assert wanted > 2 and len(travels) > 20 and all(peek[2:4] == [foes, 0] for peek in seen_so), (way, foes, seen_so)
    assert peeks['again'][-1][4] >= 50, ('too close to the door', peeks['again'][-1])
    return f'{wanted} enemies, none, {wanted - 1} and {wanted} again, each time before he is through the door'


@trial
def puzzle(args, root):
    """Link steps on the switch of a room, and the host hears of it. Somebody else has stepped on it, or moved a block, before Link comes: the door behind him stays open, and the chest is
    there. Nobody has to solve it a second time"""
    solved = [f'{step} call NovaOpen_Solved' for step in (420, 690)]
    ways = {'switch': ['160 floor 3', '400 room 17', '430 set oFloorSwitch Activated 1', *solved],
            'later': ['160 floor 3', '400 room 19', '410 call NovaOpen_Elsewhere 17 0 9000001', '440 call NovaOpen_Through 17', *solved, '700 rules hold left', '880 rules hold none'],
            'block': ['160 floor 4', '400 room 16', *solved, '430 call NovaOpen_Elsewhere 16 0 9000001']}
    with ThreadPoolExecutor(3) as pool:
        ends = dict(zip(ways, pool.map(lambda way: play(args, root, f'puzzle-{way}', ['165 safe 1', '405 rules sees oLink.RoomIndex', *ways[way]], 900), ways)))
    told = {way: {int(step): words.split() for step, words in re.findall(r'(?m)^\[solved\] (\d+) (.+)$', said)} for way, said in ends.items()}
    assert told['switch'] == {420: ['0', '0', '1', '0'], 690: ['1', '1', '0', '0']}, ('the host does not know it', told['switch'])
    assert told['later'][690] == ['1', '1', '0', '0'] and float(seen(ends['later'])[0][890][0]) == 19, ('he has to solve it again', told['later'])
    assert told['block'] == {420: ['0', '0', told['block'][420][2], '1'], 690: ['1', '1', told['block'][420][2], '0']}, ('the chest does not appear', told['block'])
    return 'a switch and a block are solved for everybody, and for whoever comes later'


@trial
def bag(args, root):
    """Link has all the bombs and arrows that he can carry. More of them stay at his feet, with the sign, and are his once he has used some"""
    said = play(args, root, 'bag', ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '430 give Bombs 0 8', '431 give ArrowQuiver 0', '432 give Arrows 0 80',
                                    '433 rules sees bag.Bombs bag.Arrows #oItem_Bombs #oItem_Arrows #oInventoryFull', '450 rules thing Bombs 0 0 1', '600 give Bombs 0 -2',
                                    '700 rules thing Arrows 6 0 1', '850 give Arrows 0 -2'], 950)
    row, _ = seen(said)
    full, used = [float(word) for word in row[595]], [float(word) for word in row[690]]
    assert full == [8, 80, 1, 0, 1], ('the bombs are gone', full)
    assert used == [7, 80, 0, 0, 0], ('the bombs do not come along', used)
    full, used = [float(word) for word in row[845]], [float(word) for word in row[940]]
    assert full == [7, 80, 0, 1, 1], ('the arrows are gone', full)
    assert used == [7, 79, 0, 0, 0], ('the arrows do not come along', used)
    return 'bombs and arrows wait at his feet until there is room'


@trial
def pile(args, root):
    """Link runs through twelve rupees, three hearts and two jars of magic, and every answer takes two seconds longer. None of it lies there again behind him"""
    things = [f'44{i} rules thing {what} {30 + 12 * i} 4 1' for i, what in enumerate(('Heart', 'Magic', 'Heart', 'Magic', 'Heart'))]
    things += [f'45{i % 8} rules thing Rupee {24 + 5 * i} 0 1' for i in range(12)]
    said = play(args, root, 'pile', ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '421 place 48 128 1', '430 call HealthAdd -5 0', '431 call MagicAdd -40', *things,
                                     '435 rules sees bag.Rupee oHUD.AddRupees #oItem_Rupee #oItem_Heart #oItem_Magic bag.Heart bag.Magic oLink.x', '458 call NovaOpen_Late 120',
                                     '470 rules hold right', '560 rules hold none'], 760)
    row, _ = seen(said)
    before, after = [float(word) for word in row[465]], [float(word) for word in row[750]]
    assert before[2:5] == [12, 3, 2], before
    assert after[7] - before[7] > 110, ('he did not run through', after)
    assert after[2:5] == [0, 0, 0], ('left behind: rupees, hearts, magic', after[2:5])
    assert after[0] + after[1] == 12 and after[5] - before[5] == 3 and after[6] > before[6], ('not all of it is his', after)
    return 'twelve rupees, three hearts and two jars of magic are his at the other end'


@trial
def late(args, root):
    """Link presses once at a chest while something else is on its way, or he leaves the room before the answer. What the host gives him is his all the same"""
    hall = ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '421 rules gear 0 0 -1 -1', '422 call NovaOpen_Stay', '424 rules sees bag.Bombs oItem_Treasure.image_index #oItem_Bombs oLink.RoomIndex']
    chest = ['425 spawn oItem_Treasure 0 -10', '426 set oItem_Treasure ContentsObj 5']
    leaves = ['430 call NovaOpen_Late 200', '450 rules through 8 none', '560 rules hold none', '700 call NovaOpen_Return', '720 rules hold A', '723 rules hold none']
    ways = {'busy': [*chest, '430 call NovaOpen_Late 40', '432 rules thing Bombs 0 0 1', '440 rules hold A', '443 rules hold none'],
            'chest': [*chest, '435 rules hold A', '438 rules hold none', *leaves], 'find': ['435 rules thing Bombs 0 0 1', *leaves]}
    with ThreadPoolExecutor(3) as pool:
        ends = dict(zip(ways, pool.map(lambda way: seen(play(args, root, f'late-{way}', hall + ways[way], 1000))[0], ways)))
    for way, row in ends.items():
        assert float(row[990][0]) > (way == 'busy'), (way, 'the bombs are not his', row[990])
        assert way == 'find' or float(row[990][1]) == 1, (way, 'the chest stays shut', row[990])
        assert row[990][2] == '0' and row[990][3] == row[430][3], (way, row[990])
        assert way == 'busy' or row[640][3] != row[430][3], (way, 'he did not leave', row[640])
    return 'a chest that had to wait, and a chest and bombs that he had left behind before the answer'


@trial
def key(args, root):
    """Five carry the key of the room, and a room has only one. It lies there also if somebody else has cleared the room, and once Link has one all others are gone"""
    rows = ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '421 rules gear 0 0 -1 -1', '430 call NovaOpen_Foes oEnemy_Popo', '431 call NovaOpen_Carry',
            '440 rules sees bag.Key #oItem_Key #oEnemy_Popo', '450 call NovaOpen_Scratch', '700 call NovaOpen_ToKey', '760 call NovaOpen_ToKey', '820 call NovaOpen_ToKey']
    ways = {'cleared': '500 call NovaOpen_Clears', 'beaten': '500 call NovaOpen_Strike'}
    with ThreadPoolExecutor(2) as pool:
        ends = dict(zip(ways, pool.map(lambda way: seen(play(args, root, f'key-{way}', [*rows, ways[way]], 900))[0], ways)))
    for way, row in ends.items():
        lie, end = [float(word) for word in row[690]], [float(word) for word in row[890]]
        assert lie == [0, 5, 0], (way, 'keys on the ring, keys on the floor, enemies', lie)
        assert end == [1, 0, 0], (way, 'one room, one key', end)
    return 'one key for the ring out of five, and it is there also in a room that somebody else has cleared'


@trial
def loose(args, root):
    """A key lies on the floor since the floor was made. Link walks onto it, and it is on the ring"""
    row = seen(play(args, root, 'loose', ['160 floor 3', '400 rules hall', '420 rules fresh 0 0 up', '421 rules gear 0 0 -1 -1', '424 rules sees bag.Key #oItem_Key',
                                          '430 call NovaOpen_Loose', '470 call NovaOpen_ToKey'], 560))[0]
    assert [float(word) for word in row[460]] == [0, 1], row[460]
    assert [float(word) for word in row[550]] == [1, 0], ('keys on the ring, keys on the floor', row[550])
    return 'a key that lies openly on the floor is on the ring'


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('trials', nargs='*', help=', '.join(TRIALS))
    parser.add_argument('--build', type=Path, default=Path('build'))
    parser.add_argument('--original', type=Path, default=os.environ.get('BEYOND_ORIGINAL'))
    args = parser.parse_args()
    if args.original is None or set(args.trials) - set(TRIALS):
        parser.error('Run with the project tool or supply --original. The trials are ' + ', '.join(TRIALS))
    if {name for _, name in socket.if_nameindex()} != {'lo'} or os.environ.get('DO_NOT_TRACK') != '1':
        raise SystemExit('Use the isolated network namespace and DO_NOT_TRACK=1')
    fill_memory()
    root = Path(tempfile.mkdtemp(prefix='open-alone-', dir=args.build))
    print('Evidence', root, flush=True)
    with ThreadPoolExecutor(2) as pool:
        for name, told in [(name, pool.submit(TRIALS[name], args, root)) for name in args.trials or TRIALS]:
            print(f'{name}: {told.result()}', flush=True)


if __name__ == '__main__':
    main()
