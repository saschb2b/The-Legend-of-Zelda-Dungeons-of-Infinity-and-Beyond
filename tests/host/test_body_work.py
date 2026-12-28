"""The workbench for bodies (tools/body_meshes.py, body_work.py): what a round says, what is measured against what, who may compare, and when a body is done. The
measuring itself has small tests in the engine, catalogue_forms.cpp and catalogue_meshes.cpp."""
import contextlib
import importlib.util
import io
import json
import re
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

import beyond
import bodies
import body_faults
import body_meshes as meshes
import body_places
import body_work as work

LIMITS = [['hidden', 'of it is never seen', True], ['spare', 'of it could be merged', False], ['dense', 'triangles for each pixel', False], ['later', 'of it are only drawn later', True],
          ['leans', 'degrees from the upright', True]]
ENTRY = 'constexpr KnownMesh kKnownMeshes[] = {\n    {"castle/door", {"hidden 9", ""}},\n    {"castle/rail", {"", ""}},\n};\n'


def mesh(triangles=100, hidden=0, spare=0, seen=50, covered=100, most=2.5, later=0, leans=(0, 0)):
    lean = max(map(abs, leans))
    return {'counts': [hidden, spare, seen, later, lean], 'numbers': [hidden, spare, seen / covered, later, lean], 'most': [2, 3, most, 3, 5], 'leans': leans, 'triangles': triangles, 'seen': seen, 'parts': 3,
            'covered': covered, 'hanging': 0}


def state(name='', shape='new', near=None, far=None, before=()):
    """One state of a body as the program behind the page tells it"""
    return {'key': 'thing oDoor', 'state': name, 'shape': shape, 'low': f'{shape}-low', 'look': f'look-{shape}', 'faces': 6, 'fit': 0.9, 'least': [0, 0, 0], 'most': [16, 8, 20], 'scale': 9.2,
            'meshes': [near or mesh(), far or mesh(40, seen=20, most=0.5)], 'drafts': ['a', 'b'], **({'before': [*before]} if before else {})}


def before(lost=0, new=0, out=0.0, triangles=300, beside=0):
    """What it was, with so much of that lost now, and an outline that has moved so far for the camera of the game"""
    still = [1, 0, 0]
    return {'look': 'old', 'meshes': [mesh(triangles), mesh(triangles)], 'fit': 0.8, 'drafts': ['c', 'd'], 'marked': ['e', 'f'],
            'lost': [[lost, new, 1, beside], [0, 0, 0, 0]], 'moved': [[[0.9, out, 0.1], *[still] * 5], [still] * 6]}


class Bench(unittest.TestCase):
    """Everything that these tools write goes into a folder of its own"""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.top, self.states = Path(folder.name), [state()]
        out = self.top / 'build/mesh'
        for place, name, value in ((meshes, 'OUT', out), (work, 'OUT', out), (work, 'KEYS', out / 'blind/key'), (work, 'ANSWERS', out / 'blind/answers.json'), (work, 'ROOT', self.top),
                                   (work, 'LEDGER', self.top / 'learned.jsonl'), (work, 'READINGS', (self.top / 'engine/docs/readings', self.top / 'shared')),
                                   (body_faults, 'ROOT', self.top), (body_faults, 'MESHES', self.top / 'known.h'), (work, 'near', str)):
            self.set(place, name, value)
        (out / 'blind').mkdir(parents=True)
        body_faults.MESHES.write_text(ENTRY)
        # Nobody asks the program behind the page.
        self.set(meshes, 'ask', lambda words, since=None: ([('castle/door', self.states, 'c0ffee' * 6)], LIMITS))
        self.set(meshes, 'sheets_of', lambda *_: (out / 'castle-door.png', out / 'castle-door-edges.png'))

    def set(self, place, name, value):
        patched = patch.object(place, name, value)
        patched.start()
        self.addCleanup(patched.stop)

    def said(self, do, *words, **more):
        """What a command prints, and what it gives back"""
        with contextlib.redirect_stdout(io.StringIO()) as text:
            code = do(*words, **more)
        return text.getvalue(), code


