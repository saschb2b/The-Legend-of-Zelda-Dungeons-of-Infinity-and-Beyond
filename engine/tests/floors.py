#!/usr/bin/env python3
"""Every floor can be finished: floors.py ORIGINAL

ORIGINAL is zeldadoi.zip or the zeldadoi.port in it. Its floors are fixed plans, and NovaData_Plans (game/scripts/NovaData.gml) mends a few of them
and adds one. This goes through all of them on paper, in every order that a player can choose: on which door he spends a key, when he hits a crystal,
through which door he goes that closes behind him. From everywhere he has to be able to get to the stairs, and no part of a room may stay out of reach.

Then it takes every room that a rail or a row of blocks parts, with every template that the game may choose for it, turned as the game would turn it:
the same doors have to lie behind the rail as in the plan.

It does not look at what lies between two doors of one part: holes, water and blocks are the author's, and the game itself makes sure that a key is laid.
"""
import collections
import io
import json
import re
import sys
import zipfile
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parents[2] / 'game/scripts'
OPEN, CLOSED, LOCKED, ENTRANCE, EXIT = range(5)  # DoorStatus
NOTHING, KEY, CRYSTAL, DOOR_SWITCH, WARP, SPECIAL_ROOM, BOSS, HOUSE, JAIL, JAIL_KEY, ENEMY_TRAP = range(11)  # SpecialDungeonObj
KINDS = ['Castle', 'CastleBasement', 'CastleJails', 'CatacombsSewers', 'BossesRuins', 'Aghanim']  # DungeonClass without the places that exist once
TURNS = ['None', 'FlipH', 'FlipV', 'FlipHV', 'RotateCW', 'RotateCCW', 'FlipHRotateCW', 'FlipHRotateCCW']  # ObjTransformation

# Doors have the numbers 1 to 12 around the room, clockwise from the right end of the upper wall. Those in the lower walls go on with 13 to 24.
# Section_ID says which corner, side or half is parted off, and so which doors lie in it. From 25 on it is a bridge from one upper door to another
BEHIND = {1: '10 11', 2: '12', 3: '1 2', 4: '9', 5: '3', 6: '7 8', 7: '6', 8: '4 5', 9: '10 11 12', 10: '12 1 2', 11: '6 7 8', 12: '4 5 6', 13: '9 10 11', 14: '1 2 3',
          15: '7 8 9', 16: '3 4 5', 17: '10 11 12 1 2', 18: '4 5 6 7 8', 19: '7 8 9 10 11', 20: '1 2 3 4 5', 21: '9 10 11 12', 22: '12 1 2 3', 23: '6 7 8 9', 24: '3 4 5 6'}
BEHIND = {section: {int(door) + aside for door in doors.split() for aside in (0, 12)} for section, doors in BEHIND.items()}
BRIDGES = range(25, 31)


def read_original(path):
    """The plans of the floors and the templates of the rooms."""
    port = Path(path).read_bytes()
    with zipfile.ZipFile(io.BytesIO(port)) as outer:
        if 'zeldadoi/zeldadoi.port' in outer.namelist():
            port = outer.read('zeldadoi/zeldadoi.port')
    with zipfile.ZipFile(io.BytesIO(port)) as inner:
        return [json.JSONDecoder().raw_decode(inner.read('assets/data/' + name).decode('utf-8', 'replace'))[0] for name in ('data_d', 'data_r')]


def places_of_doors(plans):
    """Size of a room and number of a door: on which wall it is, and where."""
    return {(room['GridW'], room['GridH'], door['Position']): door for kind in plans for plan in kind for room in plan['Rooms'] for door in room['Doors']}


def mend(plans, places):
    """What NovaData_Plans does. Every line of it that changes a plan has to be understood here."""
    text = (SCRIPTS / 'NovaData.gml').read_text(encoding='utf-8')
    text = re.search(r'^function NovaData_Plans\(plans\) \{\n(.*?)^\}', text, re.S | re.M).group(1)
    status = {'Open': OPEN, 'Closed': CLOSED, 'Locked': LOCKED}
    new = json.loads(re.search(r'var rooms = (\[.*?\n    \]);', text, re.S).group(1))
    for i, (x, y, width, height, section, thing, doors) in enumerate(new):
        doors = [dict(places[width, height, door], Position=door, ConnectedRoomIndex=room, ConnectedDoorPos=other, Status=how) for door, room, other, how in doors]
        new[i] = dict(GridX=x, GridY=y, GridW=width, GridH=height, Section_ID=section, Section_WallType=0, Section_Color=0, SpecialObj=thing, SpecialObjSection=0,
                      Warp_DestRoomIndex=-1, Doors=doors)
    for kind, number, what, value in re.findall(r'^    plans\[DungeonClass\.(\w+)\]\[(\d+)\]\.(.*) = (.*);$', text, re.M):
        plan = plans[KINDS.index(kind)][int(number)]
        if what == 'Rooms' and value == 'rooms':
            plan['Rooms'] = new
        elif changed := re.fullmatch(r'Rooms\[(\d+)\]\.SpecialObj', what):
            plan['Rooms'][int(changed.group(1))]['SpecialObj'] = int(value)
        elif changed := re.fullmatch(r'Rooms\[(\d+)\]\.Doors\[(\d+)\]\.Status', what):
            plan['Rooms'][int(changed.group(1))]['Doors'][int(changed.group(2))]['Status'] = status[value.removeprefix('DoorStatus.')]
        else:
            sys.exit(f'NovaData_Plans changes {what} to {value}, and floors.py does not know what that is')


