"""Paints the sky behind the title: clouds, mountains, the edge of a forest and the moon.

Red is how much light the moon throws on a pixel, green how bright it is by itself, alpha how much of it is there. The first two are
multiplied with that already. Only the moon has colours."""
import math

from painting import chance, layers, mix, noise, smooth

WIDE = 512  # after so many pixels all of it begins anew


def puffs_of(banks, salt):
    """Banks of clouds are heaps of round puffs, with smaller ones on their upper edges and still smaller ones on those. For each bank its
    middle, its lower edge, half its width, how high it is and how large its puffs are."""
    puffs = []
    for number, (middle, foot, half, high, size) in enumerate(banks):
        for i in range(int(half / size * 5)):
            def own(which):
                return chance(number * 97 + i, which, salt)
            along = own(1) + own(2) - 1
            if abs(along) > 0.74:  # alone beside its bank
                continue
            top = high * (1 - abs(along) ** 1.6) * (0.35 + 0.65 * noise((middle + along * half) / 26, number, salt + 3))
            x, low = middle + along * half, foot - size * 0.35 - own(3) * max(top - size, 0)
            radius = size * (0.55 + 0.6 * own(4)) * (1 - 0.45 * abs(along))
            puffs.append((x, low, radius, own(5) * 0.6, foot))
            for k in range(4):
                turn, small = math.pi * (0.05 + 0.90 * chance(i * 7 + k, number, salt + 6)), radius * (0.30 + 0.34 * chance(i * 7 + k, number, salt + 7))
                at_x, at_y = x - math.cos(turn) * radius * 0.80, low - math.sin(turn) * radius * 0.80
                puffs.append((at_x, at_y, small, 0.2 + 0.5 * chance(k, i, salt + 8), foot))
                for m in range(3):
                    turn, tiny = math.pi * (0.02 + 0.96 * chance(i * 29 + k * 5 + m, number, salt + 12)), small * (0.34 + 0.30 * chance(i * 29 + k * 5 + m, number, salt + 13))
                    puffs.append((at_x - math.cos(turn) * small * 0.82, at_y - math.sin(turn) * small * 0.82, tiny, 0.3 + 0.5 * chance(m, i * 4 + k, salt + 14), foot))
    return puffs


