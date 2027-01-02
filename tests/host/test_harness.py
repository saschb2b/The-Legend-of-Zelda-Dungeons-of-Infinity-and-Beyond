"""The rules, the guide, the direction and the skills name files, commands, keys and tools. Here all of them have to be there."""
import argparse
import cmath
import contextlib
import hashlib
import importlib.util
import io
import json
import math
import os
import re
import shlex
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

import beyond
import beyond_mcp
import changes
import clang
import clean
import films
import fresh
import guide
import hidden
import rooms
import shared
import small_tests
import tell
import world

ROOT = Path(__file__).resolve().parents[2]
SKILLS = sorted((ROOT / '.claude/skills').glob('*/SKILL.md'))
DOCUMENTS = [ROOT / 'AGENTS.md', ROOT / 'CONTRIBUTING.md', ROOT / 'docs/GUIDE.md', ROOT / 'docs/DIRECTION.md', ROOT / 'docs/PULL-REQUESTS.md', *SKILLS]
MADE = ('build/', '.build/')  # what tools make is not in the repository
STAGE = (ROOT / 'engine/tools/stage/Create_0.gml').read_text(encoding='utf-8')


def text(path):
    return path.read_text(encoding='utf-8')


def words(path):
    return len(re.findall(r'\S+', text(path)))


def files():
    return subprocess.run(['git', '-C', str(ROOT), 'ls-files', '--cached', '--others', '--exclude-standard'], capture_output=True, text=True, check=True).stdout.splitlines()


def blocks(path):
    """The lines of the blocks of commands in a document, without what is written behind a #."""
    return [line.strip() for block in re.findall(r'```sh\n(.*?)```', text(path), re.S) for line in block.splitlines() if line.strip()]


def spans(path):
    return re.findall(r'`([^`\n]+)`', re.sub(r'```.*?```', '', text(path), flags=re.S))


def slug(heading):
    """The name that GitHub gives to a heading."""
    return re.sub(r'[^\w\- ]', '', heading.lower()).strip().replace(' ', '-')


def commands(program):
    """The words behind `python3 PROGRAM` wherever a document shows such a command: (document, words)."""
    found = []
    for path in DOCUMENTS:
        for line in blocks(path) + spans(path):
            for part in line.split('&&'):
                match = re.match(rf'\s*(?:python3 )?{re.escape(program)}(?: (.*))?$', part)
                if match:
                    found.append((path.name, [word for word in shlex.split(match[1] or '', comments=True) if word != '…']))
    return found


class DocumentTests(unittest.TestCase):
    def test_what_is_always_loaded_stays_short(self):
        # Whoever wants to add a line here takes another one out, or puts it into the guide, which is only read when it is needed.
        self.assertLessEqual(words(ROOT / 'AGENTS.md'), 1100)
        for skill in SKILLS:
            with self.subTest(skill=skill.parent.name):
                self.assertLessEqual(words(skill), 650)
        for key, (_, _, section) in guide.keys().items():
            with self.subTest(key=key):
                count = len([word for word in section.split() if re.search(r'\w', word)])  # bars of tables are none
                self.assertLessEqual(count, 950 if key == 'world' else 750)  # that one has a table of all areas

    def test_links_lead_somewhere(self):
        known = {(ROOT / name).resolve() for name in files()}  # also what this checkout leaves out
        for path in [*DOCUMENTS, ROOT / 'README.md', ROOT / 'docs/TESTING.md']:
            for link in re.findall(r'\]\(([^)\s]+)\)', re.sub(r'```.*?```', '', text(path), flags=re.S)):
                if re.match(r'[a-z]+:', link):
                    continue
                with self.subTest(document=path.name, link=link):
                    name, _, anchor = link.partition('#')
                    target = path.parent / name if name else path
                    self.assertTrue(target.exists() or target.resolve() in known)
                    if anchor:
                        self.assertIn(anchor, [slug(heading) for heading in re.findall(r'^#+ (.*)$', text(target), re.M)])

    def test_files_that_are_named_are_there(self):
        known = files()
        folders = {name.split('/')[0] for name in known if '/' in name}
        for path in DOCUMENTS:
            for span in {*spans(path)}:
                name = span.split(' ')[0].split(':')[0]
                is_path = '/' in name and name.split('/')[0] in folders or re.fullmatch(r'[\w./-]+\.(py|md|h|cpp|gml|csx|sh|yml|cmake)', name)
                if not is_path or name.startswith(MADE) or re.search(r'[A-Z]{4,}(?!\.md)|…|\.\.|\.droid$', name):  # FOLDER and NAME stand for something
                    continue
                with self.subTest(document=path.name, file=name):
                    pattern = re.compile('(.*/)?' + re.escape(name.rstrip('/')).replace(r'\*', '.*') + '(/.*)?')
                    self.assertTrue(any(pattern.fullmatch(file) for file in known))

    def test_nothing_private_is_in_them(self):
        for path in [*DOCUMENTS, *(ROOT / 'tools').rglob('*.py'), *(ROOT / 'tools').glob('*.Dockerfile')]:
            with self.subTest(document=path.name):
                self.assertNotRegex(text(path), r'/home/\w|/Users/\w|[\w.]+@(?!your-)[\w-]+\.[a-z]{2,}|192\.168\.')

    def test_times_and_costs_have_a_date(self):
        self.assertRegex(text(ROOT / 'docs/GUIDE.md'), r'measured on \d+ \w+ 20\d\d')


