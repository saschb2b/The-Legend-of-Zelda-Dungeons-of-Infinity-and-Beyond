"""Read the room templates and floor plans in game/base. See rooms/README.md."""
import json

# Array indices in __RoomTemplates.gml and __Dungeon.gml. Empty groups still count.
SIZES = '1x1 1x2 2x1'
GROUPS = {
    'Main_Upper': '1x1 1x2',
    'Main_Lower': '1x1 1x2',
    'Stairs': SIZES,
    'Jails': SIZES,
    'Village': 'Main House Maze Exit',
    'Mines': 'Main House',
    'Obstacles': 'Blocks MovingFloors SpikeBlocks',
    'Sections': SIZES,
    'Special': 'Fairy Shop GemPond Treasure TreasureLarge Rupee Gem Kinstone',
    'Other': 'Boss Start Unique Save',
}
PLANS = 'Castle CastleBasement CastleJails CatacombsSewers BossesRuins Aghanim Special'.split()
# RoomTemplates_Load asks even for lists that have no objects.
LISTS = {
    'Main_Upper': 'Carpets Water CarpetsFull Spikes WallsUpper ExtraCeilings OutOfBounds Doors SplitConnections',
    'Main_Lower': 'Carpets Water CarpetsFull Spikes WallsUpper OutOfBounds Doors WallsLower LowerFloor SplitConnections',
    'Stairs': 'Water Spikes WallsUpper OutOfBounds Doors WallsLower LowerFloor WallsCommon Stairs',
    'Jails': 'WallsUpper OutOfBounds Objs Doors',
    'Village': 'Holes FloorObjs Objs Water WallsUpper ExtraCeilings OutOfBounds Doors WallsLower LowerFloor WallsCommon Pit',
    'Mines': 'Pit Holes FloorObjs Objs Water WallsUpper OutOfBounds Doors WallsLower LowerFloor WallsCommon Stairs',
    'Obstacles': 'FloorObjs Water CarpetsFull Spikes WallsUpper Doors WallsLower WallsCommon Pit Holes',
    'Sections': 'Holes Water Spikes WallsUpper OutOfBounds Doors WallsLower LowerFloor WallsCommon Pit',
    'Special': 'FloorObjs Objs Water WallsUpper OutOfBounds Doors WallsLower LowerFloor',
    'Other': 'Pit Holes FloorObjs Objs Water WallsUpper ExtraCeilings OutOfBounds Doors WallsLower LowerFloor WallsCommon Stairs',
}
REWARDS = 'Altars Kinstones Monuments Torches Crystals PotTreasures Treasures Pots'
SECTIONS = {
    'Main_Upper': 'SectionArea Enemies SectionWalls MovingSpikeBlocks RollingSpikes GuruBars Jails Zones ' + REWARDS,
    'Main_Lower': 'Enemies MovingSpikeBlocks GuruBars Zones ' + REWARDS,
    'Stairs': 'Enemies MovingSpikeBlocks Zones ' + REWARDS,
    'Jails': 'Jails Zones Altars Kinstones Monuments Torches PotTreasures Treasures Pots Enemies',
    'Obstacles': 'Enemies MovingSpikeBlocks RollingSpikes GuruBars Zones ' + REWARDS,
    'Sections': 'SectionArea Enemies SectionWalls MovingSpikeBlocks RollingSpikes GuruBars ' + REWARDS,
}
OBJECT = dict(visible=True, type='', rotation=0, name='')
PLAN_ROOM = dict(GridW=1, GridH=1, Template=-1, Lighting=0, Section_ID=0, Section_WallType=0, Section_Color=0,
                 SpecialObj=0, SpecialObjSection=0, Warp_DestRoomIndex=-1, WarpDest_WarpRoomIndex=-1, Warp_DestGridPosition=-1)
DOOR = dict(Level='Upper', Status=0)


def room_groups(base):
    for kind, groups in GROUPS.items():
        yield kind, [base / 'rooms' / kind / f'{i}-{name}' for i, name in enumerate(groups.split())]


