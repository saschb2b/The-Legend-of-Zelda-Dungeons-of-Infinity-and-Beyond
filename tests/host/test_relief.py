"""The raised room model of the HD-2D view, built by engine/game/relief.c."""
import ctypes as c
import shutil
import subprocess
import tempfile
import unittest
from collections import Counter
from pathlib import Path

GAME = Path(__file__).resolve().parents[2] / 'engine/game'
RIM, TILE, WALL_HEIGHT, LOW = 5, 8, 34, -22
WALL, ABOVE, COVER, UNDER, ROOF, INNER = 1, 2, 4, 8, 16, 32
PASS_LOWER_RIM, PASS_LOWER, PASS_RIM, PASS_UPPER, PASS_ROOF = range(5)


class Stairs(c.Structure):
    _fields_ = [('x', c.c_int), ('y', c.c_int), ('height', c.c_int), ('north', c.c_bool)]


class Part(c.Structure):
    _fields_ = [('pass_', c.c_int), ('first', c.c_int), ('count', c.c_int), ('top', c.c_double), ('bottom', c.c_double)]


class Corner(c.Structure):
    _fields_ = [('x', c.c_float), ('y', c.c_float), ('z', c.c_float),
                ('r', c.c_uint8), ('g', c.c_uint8), ('b', c.c_uint8), ('a', c.c_uint8), ('u', c.c_float), ('v', c.c_float)]


class Relief(c.Structure):
    _fields_ = [('w', c.c_int), ('h', c.c_int), ('x', c.c_double), ('y', c.c_double), ('indoors', c.c_bool), ('sky', c.c_bool),
                ('heights', c.POINTER(c.c_double)), ('depths', c.POINTER(c.c_double)),
                ('stairs', c.POINTER(Stairs)), ('stair_count', c.c_int),
                ('parts', c.POINTER(Part)), ('part_count', c.c_int),
                ('corners', c.POINTER(Corner)), ('corner_count', c.c_int)]


def room(rows, rim):
    """Cells of a room drawn as text, with the rim filled around it."""
    kinds = {'#': WALL | ROOF | COVER | INNER, '.': COVER | INNER, '_': INNER}
    w, h = len(rows[0]) + 2 * RIM, len(rows) + 2 * RIM
    cells = [rim] * (w * h)
    for y, row in enumerate(rows):
        for x, kind in enumerate(row):
            cells[(y + RIM) * w + x + RIM] = kinds[kind]
    return bytes(cells), w, h