class GuideTests(unittest.TestCase):
    def test_every_key_belongs_to_one_section(self):
        headings = [heading for name in guide.WITH_KEYS for _, heading, _ in guide.sections(ROOT / name)[1:]]
        self.assertEqual(sorted(guide.keys()), sorted(map(guide.key_of, headings)))

    def test_keys_that_are_named_are_there(self):
        known = guide.keys()
        named = [(name, word) for name, given in commands('tools/guide.py') for word in given if given[0] != 'find']
        table = known['start'][2].split('| The wish is about')[1].split('\n\n')[0]
        named += [('start', key) for row in table.splitlines()[2:] for key in re.findall(r'`(\w+)`', row.split('|')[2])]
        for path in DOCUMENTS:
            named += [(path.name, key) for key in re.findall(r'\b(?:keys?|guide) `(\w+)`', text(path))]
        self.assertGreater(len(named), 40)
        for name, key in named:
            with self.subTest(document=name, key=key):
                self.assertIn(key, known)

    def test_the_whole_world_is_measured_as_it_is_written(self):
        known = guide.keys()
        for key, column in (('world', r'\| (\d+) (.+?) \|'), ('floors', r'\| (\d+) (.+?) \|')):
            with self.subTest(key=key):
                self.assertEqual(re.findall('^' + column, known[key][2], re.M), [(str(floor), name) for floor, name in enumerate(world.NAMES)])
        rule = known['world'][2]
        self.assertIn(' lies between {} and {}'.format(*world.WANTED['full']), rule)
        self.assertIn('`quiet` below about {}'.format(world.WANTED['quiet'][1]), rule)
        self.assertIn('fire and sand up to {}'.format(world.WARM_QUIET[1]), rule)
        self.assertIn('`two` from {} on'.format(world.WANTED['two'][0]), rule)
        for number in map(str, (*world.WANTED['full'], world.WANTED['quiet'][1], world.WARM_QUIET[1], world.WANTED['two'][0])):
            self.assertIn(number, world.HELP)
        self.assertEqual({floor for floor, _ in world.ROOMS}, {*range(len(world.NAMES))})

    def test_how_much_colours_lean_to_two_hues(self):
        def lean(*degrees):
            return world.lean([cmath.rect(1, math.radians(way)) for way in degrees], [1.0] * len(degrees))
        even = lean(*range(0, 360, 5))
        self.assertAlmostEqual(even['one'], 0)
        self.assertAlmostEqual(even['two'], 2 / math.pi, places=3)  # two halves of a circle
        lamps = lean(50, 50, 50, 250)
        self.assertAlmostEqual(lamps['two'], 1)
        self.assertEqual([(way, round(share, 2)) for way, share in lamps['hues']], [(50, 0.75), (250, 0.25)])
        self.assertAlmostEqual(lean(0, 90, 180, 270)['two'], math.sqrt(0.5))

    def test_the_game_s_own_hues_stay(self):
        self.assertEqual(len(world.GAME), len(world.NAMES) - 1)
        self.assertEqual(world.lost({'hues': [(130, 0.6), (290, 0.4)]}, 8), {})
        self.assertEqual(world.lost({'hues': [(76, 0.65), (112, 0.35)]}, 8), {286: 125})  # the ruins had lost their violet
        self.assertEqual(world.lost({'hues': [(281, 0.76), (58, 0.24)]}, 1), {78: 132})   # and what is too little does not count
        self.assertEqual(world.lost({'hues': [(281, 0.76), (58, 0.24)]}, 0), {})

    @unittest.skipUnless(importlib.util.find_spec('PIL'), 'needs Pillow')
    def test_colours_of_an_area(self):
        from PIL import Image
        with tempfile.TemporaryDirectory() as folder:
            def full(*colour):
                Image.new('RGB', (1280, 960), colour).save(Path(folder, '0-0.png'))
                Image.effect_noise((1280, 960), 9).convert('RGB').save(Path(folder, '0-1.png'))  # what has no detail has no fineness
                area = world.measure([Path(folder, '0-0.png'), Path(folder, '0-1.png')])
                return area['full']
            for colour, chroma in (((120, 120, 120), 0), ((156, 71, 61), 42.9), ((20, 60, 200), 83.8)):  # worked out by hand
                with self.subTest(colour=colour):
                    self.assertAlmostEqual(full(*colour), chroma, delta=2)
            picture = Image.new('RGB', (1280, 960), (200, 60, 40))  # hue 39, 71 full
            picture.paste((40, 80, 200), (640, 0, 1280, 960))  # hue 288, as full
            picture.save(Path(folder, '0-0.png'))
            area = world.measure([Path(folder, '0-0.png'), Path(folder, '0-1.png')])
            self.assertAlmostEqual(area['two'], 1, delta=0.01)
            self.assertAlmostEqual(area['one'], 0.57, delta=0.03)  # the cosine of half of the 111 degrees between them
            self.assertEqual(sorted(round(way / 10) for way, _ in area['hues']), [4, 29])
            Image.new('RGB', (1280, 960)).save(Path(folder, '0-0.png'))
            self.assertIsNone(world.measure([Path(folder, '0-0.png')]))

    @unittest.skipUnless(importlib.util.find_spec('PIL'), 'needs Pillow')
    def test_what_sticks_out_of_all_rooms(self):
        import kinds
        from PIL import Image
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(world.belongs(Path(folder)), ({}, []))
            Path(folder, 'kinds').mkdir()
            for floor, wall in ((0, (90, 100, 80)), (1, (30, 40, 220))):
                for name, colours in ((f'{floor}-0.png', ((80, 90, 70), wall)), (f'kinds/{floor}-0.png', (kinds.COLOURS['ground'], kinds.COLOURS['wall']))):
                    picture = Image.new('RGB', (1280, 960), colours[0])
                    picture.paste(colours[1], (0, 0, 1280, 300))
                    picture.save(Path(folder, name))
            with patch.object(world, 'slot', contextlib.nullcontext):
                steps, out = world.belongs(Path(folder))
        self.assertEqual([*steps], ['0', '1'])
        self.assertGreater(steps['1'], steps['0'])
        self.assertRegex(out[0], 'floor 1 +wall +quiet')
        now, before = {'out': [out[0], '6-28   ground quiet   43, should be below 20']}, {'out': ['6-28   ground quiet   50, should be below 20', 'floor 1         wall   fine    12, should be about 39']}
        self.assertEqual([line.endswith(world.NEW) for line in world.sticks_out(now, before)], [True, False])
        self.assertEqual(world.sticks_out(now), now['out'])

    def test_find_needs_every_word(self):
        self.assertTrue(any(line.startswith('docs/DIRECTION.md') for line in guide.find(['puddles', 'moat'])))
        self.assertEqual(guide.find(['puddles', 'no such word']), [])

    def test_find_knows_the_functions_of_gamemaker(self):
        self.assertRegex(guide.find(['string_split_ext'])[0], r'library\.txt:\d+  the engine has string_split_ext/2-4')


def map_of(*walls):
    """A map of the stage that has a tile in these boxes of columns and rows."""
    return [['3,4' if any(left <= column < right and top <= row < bottom for left, top, right, bottom in walls) else '.' for column in range(33)] for row in range(29)]


def project(rim, x, y, z):
    """As TiltedCamera::aim() and project() have it."""
    high, half = tell.WALL * rim, tell.HIGH / 2
    top, bottom, far = -half * tell.COSINE - high * tell.SINE, half * tell.COSINE, tell.AWAY + half * tell.SINE - high * tell.COSINE
    near = tell.AWAY - half * tell.SINE
    down, across, away = (far + near) / (bottom - top), (far + (near - far) * 0.3) / 128, tell.AWAY - (y - half) * tell.SINE - z * tell.COSINE
    return 128 * (1 + (x - 128) * across / away), half * (1 + ((y - half) * tell.COSINE - z * tell.SINE - top - far / down) * down / away)


