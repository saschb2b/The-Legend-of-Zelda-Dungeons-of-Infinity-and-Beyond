#!/usr/bin/env python3
"""Write the original tables once, from the known 1.1.6 game file. See game/base/README.md."""
import hashlib
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from asset_names import names_of
from gamefile import GameFile

ORIGINAL = 'd1c7f76420650d27d1abd6003657e81841efe5c28d35f012166a3ec4b981c047'


def checksum(data):
    return hashlib.sha256(data).hexdigest()


def word(value):
    if value is None: return '-'
    if isinstance(value, float):
        if value.is_integer(): return format(value, '.0f')
        # The shortest number with the same bits when read as a float.
        for digits in range(1, 10):
            text = format(value, f'.{digits}g')
            if struct.pack('<f', float(text)) == struct.pack('<f', value): return text
    text = str(value)
    if not text or '#' in text or any(c.isspace() for c in text) or text == '-':
        raise ValueError(f'not one word: {value!r}')
    return text


def row(label, *values):
    return ' '.join([label, *map(word, values)])


def fields(entry, keys):
    return [entry[key] for key in keys.split()]


def sheet(data, start, end):
    """Stop after the CRC of IEND. The last page has different padding in another package."""
    at = start + 8
    while at + 12 <= end:
        kind = data[at + 4:at + 8]
        at += 12 + struct.unpack_from('>I', data, at)[0]
        if kind == b'IEND' and at <= end: return data[start:at]
    raise ValueError('incomplete PNG')


def settings(game):
    general = game.general()
    yield row('game', general['name'])
    yield '  title ' + general['display_name']
    yield row('  version', *general['version'])
    yield row('  window', *general['window'])
    yield row('  steps', general['steps_per_second'])
    yield row('  rooms', *general['room_order'])
    yield row('  last_instance', game.u32(game.chunks['GEN8'][0] + 12))
    yield row('  bytecode', general['bytecode'])
    for item in game.shaders(): yield row('shader', item['name'])
    for item in game.filters(): yield row('filter', item['name'])


def rectangles(game):
    for i, t in enumerate(game.textures()):
        data = sheet(game.data, t['start'], t['end'])
        yield row('sheet', i, len(data), checksum(data))
    yield '# Number, sheet, source x y w h, target x y w h, full width and height'
    for i, item in enumerate(game.texture_items().values()):
        yield row('rect', i, *fields(item, 'page source_x source_y source_width source_height target_x target_y target_width target_height bound_width bound_height'))