@unittest.skipUnless(shutil.which('cc'), 'needs a C compiler')
class ReliefTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        library = Path(temp.name) / 'relief.so'
        subprocess.run(['cc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC', GAME / 'relief.c', '-o', library, '-lm'],
                       check=True)
        cls.lib = c.CDLL(str(library))
        cls.lib.relief_build.restype = c.POINTER(Relief)
        cls.lib.relief_build.argtypes = [c.c_char_p, c.c_int, c.c_int, c.c_double, c.c_double, c.POINTER(Stairs), c.c_int]
        cls.lib.relief_free.argtypes = [c.POINTER(Relief)]
        cls.lib.relief_height.restype = c.c_double
        cls.lib.relief_height.argtypes = [c.POINTER(Relief), c.c_double, c.c_double, c.c_bool]

    def build(self, rows, rim=WALL | ROOF | COVER, stairs=()):
        cells, w, h = room(rows, rim)
        list_ = (Stairs * max(1, len(stairs)))(*stairs)
        relief = self.lib.relief_build(cells, w, h, 0, 0, list_, len(stairs))
        self.assertTrue(relief)
        self.addCleanup(self.lib.relief_free, relief)
        return relief

    def height(self, relief, x, y, deep=False):
        """The floor's height at a point given in tiles of the room, without the rim."""
        return self.lib.relief_height(relief, (x + RIM) * TILE, (y + RIM) * TILE, deep)

    def quads(self, relief, kind):
        """Tile and end column of every strip in one pass."""
        m = relief.contents
        for part in m.parts[:m.part_count]:
            if part.pass_ == kind:
                for i in range(part.first, part.first + part.count, 6):
                    quad = m.corners[i:i + 6]
                    yield round(quad[0].x / TILE), round(quad[1].x / TILE), round(quad[0].y / TILE), quad

    def cavern(self):
        return self.build(['#' * 32] * 6 + ['######' + '.' * 20 + '######'] * 16 + ['#' * 32] * 6)

    def test_floor_is_flat_and_walls_rise_behind_it(self):
        relief = self.cavern()
        self.assertTrue(relief.contents.indoors)
        self.assertEqual(self.height(relief, 16, 14), 0)
        self.assertEqual(self.height(relief, 16, 6), 0)
        self.assertAlmostEqual(self.height(relief, 16, 3), WALL_HEIGHT)
        steps = [self.height(relief, 16, y) for y in (6, 5, 4, 3)]
        self.assertEqual(steps, sorted(steps))

    def test_walls_in_front_of_the_floor_stay_low(self):
        relief = self.cavern()
        front = max(self.height(relief, 16, y) for y in (22, 23, 24, 25))
        self.assertGreater(front, 0)
        self.assertLessEqual(front, WALL_HEIGHT * 0.35 + 0.001)

    def test_a_step_in_a_side_wall_leaves_it_as_high_as_before(self):
        # The beam beside a door of the lower floor.
        plain, beam = '######' + '.' * 20 + '######', '######' + '.' * 19 + '#######'
        stepped = self.build(['#' * 32] * 6 + [plain] * 5 + [beam] * 2 + [plain] * 9 + ['#' * 32] * 6)
        straight = self.cavern()
        for y in range(6, 22):
            self.assertEqual(self.height(stepped, 30, y), self.height(straight, 30, y))

    def test_every_tile_of_the_room_is_drawn_once(self):
        relief = self.cavern()
        m = relief.contents
        drawn = Counter((x, y) for left, right, y, _ in self.quads(relief, PASS_UPPER) for x in range(left, right))
        inner = {(x, y) for x in range(RIM, m.w - RIM) for y in range(RIM, m.h - RIM)}
        self.assertEqual(set(drawn), inner)
        self.assertEqual(set(drawn.values()), {1})
        rim = {(x, y) for left, right, y, _ in self.quads(relief, PASS_RIM) for x in range(left, right)}
        self.assertFalse(rim & inner)

    def test_ceiling_goes_on_past_both_sides(self):
        def roof(relief):
            return {(x, y) for left, right, y, _ in self.quads(relief, PASS_ROOF) for x in range(left, right)}
        relief = self.cavern()
        m = relief.contents
        beside = {(x, y) for x in (RIM - 2, RIM - 1, m.w - RIM, m.w - RIM + 1) for y in range(RIM, m.h - RIM)}
        outside = {(x, y) for x, y in roof(relief) if not (RIM <= x < m.w - RIM and RIM <= y < m.h - RIM)}
        self.assertEqual(outside, beside)
        # Without a ceiling at the edge nothing covers what lies beyond.
        relief = self.build(['#' * 32] * 6 + ['######' + '.' * 26] * 4 + ['#' * 32] * 6, rim=COVER)
        self.assertFalse({(x, y) for x, y in roof(relief) if x >= relief.contents.w - RIM})

    def test_lower_floor_goes_on_past_the_room(self):
        # Water reaches the west edge of the room, the upper floor its east edge.
        relief = self.build(['_' * 16 + '.' * 16] * 28, rim=0)
        m = relief.contents
        rim = {(x, y): quad for left, right, y, quad in self.quads(relief, PASS_LOWER_RIM) for x in range(left, right)}
        self.assertIn((RIM - 1, RIM + 10), rim)
        self.assertEqual({corner.z for corner in rim[RIM - 1, RIM + 10]}, {LOW})
        self.assertFalse([1 for x, y in rim if RIM <= x < m.w - RIM and RIM <= y < m.h - RIM])
        relief = self.build(['.' * 32] * 28, rim=COVER)
        self.assertFalse(list(self.quads(relief, PASS_LOWER_RIM)))

    def test_strips_meet_without_gaps(self):
        relief = self.cavern()
        heights = {}
        for _, _, _, quad in self.quads(relief, PASS_UPPER):
            for corner in quad:
                self.assertEqual(heights.setdefault((corner.x, corner.y), corner.z), corner.z)

    def test_stairs_join_the_two_floors(self):
        # A lower floor with a terrace to the north. The stairs lead up to it.
        rows = ['#' * 32] * 6 + ['######' + '.' * 20 + '######'] * 6 + ['######' + '_' * 20 + '######'] * 10 + ['#' * 32] * 6
        stairs = Stairs(14 * TILE, 12 * TILE, 4 * TILE, True)
        relief = self.build(rows, stairs=[stairs])
        self.assertEqual(self.height(relief, 10, 9), 0)
        self.assertEqual(self.height(relief, 10, 18, deep=True), LOW)
        # Anything on the stairs follows them, also something that still counts as on the upper floor.
        for deep in (False, True):
            climb = [self.height(relief, 16, y, deep) for y in (15.9, 15, 14, 13, 12)]
            self.assertEqual(climb, sorted(climb))
            self.assertAlmostEqual(climb[-1], 0)
            self.assertLess(climb[0], LOW * 0.9)
        self.assertTrue(list(self.quads(relief, PASS_LOWER)))

    def test_sides_of_a_platform_are_darker_than_the_floor_around_it(self):
        relief = self.build(['_' * 32] * 10 + ['_' * 10 + '.' * 12 + '_' * 10] * 8 + ['_' * 32] * 10, rim=0)
        lights = {(left - RIM, y - RIM): [corner.r for corner in quad] for left, _, y, quad in self.quads(relief, PASS_LOWER)}
        front = lights[16, 18]
        self.assertLess(max(front), 255 * 0.7)
        self.assertEqual(lights[0, 22], [255] * 6)
        # The floor in front of it starts with its own light, so an edge shows where the wall ends.
        self.assertGreater(min(lights[16, 19]), max(front))

    def test_open_sky_is_seen_above_a_room_without_a_back_wall(self):
        outside = self.build(['.' * 32] * 28, rim=0)
        self.assertTrue(outside.contents.sky)
        self.assertFalse(outside.contents.indoors)
        self.assertFalse(self.cavern().contents.sky)

    def test_points_outside_the_model_have_a_height(self):
        relief = self.cavern()
        for x, y in ((-500, 0), (0, -500), (500, 500)):
            self.assertEqual(self.height(relief, x, y), 0)
            self.assertEqual(self.height(relief, x, y, deep=True), LOW)


if __name__ == '__main__':
    unittest.main()