class TellTests(unittest.TestCase):
    """What this view tells beside the flat one."""

    def test_it_looks_through_the_camera_of_the_view(self):
        camera, cells = (text(ROOT / f'engine/view/{name}.h') for name in ('camera', 'cells'))
        self.assertEqual([*map(float, re.search(r'kCosine = ([\d.]+), kSine = ([\d.]+)', camera).groups())], [tell.COSINE, tell.SINE])
        self.assertEqual([float(re.search(rf' {name} = (-?\d+)', camera + cells)[1]) for name in ('away_', 'kWallHeight', 'kLowerFloor', 'kWidth', 'kHeight')],
                         [tell.AWAY, tell.WALL, tell.LOWER, tell.WIDE, tell.HIGH])
        self.assertAlmostEqual(project(1, 9, 0, tell.WALL)[1], 0)  # the rim of the wall is at the upper edge, the floor ends at the lower one
        self.assertAlmostEqual(project(0.3, 9, 224, 0)[1], 224)
        for rim, height, x, y in ((0, 0, 0, 0), (1, 0, 256, 224), (0.4, 0, 30, 190), (1, tell.LOWER, 200, 60)):
            with self.subTest(rim=rim, height=height):
                for there, wanted, size in zip(tell.place((640, 480), rim, x, y, height), project(rim, x, y, height), (640 / 256, 480 / 224)):
                    self.assertAlmostEqual(there, wanted * size)

    def test_what_the_stage_says_of_a_room(self):
        def lines(name):
            return f' {name}\n' + ''.join(f'    {" ".join(row)}\n' for row in maps[name])
        # A wall around a floor with a hole of 2 to 3 tiles, blood on it, and the foot of a pillar beside the wall. One of its doors is behind a curtain, another below the picture.
        maps = {'Ceiling': map_of((0, 0, 33, 2)), 'Walls_Upper': map_of((0, 2, 33, 6)), 'Decor_Lower': map_of((20, 20, 22, 21), (30, 6, 31, 7)), 'Floor_Upper': map_of((0, 6, 10, 29), (10, 6, 12, 10), (10, 13, 12, 29), (12, 6, 33, 29))}
        doors = '[stage] 312 Top status 1 light 0 at 112,56 to 3; Left below status 10 light 3 at 16,112 to -1; Bottom status 0 light 0 at 72,262 to 2\n'
        log = (f'[stage] 200 room 0\n{doors}[stage] 312 seen from 0,40: oPot 40,96,56,112; oLink 120,104,136,120; oWall 0,0,8,8; oItem 64,64,64,80; oTorch 8,0,24,12;\ntiles\n'
               + ''.join(map(lines, maps)) + '[stage] 372 room 2\n')
        (number, (begin, boxes, found, ways)), = tell.read(log).items()
        self.assertEqual((number, begin, found, ways), (1, (0, 40), maps, [('Top', False, 1, 112, 16), ('Left', True, 10, 16, 72), ('Bottom', False, 0, 72, 222)]))
        self.assertNotIn('oItem', [name for name, *_ in boxes])  # it is not there yet
        room = tell.Room(begin, boxes, found, ways)
        self.assertEqual((room.rim, room.doors), (0.5, [('Top', False, (112, 16, 144, 40))]))
        self.assertEqual([room.kinds[place] for place in ((3, 1), (3, 3), (3, 8), (10, 11))], ['wall', 'wall', 'floor', 'hole'])
        self.assertEqual({(name, box) for name, box, _ in room.things}, {('oPot', (40, 96, 56, 112)), ('hole', (80, 80, 96, 104)), ('tile 3,4', (160, 160, 176, 168))})
        maps['Ceiling'] = map_of()
        maps['Walls_Upper'] = map_of()
        self.assertEqual(tell.Room(begin, boxes, maps).rim, 0)  # the view does not look over a wall that is not there

    def test_how_far_something_is_from_its_floor(self):
        self.assertEqual([tell.way_between(*both) for both in (([0, 4, 0], [0, 9, 0]), ([0, 4, 0], [0, 0, 8]), ([2, 0, 2], [0, 5, 0]))], [0, 1, 1])
        self.assertEqual(sorted(map(len, tell.groups([(0, 0), (1, 0), (1, 1), (3, 3)]))), [1, 3])
        for there, here, same, wanted, far in ((3, 46, None, 'plainer', True), (30, 6, None, 'harder', True), (20, 14, None, 'harder', False), (1, 2, None, 'plainer', False), (20, 20, 0.5, 'another', True)):
            with self.subTest(there=there, here=here):
                way, much = tell.judged(('oPot', (0, 0, 8, 8), there, here, same, False))
                self.assertEqual((way, much >= tell.MUCH), (wanted, far))

    def test_only_what_has_become_worse_is_told(self):
        def pot(left, there, here):
            return 'oPot', (left, 0, left + 16, 16), there, here, None, False
        rooms_now = {'now': {'3-1': ([pot(0, 30, 4), pot(32, 30, 5), pot(64, 30, 28)], {}), '3-2': ([pot(0, 30, 6)], {})},
                     'before': {'3-1': ([pot(0, 30, 29), pot(32, 30, 27), pot(64, 30, 30)], {}), '3-2': ([pot(0, 30, 6)], {})}}
        with patch.object(tell, 'everything', lambda folder, floors: rooms_now[folder]), patch.object(tell, 'sheet') as drawn:
            lines, _ = tell.make('now', 'before')
            self.assertIn('3:1    oPot at 0,0 of the picture: 30 there, 4 here, and 1 more of them in this room', lines[2])
            self.assertEqual(len(lines), 3)
            self.assertEqual([name for name, _ in drawn.call_args[0][0]], ['3-1'])
            self.assertEqual(len(tell.make('now')[0]), 4)
            self.assertRegex(tell.make('before', 'before')[0][0], r'^4 things in 2 rooms .*: nothing$')
            glows = {(20, 5): (2.0, 40.0), (20, 6): (2.0, 30.0), (0, 1): (3.0, 45.0), (9, 9): (30.0, 40.0)}  # the third belongs to the pot, a lamp is near the last
            rooms_now['now'] = {'3-1': ([pot(0, 5, 30)], glows)}  # what was too hard to see is too plain now
            rooms_now['before']['3-1'] = [pot(0, 5, 0)], {}
            lines, _ = tell.make('now', 'before')
            self.assertEqual([lines[1].split()[0], lines[3].split()[0], len(lines)], ['Bright', 'Plainer', 5])
            self.assertIn('something at 160,40 of the picture: 2 there, 40 here', lines[2])
            rooms_now['before']['3-1'] = rooms_now['now']['3-1']
            self.assertRegex(tell.make('now', 'before')[0][0], r': nothing$')

    @unittest.skipUnless(importlib.util.find_spec('PIL'), 'needs Pillow')
    def test_a_chest_that_the_dark_hides_a_floor_that_moves_and_a_pit(self):
        from PIL import Image, ImageDraw
        maps = {'Floor_Upper': map_of((0, 0, 33, 20), (0, 20, 8, 24), (12, 20, 33, 24), (0, 24, 33, 29))}
        seen = (0, 200), [['oChest', 40, 100, 56, 116], ['oMovingFloor', 160, 96, 192, 128]], maps
        with tempfile.TemporaryDirectory() as folder:
            def picture(name, chest, way, statue=(12, 12, 10), pit=(0, 0, 0)):
                whole = Image.new('RGB', (tell.WIDE, tell.HIGH), (30, 28, 26))
                draw = ImageDraw.Draw(whole)
                draw.rectangle((40, 100, 55, 115), fill=chest)
                draw.rectangle((64, 160, 95, 191), fill=pit)
                draw.rectangle((200, 24, 231, 63), fill=statue)  # the stage knows nothing of it
                for at in range(160, 192, 4):
                    draw.line((at, 96, at, 127) if way else (160, at - 64, 191, at - 64), fill=(90, 90, 90))
                whole.save(Path(folder, name))
                return Path(folder, name)
            flat = picture('flat.png', (34, 32, 28), True)
            with patch.object(tell, 'laid', lambda whole, rim, is_lower: whole.resize((tell.WIDE * tell.FINE, tell.HIGH * tell.FINE), Image.NEAREST)):
                things, glows = tell.measure(flat, flat, seen)
                self.assertLess(max(tell.judged(thing)[1] for thing in things), tell.MUCH)
                self.assertGreater(things[1][4], 0.95)
                self.assertEqual(tell.bright(glows, None, ()), [])
                things, glows = tell.measure(flat, picture('here.png', (200, 150, 60), False, (160, 160, 150), (24, 22, 20)), seen)
        self.assertEqual([(thing[0], tell.judged(thing)[0]) for thing in things], [('oChest', 'plainer'), ('oMovingFloor', 'another'), ('hole', 'harder')])
        self.assertGreater(min(tell.judged(things[0])[1], tell.judged(things[2])[1]), tell.MUCH)  # haze fills the pit nearly up to the light of the floor
        (far, statue), = tell.bright(glows, None, things[:1])
        self.assertEqual(statue[1], (200, 24, 232, 64))
        self.assertGreater(far, tell.GLOW)

    @unittest.skipUnless(importlib.util.find_spec('PIL'), 'needs Pillow')
    def test_doors_that_their_walls_hide(self):
        from PIL import Image, ImageDraw
        ways = [('Top', False, 1, 112, 16), ('Left', True, 0, 40, 96), ('Right', False, 2, 216, 96), ('Bottom', False, 0, 112, 208)]
        seen = (0, 0), [], {'Ceiling': map_of((0, 0, 33, 1)), 'Walls_Upper': map_of((0, 1, 33, 5)), 'Floor_Upper': map_of((0, 5, 33, 29))}, ways
        rim, wall, stone = tell.Room(*seen).rim, (90, 60, 40), (200, 190, 170)
        flat = Image.new('RGB', (tell.WIDE, tell.HIGH), wall)
        for *_, (left, top, right, bottom) in tell.Room(*seen).doors:
            ImageDraw.Draw(flat).rectangle((left, top, right - 1, bottom - 1), fill=stone)
        # Where they are in this view, each with a frame that stands out: one is upright, two lean back with their walls, and the last lies on the steps of a low one.
        faces = [[(112, 40, 0), (144, 40, 0), (144, 39, 35), (112, 39, 35)], [(64, 96, tell.LOWER), (64, 128, tell.LOWER), (55, 128, tell.LOWER + 35), (55, 96, tell.LOWER + 35)],
                 [(216, 96, 0), (216, 128, 0), (229, 128, 35), (229, 96, 35)], [(112, 208, 2), (144, 208, 2), (144, 236, 12), (112, 236, 12)]]
        with tempfile.TemporaryDirectory() as folder:
            def told(*colours):
                here = Image.new('RGB', (1280, 960), wall)
                for (side, *_), face, colour in zip(ways, faces, colours):
                    for out in range(4):
                        corners = [project(rim, x - out * tell.OUTWARD[side][0], y - out * tell.OUTWARD[side][1], z) for x, y, z in face]
                        ImageDraw.Draw(here).polygon([(x * 5, y * 960 / 224) for x, y in corners], fill=colour)
                flame = [project(rim, x, 40, z) for x, z in ((104, 0), (110, 0), (110, 35), (104, 35))]  # beside the first, where it makes nothing plainer
                ImageDraw.Draw(here).polygon([(x * 5, y * 960 / 224) for x, y in flame], fill=(255, 170, 40))
                flat.save(Path(folder, 'flat.png'))
                here.save(Path(folder, 'here.png'))
                return [tell.judged(thing) for thing in tell.measure(Path(folder, 'flat.png'), Path(folder, 'here.png'), seen)[0] if thing[0] == 'oDoor']
            self.assertLess(max(far for _, far in told(*[stone] * 4)), tell.MUCH / 3)
            for hidden_one in range(4):
                with self.subTest(wall=ways[hidden_one][0]):
                    self.assertEqual([way == 'harder' and far > tell.MUCH for way, far in told(*(wall if number == hidden_one else stone for number in range(4)))],
                                     [number == hidden_one for number in range(4)])


