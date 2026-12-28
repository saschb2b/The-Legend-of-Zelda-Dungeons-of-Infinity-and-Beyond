"""The catalogue of all bodies (tools/bodies.py): how it finds them in the rooms of an adventure, who has built them, and what it throws away. The bodies
themselves have a small test of their own, engine/tests/catalogue_bodies.cpp."""
import contextlib
import gzip
import importlib.util
import json
import os
import re
import tempfile
import time
import unittest
from pathlib import Path
from unittest.mock import patch

import bodies
import body_faults
import body_places
import body_rooms
import body_twins

MIRRORED = body_places.MIRRORED
WIDE = 12  # tiles of the small room below

# What the stage says of a room with two pillars, whose upper rows nobody sees behind a wall, one turned around, a rail, two doors and one
# that nobody has found yet, and a few things
TWO, TURNED = {(2, 1): 40, (3, 1): 41, (2, 2): 50, (3, 2): 51}, {(6, 2): 51 | MIRRORED, (7, 2): 50 | MIRRORED}
RAIL = {(9, 0): 70, (9, 1): 70, (9, 2): 70}


def map_of(*parts):
    tiles = {place: tile for part in parts for place, tile in part.items()}
    return 'map ' + ' '.join(f'{tiles.get((at % WIDE, at // WIDE), 0)}*1' for at in range(WIDE * 4)) + f' 0*{WIDE * 2}'


ROOM = f'''1a2b3c of 2026-12-26
[stage] 220 kept 1 4 {WIDE} 6 0 1
{map_of(TWO, RAIL)}
{map_of(TURNED)}
door 112 216 -4 15 35 1 6
door 112 16 -4 -48 35 1 0
door 40 16 -4 -48 35 1 8
[stage] 220 things 1 4
thing oPot,oLiftable sPot 16 16 0 40 48 1
thing oPot,oLiftable sPot 16 16 0 56 48 0
thing oLight sWallLight 16 24 2 80 8
thing oStranger sNobody 8 8 0 1 1
[stage] 244 room 5: no free floor in room 5'''


def body(name, key, tiles=(), **more):
    return {'name': name, 'key': key, 'state': '', 'tiles': [[2, *tiles]] if tiles else [], 'drawing': [16, 16], **more}


BODIES = [
    body('castle/pillar', 'piece 1,1', (40, 41, 50, 51)),
    body('castle/stump', 'piece 9,9', (50, 51, 60, 61)),
    body('castle/rail', 'rail 0', (70, 71)),
    body('castle/door', 'door 0'), body('castle/door-leaf', 'door leaf 0'),
    body('everywhere/pot', 'thing oPot frame 0', object='oPot'),
    body('everywhere/skull', 'thing oPot frame 1', object='oPot'),
    body('everywhere/wall-light', 'hung sWallLight', sprite='sWallLight'),
]


@contextlib.contextmanager
def no_lock(_):
    yield