class Floor:
    """A plan as a graph. A place is a room and which part of it, 1 behind the rail or on the bridge."""

    def __init__(self, rooms):
        self.rooms = rooms
        self.ways = collections.defaultdict(set)  # from a place to others, always
        self.shut = collections.defaultdict(set)  # only when the doors of the room have been opened
        self.locks = []
        doors = {(i, door['Position']): door for i, room in enumerate(rooms) for door in room['Doors']}
        self.start = {self.place(*at) for at, door in doors.items() if door['Status'] == ENTRANCE}
        self.stairs = {self.place(*at) for at, door in doors.items() if door['Status'] == EXIT}
        for at, door in doors.items():
            other = int(door['ConnectedRoomIndex']), door['ConnectedDoorPos']
            behind = doors.get(other)
            if door['Status'] in (ENTRANCE, EXIT) or behind is None or behind['ConnectedRoomIndex'] != at[0] or behind['Status'] == EXIT:
                continue  # out of the floor, or into the room of the boss
            here, there = self.place(*at), self.place(*other)
            if LOCKED in (door['Status'], behind['Status']):
                if (there, here) not in self.locks:
                    self.locks.append((here, there))
            elif door['Status'] == OPEN:
                self.ways[here].add(there)  # also through a door that is closed on the other side: it closes again behind him
            else:
                self.shut[here].add(there)
        for i, room in enumerate(rooms):
            if room['SpecialObj'] == WARP and room['Warp_DestRoomIndex'] >= 0:
                other = int(room['Warp_DestRoomIndex'])
                there = self.place_of_thing(other) if rooms[other]['SpecialObj'] == WARP else (other, 0)
                self.ways[self.place_of_thing(i)].add(there)
                self.ways[there].add(self.place_of_thing(i))
        self.things = {self.place_of_thing(i): room['SpecialObj'] for i, room in enumerate(rooms) if room['SpecialObj'] != NOTHING}
        self.blocks = {i: int(room['Section_Color']) for i, room in enumerate(rooms) if room['Section_ID'] and room['Section_WallType'] == 1}

    def place(self, room, door):
        section = int(self.rooms[room]['Section_ID'])
        return room, int(door <= 12 if section in BRIDGES else door in BEHIND.get(section, ()))

    def place_of_thing(self, room):
        return room, int(self.rooms[room]['SpecialObjSection'] > 0)

    def next(self, state):
        """Everything that he can do from here. A state: where he is, the colour of the crystals, the keys found, the locks and the rooms opened."""
        here, colour, keys, opened, rooms = state
        steps = {(there, colour, opened) for there in self.ways[here] | (self.shut[here] if here[0] in rooms else set())}
        if self.things.get(here) == CRYSTAL:
            steps.add((here, 1 - colour, opened))
        if self.blocks.get(here[0]) == colour:
            steps.add(((here[0], 1 - here[1]), colour, opened))
        for i, sides in enumerate(self.locks):
            if here in sides and (i in opened or len(keys) > len(opened)):
                steps.add((sides[1 - sides.index(here)], colour, opened | {i}))
        return {self.arrive(there, colour, keys, opened, rooms) for there, colour, opened in steps}

    def arrive(self, there, colour, keys, opened, rooms):
        thing = self.things.get(there)
        return there, colour, keys | {there} if thing in (KEY, JAIL_KEY) else keys, opened, rooms | {there[0]} if thing in (DOOR_SWITCH, ENEMY_TRAP) else rooms

    def wrong(self):
        """What is wrong with the floor, or nothing."""
        if len(self.start) != 1 or len(self.stairs) != 1:
            return f'{len(self.start)} beginnings and {len(self.stairs)} ends'
        first = self.arrive(*self.start, 0, frozenset(), frozenset(), frozenset())
        before, todo = {first: set()}, [first]
        while todo:
            state = todo.pop()
            for then in self.next(state):
                if then not in before:
                    before[then] = set()
                    todo.append(then)
                before[then].add(state)
        good = {state for state in before if state[0] in self.stairs}
        todo = list(good)
        while todo:
            for state in before[todo.pop()] - good:
                good.add(state)
                todo.append(state)
        if first not in good:
            return 'no way to the stairs'
        if stuck := sorted({state[0] for state in before.keys() - good}):
            return f'he can be caught in {stuck}'
        parts = set(self.things) | {self.place(i, door['Position']) for i, room in enumerate(self.rooms) for door in room['Doors']}
        never = sorted(part for part in parts - {state[0] for state in before} if self.rooms[part[0]]['SpecialObj'] != BOSS)
        return f'nobody gets to {never}' if never else ''