class RoundTests(Bench):
    def test_a_name_may_be_short(self):
        names = ['castle/door', 'castle/door-frame', 'mines/door', 'mines/cart']
        self.assertEqual(['castle/door', 'mines/door'], meshes.fits('door', names))
        self.assertEqual('castle/door-frame', meshes.one_of('frame', names))
        for word in ('door', 'nothing'):
            with self.assertRaises(meshes.Problem):
                meshes.one_of(word, names)

    def test_what_is_wrong_is_said_in_words(self):
        good = state(before=[before(lost=15, out=1.0)])
        self.assertEqual([[], []], meshes.wrongs(good, LIMITS), 'what is at a limit is fine')
        near, far = meshes.wrongs(state(near=mesh(100, hidden=4, seen=260), far=mesh(90, spare=30), before=[before(lost=16, out=1.2)]), LIMITS)
        self.assertEqual(4, len(near))
        self.assertIn('16 in a hundred parts of the detail', near[0])
        self.assertTrue(near[0].endswith(meshes.PINK))
        self.assertIn('moved by 1.2 pixels', near[1])
        self.assertEqual(['4 of it is never seen (at most 2)', 'one sees 260 triangles, 250 are enough'], near[2:])
        self.assertEqual(['30 of it could be merged (at most 3)', 'it has 90% of the triangles of the near one (at most half)'], far)
        text = meshes.told_of(good, LIMITS)
        for part in ('near: 100 triangles (before 300) in 3 parts. One sees 50, and there may be 250', 'clean', '15% are lost near and 0% far', 'moved by 1.0 pixels', 'covers 90% of its drawing, before 80%'):
            self.assertIn(part, text)
        self.assertNotIn('before', meshes.told_of(state(), LIMITS))
        stands = state(before=[before(lost=3, beside=70)])
        self.assertEqual([[], []], meshes.wrongs(stands, LIMITS), 'from the side a body that stands is no copy of one that leans')
        self.assertIn('from behind it looks other than before', meshes.told_of(stands, LIMITS))
        self.assertNotIn('from behind it looks other', text)
        self.assertTrue(work.is_new(state(before=[before() | {'lost': [[0, 0, 0, 40], [0, 0, 0, 0]]}])), 'somebody has to look at it')
        self.assertFalse(work.is_new(state(before=[before() | {'lost': [[0, 0, 0, 0]] * 2}])))
        tree = meshes.told_of(state(near=mesh(0, seen=0), far=mesh(0, seen=0), before=[before(lost=20)]), LIMITS)
        self.assertRegex(tree, r'^  near: it is made of leaves alone\..*\n    WRONG: 20 in a hundred parts of the detail')
        self.assertNotIn('clean', tree, 'nothing has measured it')
        self.assertEqual([['23 of it are only drawn later (at most 3)'], []], meshes.wrongs(state(near=mesh(later=23), far=mesh(40, seen=20, most=0.5, later=3)), LIMITS))
        for leans, said in (((20, 0), 'it leans 20 degrees back (at most 5, or as far as its wall)'), ((0, 56), 'it leans 56 degrees back, but only as the game draws it (at most'),
                            ((-14, -14), 'it leans 14 degrees forward (at most')):
            self.assertIn(said, meshes.wrongs(state(near=mesh(leans=leans)), LIMITS)[0][0])
        limits = (Path(__file__).resolve().parents[2] / 'engine/catalogue/mesh.cpp').read_text()
        self.assertIn(meshes.LATER, re.search(r'\{"later", "([^"]*)"', limits)[1], 'by these words the tools know it')
        self.assertTrue(all(f'{{"{name}", ' in limits for name in (meshes.DENSE, meshes.LEANS)))
        # A form of its own is what everything is measured against, but nobody forgets what was there.
        two = state(before=[before(out=0.4), before(out=2.6)])
        self.assertEqual([[], []], meshes.wrongs(two, LIMITS))
        self.assertIn('from what it was before the work on it its outline is 2.6 pixels away', meshes.told_of(two, LIMITS))
        self.assertNotIn('before the work', text)

    def test_a_round_counts_if_something_has_changed(self):
        plan = meshes.plan_of('castle/door')
        plan.parent.mkdir()
        plan.write_text('## Rounds\n')
        for shape, count in (('one', 1), ('one', 1), ('two', 2)):
            self.states = [state(shape=shape, near=mesh(hidden=9 if shape == 'one' else 0)), state('open', shape=shape)]
            text, _ = self.said(meshes.one_round, ['door'])
            self.assertIn(f'castle/door, round {count}, compared with c0ffeec0f', text)
        self.assertIn(' first state | open', text, 'states that are alike are told together')
        rounds = plan.read_text().splitlines()[1:]
        self.assertEqual(2, len(rounds))
        self.assertIn('round 1: 100 triangles near, 40 far. 9 of it is never seen (at most 2)', rounds[0])
        self.assertTrue(rounds[1].endswith('round 2: 100 triangles near, 40 far. Clean'))
        self.assertEqual('c0ffee' * 6, meshes.rounds()['castle/door']['base'], 'later rounds are compared with the same commit')

    def test_a_form_that_is_kept_comes_before_what_was_there(self):
        (meshes.OUT / 'shapes').mkdir()
        names = ['new', 'new-low', 'as-drawn', 'as-drawn-low']
        for name in names:
            (meshes.OUT / f'shapes/{name}.js').write_text(name)
        self.states = [state() | {'drawn': names[2:]}]
        with self.assertRaisesRegex(work.Problem, 'what was wrong'):
            work.form('door', False, '')
        self.assertIn('against this form', self.said(work.form, 'door', False, 'it had no arch')[0])
        line = (meshes.form_of('castle/door') / 'list.txt').read_text().rstrip('\n').split('\t')
        self.assertEqual((['thing oDoor', ''], names), (line[:2], [Path(path).read_text() for path in line[2:]]))
        self.assertEqual(2, len(meshes.scripts(state(), self.top)), 'older libraries do not know what the game draws')

        asked = {}

        def run(tree, to, before, *words):
            asked['before'], asked['words'] = before.read_text().splitlines(), words
            to.write_text(json.dumps({'limits': LIMITS, 'bodies': [state() | {'name': 'castle/door'}, state('gone') | {'name': 'castle/door', 'faces': 0}]}))
        patch.stopall()
        with patch.object(meshes, 'OUT', self.top / 'build/mesh'), patch.object(meshes, 'base', lambda: 'abc'), patch.object(bodies, 'run', run), \
                patch.object(meshes, 'shapes_of', lambda commit: [('thing oDoor', '', 'old.js', 'old-low.js')]):
            found, limits = meshes.ask(['door'])
            self.assertEqual((LIMITS, 'castle/door', 1, 'abc'), (limits, found[0][0], len(found[0][1]), found[0][2]), 'a state without a body is left out')
            self.assertEqual((('door',), [str(meshes.form_of('castle/door') / 'new.js'), 'old.js']), (asked['words'], [one.split('\t')[2] for one in asked['before']]))
            meshes.keep_form('castle/door', [])
            meshes.ask(['door'])
            self.assertEqual(['old.js'], [one.split('\t')[2] for one in asked['before']], 'what was there counts again')

    @unittest.skipUnless(importlib.util.find_spec('PIL'), 'needs Pillow')
    def test_the_sheets(self):
        from PIL import Image
        patch.stopall()
        with patch.object(meshes, 'OUT', self.top):
            (self.top / 'pictures').mkdir()
            (self.top / 'drawings').mkdir()
            for name, size in {'look-new': (288 * bodies.SIGHTS, 288), 'look-new-low': (576, 288), 'old': (288 * bodies.SIGHTS, 288), 'old-low': (576, 288), 'e': (1728, 288), **{name: (1680, 420) for name in 'abc'}}.items():
                Image.new('RGB', size, (0, 200, 0) if name.startswith('look') else (200, 0, 0)).save(self.top / f'pictures/{name}.png')
            Image.new('RGBA', (16, 20), (0, 0, 200, 255)).save(self.top / 'drawings/door.png')
            light, edges = meshes.sheets_of('castle/door', state(before=[before(lost=20)]) | {'picture': 'door'}, 1, 'c0ffee' * 6)
            with Image.open(light) as sheet:
                self.assertEqual((2016, 3 * 312), sheet.size, 'what it was, what it is, and what is lost near')
                self.assertEqual([(200, 0, 0), (0, 200, 0), (0, 0, 200)], [sheet.getpixel(place) for place in ((140, 200), (140, 500), (1870, 500))])
            with Image.open(edges) as sheet:
                self.assertEqual((1680, 24 + 3 * 444), sheet.size)
            with Image.open(meshes.sheets_of('castle/door', state(), 2, 'c0ffee' * 6)[0]) as sheet:
                self.assertEqual((2016, 312), sheet.size, 'without anything to compare with there is only what it is')
            self.assertEqual(1, len(meshes.sheets_of('castle/door', state(near=mesh(0, seen=0)), 3, 'c0ffee' * 6)), 'leaves alone have no edges to look at')