def sprites(game):
    for s in game.sprites():
        yield row('sprite', s['name'])
        yield row('  size', s['width'], s['height'])
        yield row('  origin', s['origin_x'], s['origin_y'])
        yield row('  box', *fields(s, 'left top right bottom'))
        yield row('  speed', s['speed'], s['speed_kind'])
        yield row('  flags', *fields(s, 'transparent smooth preload box_mode separate_masks'))
        if 'nine_slice' in s:
            n = s['nine_slice']
            yield row('  slices', *fields(n, 'left top right bottom'), *n['modes'], n['enabled'])
        for i in range(0, len(s['pictures']), 16):
            yield row('  frames', *s['pictures'][i:i + 16])
        if s['masks']:
            size = s['masks'] * ((s['right'] - s['left'] + 8) // 8) * (s['bottom'] - s['top'] + 1)
            yield row('  masks', s['masks'], checksum(game.data[s['masks_at']:s['masks_at'] + size]))


def tilesets(game):
    for t in game.tilesets():
        yield row('tileset', t['name'])
        yield row('  picture', t['picture'], t['sprite'])
        yield row('  size', *fields(t, 'tile_width tile_height border_x border_y columns tiles'))
        yield row('  timing', t['frames'], t['frame_length_us'])
        for i in range(t['tiles']):
            frames = t['tile_ids'][i * t['frames']:(i + 1) * t['frames']]
            if any(frame != i for frame in frames): yield row('  animate', i, *frames)


def fonts(game):
    for font in game.fonts():
        yield row('font', font['name'])
        yield row('  face', *fields(font, 'face size bold italic'))
        yield row('  range', font['first'], font['last'])
        yield row('  picture', *fields(font, 'picture scale_x scale_y'))
        yield row('  metrics', *fields(font, 'ascender_offset ascender sdf_spread line_height'))
        for glyph in font['glyphs']:
            yield row('  glyph', *fields(glyph, 'character x y width height shift offset'))
            for pair in glyph['kerning']: yield row('    kern', *pair)


def sounds(game):
    groups = game.audio_groups()
    for name in groups: yield row('group', name)
    for i, (start, size) in enumerate(game.audio()):
        yield row('audio', i, size, checksum(game.data[start:start + size]))
    for sound in game.sounds():
        yield row('sound', sound['name'])
        yield row('  file', *fields(sound, 'file type flags effects'))
        yield row('  group', groups[sound['group']], sound['data'])
        yield row('  volume', sound['volume'])
        yield row('  pitch', sound['pitch'])
        yield row('  seconds', sound['seconds'])


def objects(game):
    codes, objects, sprites = game.codes(), game.objects(), game.sprites()
    for obj in objects:
        yield row('object', obj['name'])
        if obj['sprite'] >= 0: yield row('  sprite', sprites[obj['sprite']]['name'])
        if obj['parent'] >= 0: yield row('  parent', objects[obj['parent']]['name'])
        if not obj['visible']: yield '  invisible'
        if obj['persistent']: yield '  persistent'
        if (obj['managed'], obj['solid'], obj['depth'], obj['mask'], obj['physics']) != (1, 0, 0, -1, 0):
            raise ValueError(obj['name'])
        for kind, number, code in obj['events']:
            yield row('  event', kind, number, None if code < 0 else codes[code]['name'])


def rooms(game):
    codes, objects = game.codes(), game.objects()
    for room in game.rooms():
        yield row('room', room['name'])
        yield row('  width', room['width'])
        yield row('  height', room['height'])
        yield row('  flags', *fields(room, 'flags persistent background draw_background'))
        if room['code'] >= 0: yield row('  create', codes[room['code']]['name'])
        for i, v in enumerate(room['views']):
            yield row('  view', i, *fields(v, 'x y width height port_width port_height enabled port_x port_y border_x border_y speed_x speed_y object'))
        for inst in room['instances']:
            yield row('  instance', inst['id'], objects[inst['object']]['name'],
                      *fields(inst, 'x y code scale_x scale_y image_speed image_index colour angle pre_code'))
        for layer in room['layers']:
            yield row('  layer', *fields(layer, 'name id kind depth x y speed_x speed_y visible effect_enabled effect'))
            for prop in layer['properties']: yield row('    property', *prop)
            if 'background' in layer:
                yield row('    background', *fields(layer['background'], 'visible foreground sprite tile_x tile_y stretch colour first speed speed_kind'))
            if layer.get('instances'): yield row('    instances', *layer['instances'])
            for s in layer.get('sprites', []):
                yield row('    sprite', *fields(s, 'name sprite x y scale_x scale_y colour speed speed_kind picture angle'))
            if 'tiles' in layer:
                if any(layer['tiles']): raise ValueError(layer['name'])
                yield row('    grid', *fields(layer, 'tileset columns rows'), 0)


def paths(game):
    for path in game.paths():
        yield row('path', path['name'])
        yield row('  shape', *fields(path, 'smooth closed precision'))
        for point in path['points']: yield row('  point', *point)


def track(t, indent):
    yield row(indent + 'track', *fields(t, 'kind name own_name traits creation'))
    if 'interpolation' in t: yield row(indent + '  interpolation', t['interpolation'])
    for child in t['tracks']: yield from track(child, indent + '  ')
    for key in t['keys']:
        yield row(indent + '  key', *fields(key, 'time length stretch disabled'), *(v for pair in key['channels'].items() for v in pair))
    yield indent + 'end'


def sequences(game):
    for q in game.sequences():
        yield row('sequence', q['name'])
        yield row('  playback', *fields(q, 'playback speed speed_kind length'))
        yield row('  origin', q['origin_x'], q['origin_y'])
        yield row('  volume', q['volume'])
        for t in q['tracks']: yield from track(t, '  ')


def main(original, out):
    game = GameFile(original)
    if checksum(game.data) != ORIGINAL: sys.exit('Expected the original game.droid of 1.1.6')
    if names_of(game) != json.loads((Path(__file__).resolve().parents[2] / 'game/names.json').read_text(encoding='utf-8')):
        sys.exit('The asset numbers differ from game/names.json')
    out.mkdir(parents=True, exist_ok=False)
    for table in (settings, rectangles, sprites, tilesets, fonts, sounds, objects, rooms, paths, sequences):
        data = '\n'.join(table(game)) + '\n'
        (out / (table.__name__ + '.txt')).write_bytes(data.encode('utf-8'))
        print(f'{table.__name__}: {len(data.encode("utf-8"))} bytes')


if __name__ == '__main__':
    if len(sys.argv) != 3: sys.exit('base.py GAME_FILE NEW_FOLDER')
    main(Path(sys.argv[1]), Path(sys.argv[2]))
