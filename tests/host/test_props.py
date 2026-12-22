"""Houses, trees and furniture of the HD-2D view, built by engine/game/props.c."""
import ctypes as c
import shutil
import subprocess
import tempfile
import unittest
from collections import Counter
from pathlib import Path

from tests.host.test_relief import GAME, LOW, TILE, Corner

NONE, STAND, FRONT, TOP, ROOF = range(5)
FLOOR, WALL, ABOVE = 1, 2, 4
PLANE_LOWER, PLANE_UPPER, PLANE_ABOVE = range(3)
GROUP_LOWER, GROUP_OVER, GROUP_UPPER = range(3)
RISE = 1.65  # height of a front for every pixel of its picture


class Prop(c.Structure):
    _fields_ = [('shape', c.c_uint8), ('rows', c.c_uint8), ('gap', c.c_uint8)]


class PropCell(c.Structure):
    _fields_ = [('shape', c.c_uint8), ('rows', c.c_uint8), ('gap', c.c_uint8), ('first', c.c_uint8), ('cover', c.c_uint8)]


class Props(c.Structure):
    _fields_ = [('w', c.c_int), ('h', c.c_int), ('x', c.c_double), ('y', c.c_double), ('cells', c.POINTER(PropCell)),
                ('corners', c.POINTER(Corner)), ('corner_count', c.c_int), ('rows', c.c_int), ('starts', c.POINTER(c.c_int) * 4)]


class Spot(c.Structure):
    _fields_ = [('y', c.c_double), ('z', c.c_double), ('foot', c.c_double), ('order', c.c_double)]


def tile(column, row):
    return row * 156 + column