class CommandTests(unittest.TestCase):
    """Everything that a document lets somebody type."""

    def setUp(self):
        shown = subprocess.run([sys.executable, '-B', str(beyond.SCENE), '--help'], capture_output=True, text=True, check=True).stdout
        self.options = {*re.findall(r'(--[a-z]+)', shown)}

    def test_commands_of_the_door(self):
        found = commands('tools/beyond.py') + [('beyond.py', line.split()) for line in re.findall(r'^  ([a-z]+(?: \[?[\w:]+\]?)*?)  ', beyond.__doc__, re.M)]
        parser, others = beyond.parser()
        self.assertGreater(len(found), 30)
        self.assertLessEqual({*others, *beyond.WORDS}, {given[0] for _, given in found if given})
        for name, given in found:
            if not given or given[0].isupper():
                continue
            with self.subTest(document=name, command=' '.join(given)):
                if given[0] in beyond.WORDS:
                    if given[0] in ('shot', 'film'):
                        allowed = self.options | {'--before'}
                        self.assertLessEqual({word for word in beyond.own(given) if word.startswith('--')}, allowed)
                else:
                    with contextlib.redirect_stderr(io.StringIO()) as wrong:
                        try:
                            parser.parse_args([word for word in given if not word.startswith('[')])
                        except SystemExit:
                            self.fail(wrong.getvalue())

    def test_commands_of_the_stage(self):
        known = {*re.findall(r'case "(\w+)": ', STAGE)}
        scripts = '\n'.join(text(path) for folder in ('game', 'engine/tools/stage') for path in (ROOT / folder).rglob('*.gml'))
        found = [(name, words[at + 1].split()) for name, words in commands('tools/beyond.py') for at, word in enumerate(words) if word == '--do']
        found += [('GUIDE.md', match.split()) for match in re.findall(r'`(?:shot … )?--do "([^"]+)"', text(ROOT / 'docs/GUIDE.md'))]
        self.assertGreater(len(found), 15)
        for name, words in found:
            with self.subTest(document=name, command=' '.join(words)):
                self.assertRegex(words[0], r'^(\d+|STEP)$')
                self.assertIn(words[1], known)
                for thing in words[2:]:
                    if re.match(r'o[A-Z]', thing):
                        self.assertTrue((ROOT / 'game/objects' / thing).is_dir())
                if words[1] in ('call', 'page'):
                    self.assertRegex(scripts, rf'function {words[2]}\s*\(')

    def test_tools_for_agents(self):
        servers = json.loads(text(ROOT / '.mcp.json'))['mcpServers']
        for name, server in servers.items():
            with self.subTest(server=name):
                self.assertTrue((ROOT / server['args'][0]).is_file())
                self.assertIn(f"'{name}'", text(ROOT / server['args'][0]))
        own = {name for work in (beyond_mcp.shot, beyond_mcp.gallery, beyond_mcp.world) for name in work.__code__.co_varnames}
        for tool in beyond_mcp.TOOLS.values():
            for name in tool.properties:
                with self.subTest(property=name):
                    self.assertTrue(name in own or f'--{name}' in self.options)


class SkillTests(unittest.TestCase):
    def test_skills_start_at_the_right_moment(self):
        self.assertGreaterEqual(len(SKILLS), 3)
        for skill in SKILLS:
            with self.subTest(skill=skill.parent.name):
                name, description = re.match(r'---\nname: (.*)\ndescription: (.*)\n---\n', text(skill)).groups()
                self.assertEqual(name, skill.parent.name)
                self.assertRegex(description, r'\bUse it\b')
                self.assertLess(len(description), 600)

    def test_skills_that_are_named_are_there(self):
        known = {skill.parent.name for skill in SKILLS}
        for path in DOCUMENTS:
            for name in re.findall(r'\bskill `([\w-]+)`', text(path)):
                with self.subTest(document=path.name, skill=name):
                    self.assertIn(name, known)