class WorkTests(Bench):
    def test_sides_of_a_round_part(self):
        near, far = meshes.SCREENS[1][1], meshes.SCREENS[0][1]
        self.assertEqual((4, 4, 20, 14), (work.sides(0.1, near), work.sides(0.3, far), work.sides(5.5, near), work.sides(5.5, far)), 'the last one is a pot')

    def test_a_plan_has_the_reading_and_blanks(self):
        with patch.multiple(work, seen_on=lambda *_: 'floor 1', drawn_as=lambda *_: ['Look there first.']), patch.multiple(meshes, below=lambda rows, path: path, drawing=lambda *_: None):
            text, _ = self.said(work.plan, 'door')
            self.assertRegex(text, r'pixels wide [^\n]*\.\nLook there first\.\n\n\| ')
            page = meshes.plan_of('castle/door')
            self.assertIn('Nobody has read it yet', text)
            self.assertIn('| triangles that one sees from the camera of the game, at most | 250 | 50 |', page.read_text())
            page.unlink()
            for folder, words in zip(reversed(work.READINGS), ('an old oak door', 'a new oak door')):
                folder.mkdir(parents=True)
                (folder / 'castle-door.md').write_text(f'# castle/door\n**Is:** {words}\n')
                self.assertIn(f'**Is:** {words}', work.reading_of('castle/door'), 'what is in the repository counts first')
            text = self.said(work.plan, 'door')[0]
            self.assertIn('**Is:** a new oak door', text)
            self.assertIn('## What is weak today\n\nNobody has said it.\n', text)
            page.unlink()
            repository, own = work.READINGS
            (own / 'castle-door.md').write_text('# castle/door\n**Is:** an old oak door\n**Today:** stays: its\nhinges. Wrong: white fields.\n**Sure:** yes.\n')
            (own / 'LIGHT.md').write_text('| Body | Painted today |\n|---|---|\n| castle/door | nobody asks for this list |\n')
            (repository / 'LIGHT.md').write_text('# Light\n\n| Body | Painted today | Should be |\n|---|---|---|\n| castle/door, open | white fields | one oak |\n| castle/doorstep | dust | stone |\n')
            text = self.said(work.plan, 'door')[0].partition('## What is weak today')[2]
            self.assertTrue(text.startswith('\n\n- Painted today: white fields. Should be: one oak\n- On '), text[:200])
            self.assertIn(', and perhaps not any more: stays: its hinges. Wrong: white fields.\n\n## Plan', text)
            self.assertNotIn('Today', work.reading_of('castle/door'))
            page.write_text('mine')
            self.assertIn('There is a plan already', self.said(work.plan, 'door')[0])
            self.assertEqual('mine', page.read_text())

    def test_a_page_and_a_row_can_belong_to_several_bodies(self):
        self.assertEqual(['ruins/owl', 'ruins/idol', 'castle/door'], work.names_in('ruins/owl, idol, castle/door'))
        self.assertEqual(['castle/door'], work.names_in('castle/door (when it is shut, too)'))
        self.assertTrue(work.is_among('castle/rail', ['everywhere/door', 'everywhere/rail']), 'one page for the rails of all areas')
        self.assertFalse(work.is_among('castle/rail', ['everywhere/door', 'ruins/rail']))
        work.READINGS[0].mkdir(parents=True)
        (work.READINGS[0] / 'castle-door.md').write_text('# castle/door, castle/gate\n**Is:** oak\n')
        self.assertEqual('**Is:** oak', work.reading_of('castle/gate'))
        (work.READINGS[0] / work.ROWS).write_text('# Which rows lie, which rows stand\n\n| Body | Top: rows | Front: rows |\n|---|---|---|\n| castle/gate, rail | 0 to 3 | 4 to 20 |\n')
        self.assertEqual('**Is:** oak\n\n**Its rows.** Top: rows: 0 to 3. Front: rows: 4 to 20', work.reading_of('castle/gate'))
        self.assertTrue(work.reading_of('castle/rail').startswith('Nobody has read it yet') and work.reading_of('castle/rail').endswith('Front: rows: 4 to 20'))

    def compare(self, new, *letters, by='sculptor'):
        self.asked = getattr(self, 'asked', set())
        with patch.object(meshes, 'in_light', lambda look, _: look), patch.object(meshes, 'label', lambda picture, text: (text[0], picture)), patch.object(work.secrets, 'randbelow', lambda _: 'AB'.index(new)):
            rows = []
            with patch.object(meshes, 'below', lambda all_, path: rows.extend(all_) or path):
                self.asked.add(self.said(work.blind, ['door'])[0])
        self.assertEqual(1, len(self.asked), 'nothing that it says tells which one is new')
        self.assertNotIn('castle', work.KEYS.read_text())
        self.assertEqual({new: 'look-new', 'AB'.replace(new, ''): 'old'}, dict(rows))
        return self.said(work.answer, ['door', *letters, 'the hinges', 'are gone'], by)

    def test_every_drawing_of_a_body_is_shown(self):
        signs = [state(shape=f'sign{number}', before=[before()]) | {'key': f'thing oSign frame {number}', 'picture': f'sign{number}'} for number in range(10)]
        doors = [state(name, shape=name, before=[before(lost=9)]) | {'picture': 'door'} for name in ('shut', 'open', 'blown open', 'burnt', 'gone')]
        for states, shown, left in ((signs, signs, 0), (doors, doors[:4], 1), (doors[:3] + signs[:2], [doors[0], *signs[:2], doors[1]], 1), ([*signs, *signs], signs, 0), ([], [], 0),
                                    ([one | {'shape': f'{one["shape"]}{again}', 'picture': f'{one["picture"]}{again}'} for one in signs for again in 'ab'], None, 8)):
            found, none = meshes.looks_of(states)
            self.assertEqual(left, none)
            self.assertEqual([one['shape'] for one in shown] if shown is not None else 12, [one['shape'] for one in found] if shown is not None else len(found))
        self.assertEqual(['thing oSign frame 3', 'open', ''], [meshes.called(one, all_) for one, all_ in ((signs[3], signs), (doors[1], doors), (state(), [state()]))])
        # Nobody has to guess which sign it is, and a sheet of a former time does not stay.
        self.states = [one | {'before': [before(lost=9)]} for one in signs]
        old, sheets = work.OUT / 'blind/castle-door-4.png', {}
        old.touch()
        with patch.object(meshes, 'in_light', lambda look, _: look), patch.object(meshes, 'label', lambda picture, text: text), patch.object(meshes, 'below', lambda rows, path: sheets.setdefault(path, rows) and path):
            text = self.said(work.blind, ['door'])[0]
        self.assertEqual(['castle-door.png', 'castle-door-2.png', 'castle-door-3.png'], [path.name for path in sheets])
        self.assertEqual([8, 8, 4], [len(rows) for rows in sheets.values()])
        self.assertTrue(all(str(path) in text for path in sheets) and not old.exists())
        self.assertIn('B thing oSign frame 9', sheets[work.OUT / 'blind/castle-door-3.png'])

    def test_only_somebody_else_compares(self):
        self.assertIn('nothing to compare', self.said(work.blind, ['door'])[0])
        self.states = [state(before=[before(lost=20)])]
        with patch.object(work, 'git', lambda *_: 'look-doors'):
            for by in ('', 'look-doors', self.top.name):
                with self.assertRaises(work.Problem):
                    self.compare('A', 'A', 'A', by=by)
            self.assertIn('so sculptor finds the new one better.', self.compare('A', 'A', 'A')[0])
            self.assertIn('so sculptor finds the old one better.', self.compare('B', 'A', 'A')[0])
            self.assertIn('so sculptor finds both as good from above, the new one better from behind Link.', self.compare('B', 'same', 'B')[0])
            for letters in (('A',), ('C', 'A'), ('A', 'C')):  # somebody has not looked at both, or says another word
                with self.assertRaisesRegex(work.Problem, 'NAME A|B|same A|B|same "what disturbs'):
                    self.compare('A', *letters)
        told = work.answers()['castle/door']
        self.assertEqual([('new', 'new'), ('old', 'old'), ('same', 'new')], [(one['better'], one['behind']) for one in told])
        self.assertEqual('the hinges are gone', told[-1]['why'])
        self.assertEqual('the old one better', work.in_words({'better': 'old'}), 'nobody was asked for the second view before there was one')

    def test_when_a_body_is_done(self):
        self.states = [state(near=mesh(hidden=5), before=[before(lost=30)])]
        text, code = self.said(work.done, ['door', 'hinges are studs'], '')
        self.assertEqual(1, code)
        for part in ('first state, near: 30 in a hundred', 'first state, near: 5 of it is never seen', 'there is no plan', 'nobody else has compared it'):
            self.assertIn(part, text)
        self.assertIn('whatever the reason', self.said(work.done, ['door', 'hinges are studs'], 'it is lighter')[0])
        self.assertFalse(work.LEDGER.exists())
        plan = meshes.plan_of('castle/door')
        plan.parent.mkdir()
        plan.write_text(f'# castle/door\n\n## Plan. Every {work.BLANK} has to go\n\n- What stays: {work.BLANK}\n\n## Rounds\n')
        self.assertIn('the plan still has blanks', self.said(work.done, ['door', 'x'], '')[0])
        plan.write_text(f'# castle/door\n\n## Plan. Every {work.BLANK} has to go\n\n- What stays: six studs\n\n## Rounds\n')
        with patch.object(work, 'git', lambda *_: 'look-doors'):
            for letters, found in (('AA', 'the old one better'), (('B', 'A'), 'the new one better from above, the old one better from behind Link'), (('A', 'B'), 'the old one better from above')):
                self.compare('B', *letters)
                self.assertIn(f'sculptor finds {found}', self.said(work.done, ['door', 'x'], 'it is lighter')[0], 'it may lose nowhere')
            self.compare('B', 'same', 'same')
            self.assertNotIn('as good', self.said(work.done, ['door', 'x'], '')[0], 'a new shell is not to be told from the old one')
            with patch.object(meshes, 'form_of', lambda _: self.top):
                self.assertIn('sculptor finds both as good. A new form has to win', self.said(work.done, ['door', 'x'], 'it is lighter')[0])
            for letters in (('same', 'B'), ('B', 'same'), 'BB'):
                self.compare('B', *letters)
                with patch.object(meshes, 'form_of', lambda _: self.top):
                    text = self.said(work.done, ['door', 'x'], '')[0]
                self.assertNotIn('30 in a hundred', text, 'somebody else likes it more, though something is lost')
                self.assertEqual(3, len(text.splitlines()))
        work.READINGS[0].mkdir(parents=True)
        (work.READINGS[0] / 'OTHER.md').write_text('| Body | Drawn | Today |\n|---|---|---|\n| castle/door | oak | iron |\n')
        self.assertRegex(self.said(work.done, ['door', 'x'], '')[0], r'OTHER\.md still says what was wrong with it')
        (work.READINGS[0] / 'OTHER.md').unlink()
        good, self.states = self.states, [state(near=mesh(hidden=5), far=mesh(40, seen=20, most=0.5, later=4), before=[before(lost=30)])]
        text, code = self.said(work.done, ['door', 'x'], 'it was always like that')
        self.assertEqual(1, code)
        self.assertIn('first state, far: 4 of it are only drawn later (at most 3)', text)
        self.assertIn('No reason excuses that.', text)
        self.assertNotIn('Nothing replaces', text)
        self.states = good
        self.assertEqual(0, self.said(work.done, ['door', 'hinges are studs'], 'they lie behind the frame')[1])
        entry = json.loads(work.LEDGER.read_text())
        self.assertEqual(('castle/door', [300, 300], [100, 40], 'new', ['first state, near: 5 of it is never seen (at most 2)'], 'they lie behind the frame'), tuple(entry[key] for key in ('name', 'was', 'now', 'better', 'left', 'because')))
        self.assertIn('{"castle/door", {"hidden 5", ""}}', body_faults.MESHES.read_text(), 'what is above a limit has somebody who said why')
        self.states = [state(before=[before()])]
        self.assertEqual(0, self.said(work.done, ['door', 'and iron ones too'], '')[1], 'it looks as before, so nobody has to compare it')
        self.assertIn('{"castle/door", {"", ""}}', body_faults.MESHES.read_text())
        self.assertIn('2 bodies are done.', self.said(work.learned, [])[0])
        text = self.said(work.learned, ['iron'])[0]
        self.assertTrue('1 bodies' in text and 'and iron ones too' in text and 'studs' not in text)

    @unittest.skipUnless(importlib.util.find_spec('PIL'), 'needs Pillow')
    def test_what_does_not_stand_upright(self):
        from PIL import Image
        states = {'castle/throne': [state(near=mesh(leans=(0, 56))), state('gone') | {'faces': 0}], 'castle/sign': [state(), state('old', near=mesh(leans=(-20, 0)))], 'castle/stair': [state(near=mesh(leans=(38, 38)))],
                  'castle/door': [state()], 'mines/cart': [state(far=mesh(leans=(9, 9)))], 'mines/stair': [state(near=mesh(leans=(39, 39)))]}
        told = {'limits': LIMITS, 'bodies': [one | {'name': name} for name, all_ in states.items() for one in all_]}
        (self.top / 'pictures').mkdir()
        Image.new('RGB', (144 * bodies.SIGHTS, 144)).save(self.top / 'pictures/look-new.png')

        def listed(*words, because=''):
            counts = {'castle/throne': {'1': [2, 4]}, 'castle/stair': {'1': [1, 1]}, 'mines/stair': {'10': [2, 2]}}
            with patch.object(bodies, 'listed', lambda: told), patch.object(bodies, 'OUT', self.top), patch.object(body_places, 'places', lambda _: (counts, {})):
                return self.said(work.leaning, words, because)[0].splitlines()
        lines = listed()
        self.assertEqual('5 bodies do not stand upright, and 0 more slope by nature.', lines[0])
        self.assertEqual(['castle/throne: leans 56 degrees back, but only as the game draws it. Met 3 times in a game', 'castle/stair, also in mines: leans 39 degrees back. Met 3 times in a game',
                          'castle/sign, old: leans 20 degrees forward. Met 0 times in a game', 'mines/cart: leans 9 degrees back. Met 0 times in a game'], lines[1:5])
        self.assertTrue(lines[-1].endswith('found.png'))
        self.assertIn('castle/sign (', listed('sign', because='it hangs from its beam')[0])
        self.assertTrue(listed('stair', because='one walks up there.')[0].startswith('everywhere/stair ('))
        for word in ('door', 's'):  # one that does not lean, and too many
            with self.assertRaisesRegex(work.Problem, 'These lean: '):
                listed(word, because='nobody knows of what')
        lines = listed()
        self.assertEqual('2 bodies do not stand upright, and 3 more slope by nature.', lines[0])
        self.assertTrue(lines[3].endswith('3 times in a game. By nature: one walks up there') and lines[4].endswith('By nature: it hangs from its beam'), 'they come last')
        self.assertEqual({'mines/stair': 'one walks up there'}, work.slopes(['mines/stair', 'mines/cart']))
        text = self.said(work.learned, [])[0]
        self.assertTrue(text.startswith('0 bodies are done.') and 'slopes by nature: one walks up there' in text)

    def test_which_ones_first(self):
        rare, often = (state(near=mesh(500, hidden=100, seen=50)) | {'name': name} for name in ('castle/rare', 'castle/often'))
        fine = state() | {'name': 'castle/fine'}
        self.assertEqual((100, 0, 8 + 150), (work.waste(rare, LIMITS), work.waste(fine, LIMITS), work.waste(state(near=mesh(100, 5, 3, 400)), LIMITS)))
        counts = {'castle/rare': {'1': [1, 1]}, 'castle/often': {'1': [9, 9], '2': [3, 1]}, 'castle/fine': {'3': [80, 80]}}
        def ordered(*all_):
            with patch.object(bodies, 'listed', lambda: {'limits': LIMITS, 'bodies': all_}), patch.object(body_places, 'places', lambda _: (counts, {})):
                return self.said(work.order, 2)[0].splitlines()
        lines = ordered(rare, often, fine)
        self.assertTrue(lines[0].startswith('1 of 3 bodies keep every limit in the near level and 3 in the far one. Each once they have 1100 triangles and 120'))
        self.assertIn('0 bodies are only seen because they are drawn later', lines[1])
        self.assertEqual(['castle/often', 'castle/rare'], [line.split()[0] for line in lines[3:]])
        self.assertIn('met    11 times in a game, floors 1–2', lines[3])
        # What is wrong comes before what is heavy, and what one meets often before what is worse. The worst state of a body counts.
        shown = fine | {'meshes': [mesh(later=4), mesh(40, seen=20, most=0.5)]}
        lines = ordered(rare, rare | {'meshes': [mesh(later=60), mesh(later=70)]}, often, fine, shown)
        self.assertEqual(['castle/fine', 'castle/rare'], [line.split()[0] for line in lines[2:4]])
        self.assertTrue(lines[3].endswith(' 60% near,  70% far'))

    def test_every_option_has_somebody_who_does_it(self):
        def given(*words):
            return beyond.parser()[0].parse_args(['bodies', *words])
        self.assertIsNone(work.main(given('door', '--rooms')))
        with self.assertRaises(work.Problem):
            work.main(given('--plan'))
        for option, name in (('plan', 'plan'), ('form', 'form'), ('blind', 'blind'), ('answer', 'answer'), ('done', 'done'), ('learned', 'learned'), ('order', 'order'), ('leaning', 'leaning'), ('score', 'score')):
            with self.subTest(option=option), patch.object(work, name, lambda *_: 7):
                self.assertEqual(7, work.main(given(f'--{option}', *(() if option == 'order' else ('door',)))))
        with patch.object(meshes, 'one_round', lambda words, since: (words, since)):
            self.assertEqual((['door'], 'main'), work.main(given('door', '--mesh', '--base', 'main')))