class PlaceTests(unittest.TestCase):
    def test_what_the_stage_says_of_a_room(self):
        rooms = body_places.read(ROOM)
        self.assertEqual([4], [*rooms])
        self.assertEqual((WIDE, 6, 2), (rooms[4]['wide'], rooms[4]['high'], len(rooms[4]['maps'])))
        self.assertEqual([(112, 216, 6), (112, 16, 0), (40, 16, 8)], rooms[4]['doors'])
        self.assertEqual((['oPot', 'oLiftable'], 'sPot', 16, 16, 0, 40, 48, 1), rooms[4]['things'][0])
        self.assertIsNone(rooms[4]['things'][2][-1])

    def test_a_drawing_is_known_by_the_tiles_that_nobody_else_has(self):
        own = {name: {*tiles} for name, *_, tiles in body_places.drawings(BODIES)}
        self.assertEqual({'castle/pillar': {40, 41}, 'castle/stump': {60, 61}, 'castle/rail': {70, 71}}, own)

    def test_one_without_such_tiles_is_known_by_how_they_lie(self):
        others = [body('castle/capital', 'piece 1,1', (40, 41)), body('castle/lintel', 'piece 1,2', (41, 40)), body('castle/steps', 'steps 0', (70, 0, 70, 0))]
        found = body_places.standing([*BODIES, *others], body_places.read(ROOM), 1)[4]
        self.assertEqual([('castle/capital', 24, 12), ('castle/steps', 80, 8)], [one for one in found if one[0] in ('castle/capital', 'castle/lintel', 'castle/steps')])

    def test_a_part_of_a_thing_is_where_that_is(self):
        eye, second = body('castle/eye', 'eye', object='oStranger', place=body_places.RESTS), body('castle/other', 'thing oStranger frame 0', object='oStranger')
        first = body('castle/stranger', 'thing oStranger frame -1', object='oStranger') | {'drawing': [8, 8]}
        found = body_places.standing([first, second | {'drawing': [8, 8]}, eye], body_places.read(ROOM), 1)[4]
        self.assertEqual([('castle/stranger', 1, 1), ('castle/eye', 1, 1)], [one for one in found if 'door' not in one[0]])

    def test_what_only_christmas_brings_is_counted_there(self):
        def there(**floors):
            """The rooms of these floors as they are kept"""
            for path in Path(folder).iterdir():
                path.unlink()
            for floor, rooms in floors.items():
                (Path(folder) / f'{floor[1:].replace("_", "-")}.gz').write_bytes(gzip.compress(rooms.encode()))
        present = body('winter/globe', 'thing oStranger frame -1', object='oStranger') | {'drawing': [8, 8]}
        snowman = body('winter/snowman', 'snowman', least=[10, 20, 0], most=[30, 60, 9])
        cock = body('village/weathercock', 'hung sWallLight', sprite='sWallLight')
        quiet = {name: lambda *_: None for name in ('build', 'say', 'everywhere')}
        with tempfile.TemporaryDirectory() as folder, tempfile.TemporaryDirectory() as own, patch.multiple(body_places, KEPT=Path(folder), COUNTED=Path(own) / 'counted.json', lock=no_lock, **quiet):
            there(_1_0=ROOM, _1_2=ROOM, _2_2=ROOM, _1_3_christmas=ROOM)
            counts, best = body_places.places([*BODIES[:4], cock, snowman])
            self.assertEqual({'0': [1, 0, 0], '2': [1, 1, 0]}, counts['castle/pillar'])
            self.assertEqual([1, 2, 4, 24, 16, ''], best['castle/pillar'], 'it is night when the game begins')
            self.assertEqual(({'2': [1]}, [1, 2, 4, 20, 40, 'at Christmas']), (counts['winter/snowman'], best['winter/snowman']), 'the view puts him beside the weathercock')
            with patch.object(body_places, 'standing', lambda *_: self.fail('nothing has changed')):
                self.assertEqual((counts, best), body_places.places([*BODIES[:4], cock, snowman]))
            only = ROOM.replace('oStranger', 'oNobody')
            there(**{f'_1_{floor}_christmas': ROOM for floor in range(14)}, **{f'_{seed}_3': only for seed in (1, 2, 3)})
            counts, best = body_places.places([*BODIES[:4], present])
            self.assertEqual({'3': [1, 1, 1]}, counts['castle/pillar'])
            self.assertEqual({str(floor): [1] for floor in range(14)}, counts['winter/globe'])
            self.assertEqual('at Christmas', best['winter/globe'][-1])

    def test_the_rooms_are_gone_through_once_for_all_checkouts(self):
        visited = []

        def visit(job):
            visited.append(job)
            if job[1]:  # the game does not get through the first floor
                body_places.kept_of(*job).write_bytes(gzip.compress(ROOM.encode()))

        @contextlib.contextmanager
        def behind_another(_):
            """While this one waits, another checkout goes through all of them."""
            for job in body_places.JOBS:
                body_places.kept_of(*job).write_bytes(gzip.compress(b'theirs'))
            yield
        with tempfile.TemporaryDirectory() as folder, tempfile.TemporaryDirectory() as own:
            fake = {'KEPT': Path(folder), 'COUNTED': Path(own) / 'counted.json', 'build': lambda: None, 'say': lambda *_: None, 'visit': visit,
                    'everywhere': lambda work, jobs: [work(job) for job in jobs]}
            with patch.multiple(body_places, lock=behind_another, **fake):
                body_places.places(BODIES[:4])
                self.assertEqual([], visited)
            with patch.multiple(body_places, lock=no_lock, **fake):
                body_places.places(BODIES[:4], again=True)
                self.assertEqual(('theirs', ROOM, []), (body_places.said((1, 0, '')), body_places.said((1, 1, '')), body_places.missing()), 'what is there stays until something better comes')
            self.assertEqual(body_places.JOBS, visited)

    def test_the_page_does_not_wait_until_the_game_is_counted_through(self):
        pages, counted = [], ({'castle/pillar': {'3': [1, 1, 1]}}, {'castle/pillar': [1, 3, 4, 24, 16, '']})
        quiet = {'save_page': lambda page, data, told, more: pages.append(more), 'say': lambda *_: None}
        for missing, floors in (([(1, 3, '')], [{}, {'3': [1, 1, 1]}]), ([], [{'3': [1, 1, 1]}])):
            with patch.multiple(bodies, **quiet), patch.multiple(body_places, missing=lambda: missing, places=lambda *_: counted):
                kinds = bodies.make_page({'bodies': BODIES[:1]})
            self.assertEqual(floors, [page['kinds'][0]['floors'] for page in pages])
            self.assertEqual([bool(there) for there in floors], [bool(page['seeds']) for page in pages])
            self.assertEqual(counted[1]['castle/pillar'], kinds[0]['at'])
            pages.clear()

    def test_all_of_a_room_are_found_where_they_stand(self):
        found = body_places.standing(BODIES, body_places.read(ROOM), 1)[4]
        self.assertEqual([(24, 16)], [(x, y) for name, x, y in found if name == 'castle/pillar'])
        names = [name for name, _, _ in found]
        self.assertEqual({'castle/pillar': 1, 'castle/rail': 1, 'castle/door': 2, 'castle/door-leaf': 1, 'everywhere/pot': 1, 'everywhere/skull': 1, 'everywhere/wall-light': 1},
                         {name: names.count(name) for name in names})
        end = body('castle/rail', 'rail 0', (70, 0, 70, 0))
        names = [name for name, _, _ in body_places.standing([*BODIES, end], body_places.read(ROOM), 1)[4]]
        self.assertEqual(1, names.count('castle/rail'), 'what goes on and on counts once for a room')

    def test_whether_a_room_has_a_drawing_as_the_library_lays_it(self):
        def laid(*tiles):
            with patch.multiple(body_places, JOBS=[(1, 1, ''), (1, 2, '')], said=lambda job: ROOM if job[1] == 1 else self.fail('nobody meets it there')):
                return body_places.laid(body('castle/pillar', 'piece 1,1', tiles), {'1': [1]})
        self.assertEqual((4, 4, 1, 4), laid(40, 41, 50, 51))
        self.assertEqual((4, 4, 1, 4), laid(40, 41, 50, 51, 99, 0), 'no room has the last one, so the game draws it later')
        self.assertEqual((3, 4, 1, 4), laid(40, 41, 51, 51))
        self.assertEqual((0, 0), laid(98, 99)[:2])

    def test_a_drawing_that_is_turned_around_has_its_middle_where_it_is(self):
        lonely = [body('castle/stump', 'piece 9,9', (50, 51))]
        spots = sorted((x, y) for _, x, y in body_places.standing(lonely, body_places.read(ROOM), 1)[4])
        self.assertEqual([(24, 20), (56, 20)], spots)