class CheckTests(unittest.TestCase):
    def test_checks_that_play_share_a_place(self):
        taken, ran, names = [], [], ['diff', 'build', 'names', 'tests', 'strict', 'same', 'tour', 'rules']

        @contextlib.contextmanager
        def slot(line):
            taken.append(line)
            yield

        checks = {name: (lambda since, name=name: ran.append(name) or (name != 'rules', [], ''), folders) for name, (_, folders) in changes.CHECKS.items()}
        with (tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()),
              patch.multiple(changes, CHECKS=checks, OUT=Path(folder), slot=slot, alone_in=lambda folder: contextlib.nullcontext(), fingerprint=lambda folders: 'as it is')):
            self.assertEqual({name: 'wrong' if name == 'rules' else 'right' for name in names}, changes.run(names, None, False))
            self.assertEqual((['diff', 'build'], sorted(names), ['build', 'long', 'short']), (ran[:2], sorted(ran), sorted(taken)))
            ran.clear(), taken.clear()
            changes.run(names, None, False)
            self.assertEqual((['rules'], ['short']), (ran, taken), 'what was right is not done again')

    def test_a_check_is_only_known_for_the_files_that_it_saw(self):
        with (tempfile.TemporaryDirectory() as folder, patch.multiple(changes, OUT=Path(folder), changed=lambda since: ['engine/view/water.cpp'], fingerprint=lambda folders: 'as it is', git=lambda *_: '')):
            needs = changes.needed(['engine/view/water.cpp'])[0]
            self.assertEqual(needs, changes.unseen('origin/main'))
            Path(folder, 'done.json').write_text(json.dumps({name: 'as it is' for name in needs} | {'tests': '', 'same': 'as it was'}))
            self.assertEqual(['tests', 'same'], changes.unseen('origin/main'))

    def test_the_table_names_files_and_checks_that_exist(self):
        known, table = files(), guide.checks()
        self.assertGreater(len(table), 7)
        for patterns, names, _ in table:
            for pattern in patterns:
                with self.subTest(pattern=pattern):
                    self.assertTrue(any(changes.fnmatch.fnmatch(file, pattern) for file in known))
            self.assertLessEqual({*names}, {*changes.CHECKS})
        self.assertEqual({name for _, names, _ in table for name in names} | {'diff', 'python'}, {*changes.CHECKS})

    def test_every_line_of_the_table_is_read(self):
        lines = [line for line in guide.keys()['checks'][2].splitlines() if line.startswith('| `')]
        self.assertEqual(len(lines), len(guide.checks()))

    def test_what_a_change_needs(self):
        for name, wanted in (('engine/view/water.cpp', 'diff clang python build tests strict same twice cost gallery'), ('engine/library/texts.cpp', 'diff clang python build tests strict same cases'),
                             ('game/scripts/NovaHUD.gml', 'diff python build names same tour rules'), ('platforms/apk/sign.sh', 'diff python shell'), ('docs/GUIDE.md', 'diff python')):
            with self.subTest(file=name):
                self.assertEqual(changes.needed([name])[0], wanted.split())
        self.assertEqual(changes.needed([]), ([], []))

    def test_who_shares_a_pc_leaves_the_strict_compilers_to_github(self):
        for common, wanted in (('look', ['diff', 'tests']), ('', ['diff', 'tests', 'strict'])):
            with self.subTest(common=common), patch.object(changes, 'git', lambda *words: common):
                names, said = changes.left_to_github(['diff', 'tests', 'strict'])
                self.assertEqual((wanted, bool(common)), (names, bool(said)))
        self.assertEqual((['diff'], []), changes.left_to_github(['diff']))

    def test_kinds_of_rooms_are_found_in_what_the_stage_says(self):
        told = ', 0 start Castle_0 locked north, 3 dark, 12 gem pond dark hidden west'
        self.assertEqual([(room, words.split()) for room, words in rooms.kinds_of(told)],
                         [('0', ['start', 'Castle_0', 'locked', 'north']), ('3', ['dark']), ('12', ['gem', 'pond', 'dark', 'hidden', 'west'])])

    def test_what_was_cut_off_is_not_kept_for_everybody(self):
        whole, cut = 'floor 4: 20 of 20 rooms', 'floor 12: 9 of 64 rooms, exit 130'
        self.assertEqual(rooms.unfinished([whole, cut, 'floor 9 did not begin, see log.txt']), [cut, 'floor 9 did not begin, see log.txt'])
        with tempfile.TemporaryDirectory() as folder, patch.object(shared, 'shared', lambda: Path(folder)):
            for text_of, kept in (('smallest 1 calls, 12.3 reads', False), ('smallest 12.3 reads\nlight 20.1 reads\nfull 40.2 reads', True)):
                with patch.object(rooms, 'frame', lambda floor, tree: (text_of, 130)):
                    Path(folder, 'build/cost').mkdir(parents=True, exist_ok=True)
                    self.assertEqual(rooms.frame_before(3, Path(folder)), text_of)
                    self.assertEqual(Path(folder, 'build/cost/3.txt').exists(), kept)

    def test_reads_are_found_in_what_the_test_says(self):
        said = ('smallest   704 calls, 14.5 targets, 12.3 reads for a pixel of the screen, never more than  15.6, 0.400 ms. A new room: 19.5 ms, at most 40.2\n'
                'flat   197 calls, 11.6 reads for a pixel\nfull  43.7 reads')
        self.assertEqual(rooms.reads_of(said), {'smallest': 12.3, 'full': 43.7})
        self.assertEqual(rooms.rooms_of(said), {'smallest': 19.5})

    def test_limits_of_the_cost(self):
        numbers = list(map(str, rooms.LIMITS.values()))
        self.assertEqual(re.findall(r'(\d+) in the', guide.keys()['cost'][2])[:3], numbers)
        added = re.search(r'at most ([\d.]+) reads in the smallest quality, ([\d.]+) in the light and ([\d.]+) in the full one', guide.keys()['cost'][2])
        self.assertEqual([*map(float, added.groups())], [*rooms.MORE.values()])
        self.assertEqual(re.findall(r'\*\*The limits\*\* are (\d+) reads in the smallest quality, (\d+) in the light one and (\d+)', text(ROOT / 'engine/docs/VIEW.md')), [tuple(numbers)])

    def test_strict_has_what_github_has(self):
        ours, theirs = text(ROOT / 'tools/strict.Dockerfile'), text(ROOT / '.github/workflows/ci.yml')
        installed = next(line for line in re.findall(r'apt-get install -y --no-install-recommends (.*)', theirs) if 'libsdl2-dev' in line).split()
        self.assertLessEqual({*installed}, {*ours.split()})
        self.assertIn('FROM ubuntu:' + re.search(r'engine:\n    runs-on: ubuntu-([\d.]+)', theirs)[1], ours)
        self.assertEqual(sorted(compiler for _, compiler, _ in changes.GITHUB), sorted(re.search(r'compiler: \[(.*)\]', theirs)[1].split(', ')))

    def test_tests_that_need_more_are_named(self):
        alone, with_game, others = changes.tests_there(['library', 'native_n'])
        self.assertLessEqual({'native_names'}, {*alone})
        self.assertEqual(with_game, ['library_files', 'library_system'])
        self.assertIn('library_data', others)

    def test_who_plays_the_game_for_a_test_fills_its_memory(self):
        """What was given back or never written looks like rubbish there at once, and not some day on a player's phone (engine/docs/TESTS.md)."""
        others = {'leave_saves.py': 'plays older versions, to keep what they have saved'}
        for folder in ('engine/tests', 'engine/tools', 'tests/platforms'):
            for script in sorted((ROOT / folder).rglob('*.py')):
                if script.name not in others and re.search(r"'--(saves|hidden)'", text(script)):
                    self.assertTrue(re.search(r'\bfill_memory\(\)|\*\*FILLED\b', text(script)), f'{script.relative_to(ROOT)} plays with memory that nobody fills. It has to call fill_memory() first, like engine/tests/walks.py')

    def test_small_tests_are_found_by_themselves(self):
        found = small_tests.programs()
        self.assertLessEqual({'view_wind', 'core_zip'}, {*found})
        self.assertLessEqual({*found}, {path.stem for path in (ROOT / 'engine/tests').glob('*.cpp')})
        self.assertNotIn('view_frame', found)

    def small(self, *words):
        """What small_tests.py starts for these words, as (name, what stands behind the program), and what it says."""
        with patch.object(small_tests, 'run', return_value=None) as run, patch.object(small_tests, 'fill_memory'), \
                patch.object(sys, 'argv', ['small_tests.py', 'build', *words]), contextlib.redirect_stdout(io.StringIO()) as said:
            try:
                small_tests.main()
            except SystemExit as end:
                run.assert_not_called()
                return [], str(end)
        return [(call.args[0], call.args[1][1:]) for call in run.call_args_list], said.getvalue().strip()

    def test_nothing_that_ran_is_not_right(self):
        with tempfile.TemporaryDirectory() as reference:
            game = ('--game', reference)
            for words, said in (((*game, 'veiw_owners'), 'No small test begins with "veiw_owners". Near it: view_owners'), ((*game, 'owners'), 'Near it: view_owners'),
                                (('core_zip', 'nothing_like_it'), 'No small test begins with "nothing_like_it"'), ((*game, 'view_own 1 12'), 'No small test is called "view_own"'),
                                ((*game, 'view_owners', '1', '12'), "stand with its name in quotes, like 'view_owners 1 12'"), (('view_owners 1 12',), 'cannot run here without the original'),
                                ((*game, 'core_numbers'), 'cannot run here without the recordings')):
                with self.subTest(words=words):
                    ran, told = self.small(*words)
                    self.assertEqual(ran, [])
                    self.assertIn(said, told)
        ran, told = self.small()
        self.assertLessEqual({*small_tests.programs()}, {name for name, _ in ran})
        self.assertEqual(told, f'All small tests are right, {len(ran)} ran.')

    def test_several_small_tests_at_a_time(self):
        alone, beside = self.small()[0], self.small('--jobs', '3')[0]
        self.assertEqual(sorted(alone), sorted(beside))
        names = [name for name, _ in beside]
        self.assertLess(names.index('view_shaders'), names.index('view_shaders old'))  # one program after itself: it needs most of the memory
        self.assertLess(max(names.index(name) for name in names if name.partition(' ')[0] not in small_tests.WAITS), min(map(names.index, small_tests.WAITS)))
        self.assertLessEqual({*small_tests.LONG, *small_tests.WAITS}, {name.partition(' ')[0] for name in names})

    def test_a_small_test_gets_words_of_its_own(self):
        with tempfile.TemporaryDirectory() as reference:
            game, folder = ('--game', reference), [str(Path(reference).resolve()), '{}']
            self.assertEqual(self.small(*game, 'view_owners 1 12'), ([('view_owners 1 12', [*folder, '1', '12'])], 'All small tests are right, 1 ran.'))
            floors = [name for name, _ in self.small(*game, 'view_owner')[0]]
            self.assertEqual(sorted(floors), ['view_owners 1 12', 'view_owners 10 13', 'view_owners 6'])  # side by side, so in any order; the whole game only for whoever gives the full name
            self.assertIn('view_owners fights', [name for name, _ in self.small(*game, 'view_owners')[0]])
        self.assertEqual(self.small('view_shaders old')[0], [('view_shaders old', ['old'])])
        self.assertEqual([name for name, _ in self.small('view_shaders', 'view_shaders')[0]], ['view_shaders', 'view_shaders old'])
        self.assertEqual(changes.small_ones(['beyond', 'test_view_frame', 'test_core_zip']), ['core_zip'])  # `strict` with only these targets

    def test_a_wrong_name_beside_a_right_one_is_told(self):
        with patch.object(shared, 'build') as build, self.assertRaisesRegex(shared.Problem, '^No test begins with nothing_like_it.$'):
            beyond.tests(argparse.Namespace(names=['core_zip', 'nothing_like_it']))
        build.assert_not_called()