def turnings():
    """(section of the template, section that the room needs, whether the room is a wide one): how the game turns the template."""
    text = (SCRIPTS / '__Transformations.gml').read_text(encoding='utf-8')
    text = re.search(r'^function GetTransformedSectionIDReversed\(.*?^\}', text, re.S | re.M).group(0)
    found, section, wide = {}, None, (False, True)
    for line in text.split('\n'):
        if one := re.match(r'\t\tcase (\d+):', line):
            section, wide = int(one.group(1)), (False, True)
        elif 'if(_2x1Room)' in line:
            wide = (True,)
        elif re.search(r'\}\s*else\s*\{', line):
            wide = (False,)
        elif one := re.search(r'case (\d+): return ObjTransformation\.(\w+)', line):
            found.update({(section, int(one.group(1)), each): TURNS.index(one.group(2)) for each in wide})
    return found


def turned(area, width, height, turn):
    x, y, w, h = (int(area[name]) for name in ('x', 'y', 'width', 'height'))
    if turn in (1, 3, 6):
        x = width - x - w
    if turn in (2, 3):
        y = height - y - h
    if turn in (4, 6):
        return height - y - h, x, h, w
    return (y, width - x - w, h, w) if turn == 5 else (y, x, h, w) if turn == 7 else (x, y, w, h)


def lies_in(door, area, width, height):
    """Whether the middle of the door is where the area touches the wall."""
    x, y, w, h = area
    along = x <= door['x'] + 16 <= x + w if door['Location'] in ('Top', 'Bottom') else y <= door['y'] + 16 <= y + h
    return along and {'Top': y <= 48, 'Bottom': y + h >= height - 48, 'Left': x <= 48, 'Right': x + w >= width - 48}[door['Location']]


def words_of(template, name):
    return next((str(word['value']) for word in template['properties'] if word['name'] == name), '')


def layouts(room, templates, turns):
    """How the game may lay a parted room: the areas behind the rail, once for each template and turn."""
    section, size, doors = int(room['Section_ID']), (room['GridW'], room['GridH']), {door['Position'] for door in room['Doors']}
    upper, lower = min(doors) <= 12, max(doors) > 12
    code = sum(1 << int(door) - 1 for door in doors)
    ways = []
    if size == (1, 1) and (section > 20 or room['Section_WallType'] == 0):
        ways += [(template, 0, float(words_of(template, 'BuiltInSection'))) for template in templates[7][0]]
    if section <= 20 or size != (1, 1):
        group = templates[2][0] if upper and lower else templates[1 if lower else 0][size != (1, 1)]
        ways += [(template, int(float(own)), float(own)) for template in group for own in (words_of(template, 'Split_MainSectionIDs') or '0').split(',') if float(own)]
    for template, place, own in ways:
        wide = size == (2, 1)
        turn = 0 if own == section and not wide else turns.get((int(own), section, wide))
        if turn is not None and template['RoomTransformationsAllowed'][turn] and int(template['DoorCode'][turn]) & code == code:
            yield [turned(area, int(template['width']), int(template['height']), turn) for area in template['Sections'][place]['SectionArea']]


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    plans, templates = read_original(sys.argv[1])
    mend(plans, places_of_doors(plans))
    turns = turnings()
    floors = rooms = ways = wrong = 0
    for kind, name in enumerate(KINDS):
        for number, plan in enumerate(plans[kind]):
            floors += 1
            if reason := Floor(plan['Rooms']).wrong():
                wrong += 1
                print(f'{name} {number}: {reason}')
            for i, room in enumerate(plan['Rooms']):
                if not 0 < room['Section_ID'] < BRIDGES.start:
                    continue
                rooms += 1
                doors = {door['Position']: door for door in room['Doors']}
                width, height = int(room['GridW']) * 256, int(room['GridH']) * 256
                laid = 0
                for areas in layouts(room, templates, turns):
                    laid += 1
                    behind = {number for number, door in doors.items() if any(lies_in(door, area, width, height) for area in areas)}
                    if behind != BEHIND[room['Section_ID']] & doors.keys():
                        wrong += 1
                        print(f'{name} {number}, room {i}: the doors {sorted(behind)} lie behind the rail, in the plan {sorted(BEHIND[room["Section_ID"]] & doors.keys())}')
                if not laid:
                    wrong += 1
                    print(f'{name} {number}, room {i}: no template fits')
                ways += laid
    print(f'{floors} floors, {rooms} parted rooms laid in {ways} ways, {wrong} wrong')
    sys.exit(1 if wrong else 0)


if __name__ == '__main__':
    main()