class ProgramTests(unittest.TestCase):
    def test_a_few_changed_files_do_not_wait_in_the_line_of_the_builds(self):
        """With programs that only say what those would. Without a compiler as many files fail as there are in left.txt."""
        ninja = 'if [ "$CCACHE_PREFIX" ]; then for file in $(cat ../../../left.txt); do echo "FAILED: $file.o"; done; else echo "$@" >> ../../../made.txt; touch "$2/bodies"; fi'
        places = []

        @contextlib.contextmanager
        def slot(kind):
            places.append(kind)
            yield
        with tempfile.TemporaryDirectory() as folder:
            tree, programs = Path(folder) / 'tree', Path(folder) / 'programs'
            for made in (tree / 'build/bodies/program/CMakeFiles', programs):
                made.mkdir(parents=True)
            (tree / 'build/bodies/program/libview.a').write_text('')
            for name, does in (('cmake', ''), ('ccache', ''), ('ninja', f'cd {tree}/build/bodies/program; {ninja}')):
                (programs / name).write_text(f'#!/bin/sh\n{does}\n')
                (programs / name).chmod(0o755)
            with patch.dict(os.environ, PATH=f'{programs}:{os.environ["PATH"]}'), patch.multiple(bodies, slot=slot, say=lambda *_: None):
                for now, files, wanted in (('one', 'a b', []), ('two', 'a b c d e f g', ['build']), ('two', '', []), ('three', '', [])):
                    (tree / 'left.txt').write_text(files)
                    places.clear()
                    self.assertEqual(tree / 'build/bodies/program/bodies', bodies.make_program(tree, now))
                    self.assertEqual(wanted, places, files)
                (tree / 'build/bodies/program/bodies').write_text('of another day')  # and the note came from another PC
                bodies.make_program(tree, 'three')
            self.assertEqual(['bodies'], [path.name for path in (tree / 'build/bodies/program').iterdir()], 'of an older state only the program stays')
            self.assertEqual(['-j3', '-j5', '-j3', '-j3'], [word for word in (tree / 'made.txt').read_text().split() if word.startswith('-j')])


