"""Paints what the castle behind the title is built of: its walls and towers, roofs, the gate, the bridge and the bank of its moat."""
import math

from painting import blend, chance, colour, colours, layers, mix, noise, smooth, tone_of
from place_masonry import BLACK, FIRE, IRON, MOSS, STONE, Courses, Wall, lit_edge, rounded

SLATE = colours('1a2430', '203848', '284860', '406888', '7191bc')
WOOD = colours('24120b', '3c241b', '6e452d', '8a5a39', '9d6942', 'be8653')

LEFT = 352   # where the picture of what stands begins
WATER = 22   # so far the walls go down below the upper floor (kLowerFloor in view/cells.h)
CURB = 24    # from one stone of the bank to the next
AGAIN = 40   # after so many pixels the slates of a roof begin anew (Masonry::cone)


def wall_of(sheet, name, x, y, width, high, salt, around=False):
    wall = Wall(sheet.part(name, x, y, width, high + WATER), salt)
    wall.lay(Courses(width, high + WATER, salt, around=around))
    return wall


def paint_castle(sheet):
    great = wall_of(sheet, 'Great', LEFT + 106, 0, 76, 112, 21)
    for y in (40, 84):
        great.moulding(y, 3.4)
    great.window(20, 21)
    great.slit(52, 24)
    great.slit(26, 56)
    great.window(46, 59)
    great.slit(44, 94)
    great.weather(112)

    gate = wall_of(sheet, 'GateTower', LEFT + 186, 0, 56, 48, 31)
    gate.moulding(0, 3.4)
    gate.moulding(31, 3.4)
    gate.window(24, 15)
    gate.weather(48)

    small = wall_of(sheet, 'Small', LEFT + 246, 0, 62, 70, 41)
    small.moulding(34, 3.4)
    small.window(26, 15)
    small.slit(14, 48)
    small.weather(70)

    wall = wall_of(sheet, 'Wall', LEFT + 8, 243, 192, 36, 11, around=True)
    wall.moulding(0, repeats=True)
    for x in (20, 68, 123, 164):
        wall.slit(x, 12)
    wall.weather(36, repeats=True)
    sheet.go_on('Wall', 1, 0)

    paint_ring(sheet.part('Ring', LEFT, 66, 96, 14))
    sheet.go_on('Ring', 1, 0)
    paint_merlons(sheet.part('Merlon', LEFT, 82, 48, 12))
    paint_flags(sheet.part('Top', LEFT + 200, 192, 32, 16))
    sheet.go_on('Top', 1, 1)
    paint_gate(sheet.part('Gate', LEFT + 186, 84, 36, 40 + WATER))
    paint_round(sheet.part('Round', LEFT + 106, 142, 56, 56))
    paint_slates(sheet.part('Slates', LEFT + 252, 212, AGAIN + 16, AGAIN + 16))
    paint_lead(sheet.part('Lead', LEFT + 54, 126, 8, 8))
    paint_curb(sheet.part('Curb', LEFT, 222, 8 * CURB, 16))
    paint_planks(sheet.part('Planks', LEFT, 102, 24, 48))
    sheet.go_on('Planks', 0, 1)
    paint_chain(sheet.part('Chain', LEFT + 46, 142, 3, 72))
    paint_beam(sheet.part('Beam', LEFT + 28, 102, 20, 8))
    paint_holder(sheet.part('Holder', LEFT + 44, 126, 9, 15))


# --- Battlements -----------------------------------------------------------------------------------------------------


def paint_ring(part):
    """A band of stone under the battlements, on small arches."""
    def look(x, y):
        aside = (x % 8) - 4  # from the middle of an arch
        tone = 4.9 + 0.6 * smooth(0, 0.5, y) - 1.1 * smooth(0.9, 2.0, y) + 0.7 * (layers(x / 4, y / 2.5, 301, 3, 24) - 0.5)
        joint = min(abs((x + 5) % 16 - 8), 9)
        if y > 2.2:
            tone = 3.7 - 0.5 * smooth(2.2, 6.0, y) + 0.9 * (layers(x / 4, y / 2.5, 301, 3, 24) - 0.5) - 1.2 * (1 - smooth(0.1, 0.35, joint))
            tone -= 1.3 * (1 - smooth(0.0, 0.6, y - 2.2))
        there = 1
        if y > 6.2:
            # The stones between the arches get narrower, and round at their ends.
            arch = 2.75 - math.hypot(aside, y - 10.2) if y < 10.2 else 2.75 - abs(aside)
            stone = -arch
            ends = 13.4 - y - 0.5 * max(abs(abs(aside) - 4) - 0.6, 0)
            tone -= 0.5 * smooth(6.2, 6.8, y)
            if stone > 0:
                tone += 0.7 * (1 - smooth(0.0, 0.5, stone)) * (1 if y < 10 or aside > 0 else -1) - 0.8 * smooth(11, 13.4, y)
                there = smooth(0, 0.4, ends)
            else:
                # Dark below, and open at the end
                tone, there = 0.15 + 0.5 * smooth(9, 12, y) * smooth(0.5, 3, abs(aside)), smooth(12.6, 11.4, y)
                if arch < 0.35:
                    tone += 1.2 * (1 - arch / 0.35)
        return tone_of(STONE, tone), there
    part.fill(look)