def mask(doors, transform):
    """GetTransformedDoorPosition counts clockwise on a clock face, once per level."""
    result = 0
    for door in doors:
        p = door['Position']
        pos = (p, -p, 6 - p, 6 + p, p + 3, p - 3, 3 - p, 9 - p)[transform]
        result |= 1 << ((pos - 1) % 12 + (12 if p > 12 else 0))
    return result


def overlaps(door, zone):
    return all(door[k] < zone[k] + zone[size] and zone[k] < door[k] + door[size] for k, size in (('x', 'width'), ('y', 'height')))


def codes(room, kind):
    """RoomTemplates_Parse_GenerateDoorCodes. Each section has space for four zones."""
    doors = room['Doors']
    allowed = room['RoomTransformationsAllowed']
    if kind in (*SECTIONS, 'Special'):
        room['DoorCode'] = [mask(doors, t) if ok else 0 for t, ok in enumerate(allowed)]
    if 'Zones' in SECTIONS.get(kind, ''):
        rows = []
        for n in room.get('Split_MainSectionIDs', [0]):
            zones = room['Sections'][n]['Zones']
            rows.append([[d for d in doors if overlaps(d, z)] for z in zones] + [[]] * (4 - len(zones)))
        room['ZoneCodes'] = [[[mask(group, t) if ok else 0 for group in row] for row in rows] for t, ok in enumerate(allowed)]


def properties(values):
    def kind(name, value):
        if name in ('Room', 'House'):
            return 'object'
        if name == 'LightStrength':
            return 'float'
        return 'string' if isinstance(value, str) else 'int'
    return [dict(type=kind(k, v), value=v, name=k) for k, v in sorted(values.items())]


def room(source, kind):
    def objects(part, names):
        result = {}
        for name in names.split():
            result[name] = []
            for item in part.pop(name, []):
                props = {'Room': source['id'], **item.pop('properties', {})}
                result[name].append({**OBJECT, **item, 'properties': properties(props)})
        return result

    sections = [{} for _ in range(31)]
    for key, part in source.pop('Sections', {}).items():
        if key not in map(str, range(31)):
            raise ValueError(f'no section {key}')
        sections[int(key)] = part
    for i, part in enumerate(sections):
        sections[i] = objects(part, SECTIONS.get(kind, ''))
        if part:
            raise ValueError(f'unknown section lists {list(part)}')
    result = objects(source, LISTS[kind])
    result.update(OBJECT)
    result.update(source)
    result['Sections'] = sections
    result['SizeIndex'] = ((256, 256), (256, 512), (512, 256), (512, 512)).index((source['width'], source['height']))
    result.setdefault('RoomTransformationsAllowed', [True] * 8)
    if 'properties' in source:
        result['properties'] = properties(source['properties'])
    if kind in ('Main_Upper', 'Main_Lower'):
        result.setdefault('Split_MainSectionIDs', [0] * 5)
    codes(result, kind)
    return result


def plan(source):
    rooms = []
    for item in source['Rooms']:
        r = {**PLAN_ROOM, **item}
        r.update(x=r['GridX'] * 256, y=r['GridY'] * 256, width=r['GridW'] * 256, height=r['GridH'] * 256)
        r['Doors'] = [{**DOOR, **d} for d in item.get('Doors', [])]
        rooms.append(r)
    return {'Rooms': rooms}


def group(folder, expand):
    items = []
    for index, path in enumerate(sorted(folder.glob('*.json'))):
        if path.name != f'{index:03}.json':
            raise ValueError(f'{path}: expected {index:03}.json')
        try:
            items.append(expand(json.loads(path.read_bytes())))
        except (ValueError, KeyError, TypeError, IndexError) as error:
            raise ValueError(f'{path}: {error}') from error
    return items


def read(base, name):
    if name == 'data_d':
        return [group(base / 'plans' / key, plan) for key in PLANS]
    return [[group(path, lambda data: room(data, kind)) for path in paths] for kind, paths in room_groups(base)]