@unittest.skipUnless(shutil.which('cc'), 'needs a C compiler')
class PropsTests(unittest.TestCase):
    W, H = 24, 24
    LEFT, TOP = 512, 256  # of the room

    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        library = Path(temp.name) / 'props.so'
        subprocess.run(['cc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC', GAME / 'props.c', '-o', library, '-lm'],
                       check=True)
        cls.lib = c.CDLL(str(library))
        cls.lib.prop_of.restype = Prop
        cls.lib.prop_of.argtypes = [c.c_uint32, c.c_int]
        cls.lib.props_build.restype = c.POINTER(Props)
        cls.lib.props_build.argtypes = [c.POINTER(PropCell), c.c_int, c.c_int, c.c_double, c.c_double]
        cls.lib.props_free.argtypes = [c.POINTER(Props)]
        cls.lib.props_between.argtypes = [c.POINTER(Props), c.c_int, c.c_double, c.c_double, c.POINTER(c.c_int), c.POINTER(c.c_int)]
        cls.lib.props_spot.restype = c.c_bool
        cls.lib.props_spot.argtypes = [c.POINTER(Props), c.c_double, c.c_double, c.c_bool, c.POINTER(Spot)]

    def setUp(self):
        self.cells = (PropCell * (3 * self.W * self.H))()
        self.covered(lambda x, y: True)

    def covered(self, upper):
        """Where the upper floor is."""
        for plane in range(3):
            for y in range(self.H):
                for x in range(self.W):
                    self.cells[(plane * self.H + y) * self.W + x].cover = upper(x, y)

    def put(self, plane, x, y, w, h, shape, rows=None):
        """A block of tiles. What stands reaches down to the block's lower edge."""
        for ty in range(h):
            for tx in range(w):
                cell = self.cells[(plane * self.H + y + ty) * self.W + x + tx]
                cell.shape, cell.rows = shape, h - ty if rows is None else rows

    def house(self, x, y, w, h):
        """A roof of h rows above a wall of two."""
        self.put(PLANE_ABOVE, x, y, w, h, ROOF, 2)
        self.put(PLANE_LOWER, x, y + h, w, 2, FRONT)

    def build(self):
        props = self.lib.props_build(self.cells, self.W, self.H, self.LEFT, self.TOP)
        self.assertTrue(props)
        self.addCleanup(self.lib.props_free, props)
        return props

    def faces(self, props, group, start=-1e6, end=1e6):
        """The faces of a group between two rows of pixels in the room, as lists of six corners."""
        first, count = c.c_int(), c.c_int()
        self.lib.props_between(props, group, self.TOP + start, self.TOP + end, first, count)
        corners = props.contents.corners[first.value:first.value + count.value]
        return [corners[i:i + 6] for i in range(0, len(corners), 6)]

    def picture(self, faces):
        """The tiles whose pictures the faces show, without the walls around the corners of a top."""
        shown = Counter()
        for face in faces:
            left, right = min(p.u for p in face), max(p.u for p in face)
            if right > left:
                shown[round((left - self.LEFT) / TILE), int((min(p.v for p in face) + 1 - self.TOP) // TILE), face[0].g > 0] += 1
        return shown

    def spot(self, props, x, y, lower=False):
        spot = Spot()
        found = self.lib.props_spot(props, self.LEFT + x, self.TOP + y, lower, spot)
        return spot if found else None

    def test_table_knows_the_scenery(self):
        for column, row, use, shape, rows in ((3, 78, ABOVE, ROOF, 2),     # the blue roof
                                              (3, 82, WALL, FRONT, 2),     # its wall
                                              (3, 83, WALL, FRONT, 1),
                                              (94, 76, ABOVE, STAND, 10),  # a tree of the forest
                                              (94, 85, WALL, STAND, 1),
                                              (82, 80, WALL, TOP, 1),      # a counter
                                              (82, 80, FLOOR, NONE, 0),    # and a carpet of the same tile
                                              (136, 20, ABOVE, TOP, 2),    # a pillar
                                              (138, 20, FLOOR, FRONT, 2),
                                              (126, 29, WALL, NONE, 0),    # a hole
                                              (10, 40, WALL, NONE, 0)):    # a wall
            with self.subTest(column=column, row=row):
                prop = self.lib.prop_of(tile(column, row), use)
                self.assertEqual((prop.shape, prop.rows), (shape, rows))
        self.assertEqual(self.lib.prop_of(tile(3, 82) | 1 << 28, WALL).shape, FRONT)
        self.assertEqual(self.lib.prop_of(tile(3, 82) | 1 << 29, WALL).shape, NONE)
        self.assertEqual(self.lib.prop_of(0x7FFFF, WALL).shape, NONE)

    def test_every_tile_is_drawn_once(self):
        self.covered(lambda x, y: y < 12)
        self.house(8, 13, 7, 5)
        self.put(PLANE_LOWER, 18, 14, 4, 4, STAND)
        self.put(PLANE_UPPER, 6, 4, 8, 2, TOP, 1)
        self.put(PLANE_UPPER, 6, 6, 8, 1, FRONT)
        props = self.build()
        shown = self.picture(face for group in range(3) for face in self.faces(props, group))
        expected = {(x, y, plane == PLANE_ABOVE) for plane in range(3) for y in range(self.H) for x in range(self.W)
                    if self.cells[(plane * self.H + y) * self.W + x].shape}
        self.assertEqual(set(shown), expected)
        self.assertEqual({tile for tile, count in shown.items() if count > 1}, {(21, y, False) for y in range(14, 18)})

    def test_pictures_end_before_the_pixels_beside_them(self):
        self.put(PLANE_UPPER, 4, 4, 4, 5, STAND)
        self.put(PLANE_UPPER, 8, 6, 4, 4, STAND)  # another one right beside it
        self.put(PLANE_ABOVE, 14, 4, 6, 4, ROOF, 2)
        inside = {4: (4, 8, 4, 9), 8: (8, 12, 6, 10), 14: (14, 20, 4, 8)}
        for face in self.faces(self.build(), GROUP_UPPER):
            columns, rows = [(p.u - self.LEFT) / TILE for p in face], [(p.v - self.TOP) / TILE for p in face]
            if min(columns) == max(columns):
                continue
            x, y = round(min(columns)), round(min(rows))
            left, right, top, bottom = inside[max(key for key in inside if key <= x)]
            for value, whole, end in ((min(columns), x, x == left), (max(columns), x + 1, x + 1 == right),
                                      (min(rows), y, y == top), (max(rows), y + 1, y + 1 == bottom)):
                self.assertAlmostEqual(abs(value - whole) * TILE, 0.13 if end else 0, 3)

    def test_the_edges_of_the_room_mirror_what_stands_there(self):
        self.put(PLANE_UPPER, 0, 4, 4, 4, STAND)
        self.put(PLANE_UPPER, 12, self.H - 2, 4, 4 - 2, STAND, 4)
        faces = self.faces(self.build(), GROUP_UPPER)
        self.assertEqual(min(p.x for face in faces for p in face), self.LEFT - 3 * TILE)
        # A tree cut off by the lower edge goes on for one more row.
        self.assertEqual(min(p.b for face in faces for p in face if p.x >= self.LEFT + 12 * TILE), 4 * TILE - 2 * TILE)

    def test_a_wall_carries_its_roof(self):
        self.covered(lambda x, y: False)
        self.house(8, 4, 7, 6)
        faces = self.faces(self.build(), GROUP_LOWER)
        foot = self.TOP + 12 * TILE
        front = [p for face in faces for p in face if p.g == 0 and p.y == foot and face[0].x != face[1].x]
        self.assertEqual({round(p.z, 2) for p in front}, {LOW, round(LOW + 8 * RISE, 2), round(LOW + 16 * RISE, 2)})
        roof = [p for face in faces for p in face if p.g]
        self.assertAlmostEqual(min(p.z for p in roof), LOW + 16 * RISE, 3)
        self.assertGreater(max(p.z for p in roof), LOW + 16 * RISE + 8)
        # The roof lies above the ground that the house stands on.
        self.assertEqual((min(p.y for p in roof), max(p.y for p in roof)), (self.TOP + 6 * TILE, foot))

    def test_who_is_in_a_doorway_stands_between_wall_and_roof(self):
        self.covered(lambda x, y: False)
        self.house(8, 4, 7, 6)
        props = self.build()
        behind, inside, before = 6 * TILE - 1, 11 * TILE, 12 * TILE + 1
        self.assertFalse(self.faces(props, GROUP_LOWER, end=behind))
        drawn = self.picture(self.faces(props, GROUP_LOWER, end=inside))
        self.assertEqual({above for _, _, above in drawn}, {False})
        self.assertEqual({above for _, _, above in self.picture(self.faces(props, GROUP_LOWER, inside, before))}, {True})
        self.assertFalse(self.faces(props, GROUP_LOWER, start=before))

    def test_a_tree_rises_in_front_of_the_upper_floor(self):
        self.covered(lambda x, y: y < 10)
        self.put(PLANE_ABOVE, 8, 8, 8, 5, STAND, None)
        self.put(PLANE_LOWER, 8, 13, 8, 5, STAND)
        for y in range(8, 13):
            for x in range(8, 16):
                self.cells[(PLANE_ABOVE * self.H + y) * self.W + x].rows = 18 - y
        props = self.build()
        over = self.faces(props, GROUP_OVER)
        self.assertEqual({y for _, y, _ in self.picture(over)}, {8, 9})
        self.assertEqual({p.z for face in over for p in face}, {LOW})
        self.assertFalse(self.faces(props, GROUP_UPPER))
        self.assertEqual({y for _, y, _ in self.picture(self.faces(props, GROUP_LOWER))}, set(range(10, 18)))

    def test_goods_lie_on_the_counter(self):
        self.put(PLANE_UPPER, 4, 8, 8, 3, TOP, 1)
        self.put(PLANE_UPPER, 4, 11, 8, 1, FRONT)
        self.put(PLANE_UPPER, 16, 8, 4, 4, STAND)
        props = self.build()
        spot = self.spot(props, 6 * TILE, 9 * TILE + 3)
        self.assertAlmostEqual(spot.z, 8 * RISE)
        self.assertEqual((spot.y, spot.foot, spot.order), (self.TOP + 10 * TILE + 3, self.TOP + 9 * TILE + 3, self.TOP + 12 * TILE))
        # On a table they share its foot.
        spot = self.spot(props, 17 * TILE, 9 * TILE)
        self.assertEqual((spot.y, spot.z, spot.foot, spot.order), (self.TOP + 12 * TILE, 0, self.TOP + 12 * TILE, self.TOP + 12 * TILE))
        self.assertIsNone(self.spot(props, 14 * TILE, 9 * TILE))
        self.assertIsNone(self.spot(props, 6 * TILE, 9 * TILE, lower=True))
        self.assertIsNone(self.spot(props, -5, 9 * TILE))
        self.assertIsNone(self.spot(props, 6 * TILE, self.H * TILE + 5))

    def test_furniture_stands_where_its_picture_ends(self):
        self.assertEqual([self.lib.prop_of(tile(column, 79), WALL).gap for column in (64, 67, 73)], [0, 2, 2])
        self.put(PLANE_UPPER, 4, 6, 3, 4, STAND)
        for y in range(6, 10):
            for x in range(4, 7):
                self.cells[(PLANE_UPPER * self.H + y) * self.W + x].gap = 2
        props = self.build()
        corners = [p for face in self.faces(props, GROUP_UPPER) for p in face]
        self.assertEqual({p.y for p in corners}, {self.TOP + 10 * TILE - 2})
        self.assertEqual({p.b for p in corners}, {30, 22, 14, 6, 0})
        ground = {round(p.v - self.TOP, 1) for p in corners if p.b == 0}
        self.assertEqual(ground, {10 * TILE - 2.1})
        spot = self.spot(props, 5 * TILE, 8 * TILE)
        self.assertEqual((spot.y, spot.foot), (self.TOP + 10 * TILE - 2, self.TOP + 10 * TILE - 2))

    def test_rows_split_the_scenery_without_gaps(self):
        self.house(2, 1, 7, 6)
        self.put(PLANE_UPPER, 12, 3, 4, 10, STAND)
        self.put(PLANE_UPPER, 18, 12, 5, 6, TOP, 1)
        self.put(PLANE_UPPER, 18, 18, 5, 1, FRONT)
        props = self.build()
        for group in range(3):
            whole = len(self.faces(props, group))
            pieces = sum(len(self.faces(props, group, y, y + 5)) for y in range(-20, 400, 5))
            self.assertEqual(pieces, whole)
        self.assertEqual(sum(len(self.faces(props, group)) for group in range(3)) * 6, props.contents.corner_count)


if __name__ == '__main__':
    unittest.main()