def paint_merlons(part):
    """Four of them side by side. Each has two or three stones under a cap that hangs over a little."""
    def look(x, y):
        number, x = int(x // 12), x % 12
        cap = 3.1 + 0.3 * (noise(x / 2, number, 311) - 0.5)
        grain = 0.9 * (layers(x / 4 + number * 9, y / 3, 312, 3) - 0.5) + 0.35 * (noise(x * 1.5 + number * 30, y * 1.5, 313) - 0.5)
        if y < cap:
            inside, across, down = rounded(x, y, 0, 0, 12, cap, 0.6)
            return tone_of(STONE, 4.4 + lit_edge(inside, across, down, 1.1) + 0.6 * grain), 1
        cut = 7.4 + (number % 2) * 0.8
        upper = y < cut
        middle = (4.4 if upper else 7.8) + 1.2 * (chance(number, upper, 314) - 0.5)
        if number == 2 and upper:
            middle = 99
        left, right = (0, middle) if x < middle else (middle, 12)
        inside, across, down = rounded(x + 0.3 * (noise(y / 1.5, number, 315) - 0.5), y, left, cap if upper else cut, right, cut if upper else 12.6, 0.8)
        tone = 3.1 + 0.5 * (chance(number * 2 + (x < middle), upper, 316) - 0.5) + lit_edge(inside, across, down) + grain - 1.5 * (1 - smooth(0, 1.5, y - cap))
        return tone_of(STONE, mix(0.9, tone, smooth(0.10, 0.5, inside))), 1
    part.fill(look)


def paint_flags(part):
    """Slabs that lie on top of walls, the same at both ends."""
    def look(x, y):
        row = int(y // 8)
        x += 0.5 * (noise(x / 2, y / 2, 321, 16, 8) - 0.5) + (8 if row else 0)
        y += 0.4 * (noise(x / 2, y / 2, 322, 0, 8) - 0.5)
        number = int(x // 16) % 2
        inside, across, down = rounded(x % 16, y % 8, 0, 0, 16, 8, 1.0 + 1.2 * chance(number, row, 323))
        tone = 4.0 + 0.5 * (chance(number, row, 324) - 0.5) + 0.7 * lit_edge(inside, across, down) + 0.8 * (layers(x / 4, y / 4, 325, 3, 8, 2) - 0.5)
        tone -= 0.6 * smooth(0.72, 0.86, noise(x, y, 326, 32, 16))
        return tone_of(STONE, mix(1.2, tone, smooth(0.10, 0.5, inside))), 1
    part.fill(look)


def paint_round(part):
    """The floor on top of a tower, in rings."""
    def look(x, y):
        across, down = x - 28, y - 28
        far, turn = math.hypot(across, down) + 0.5 * (noise(x / 2.4, y / 2.4, 331) - 0.5), math.atan2(down, across) / math.pi * 0.5 + 0.5
        ring = int(far // 6)
        count = max(ring * 6, 1)
        along = turn * count + chance(ring, 0, 62)
        number, wide = int(along) % count, 2 * math.pi * max(far, 0.5) / count
        aside = (along % 1) * wide if ring else 9
        inside, end, side = rounded(min(aside, wide - 0.001) if ring else 3, far % 6 if ring else 6 - far, 0, 0, max(wide, 6) if not ring else wide, 6 if ring else 12, 0.9)
        # The way of that edge in the picture
        out = side if ring else -side
        edge_x, edge_y = math.cos(math.atan2(down, across)) * out - math.sin(math.atan2(down, across)) * end, math.sin(math.atan2(down, across)) * out + math.cos(math.atan2(down, across)) * end
        tone = 3.75 + 0.6 * (chance(ring, number, 63) - 0.5) + 0.8 * lit_edge(inside, edge_x, edge_y) + 1.0 * (layers(x / 4, y / 4, 332, 3) - 0.5)
        tone -= 0.6 * smooth(0.74, 0.86, noise(x, y, 333))
        return tone_of(STONE, mix(1.0 + 0.6 * noise(x, y, 334), tone, smooth(0.10, 0.5, inside))), 1
    part.fill(look)


# --- Roofs -----------------------------------------------------------------------------------------------------------


def paint_slates(part):
    """Each row hangs over the one below it. Their ends are round and worn."""
    high, wide = 5.0, 5.0

    def look(x, y):
        # The slate whose end covers this place: one of the row above if it reaches down to here
        found = None
        for row in (int(y // high) - 1, int(y // high)):
            along = x + (wide / 2 if row % 2 else 0) + 0.25 * (noise(x / 3, y / 3, 341, 0) - 0.5) * 0
            number = math.floor(along / wide)
            own = chance(number % 8, row % 8, 342)
            aside = along - (number + 0.5) * wide - 0.3 * (chance(number % 8, row % 8, 343) - 0.5)
            half = wide / 2 - 0.16
            down = y - row * high
            end = high + 1.25 + 0.5 * (own - 0.5) - 1.5 * (abs(aside) / half) ** 2.6
            if down < end and abs(aside) < half + 0.16:
                found = (row, number, own, aside, half, down, end)
                break
        if not found:
            return tone_of(SLATE, 0.0), 1
        row, number, own, aside, half, down, end = found
        gap, rest = half - abs(aside), end - down
        tone = 1.35 + 1.15 * chance(number % 8, row % 8, 344) + 0.5 * (layers(aside / 1.2 + number % 8 * 5, y / 7, 345, 3, 0) - 0.5) + 0.35 * (noise(aside * 1.6 + number % 8 * 9, y * 0.9, 346) - 0.5)
        tone += 0.75 * smooth(2.6, 0.5, rest) * smooth(0, 0.3, rest) + 0.35 * smooth(0.9, 0.3, rest) - 0.25 * aside / half
        tone -= 1.5 * (1 - smooth(0.0, 0.35, gap)) * smooth(0, 1.5, down)
        # In the shade of those above
        tone *= 0.35 + 0.65 * smooth(1.0, 3.4, down)
        return tone_of(SLATE, tone), 1
    part.fill(look)


def paint_lead(part):
    """The tips of the roofs"""
    part.fill(lambda x, y: (tone_of(IRON, 3.1 + 1.0 * math.exp(-((x - 2.6) / 1.4) ** 2) - 0.32 * max(x - 3.5, 0) + 0.7 * (noise(x, y / 2, 351) - 0.5)), 1))


# --- The gate --------------------------------------------------------------------------------------------------------


def paint_gate(part):
    """The front between the two towers: an arch of large stones, the raised grating, and the dark behind it."""
    wide, foot, radius, band = 36, 40, 11.0, 5.0
    middle, spring = wide / 2, foot - 18.5
    wall = Wall(part, 51)
    wall.lay(Courses(wide, foot + WATER, 51))
    wall.moulding(0, 3.4)
    stones = 9
    for row, column, x, y in wall.around(0, 3, wide, foot + 0.4):
        across, down = x - middle, y - spring
        above = down < 0
        far = math.hypot(across, down) if above else abs(across)
        turn = math.atan2(-down, across) / math.pi if above else 0
        if far < radius + 0.2:
            # Light comes from somewhere further in, along the floor.
            warm = math.exp(-((y - foot) / 9) ** 2 - (across / 8.5) ** 2)
            dark = blend(BLACK, colour('5a3216'), 0.85 * warm)
            # The side of the opening that is turned to the light
            depth = radius - far
            dark = blend(dark, tone_of(STONE, 1.0 + 0.5 * warm), (1 - smooth(0.3, 1.5, depth)) * (0.75 if across > 0 else 0.35))
            ends = spring + 6.4  # of the grating, which hangs half way down
            bar_x, bar_y = (across + 42) % 4 - 2, (y - 1.6) % 5 - 2.5
            tip = max(y - (ends - 1.8), 0) * 0.30
            upright, level = 0.62 - tip - abs(bar_x), 0.50 - abs(bar_y)
            if y < ends and upright > -0.15:
                dark = blend(dark, tone_of(IRON, 2.5 - 1.9 * bar_x + 0.6 * smooth(ends - 4, ends, y)), smooth(-0.15, 0.2, upright))
            if y < ends - 2 and level > -0.15:
                dark = blend(dark, tone_of(IRON, 2.1 - 1.7 * bar_y), smooth(-0.15, 0.2, level) * (0.8 if upright < 0 else 1))
                if math.hypot(bar_x, bar_y) < 0.8:
                    dark = tone_of(IRON, 3.4 - 1.6 * (bar_x + bar_y))
            wall.others[row][column] = (dark, smooth(radius + 0.15, radius - 0.15, far))
        reach = radius + band + (0.9 if above and abs(turn - 0.5) < 0.5 / stones else 0)
        if radius - 0.3 < far < reach + 1.4:
            if far > reach:
                wall.tones[row][column] -= 1.3 * (1 - (far - reach) / 1.4)
                continue
            # The box of its stone, unrolled
            if above:
                number = int(turn * stones)
                along, length = (turn * stones - number) * math.pi * far / stones, math.pi * far / stones
            else:
                course, number = 6.2, 20 + int(down // 6.2) + (10 if across > 0 else 0)
                along, length = down % course, course
            inside, _, out = rounded(along, far - radius, 0, 0, length, reach - radius, 0.8)
            tone = 3.75 + 0.55 * (chance(number, 0, 361) - 0.5) + 0.9 * (layers(x / 4, y / 4, 362, 3) - 0.5) + 0.3 * (noise(x * 1.5, y * 1.5, 363) - 0.5)
            light = (1 if above else 0.3) * out if out else 0.4
            tone += (1 - smooth(0.3, 1.4, inside)) * (0.35 + 0.8 * light) - 0.6 * (1 - smooth(0, 1.6, far - radius))
            wall.tones[row][column] = mix(0.8, tone, smooth(0.12, 0.5, inside))
            wall.joints[row][column] = smooth(0.12, 0.5, inside)
    wall.weather(foot)


# --- The bridge ------------------------------------------------------------------------------------------------------


def grain_of(x, y, salt, below=0):
    """Fibres along x, bent around a few knots"""
    y += 0.5 * (noise(x / 5, y / 3, salt) - 0.5)
    return 0.6 * (noise(x / 7, y * 1.9, salt + 1) - 0.5) + 0.5 * (noise(x / 11, y * 3.6, salt + 2) - 0.5) + 0.35 * (noise(x / 3, y / 2, salt + 3) - 0.5)


def paint_planks(part):
    def look(x, y):
        number, on = int(y // 6), y % 6
        begin, end = 0.5 * chance(number, 1, 371), 24 - 0.5 * chance(number, 2, 371)
        inside, across, down = rounded(x, on, begin, 0.10, end, 5.75, 0.5)
        if inside <= 0:
            return tone_of(WOOD, 0.0), 1
        tone = 2.55 + 0.9 * (chance(number, 0, 372) - 0.4) + 1.5 * grain_of(x + number * 31, on + number * 13, 373)
        tone += 0.75 * (1 - smooth(0.2, 0.9, inside)) * (-down if down else -0.3) + 0.35 * (1 - smooth(0, 2.4, on)) - 0.5 * smooth(3.6, 5.6, on)
        knot = math.hypot((x - 5 - 14 * chance(number, 3, 374)) / 1.5, on - 3 - chance(number, 4, 374))
        if chance(number, 5, 374) < 0.5:
            tone -= 1.1 * (1 - smooth(0.2, 0.7, knot)) + 0.3 * (1 - smooth(0.1, 0.35, abs(knot - 1.1)))
        seen = blend(tone_of(WOOD, 0.0), tone_of(WOOD, tone), smooth(0, 0.35, inside))
        for nail in (2.8, 21.2):
            far = math.hypot(x - nail, on - 2.9)
            # Rust has run down from it.
            seen = blend(seen, tone_of(WOOD, 0.8), 0.45 * (1 - smooth(0.3, 0.9, abs(x - nail))) * smooth(2.4, 3.4, on) * smooth(6, 3.6, on))
            if far < 1.0:
                seen = blend(seen, tone_of(IRON, 3.0 - 1.5 * (x - nail) - 1.7 * (on - 2.9)), smooth(0.95, 0.65, far))
        return seen, 1
    part.fill(look)


def paint_beam(part):
    def look(x, y):
        tone = 3.3 - 0.5 * smooth(0.3, 1.2, y) - 1.0 * smooth(1.5, 7.5, y) + 1.4 * grain_of(x, y, 381)
        return tone_of(WOOD, tone + 0.5 * (1 - smooth(0, 0.6, y))), 1
    part.fill(look)


def paint_chain(part):
    """Links that one sees from the front and from the side by turns"""
    def look(x, y):
        on, best = y % 6, None
        across = x - 1.5
        for middle in (2.0, 8.0, -4.0):
            ring = 0.42 - abs(math.hypot(across / 0.95, (on - middle) / 2.15) - 1) * 1.05
            if ring > 0 and (not best or ring > best[0]):
                best = (ring, 3.0 - 1.3 * across - 0.5 * (on - middle))
        for middle in (5.0, -1.0):
            bar = min(0.46 - abs(across), 1.9 - abs(on - middle))
            if bar > 0 and (not best or bar > best[0]):
                best = (bar + 0.2, 2.3 - 2.0 * across)
        return (tone_of(IRON, best[1]), smooth(0, 0.22, best[0])) if best else None
    part.fill(look)


def paint_holder(part):
    """Iron rings on a wall that carry a torch"""
    def look(x, y):
        across, seen = x - 4.2, None
        half = 1.75 if y < 11 else max(1.75 - (y - 11) * 0.45, 0)
        shaft = half - abs(across)
        if y < 14.6 and shaft > 0:
            tone = 1.9 - 0.75 * across + 1.3 * grain_of(y, x * 1.4, 391) - 0.8 * (1 - smooth(1, 3.4, y))
            seen = (tone_of(WOOD, tone), smooth(0, 0.35, shaft))
        for top, bottom, wide in ((0.9, 3.0, 3.6), (7.0, 9.0, 2.9)):
            inside, _, down = rounded(across, y, -wide, top, wide, bottom, 0.8)
            if inside > 0:
                tone = 2.4 - 0.45 * across + (1.1 if down < 0 else -0.8) * (1 - smooth(0.1, 0.6, inside)) + 0.5 * (noise(x, y, 392) - 0.5)
                seen = (tone_of(IRON, tone), max(smooth(0, 0.35, inside), seen[1] if seen else 0))
        # An arm goes back to the wall, and it ends in a tip.
        tip = min(0.5 - 0.3 * max(y - 13.6, 0) - abs(across), 15 - y)
        if y > 12.6 and tip > 0:
            seen = (tone_of(IRON, 2.6 - across), smooth(0, 0.25, tip))
        ember = 2.6 - abs(across)
        if y < 1.2 and ember > 0:
            seen = (tone_of(FIRE, 0.4 + 1.2 * noise(x * 1.2, 0, 393)), smooth(0, 0.5, ember) * smooth(0, 0.5, y))
        return seen
    part.fill(look)


# --- The bank --------------------------------------------------------------------------------------------------------


def paint_curb(part):
    """Eight stones for the bank of the moat, worn and round, with moss on them. The last rows are their fronts."""
    def look(x, y):
        number, on = int(x // CURB), x % CURB
        rough_x, rough_y = 1.0 * (noise(x / 3, y / 3, 401) - 0.5), 0.9 * (noise(x / 3, y / 3, 402) - 0.5)
        inside, across, down = rounded(on + rough_x, y + rough_y, 0.1, 0.1, CURB - 4.1, 15.8, 1.6 + 1.6 * chance(number, 1, 403))
        if inside <= 0:
            return None
        grain = 1.2 * (layers(x / 5, y / 4, 404, 4) - 0.5) + 0.35 * (noise(x * 1.5, y * 1.5, 405) - 0.5)
        edge = 10 + 0.8 * (noise(x / 3, 0, 406) - 0.5)
        front = smooth(edge - 0.3, edge + 0.5, y)
        tone = mix(3.55 + 0.5 * (chance(number, 0, 407) - 0.5), 2.1 - 0.12 * (y - 10), front) + grain
        tone += 0.8 * math.exp(-((y - edge + 0.35) / 0.55) ** 2) + lit_edge(inside, across, down) * (1 - 0.7 * front)
        tone -= 0.8 * smooth(0.74, 0.86, noise(x / 0.9, y / 0.9, 408))
        bent_x, bent_y = x + 3 * (noise(x / 2.6, y / 2.6, 411) - 0.5), y + 3 * (noise(x / 2.6, y / 2.6, 412) - 0.5)
        moss = smooth(0.56, 0.66, layers(bent_x / 6, bent_y / 5, 409, 4) + 0.10 * front + 0.05 * (1 - smooth(0.5, 2, inside)))
        green = tone_of(MOSS, 0.5 + 2.2 * noise(x * 1.2, y * 1.3, 410) + 0.4 * (tone - 3))
        return blend(tone_of(STONE, tone), green, moss * 0.9), smooth(0, 0.45, inside)
    part.fill(look)