class BuilderTests(unittest.TestCase):
    def test_a_function_is_named_as_one_calls_it(self):
        for name, plain in {'beyond::(anonymous namespace)::add_pot(beyond::ShapeMaker&, int)': 'add_pot',
                            'void beyond::add_ring<beyond::Modeller>(beyond::Modeller&)::{lambda(int)#1}::operator()(int) const': 'add_ring',
                            'beyond::Gardener::put_tub()': 'Gardener::put_tub'}.items():
            self.assertEqual(plain, bodies.plain(name))

    def test_who_has_built_a_body(self):
        functions = [{'name': name, 'builds': True} for name in ('add_shape', 'add_chest', 'add_lid', 'add_leg', 'add_table')]
        # by which call, which function, how often, and how many faces came from there
        chest = {'calls': [[-1, 0, 1, 100], [0, 1, 1, 100], [1, 2, 1, 40]]}
        table = {'calls': [[-1, 4, 1, 100], [0, 3, 4, 95]]}
        both = {'calls': [[-1, 1, 1, 60], [-1, 3, 1, 40]]}
        users = {number: {'one'} for number in range(len(functions))}
        self.assertEqual([1], bodies.builders_of(chest, functions, users), 'whoever only looks for the builder is none')
        self.assertEqual([4], bodies.builders_of(table, functions, users), 'one that builds its legs four times is a table')
        self.assertEqual([1, 3], bodies.builders_of(both, functions, users))
        round_table = {'calls': [[-1, 1, 1, 100], [0, 4, 1, 100]]}
        self.assertEqual([4, 1], bodies.builders_of(round_table, functions, users), 'of two that are only for this body the inner one')
        self.assertEqual([1, 4], bodies.builders_of(round_table, functions, users | {4: {'one', 'two'}}), 'one that also builds others says less about it')


ROD = '''// A rod with two ends
void add_rod(Modeller& to) {
    const double thick = 1.2;  // { of the rod
    to.rod(from, end, thick, wood);
    to.ball(from, thick, wood);
    to.ball(end, thick, wood);
}
void add_wooden_rod(Modeller& to) { add_rod(to, 1.2); }
'''
WHEEL = '''
void add_wheel(Modeller& to) {
    for (int i = 0; i < 8; i++) to.cord(spoke(i), 0.5, iron);
    to.ring(middle, 6, rim);
    const Paint shine = lit(rim);
    to.stud(middle, shine);
}
'''


class TwinTests(unittest.TestCase):
    def test_functions_that_are_much_alike(self):
        functions = [{'name': name, 'file': f'view/{file}.cpp', 'line': line, 'builds': True} for name, file, line in
                     (('add_rod', 'one', 2), ('add_wooden_rod', 'one', 8), ('add_wheel', 'one', 10), ('add_iron_rod', 'two', 2), ('add_iron_rod', 'gone', 2))]
        with tempfile.TemporaryDirectory() as folder:
            view = Path(folder) / 'engine/view'
            view.mkdir(parents=True)
            (view / 'one.cpp').write_text(ROD + WHEEL)
            (view / 'two.cpp').write_text(ROD.replace('rod(M', 'iron_rod(M').replace('1.2', '0.9').replace('wood', 'iron'))
            found = body_twins.twins(functions, Path(folder))
        self.assertEqual([(0, 3)], [tuple(sorted(pair)) for _, *pair in found])
        self.assertGreater(found[0][0], 0.6)

    def test_what_somebody_has_written_down_again_is_found(self):
        files = {
            'one.cpp': 'namespace {\n\ndouble mix(double a, double b, double part) { return a + (b - a) * part; }\nint few(int a) { return a; }\n\n}  // namespace\n',
            'two.h': 'inline double between(double from, double to, double part) {\n    // the same\n    return from + (to - from) * part;\n}\ndouble other(double a, double b, double part) { return a - (b - a) * part; }\n',
            'three.cpp': 'int few(int a) { return a; }\nPaint wood(double light) { return painted(kOak, light); }\nPaint beech(double light) { return painted(kBeech, light); }\n',
            'a_shaders.h': 'double mix(double a, double b, double part) { return a + (b - a) * part; }\n',
        }
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / 'engine/view').mkdir(parents=True)
            for name, text in files.items():
                (Path(folder) / 'engine/view' / name).write_text(text)
            found = body_twins.copies(Path(folder))
        self.assertEqual([[('mix', 'view/one.cpp', 3), ('between', 'view/two.h', 1)]], [all_ for _, all_ in found])
        self.assertEqual('double mix(double a, double b, double part) { return a + (b - a) * part; }', found[0][0])