def paint_clouds(sheet, name, y, height, salt, banks):
    """The moon stands on the left above them. Where puffs meet they melt into each other."""
    part = sheet.part(name, 0, y, WIDE, height)
    fine, columns, rows = sheet.fine, part.columns, part.rows
    ragged = [[(noise(part.at(column) / 3.2, part.at(row) / 2.6, salt + 20, WIDE * 5 // 16) - 0.5) * 2.2 +
               (noise(part.at(column) / 1.0, part.at(row) / 0.9, salt + 21, WIDE) - 0.5) * 0.9 for column in range(columns)] for row in range(rows)]
    hanging = [5 * (layers(part.at(column) / 16, 0, salt + 9, 3, 32) - 0.5) for column in range(columns)]
    found = [dict() for _ in range(rows)]
    for x, low, radius, nearer, foot in puffs_of(banks, salt):
        more = radius + 1.6
        for row in range(max(int((low - more) * fine), 0), min(int((low + more) * fine) + 1, rows)):
            at_y = part.at(row)
            down = at_y - low
            if foot + 3 < at_y:
                break
            line, rags = found[row], ragged[row]
            wide = math.sqrt(max(more * more - down * down, 0))
            for column in range(int((x - wide) * fine), int((x + wide) * fine) + 1):
                across = (column + 0.5) / fine - x
                place = column % columns
                inside = radius - math.sqrt(across * across + down * down) + rags[place] * min(radius / 9, 1)
                fades = smooth(0, 11, foot + hanging[place] - at_y)  # towards the lower edge of its bank
                if inside <= 0 or fades <= 0:
                    continue
                out = math.sqrt(1 - min((1 - inside / radius) ** 2, 1)) if inside < radius else 1
                weight = math.exp((out * radius + nearer * 5) / 2.6) * fades
                sums = line.get(place)
                if sums is None:
                    sums = line[place] = [0, 0, 0, 0, 0, 0, 0]
                sums[0] += weight
                sums[1] += weight * across / radius
                sums[2] += weight * down / radius
                sums[3] += weight * out
                sums[4] += weight * foot
                sums[5] = max(sums[5], inside)
                sums[6] = max(sums[6], smooth(0, 1.3, inside) * fades)
    for row, line in enumerate(found):
        at_y = part.at(row)
        for column, (weight, across, down, out, foot, inside, there) in line.items():
            x = part.at(column)
            across, down, out, low = across / weight, down / weight, out / weight, foot / weight - at_y
            rough = (layers(x / 8, at_y / 6, salt + 11, 4, WIDE // 8) - 0.5) * 0.50
            light = max(-0.50 * across - 0.80 * down + 0.10 * out - 0.12 + rough, 0) * 1.25
            # What lies deeper in the bank gets less of it.
            above = 0
            for step in (4, 9, 15, 22):
                other = found[row - step * fine].get((column - step * fine // 2) % columns) if row >= step * fine else None
                above += min(other[5] / 2, 1) / 4 if other else 0
            light *= 1 - 0.80 * above
            # Its edge shines where it is turned to the moon.
            rim = (1 - smooth(0.2, 2.4, inside)) * smooth(-0.35, 0.65, -0.5 * across - 0.8 * down)
            light = max(light, 0.62 * rim * (1 - 0.6 * above))
            own = 0.46 + 0.30 * smooth(0, 60, low) + 0.12 * (0.5 - down) + rough * 0.4
            part.put_multiplied(column, row, (min(light, 1), min(max(own, 0), 1), 0), there)


def over(line, column, light, own, there):
    """Paints over what lies there already."""
    before = line[column]
    line[column] = (mix(before[0], light, there), mix(before[1], own, there), before[2] + (1 - before[2]) * there)


def put_lines(part, lines):
    for row, line in enumerate(lines):
        for column, (light, own, there) in enumerate(line):
            if there > 0:
                part.put_multiplied(column, row, (light, own, 0), there)


def crags(x, y, side, salt):
    """How high the rock stands out: sharp ribs with smaller ones on them, that run down and to one side."""
    across, along = (x - side * 0.62 * y) / 9, (y + side * 0.62 * x) / 21
    value, part = 0, 1.0
    for i in range(4):
        rib = 1 - abs(2 * noise(across * 2 ** i, along * 2 ** i, salt + i) - 1)
        value += part * rib * rib
        part *= 0.50
    return value


def paint_mountains(sheet, name, y, height, salt):
    """Peaks one behind the other. Their western faces lie in the light of the moon."""
    part = sheet.part(name, 0, y, WIDE, height)
    fine, columns = sheet.fine, part.columns
    lines = [[(0, 0, 0)] * columns for _ in range(part.rows)]
    peaks = [(i * WIDE / 15 + chance(i, 2, salt) * 26, height * (0.45 + 0.52 * chance(i, 1, salt)), 1.05 + 0.5 * chance(i, 3, salt), i) for i in range(15)]
    peaks.sort(key=lambda peak: -peak[1])
    for number, (middle, high, broad, own) in enumerate(peaks):
        behind = 1 - number / len(peaks)  # the higher ones are further away
        for row in range(max(int((height - high) * fine), 0), part.rows):
            at_y = part.at(row)
            deep = at_y - (height - high)
            if deep <= 0:
                continue
            ridge = middle + 8 * (noise(deep / 9, own, salt + 4) - 0.5) + 3 * (noise(deep / 3.4, own, salt + 5) - 0.5) + 0.8 * (noise(deep / 1.4, own, salt + 9) - 0.5)
            jags = [2.4 * (noise(deep / 3.1, own, salt + 10 + side) - 0.5) + 0.9 * (noise(deep / 1.3, own, salt + 12 + side) - 0.5) for side in (0, 1)]
            left = ridge - deep * broad * (0.9 + 0.25 * noise(deep / 7, own, salt + 6)) + jags[0]
            right = ridge + deep * broad * (0.9 + 0.25 * noise(deep / 7, own, salt + 7)) + jags[1]
            low = smooth(height * 0.30, height * 0.9, at_y)
            brightness = 0.34 + 0.30 * behind + 0.36 * smooth(height * 0.35, height, at_y)
            for column in range(int(left * fine) - 1, int(right * fine) + 2):
                x = (column + 0.5) / fine
                there = min(max(min(x - left, right - x) * fine + 0.5, 0), 1)
                if there <= 0:
                    continue
                # Its ribs run down to both sides.
                aside = (x - ridge) / max(deep, 2)
                west = smooth(-0.14, 0.14, -aside)
                turned = 0  # to the light
                for side, much in ((-1, west), (1, 1 - west)):
                    if much > 0:
                        turned += much * (crags(x - middle, deep, side, salt + 30 + own * 5) - crags(x - middle + 0.7, deep + 0.6, side, salt + 30 + own * 5))
                light = mix(0.02, 0.44, west) + mix(0.8, 1.6, west) * turned
                light = max(light, 0.50 * (1 - smooth(0.2, 1.4, x - left)), 0)
                over(lines[row], column % columns, light * (1 - 0.75 * low), brightness + 0.5 * turned, there)
    put_lines(part, lines)


def paint_woods(sheet, name, y, height, salt):
    """The edge of a forest far away: firs of all sizes, whose western sides catch some light."""
    part = sheet.part(name, 0, y, WIDE, height)
    fine, columns = sheet.fine, part.columns
    lines = [[(0, 0, 0)] * columns for _ in range(part.rows)]
    for line in range(3):
        count = 124 - 22 * line
        for i in range(count):
            def own(which):
                return chance(i, line * 10 + which, salt)
            middle = (i + own(1)) * WIDE / count
            hill = height * (0.30 + 0.20 * noise(middle / 64, line, salt + 5, 8)) - line * 9
            tall = 12 + 15 * own(2) ** 1.5 - line
            top, tier, widest, droop = height - hill - tall, 3.6 + 1.6 * own(4), tall * (0.25 + 0.08 * own(3)), 0.34 + 0.2 * own(5)
            count_of = max(int(tall / tier), 2)
            for row in range(max(int(top * fine), 0), part.rows):
                at_y = part.at(row)
                deep = at_y - top
                brightness = 0.25 + 0.12 * (2 - line) + 0.42 * smooth(height * 0.45, height, at_y)
                for column in range(int((middle - widest - 1.5) * fine), int((middle + widest + 1.5) * fine) + 2):
                    x = (column + 0.5) / fine
                    aside = x - middle
                    far = abs(aside)
                    needles = 1.5 * (noise(x / 0.9, at_y / 0.7, salt + 6 + line) - 0.5)
                    there, light, dark = min(max((min(0.16 + deep * 0.12, 0.7) - far) * fine + 0.5, 0), 1) if deep > 0 else 0, 0, 0.05
                    # Rows of boughs like skirts, the upper ones lie over the lower ones. Their tips hang down.
                    for k in range(count_of):
                        begin, end = k * tier * 0.94, (k + 1.35) * tier + droop * far + 0.6 * needles
                        half = widest * ((k + 1.2) / (count_of + 0.2)) ** 0.85 * (0.86 + 0.28 * chance(k * 2 + (aside > 0), i, salt + 7))
                        inside = min(half * min(max((deep - begin) / (tier * 1.35 + droop * half), 0), 1) ** 0.8 + 0.5 * needles - far, end - deep)
                        if inside * fine > -0.5:
                            there = max(there, min(inside * fine + 0.5, 1))
                            near = smooth(2.4, 0.2, end - deep)  # to its lower edge
                            light = 0.34 * smooth(0.30, -0.70, aside / max(half, 1)) * (0.35 + 0.65 * near) * (0.75 + needles * 0.6)
                            dark = 0.10 * (1 - near)
                            break
                    if deep > tall * 0.98:
                        there, light, dark = 1 if deep > tall * 1.02 else there, 0, 0
                    if there > 0:
                        over(lines[row], column % columns, max(light, 0), brightness - dark, there)
    # The ground below them
    for row in range(part.rows):
        at_y = part.at(row)
        for column in range(columns):
            solid = smooth(height * 0.66, height * 0.80, at_y)
            if solid > lines[row][column][2]:
                light, own, there = lines[row][column]
                lines[row][column] = (light, own if there > 0.5 else 0.25 + 0.42 * smooth(height * 0.45, height, at_y), solid)
    put_lines(part, lines)


# The dark plains of the moon and its youngest craters, measured from its middle in half its width
SEAS = [(-0.26, -0.46, 0.34, 1.0), (0.22, -0.42, 0.22, 1.0), (0.42, -0.08, 0.25, 1.0), (0.76, -0.27, 0.11, 0.9), (0.66, 0.14, 0.16, 0.8), (0.48, 0.28, 0.10, 0.8),
        (-0.64, -0.08, 0.34, 0.8), (-0.36, 0.08, 0.26, 0.8), (-0.56, 0.42, 0.13, 0.9), (-0.20, 0.40, 0.22, 0.8), (0.02, -0.10, 0.14, 0.6), (-0.30, -0.80, 0.16, 0.5), (0.05, -0.78, 0.18, 0.5)]
CRATERS = [(-0.12, 0.70, 0.050, 1.0), (-0.33, 0.13, 0.042, 0.8), (-0.62, -0.12, 0.030, 0.7), (-0.68, -0.40, 0.028, 0.6), (0.56, -0.28, 0.022, 0.5), (0.30, 0.62, 0.030, 0.4), (0.72, 0.42, 0.026, 0.4)]


def paint_moon(sheet, x, y, size):
    part = sheet.part('Moon', x, y, size, size)
    half = size / 2 - 0.6
    for row in range(part.rows):
        for column in range(part.columns):
            across, down = (part.at(column) - size / 2) / half, (part.at(row) - size / 2) / half
            far = math.hypot(across, down)
            there = min(max((1 - far) * half * sheet.fine + 0.5, 0), 1)
            if there <= 0:
                continue
            bent_x = across + 0.34 * (layers(across * 4 + 40, down * 4 + 40, 111, 4) - 0.5)
            bent_y = down + 0.34 * (layers(across * 4 + 80, down * 4 + 40, 112, 4) - 0.5)
            light = 1.0
            for sea_x, sea_y, wide, much in SEAS:
                light *= 1 - much * (1 - smooth(wide * 0.45, wide * 1.20, math.hypot(bent_x - sea_x, bent_y - sea_y)))
            grain = layers(across * 9 + 20, down * 9 + 60, 113, 4) - 0.5
            tone = 1.0 - (1 - light) * (0.27 + 0.14 * grain) + 0.14 * grain * light
            for at_x, at_y, wide, much in CRATERS:
                away = math.hypot(across - at_x, down - at_y) / wide
                if away < 12:
                    # A bright rim, and rays that run out from it
                    turn = math.atan2(down - at_y, across - at_x) / math.pi * 8 + 20
                    tone += much * (0.09 * math.exp(-((away - 0.8) * 1.6) ** 2) + 0.10 * smooth(12, 1, away) ** 2 * smooth(0.45, 0.80, noise(turn, 0, 114, 16)))
            tone = min(tone * (1 - 0.22 * far ** 5), 1)
            part.put_multiplied(column, row, (tone, tone * 0.975, tone * 0.885), there)


def paint_sky(sheet):
    paint_clouds(sheet, 'CloudsFar', 0, 64, 201, [(60, 40, 58, 20, 8), (190, 56, 46, 14, 6), (300, 34, 70, 22, 8), (430, 52, 60, 18, 7)])
    paint_clouds(sheet, 'CloudsNear', 64, 128, 221, [(70, 104, 120, 78, 19), (330, 118, 150, 92, 22), (200, 60, 60, 24, 10), (470, 70, 60, 34, 12)])
    paint_clouds(sheet, 'Cover', 192, 128, 261, [(i * 64 + 20, 116 - 18 * (i % 3), 92, 88, 22) for i in range(8)] + [(i * 73, 74, 90, 74, 24) for i in range(7)])
    paint_mountains(sheet, 'Mountains', 320, 80, 241)
    paint_woods(sheet, 'Woods', 400, 64, 251)
    paint_moon(sheet, 0, 464, 48)