class ToolTests(unittest.TestCase):
    def test_words_for_the_program_stay_with_it(self):
        words = ['scene', '--size', '640x480', '--', '--touch', '3', '--before']
        self.assertFalse(beyond.taken(words, '--before'))
        self.assertEqual(beyond.taken(words, '--size', True), '640x480')
        self.assertEqual(words, ['scene', '--', '--touch', '3', '--before'])
        with patch.object(beyond, 'scene', return_value=(0, None)) as scene:
            beyond.shot(['scene', '--', '--touch', '3'])
        self.assertEqual(scene.call_args[0][0], ['scene', '--shots', '260', '--', '--touch', '3'])

    def test_a_film_is_judged_by_its_steps(self):
        size = films.WIDE * films.HIGH
        frames = [bytes([number]) * size for number in range(20)]
        self.assertEqual(films.judge(frames), ['20 pictures, 0 of them the same as the one before. They change by 1.00 of 255 from one to the next'])
        jump = frames[:10] + [bytes([200 + number]) * size for number in range(10)]
        self.assertIn('it changes suddenly at the steps 110. Is that meant?', films.judge(jump, first=100))
        flicker = frames[:10] + [bytes([90]) * size] + frames[10:]
        self.assertIn('one picture unlike those before and after it at the steps 120. That is a flicker', films.judge(flicker, first=100, every=2))
        self.assertIn('1 of them the same', films.judge(frames[:5] + frames[4:])[0])
        with self.assertRaises(films.NoPiece):
            films.piece('10:20:30')

    def test_clang_gets_the_flags_and_nothing_else(self):
        words = 'ccache /usr/bin/c++ -DX="a b" -I/src -O2 -std=c++17 -MD -MT a.o -MF a.o.d -o a.o -c /src/view/a.cpp'.split(' ')
        self.assertEqual(clang.flags(words), ['-DX="a', 'b"', '-I/src', '-O2', '-std=c++17'])

    def test_a_header_is_read_with_a_source_that_has_it(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(clang, 'ROOT', Path(folder)), patch.object(clang, 'ENGINE', Path(folder, 'engine')):
            view = Path(folder, 'engine/view')
            view.mkdir(parents=True)
            for name, code in {'a.h': '', 'a.cpp': '#include "view/a.h"', 'b.h': '', 'c.h': '#include "view/b.h"', 'd.cpp': '#include "view/c.h"', 'alone.h': ''}.items():
                (view / name).write_text(code)
            found = clang.readers([f'engine/view/{name}.h' for name in ('a', 'b', 'c', 'alone')], {'engine/view/a.cpp', 'engine/view/d.cpp'})
        self.assertEqual(found, {'engine/view/a.h': 'engine/view/a.cpp', 'engine/view/b.h': 'engine/view/d.cpp', 'engine/view/c.h': 'engine/view/d.cpp'})

    def test_a_name_in_a_class_that_hides_a_constant(self):
        # The Clang of GitHub was asked about this text, too: it refuses the lines with NO.
        parts = {'a.h': 'namespace beyond {\nconstexpr int kOne = 1, kTwo[] = {2, 3}, kThree = 3;\nenum { kFour, kFive = 5 };\n}\n', 'b.cpp': '''#include "view/a.h"
namespace beyond {
struct A { enum { kOne }; };  // NO
struct B { enum Side : int { kLeft = 1, kTwo } side = kLeft; };  // NO
struct C { struct D { enum { kFive }; }; };  // NO
class E { static constexpr int kMine = 1; struct F { enum { kMine }; }; };  // NO
struct G { enum class Kind { kOne }; static constexpr int kThree = 4; int at(int x) const { return x; } };
struct H { enum { kLater }; };
const char kLater = '{';
namespace {
struct I { enum { kOne }; };
constexpr int kInner = 1;
struct J { enum { kInner }; };  // NO
}
namespace other { struct K { enum { kThree }; }; }
template <class T> struct L { enum { kThree }; };  // NO
}
'''}
        with tempfile.TemporaryDirectory() as folder:
            view = Path(folder, 'view')
            view.mkdir()
            for name, code in parts.items():
                (view / name).write_text(code)
            found = hidden.hidden(Path(folder))
        self.assertEqual(sorted(int(line.split(':')[1]) for line in found), [number for number, line in enumerate(parts['b.cpp'].split('\n'), 1) if 'NO' in line])
        self.assertTrue(any(line.startswith('engine/view/b.cpp:3: error: kOne hides the one of engine/view/a.h:2,') for line in found))

    def test_who_reads_a_note_never_gets_half_of_it(self):
        with tempfile.TemporaryDirectory() as folder:
            note = Path(folder) / 'done.json'
            shared.note_down(note, 'the old one')
            with note.open() as reader:
                shared.note_down(note, 'the new one')
                self.assertEqual('the old one', reader.read())
            self.assertEqual(['the new one'], [file.read_text() for file in Path(folder).iterdir()])

    def test_only_what_is_really_built_waits_for_a_place(self):
        taken, first = [], []

        @contextlib.contextmanager
        def slot(line):
            taken.append(line)
            yield

        @contextlib.contextmanager
        def lock(name, folder):
            taken.append(name)
            while first:  # somebody else was in the folder until now, and has built this
                shared.note_down(folder / 'built.json', json.dumps({first.pop(): 'as it is', 'program': shared.mark_of(folder / 'beyond')}))
            yield

        with tempfile.TemporaryDirectory() as folder:
            done, tree = subprocess.CompletedProcess([], 0, '', ''), Path(folder)
            with (patch.multiple(shared, slot=slot, lock=lock, needs=lambda *programs, why: None, original=lambda: tree, fingerprint=lambda folders, tree: 'as it is'),
                  patch.object(shared.subprocess, 'run', return_value=done), contextlib.redirect_stderr(io.StringIO())):
                (tree / 'build').mkdir()
                (tree / 'build/beyond').touch()
                shared.build(['build.ninja'], tree=tree)
                self.assertEqual([], taken)  # to prepare a build takes some seconds
                shared.build(['all'], tree=tree)
                shared.build(tree=tree)
                self.assertEqual(['folder', 'build'], taken, 'the game is one of all')
                first.append('test_view_wind')
                shared.build(['test_view_wind'], tree=tree)
                self.assertEqual(['folder', 'build', 'folder'], taken)
                shared.build(['test_view_wind'], tree=tree)
                self.assertEqual(3, len(taken))
                (tree / 'build/beyond').write_text('of another day')  # and the note came from another PC
                shared.build(['test_view_wind'], tree=tree)
                self.assertEqual(['folder', 'build'], taken[3:], 'a note is about one program only')

    def test_who_is_alone_in_a_folder_does_not_wait_for_themselves(self):
        with tempfile.TemporaryDirectory() as folder:
            with shared.alone_in(Path(folder)):
                with shared.alone_in(Path(folder)):
                    pass
                self.assertIsNone(shared.free_place([f'{folder}/folder1']))
            with shared.free_place([f'{folder}/folder1']) as free:
                self.assertTrue(free)

    def test_places_for_heavy_work_are_shared(self):
        inside, most, count = [], [], threading.Lock()

        def work():
            with shared.lock('try', ['try1', 'try2'], Path(folder)):
                with count:
                    inside.append(1)
                    most.append(len(inside))
                    if len(inside) > 1:
                        together.set()
                together.wait(20)  # on a busy PC the second one may come late
                done.wait(0.05)    # a third one would come in now
                with count:
                    inside.pop()

        done, together = threading.Event(), threading.Event()
        with tempfile.TemporaryDirectory() as folder:
            threads = [threading.Thread(target=work) for _ in range(6)]
            for thread in threads:
                thread.start()
            for thread in threads:
                thread.join()
        self.assertEqual((len(most), max(most)), (6, 2))

    def test_every_checkout_has_one_turn_at_a_time(self):
        order = []

        def work(name):
            with shared.lock('try', folder=Path(folder), turns=True):
                order.append(name)

        def is_taken(file):
            with shared.free_place([file.name]) or contextlib.nullcontext() as free:
                return not free

        def stands(line, others):
            with open(Path(folder, line), 'w') as file:
                late = time.monotonic() + 20
                while time.monotonic() < late and not (shared.queue_of(file) if others else is_taken(file)):
                    time.sleep(0.01)

        with tempfile.TemporaryDirectory() as folder:
            threads = []
            with shared.lock('try', folder=Path(folder)):
                for checkout, name, line, others in (('one', 'its first', 'try-queue', 0), ('one', 'its second', 'try-of-one', 1), ('two', 'of another', 'try-queue', 1)):
                    with patch.object(shared, 'ROOT', Path(checkout)):
                        threads.append(threading.Thread(target=work, args=(name,)))
                        threads[-1].start()
                        stands(line, others)
            for thread in threads:
                thread.join()
        self.assertEqual(['its first', 'of another', 'its second'], order)

    def test_what_is_short_does_not_wait_behind_what_is_long(self):
        games, short, long = ({*shared.LINES[name]} for name in ('first', 'short', 'long'))
        self.assertLessEqual(short | long, games)
        self.assertTrue(short - long)
        self.assertTrue(long)

    def test_short_games_keep_their_place(self):
        taken, places, work = [], [], lambda job: self.assertTrue(shared.has_place()) or places.append(threading.get_ident()) or job * 2

        @contextlib.contextmanager
        def lock(name, *_, **__):
            taken.append(name)
            yield

        def everywhere(work, jobs):
            before = {*threading.enumerate()}
            try:
                return shared.everywhere(work, jobs)
            finally:
                late = time.monotonic() + 20
                while {*threading.enumerate()} - before and time.monotonic() < late:
                    time.sleep(0.01)  # one row may still come when nothing is left

        with patch.multiple(shared, lock=lock, say=lambda *_: None, has_room=lambda: True), patch.dict(os.environ):
            for name in ('HAS_PLACE', 'FIRST'):
                os.environ.pop(name, None)
            self.assertEqual([2, 4, 6, 8, 10, 12], everywhere(work, range(1, 7)))
            self.assertEqual({'short'}, {*taken})
            self.assertLessEqual(len(taken), shared.ROWS)
            taken.clear()
            with patch.object(shared, 'KEEPS', 0):  # and give it back in time
                self.assertEqual([2, 4, 6, 8, 10, 12], everywhere(work, range(1, 7)))
            self.assertEqual(['short'] * 6, taken[:6])
            with self.assertRaises(ZeroDivisionError):
                everywhere(lambda job: job // 0, range(9))
            self.assertEqual([], everywhere(work, []))
            taken.clear()
            here, joined = threading.get_ident(), threading.Event()
            with shared.slot('long'):  # one of the rows is whoever has a place already
                with shared.slot():
                    self.assertEqual(['long'], taken)
                self.assertTrue(all(everywhere(lambda job: joined.set() or True if threading.get_ident() == here else joined.wait(20), range(40))))
            places.clear(), taken.clear()
            with patch.dict(os.environ, HAS_PLACE='1'):  # everything that a command in a place starts goes on in it
                everywhere(work, range(4))
            self.assertEqual(([], {threading.get_ident()}), (taken, {*places}))


class OriginalTests(unittest.TestCase):
    """The original game in a fresh clone, where nothing lies in the folder that all checkouts share."""

    def setUp(self):
        self.folder = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.game = self.zipped('assets/game.droid', b'the game')
        self.package = self.zipped('zeldadoi/zeldadoi.port', self.game)
        self.enterContext(patch.dict(os.environ))
        os.environ.pop('BEYOND_ORIGINAL', None)
        self.enterContext(patch.object(shared, 'shared', lambda: self.folder / 'shared'))
        self.enterContext(patch.object(shared, 'CHECKSUM', hashlib.sha256(self.package).hexdigest()))
        self.enterContext(contextlib.redirect_stderr(io.StringIO()))
        self.network = self.enterContext(patch('urllib.request.urlopen', side_effect=lambda *_, **__: io.BytesIO(self.package)))

    def zipped(self, name, data):
        file = io.BytesIO()
        with ZipFile(file, 'w') as archive:
            archive.writestr(name, data)
        return file.getvalue()

    def test_it_is_loaded_once(self):
        for _ in range(2):
            folder = shared.original()
            self.assertEqual([(folder / name).read_bytes() for name in ('zeldadoi.port', 'game.droid')], [self.game, b'the game'])
        self.network.assert_called_once()

    def test_what_arrives_damaged_is_loaded_again(self):
        whole, self.package = self.package, self.package[:50]
        self.assertRaisesRegex(shared.Problem, 'Try again', shared.original)
        self.package = whole
        self.assertEqual((shared.original() / 'zeldadoi.port').read_bytes(), self.game)

    def test_what_is_wrong_is_said(self):
        self.network.side_effect = OSError('nobody answers')
        self.assertRaisesRegex(shared.Problem, 'nobody answers', shared.original)
        (self.folder / 'port.zip').write_bytes(b'something else')
        self.assertRaisesRegex(shared.Problem, 'port.zip is damaged', shared.original)


class RepositoryTests(unittest.TestCase):
    """Each of these gets a small repository of its own."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve() / 'clone'
        self.root.mkdir()
        self.git('init', '-q')
        (self.root / '.gitignore').write_text('/build/\n/.build/\n__pycache__/\n')
        (self.root / 'file').write_text('one')
        self.git('add', '.')
        self.git('commit', '-qm', 'one')
        self.git('update-ref', 'refs/remotes/origin/main', 'HEAD')

    def git(self, *words, tree=None):
        call = ['git', '-C', str(tree or self.root), '-c', 'user.name=somebody', '-c', 'user.email=somebody', *words]
        return subprocess.run(call, check=True, capture_output=True, text=True).stdout

    def put(self, name, text=''):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)


class BaseTests(RepositoryTests):
    """With what a change is compared."""

    def base(self, given=None):
        with patch.object(changes, 'git', lambda *words: shared.git(*words, tree=self.root)):
            return self.git('log', '-1', '--format=%s', changes.base(given)).strip()

    def test_where_the_work_of_a_checkout_began(self):
        self.assertEqual(self.base(), 'one')
        self.git('config', 'beyond.common', 'look')
        self.put('file', 'two')
        self.git('commit', '-qam', 'two')
        self.git('branch', 'look')
        self.assertEqual(self.base(), 'one')  # on the common branch itself all of its work counts
        self.put('new')
        self.assertEqual(self.base(), 'two')
        self.git('add', '.')
        self.git('commit', '-qm', 'three')
        self.assertEqual([self.base(), self.base('origin/main'), self.base('HEAD')], ['two', 'one', 'three'])
        with self.assertRaises(shared.Problem):
            self.base('nobody')

    def test_main_that_has_gone_on(self):
        def behind():
            with patch.object(changes, 'git', lambda *words: shared.git(*words, tree=self.root)):
                return changes.behind(self.git('merge-base', 'HEAD', 'origin/main').strip())

        look = self.git('branch', '--show-current').strip()
        self.assertEqual(behind(), '')
        self.put('file', 'two')
        self.git('commit', '-qam', 'two')
        self.assertEqual(behind(), '')
        self.git('checkout', '-q', '-b', 'portion', 'origin/main')  # the same goes to main as a commit of its own
        self.put('file', 'two')
        self.git('commit', '-qam', 'portion')
        self.git('update-ref', 'refs/remotes/origin/main', 'HEAD')
        self.git('checkout', '-q', look)
        self.assertIn('All of it has been here before', behind())
        self.git('checkout', '-q', 'portion')
        self.put('new', 'from somebody else')
        self.git('add', '.')
        self.git('commit', '-qm', 'new')
        self.git('update-ref', 'refs/remotes/origin/main', 'HEAD')
        self.git('checkout', '-q', look)
        self.assertIn('New of it here: new.', behind())
        self.git('merge', '-qs', 'ours', 'origin/main')
        self.assertEqual(behind(), '')


class FreshTests(RepositoryTests):
    """Whether a checkout is on the newest main."""

    def setUp(self):
        super().setUp()
        for key in ('user.name', 'user.email'):
            self.git('config', key, 'somebody')
        for where in (patch.object(fresh, 'ROOT', self.root), patch.object(fresh, 'git', lambda *words: shared.git(*words, tree=self.root))):
            where.start()
            self.addCleanup(where.stop)

    def say(self, what=''):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            code = fresh.main(what)
        return code, out.getvalue()

    def others(self, name, words, title):
        """Somebody else brings a file into the common branch."""
        mine = self.git('branch', '--show-current').strip()
        self.git('checkout', '-q', 'look')
        self.put(name, words)
        self.git('add', '.')
        self.git('commit', '-qm', title)
        self.git('checkout', '-q', mine)

    def test_it_is_main_unless_another_state_is_named(self):
        self.assertIn('on the newest state of origin/main', self.say()[1])
        self.git('config', 'beyond.common', 'gone')
        with self.assertRaisesRegex(shared.Problem, 'git knows no gone'):
            fresh.main()

    def test_what_others_have_finished_comes_in(self):
        self.git('config', 'beyond.common', 'look')
        self.git('branch', 'look')
        self.git('checkout', '-q', '-b', 'water')
        self.assertEqual(self.say('stamp')[0], 0)
        self.assertIn('on the newest state of look', self.say()[1])
        self.others('well', 'deep', 'The well has a rope')
        self.assertEqual(self.say('stamp')[0], 1)
        self.assertRegex(self.say('stamp')[1], r'^water \w+, OLD: look has gone on since ')
        self.assertRegex(self.say()[1], 'The well has a rope[^$]*nothing meets')
        self.put('file', 'mine')
        with self.assertRaisesRegex(shared.Problem, 'not committed'):
            fresh.main('merge')
        self.git('commit', '-qam', 'mine')
        self.assertEqual(self.say('merge')[0], 0)
        self.assertEqual(((self.root / 'well').read_text(), (self.root / 'file').read_text(), self.say()[0]), ('deep', 'mine', 0))

    def test_what_git_cannot_join_stays_open(self):
        self.git('config', 'beyond.common', 'look')
        self.git('branch', 'look')
        self.git('checkout', '-q', '-b', 'water')
        self.others('file', 'theirs', 'The same place')
        self.put('file', 'mine')
        self.git('commit', '-qam', 'mine')
        self.assertIn('Both sides have written in file', self.say()[1])
        code, said = self.say('merge')
        self.assertEqual((code, 'Both sides have written in file' in said), (1, True))
        self.assertIn('<<<<<<<', (self.root / 'file').read_text())

    def test_a_branch_can_follow_another(self):
        self.git('config', 'beyond.common', 'look')
        self.git('branch', 'look')
        self.git('checkout', '-q', '-b', 'houses')
        self.others('well', 'deep', 'The well has a rope')
        self.git('branch', 'next', 'houses')
        self.git('config', 'branch.houses.follows', 'next')
        self.assertIn('on the newest state of next', self.say()[1])


class CleanTests(RepositoryTests):
    """What a command makes again may go. Everything else stays, whatever it is."""

    def test_only_what_can_be_made_again_goes(self):
        for name in ('merged', 'changed', 'new', 'ahead', 'saves', 'notes', 'outer'):
            self.git('worktree', 'add', '-q', '-b', name, str(self.root / '.build' / name))
        self.git('worktree', 'add', '-q', '--detach', str(self.root / '.build/outer/build/inner'))
        for name in ('merged/build/scenes/pots/log.txt', 'merged/tools/__pycache__/a.pyc', 'new/idea.md', 'saves/.build/savedata/save', 'notes/build/notes.md',
                     'shared/before/abc/build/beyond', 'reference/walk.txt'):
            self.put(f'.build/{name}')
        self.put('.build/changed/file', 'two')
        self.put('.build/ahead/file', 'two')
        self.git('commit', '-qam', 'two', tree=self.root / '.build/ahead')
        self.put('build/scenes/pots/log.txt')
        self.put('build/notes.md')
        shared_folder = self.root / '.build/shared'
        with patch.object(clean, 'KEPT', 3600):
            self.assertEqual(clean.look(self.root, shared_folder)[0], [])
        with patch.object(clean, 'KEPT', -1):
            goes, stays = clean.look(self.root, shared_folder)
        self.assertEqual({folder.name for folder, *_ in goes}, {'merged', 'inner', 'pots', 'abc'})
        reasons = {folder.name: why for folder, why in stays}
        self.assertEqual({*reasons}, {'changed', 'new', 'ahead', 'saves', 'notes', 'outer', 'reference'})
        self.assertEqual([reasons[name] for name in ('changed', 'new', 'saves', 'notes')], [f'only there: {name}' for name in ('file', 'idea.md', '.build/', 'build/notes.md')])
        for folder, _, is_checkout, branch in goes:
            self.assertEqual(clean.remove(folder, is_checkout, branch, self.root), '')
            self.assertFalse(folder.exists())
        self.assertNotIn('merged', self.git('branch'))
        self.assertTrue((self.root / 'build/notes.md').exists())
        # Git refuses what this would have overlooked.
        self.assertTrue(clean.remove(self.root / '.build/new', True, 'new', self.root))
        self.assertTrue((self.root / '.build/new/idea.md').exists())


if __name__ == '__main__':
    unittest.main()