class PageTests(unittest.TestCase):
    def test_floors_and_what_is_wrong_are_said_in_short(self):
        self.assertEqual('1–3, 7', bodies.runs({'7': 1, '1': 1, '2': 1, '3': 1}))
        self.assertEqual('13, the tent', bodies.runs({'14': 1, '13': 1}))
        kind = {'states': [{'faces': 10, 'judged': [0.1, 9]}, {'faces': 10, 'judged': [2, 1]}, {'faces': 0, 'judged': [99, 99]}]}
        self.assertEqual(['one sees into it (2.0)', 'it hovers (9.0)'], bodies.wrongs(kind, [['one sees into it', 1.5, 1], ['it hovers', 3, 2]]))

    @unittest.skipUnless(importlib.util.find_spec('PIL'), 'needs Pillow')
    def test_whoever_cannot_turn_the_page_gets_sheets(self):
        from PIL import Image
        told = {'functions': [{'file': 'view/one.cpp', 'line': 3, 'name': 'add_one'}]}

        def state(name, look, faces=4):
            return {'state': name, 'look': look, 'faces': faces, 'simple': 2, 'by': [0], 'key': 'piece 1,1'}

        names = {(200, 0, 0): 'now', (0, 0, 200): 'before'}

        def seen(files, *rows):
            """What is on the left and on the right in each of these rows"""
            self.assertEqual(sorted(files), sorted(bodies.OUT.glob('found*.png')))
            with Image.open(files[-1]) as sheet:
                return [tuple(names.get(sheet.getpixel((x, row * 76 + 50)), '') for x in (300, 1000)) for row in rows]
        kind = {'name': 'castle/door', 'floors': {}, 'at': None, 'endless': False, 'states': [state('', 'aa'), state('open', 'bb'), state('gone', 'aa', 0)]}
        with tempfile.TemporaryDirectory() as folder, patch.object(bodies, 'OUT', Path(folder)):
            (Path(folder) / 'pictures').mkdir()
            for look, colour in (('aa', (200, 0, 0)), ('bb', (0, 0, 200))):
                Image.new('RGB', (144 * bodies.SIGHTS, 144), colour).save(Path(folder) / f'pictures/{look}.png')
            few = bodies.sheets_of([kind], told)
            with Image.open(few[0]) as sheet:
                self.assertEqual((1, (1560, 272)), (len(few), sheet.size))
            self.assertEqual([('now', '')], seen(bodies.sheets_of([kind] * 45, told), 0))  # 44 are on the first one
            changed = {'name': 'castle/door', 'states': [state('', 'aa'), state('before', 'bb'), state('open', 'aa')]}, {'name': 'castle/gate', 'states': [state('before', 'bb')]}
            self.assertEqual([('now', 'before'), ('now', ''), ('', 'before')], seen(bodies.sheets_of_pairs(changed, told), 0, 1, 2))
            self.assertEqual([], bodies.sheets_of([], told))
            # Only some of the pictures of a strip, and of a commit from before there were so many of them those that it has
            strip = Image.new('RGB', (1440, 144), (0, 0, 200))
            strip.paste((200, 0, 0), (bodies.OF_GAME * 144, 0, (bodies.OF_GAME + 1) * 144, 144))
            strip.save(Path(folder) / 'pictures/old.png')
            with Image.open(bodies.make_sheets([('one', state('', 'old'))], 3, (0, bodies.OF_GAME, bodies.FROM_SIDE))[0]) as sheet:
                self.assertEqual((1560 // 9 * 9, ['before', 'now', '']), (sheet.width, [names.get(sheet.getpixel((at * 173 + 80, 100)), '') for at in range(3)]))
            hut = {'name': 'village/hut', 'states': [state('', 'bb')]}
            with Image.open(bodies.make_overview([kind] * 18 + [hut])) as sheet:  # a line begins with its area, and holds seventeen of them besides
                rows = [tuple(names.get(sheet.getpixel((across * 120 + 60, down * 132 + 40)), '') for across in range(3)) for down in range(3)]
            self.assertEqual([('', 'now', 'now'), ('now', '', ''), ('', 'before', '')], rows)
        self.assertEqual('castle/door open: 8 triangles, 4 in the smallest quality, engine/view/one.cpp:3 add_one', bodies.told_of(kind, kind['states'][1], told))
        self.assertEqual('nowhere in three games', bodies.seen_on(kind))
        self.assertEqual('floors 1, 7, 2.5 rooms in a game', bodies.seen_on(kind | {'floors': {'1': [1, 2], '7': [1, 1]}, 'endless': True, 'at': ['']}))

    def test_what_is_mended_goes_off_the_lists(self):
        lists = body_faults.LISTS.read_text()
        self.assertEqual(body_faults.shorter(lists, set(), {*' '.join(re.findall(r'"(.*?)"', lists)).split()}), (lists, 0), 'they are written as the tool writes them')
        text = 'before\nkKnown[kRules] = {\n    // One sees into it.\n    "castle/door castle/rail "\n    "mines/cart",\n    // It hovers over its ground.\n    "castle/door",\n};\nafter\n'
        rules = [['One sees into it', 1, 0.8], ['It hovers over its ground', 2, 1.9]]
        kinds = {'castle/door': [{'judged': [9, 0]}, {'judged': [0, 1.9]}], 'castle/rail': [{'judged': [0.9, 2.5]}], 'castle/table': [{'judged': [12, 0]}]}
        right = body_faults.right_now(kinds, rules)
        self.assertEqual({('castle/door', 'it hovers over its ground'), ('castle/table', 'it hovers over its ground')}, right)
        self.assertEqual(body_faults.shorter(text, right, kinds), ('before\nkKnown[kRules] = {\n    // One sees into it.\n    "castle/door castle/rail",\n    // It hovers over its ground.\n    "",\n};\nafter\n', 2))
        self.assertEqual(['has to be mended: castle/table: One sees into it (12.0, at most 1)', 'has to be mended: castle/rail: It hovers over its ground (2.5, at most 2)'],
                         body_faults.unlisted(text, kinds, rules), 'nothing new comes onto this list')
        with self.assertRaises(body_faults.Problem):
            body_faults.shorter(text.replace('    "mines', '<<<<<<< HEAD\n    "mines'), right, kinds)

    def test_what_is_above_a_limit_only_gets_less(self):
        lists = body_faults.MESHES.read_text()
        self.assertEqual(lists, body_faults.write_meshes(lists, body_faults.read_meshes(lists)), 'they are written as the tool writes them')
        limits = [['hidden', 'of it is never seen', True], ['small', 'of it is too small', False]]
        state = lambda near, far: {'meshes': [{'counts': [*level], 'numbers': [*level], 'most': [2, 10]} for level in (near, far)]}
        kinds = {'castle/door': [state((5, 11), (0, 0)), state((7, 8), (3, 10))], 'castle/new': [state((9, 12), (0, 30))], 'castle/rail': [state((1, 1), (2, 10))]}
        self.assertEqual(({'hidden': 7, 'small': 11}, {'hidden': 3}), body_faults.above(kinds['castle/door'], limits), 'the worst of all states, and only what is above its limit')
        known = {'castle/door': ({'hidden': 6}, {'hidden': 9, 'small': 4}), 'castle/gone': ({'small': 90}, {}), 'castle/rail': ({'hidden': 5}, {})}
        now = body_faults.lowered(known, kinds, limits)
        self.assertEqual({'castle/door': ({'hidden': 6}, {'hidden': 3}), 'castle/new': ({'small': 12}, {'small': 30}), 'castle/rail': ({}, {})}, now)
        with self.subTest('whoever has merged writes down what has risen, too'):
            kinds['castle/rail'].append(state((8, 1), (2, 11)))  # one more than the limit of the far level is no more than another compiler makes of it
            renewed, said = body_faults.renewed(known, kinds, limits)
            self.assertEqual({'castle/door': ({'hidden': 6}, {'hidden': 3}), 'castle/new': ({'hidden': 9, 'small': 12}, {'small': 30}), 'castle/rail': ({'hidden': 8}, {})}, renewed)
            self.assertEqual(['rises: castle/rail, near: hidden 5 -> 8', 'new: castle/new', 'gone: castle/gone'], said)
            self.assertEqual({}, body_faults.risen(renewed, kinds, limits), 'the small test finds nothing after it')
        text = 'before\nconstexpr KnownMesh kKnownMeshes[] = {\n};\nafter\n'
        written = body_faults.write_meshes(text, now)
        self.assertEqual('before\nconstexpr KnownMesh kKnownMeshes[] = {\n    {"castle/door", {"hidden 6", "hidden 3"}},\n    {"castle/new", {"small 12", "small 30"}},\n    {"castle/rail", {"", ""}},\n};\nafter\n', written)
        self.assertEqual(now, body_faults.read_meshes(written))
        with self.assertRaises(body_faults.Problem):
            body_faults.read_meshes(written.replace('    {"castle/new', '<<<<<<< HEAD\n    {"castle/new'))
        with tempfile.TemporaryDirectory() as folder, patch.object(body_faults, 'MESHES', Path(folder) / 'known.h'), patch.object(body_faults, 'ROOT', Path(folder)):
            body_faults.MESHES.write_text(written)
            body_faults.note_mesh('castle/rail', [state((8, 1), (2, 40))], limits)
            self.assertEqual(now | {'castle/rail': ({'hidden': 8}, {'small': 40})}, body_faults.read_meshes(body_faults.MESHES.read_text()), 'with a reason a number may rise')

    def test_only_pictures_that_no_body_has_any_more_go(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(bodies, 'OUT', Path(folder)):
            kept = ('pictures/aa.png', 'pictures/aa-low.png', 'shapes/bb.js', 'shapes/dd.js', 'shapes/ee.js', 'shapes/ff.js', 'drawings/cc.png', 'drawings/paints.png', 'notes.json', 'rooms/castle-door-today.jpg', 'bodies.json', 'bodies1')
            gone = ('pictures/old.png', 'pictures/old-low.png', 'shapes/old.js', 'drawings/old.png', 'changed.html')
            for name in kept + gone:
                path = Path(folder) / name
                path.parent.mkdir(exist_ok=True)
                path.touch()
            (Path(folder) / 'bodies.json').write_text(json.dumps({'paints': 'paints', 'bodies': [{'look': 'aa', 'shape': 'bb', 'low': 'dd', 'drawn': ['ee', 'ff'], 'picture': 'cc'}]}))
            with bodies.lock('bodies', folder=Path(folder)):
                bodies.forget()  # somebody draws new ones
                self.assertTrue((Path(folder) / 'pictures/old.png').exists())
            bodies.forget()
            self.assertTrue((Path(folder) / 'pictures/old.png').exists(), 'a page of today may still show it')
            for path in Path(folder).rglob('*.*'):
                os.utime(path, (0, time.time() - bodies.STAYS - 60))
            bodies.forget()
            self.assertEqual(sorted((*kept, 'bodies-queue')), sorted(path.relative_to(folder).as_posix() for path in Path(folder).rglob('*') if path.is_file()))

    def test_the_program_is_asked_again_only_if_something_has_changed(self):
        with tempfile.TemporaryDirectory() as folder:
            here, other, asked = Path(folder) / 'here', Path(folder) / 'other', []

            def run(tree, to):
                """Builds the program and asks it."""
                asked.append(tree.name)
                (tree / 'build/bodies/program').mkdir(parents=True, exist_ok=True)
                (tree / 'build/bodies/program/bodies').touch()
                to.write_text('{"bodies": []}')
                return '1', '2', '3'

            with patch.object(bodies, 'run', run), patch.object(bodies, 'state_of', lambda tree: ['1', '2', '3']), patch.object(bodies, 'are_drawn', Path.exists):
                for tree in (here, here, other, other):
                    self.assertEqual({'bodies': []}, bodies.listed(tree, Path(folder) / 'bodies.json'))
            self.assertEqual(['here', 'other'], asked, 'the other one has the same bodies, but no program yet that knows their functions')

    @unittest.skipUnless(importlib.util.find_spec('PIL'), 'needs Pillow')
    def test_an_older_library_has_fewer_pictures_to_compare(self):
        from PIL import Image
        with tempfile.TemporaryDirectory() as folder, patch.object(bodies, 'OUT', Path(folder)):
            (Path(folder) / 'pictures').mkdir()

            def body(name, sights, red=(), **more):
                """Its strips are grey but for these pictures of the near one."""
                for end, many in (('', sights), ('-low', 2)):
                    strip = Image.new('RGB', (many * 8, 8), (90, 90, 90))
                    for at in red if not end else ():
                        strip.paste((200, 0, 0), (at * 8, 0, at * 8 + 8, 8))
                    strip.save(Path(folder) / f'pictures/{name}{end}.png')
                return {'look': name, 'faces': 4, **({'sights': sights} if sights > 10 else {}), **more}

            now = body('now', bodies.SIGHTS, (bodies.FROM_SIDE,))
            self.assertFalse(bodies.differs(now, body('old', 10, (bodies.OF_GAME,))), 'the game had it in another order there')
            self.assertTrue(bodies.differs(now, body('red', 10, (3,))))
            self.assertTrue(bodies.differs(now, body('few', 10, faces=3)))
            self.assertTrue(bodies.differs(now, body('same', bodies.SIGHTS, (bodies.OF_GAME,))))

    def test_the_page_says_which_state_it_shows(self):
        told = {('config', 'beyond.common'): 'look', ('rev-parse', '--verify', '--quiet', 'look'): '1', ('merge-base', 'HEAD', 'look'): 'abcdef0123456',
                ('show', '-s', '--format=%ct', 'abcdef0123456'): '1700000000', ('diff', '--name-only', 'abcdef0123456', '--', 'engine/view', 'game'): 'engine/view/a.cpp\nengine/view/b.h'}
        with patch.object(bodies, 'git', lambda *words: told.get(words, '')), patch.object(bodies.time, 'time', lambda: 1700000600.5):
            self.assertEqual({'made': 1700000600, 'own': 2, 'branch': 'look', 'commit': 'abcdef012', 'at': 1700000000}, bodies.shown())
            told |= {('branch', '--show-current'): 'mine', ('config', 'branch.mine.follows'): 'next', ('rev-parse', '--verify', '--quiet', 'next'): '1',
                     ('merge-base', 'HEAD', 'next'): 'fedcba9876543', ('show', '-s', '--format=%ct', 'fedcba9876543'): '1700000300'}
            self.assertEqual({'made': 1700000600, 'own': 0, 'branch': 'next', 'commit': 'fedcba987', 'at': 1700000300}, bodies.shown())
            told.clear()  # somebody has unpacked the sources without git
            self.assertEqual({'made': 1700000600, 'own': 0}, bodies.shown())

    def test_an_enemy_stays_when_the_room_is_cleared_for_a_picture(self):
        self.assertTrue(body_rooms.is_alive({'states': [{'object': 'oEnemy_Beamos'}]}))
        self.assertFalse(body_rooms.is_alive({'states': [{'object': 'oPot'}, {}]}))

    def test_a_picture_shows_what_the_game_still_hides(self):
        for key, wanted in (('chest sItem_Treasure', 1), ('thing oFloorSwitch frame 0', 1), ('piece 1,0', 0)):
            with self.subTest(key=key):
                self.assertEqual(wanted, len(body_rooms.shown_at_once({'states': [{'key': key}]})))

    def test_a_picture_follows_what_has_run_on(self):
        boxes = [('oEnemy_Runner', 92, 52, 108, 68), ('oEnemy_Runner', 10, 10, 26, 26), ('oEnemy_Beamos', 60, 40, 76, 56), ('oTree', 60, 80, 76, 96)]
        for name, wanted in (('oEnemy_Runner', (100, 60)), ('oEnemy_Beamos', (60, 50)), ('oEnemy_Cannon', (60, 50)), ('oTree', (60, 50))):
            with self.subTest(name=name):
                self.assertEqual(wanted, body_rooms.place_of({'at': [1, 2, 3, 160, 250, ''], 'states': [{'object': name}, {}]}, (100, 200, 0, boxes)))


if __name__ == '__main__':
    unittest.main()