class ReadingTests(unittest.TestCase):
    """engine/docs/readings: what the game's drawings mean"""

    def setUp(self):
        known = body_faults.read_meshes(body_faults.MESHES.read_text())
        self.known = {*known, *(f'everywhere/{name.partition("/")[2]}' for name in known)}

    def test_each_belongs_to_a_body_or_a_floor(self):
        for path in sorted(work.READINGS[0].glob('*.md')):
            with self.subTest(reading=path.name):
                text = path.read_text()
                name, floor = text.splitlines()[0].removeprefix('# '), re.fullmatch(r'floor-(\d+)\.md', path.name)
                self.assertNotRegex(text, r'/home/\w|[\w.]+@[\w-]+\.[a-z]{2,}|!\[|\.build\b|own-reference')
                self.assertIsNone(work.TODAY.search(text), 'what is wrong with a body of today ages: LIGHT.md and OTHER.md')
                if path.name in (*work.LISTS, work.ROWS):
                    continue
                if floor:
                    self.assertRegex(name, rf'^floor/{floor[1]} \([\w, ]+\)$')
                else:
                    names = work.names_in(name)
                    self.assertLessEqual({*names}, self.known)
                    self.assertEqual(meshes.file_of(names[0]) + '.md', path.name)
                    self.assertIn('**Form:**', text, 'BODIES.md: a reading has the parts **Is:**, **Form:** and **Sure:**')
                self.assertIn('**Is:**', text)
                self.assertIn('**Sure:**', text)

    def test_the_lists_name_bodies(self):
        for path in (path for name in (*work.LISTS, work.ROWS) if (path := work.READINGS[0] / name).exists()):
            named = re.findall(r'^\| ([a-z-]+/[\w-]+)', path.read_text(), re.M)
            self.assertGreater(len(named), 5)
            self.assertLessEqual({*named}, self.known)
            self.assertTrue(all([*work.rows_of(name, path)] for name in named))
