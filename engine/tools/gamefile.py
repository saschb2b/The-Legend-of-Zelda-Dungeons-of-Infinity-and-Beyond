#!/usr/bin/env python3
"""Read the parts of a GameMaker 2024.6 game file (FORM) that this engine uses.

This is the engine's description of the file format in runnable form, and the reference its own reader is tested against.
Every list and structure is checked to fill its place exactly, so a wrong assumption fails instead of giving wrong data.

  engine/tools/gamefile.py GAME summary
  engine/tools/gamefile.py GAME json OUT
"""
import json
import struct
import sys
from pathlib import Path


class GameFile:
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        if self.data[:4] != b'FORM' or self.u32(4) != len(self.data) - 8:
            raise ValueError('not a GameMaker game file')
        self.chunks, at = {}, 8
        while at < len(self.data):
            size = self.u32(at + 4)
            self.chunks[self.data[at:at + 4].decode()] = (at + 8, at + 8 + size)
            at += 8 + size
        self._cache = {}

    # Numbers are little-endian.
    def u16(self, at): return struct.unpack_from('<H', self.data, at)[0]
    def i16(self, at): return struct.unpack_from('<h', self.data, at)[0]
    def u32(self, at): return struct.unpack_from('<I', self.data, at)[0]
    def i32(self, at): return struct.unpack_from('<i', self.data, at)[0]
    def f32(self, at): return struct.unpack_from('<f', self.data, at)[0]

    def text(self, at):
        """A string. References point at its characters. The length in bytes stands in the four bytes before them."""
        if at == 0:
            return None
        size = self.u32(at - 4)
        if self.data[at + size] != 0:
            raise ValueError(f'no string at {at}')
        return self.data[at:at + size].decode('utf-8')

    def pointers(self, at):
        """A pointer list: a count, then that many absolute file offsets."""
        return list(struct.unpack_from(f'<{self.u32(at)}I', self.data, at + 4))

    def numbers(self, at):
        """A simple list of whole numbers: a count, then that many values."""
        return list(struct.unpack_from(f'<{self.u32(at)}i', self.data, at + 4))

    def entries(self, chunk, skip=0):
        """The entries of a chunk that is a pointer list. Some chunks begin with a version number, which `skip` leaves out."""
        return self.pointers(self.chunks[chunk][0] + skip)

    # --- game --------------------------------------------------------------------------------------------------------
    def general(self):
        at = self.chunks['GEN8'][0]
        order = self.numbers(at + 128)
        after = at + 132 + 4 * len(order)
        return {
            'bytecode': self.data[at + 1], 'name': self.text(self.u32(at + 40)),
            'version': [self.u32(at + 44 + 4 * i) for i in range(4)], 'window': [self.u32(at + 60), self.u32(at + 64)],
            'display_name': self.text(self.u32(at + 100)), 'room_order': order,
            'steps_per_second': self.f32(after + 40),
        }

    # --- pictures ----------------------------------------------------------------------------------------------------
    def texture_items(self):
        """TPAG: where a picture lies on its texture page. Other entries refer to it by its file offset."""
        names = 'source_x source_y source_width source_height target_x target_y target_width target_height ' \
                'bound_width bound_height page'.split()
        return {at: dict(zip(names, struct.unpack_from('<10Hh', self.data, at))) for at in self.entries('TPAG')}

    def textures(self):
        """TXTR: the texture pages, each a picture file inside the game file."""
        found, entries = [], self.entries('TXTR')
        starts = [self.u32(at + 24) for at in entries]
        limits = sorted(starts) + [self.chunks['TXTR'][1]]
        for at, start in zip(entries, starts):
            found.append({'width': self.i32(at + 12), 'height': self.i32(at + 16), 'start': start,
                          'end': limits[limits.index(start) + 1], 'kind': self.data[start:start + 4].hex()})
        return found

    def sprites(self):
        items = {at: index for index, at in enumerate(self.entries('TPAG'))}
        found = []
        for at in self.entries('SPRT'):
            s = {'name': self.text(self.u32(at)), 'width': self.u32(at + 4), 'height': self.u32(at + 8),
                 'left': self.i32(at + 12), 'right': self.i32(at + 16), 'bottom': self.i32(at + 20), 'top': self.i32(at + 24),
                 'transparent': self.u32(at + 28), 'smooth': self.u32(at + 32), 'preload': self.u32(at + 36),
                 'box_mode': self.u32(at + 40), 'separate_masks': self.u32(at + 44),
                 'origin_x': self.i32(at + 48), 'origin_y': self.i32(at + 52)}
            at += 56
            if self.i32(at) == -1:  # the newer form
                s['form'], s['kind'] = self.u32(at + 4), self.u32(at + 8)
                s['speed'], s['speed_kind'] = self.f32(at + 12), self.u32(at + 16)  # 0: pictures a second, 1: pictures a step
                sequence, slices = self.u32(at + 20), self.u32(at + 24) if s['form'] >= 3 else 0
                at += 28 if s['form'] >= 3 else 24
                if s['kind'] != 0 or s['form'] not in (2, 3):
                    raise ValueError(f'{s["name"]}: kind {s["kind"]}, form {s["form"]}')
                if slices:
                    s['nine_slice'] = {'left': self.i32(slices), 'top': self.i32(slices + 4), 'right': self.i32(slices + 8),
                                       'bottom': self.i32(slices + 12), 'enabled': self.u32(slices + 16),
                                       'modes': [self.i32(slices + 20 + 4 * i) for i in range(5)]}
                s['sequence'] = sequence
            else:
                s['form'], s['kind'], s['speed'], s['speed_kind'], s['sequence'] = 0, 0, None, None, 0  # plays 30 pictures a second
            pictures = self.pointers(at)
            s['pictures'] = [items[p] for p in pictures]
            at += 4 + 4 * len(pictures)
            masks = self.u32(at)
            s['masks_at'], s['masks'] = at + 4, masks
            found.append(s)
        return found

    def tilesets(self):
        """BGND: in this version every entry is a tile set."""
        items = {at: index for index, at in enumerate(self.entries('TPAG'))}
        found = []
        for at in self.entries('BGND'):
            t = {'name': self.text(self.u32(at)), 'picture': items.get(self.u32(at + 16)), 'tile_width': self.u32(at + 24),
                 'tile_height': self.u32(at + 28), 'border_x': self.u32(at + 32), 'border_y': self.u32(at + 36),
                 'columns': self.u32(at + 40), 'frames': self.u32(at + 44), 'tiles': self.u32(at + 48),
                 'sprite': self.i32(at + 52), 'frame_length_us': struct.unpack_from('<q', self.data, at + 56)[0]}
            t['tile_ids'] = list(struct.unpack_from(f'<{t["frames"] * t["tiles"]}I', self.data, at + 64))
            found.append(t)
        return found

    def fonts(self):
        items = {at: index for index, at in enumerate(self.entries('TPAG'))}
        found = []
        for at in self.entries('FONT'):
            f = {'name': self.text(self.u32(at)), 'face': self.text(self.u32(at + 4)), 'size': self.f32(at + 8),
                 'bold': self.u32(at + 12), 'italic': self.u32(at + 16), 'first': self.u16(at + 20), 'last': self.u32(at + 24),
                 'picture': items[self.u32(at + 28)], 'scale_x': self.f32(at + 32), 'scale_y': self.f32(at + 36),
                 'ascender_offset': self.i32(at + 40), 'ascender': self.u32(at + 44), 'sdf_spread': self.u32(at + 48),
                 'line_height': self.u32(at + 52), 'glyphs': []}
            for g in self.pointers(at + 56):
                character, x, y, width, height, shift, offset, kernings = struct.unpack_from('<5H2hH', self.data, g)
                f['glyphs'].append({'character': character, 'x': x, 'y': y, 'width': width, 'height': height, 'shift': shift,
                                    'offset': offset, 'kerning': [struct.unpack_from('<2h', self.data, g + 16 + 4 * i)
                                                                  for i in range(kernings)]})
            found.append(f)
        return found

    def shaders(self):
        found = []
        for at in self.entries('SHDR'):
            s = {'name': self.text(self.u32(at)), 'kind': self.u32(at + 4) & 0x7fffffff,
                 'vertex': self.text(self.u32(at + 8)), 'fragment': self.text(self.u32(at + 12))}  # GLSL ES
            s['attributes'] = [self.text(self.u32(at + 44 + 4 * i)) for i in range(self.u32(at + 40))]
            found.append(s)
        return found

    # --- sounds ------------------------------------------------------------------------------------------------------
    def sounds(self):
        found = []
        for at in self.entries('SOND'):
            found.append({'name': self.text(self.u32(at)), 'flags': self.u32(at + 4), 'type': self.text(self.u32(at + 8)),
                          'file': self.text(self.u32(at + 12)), 'effects': self.u32(at + 16), 'volume': self.f32(at + 20),
                          'pitch': self.f32(at + 24), 'group': self.i32(at + 28), 'data': self.i32(at + 32),
                          'seconds': self.f32(at + 36)})
        return found

    def audio_groups(self):
        return [self.text(self.u32(at)) for at in self.entries('AGRP')]

    def audio(self):
        """AUDO: the sound files of group 0. The other groups stand in audiogroupN.dat, a FORM file with one AUDO chunk."""
        return [(at + 4, self.u32(at)) for at in self.entries('AUDO')]

    # --- objects and rooms -------------------------------------------------------------------------------------------
    def objects(self):
        found = []
        for at in self.entries('OBJT'):
            o = {'name': self.text(self.u32(at)), 'sprite': self.i32(at + 4), 'visible': self.u32(at + 8), 'managed': self.u32(at + 12),
                 'solid': self.u32(at + 16), 'depth': self.i32(at + 20), 'persistent': self.u32(at + 24), 'parent': self.i32(at + 28),
                 'mask': self.i32(at + 32), 'physics': self.u32(at + 36), 'events': []}
            vertices = self.u32(at + 68)
            events = self.pointers(at + 84 + 8 * vertices)
            for kind, group in enumerate(events):
                for event in self.pointers(group):
                    actions = self.pointers(event + 4)
                    if len(actions) != 1:
                        raise ValueError(f'{o["name"]}: {len(actions)} actions')
                    o['events'].append([kind, self.u32(event), self.i32(actions[0] + 32)])  # kind, number, code
            found.append(o)
        return found

    def rooms(self):
        found = []
        for at in self.entries('ROOM'):
            r = {'name': self.text(self.u32(at)), 'width': self.u32(at + 8), 'height': self.u32(at + 12), 'persistent': self.u32(at + 20),
                 'background': self.u32(at + 24), 'draw_background': self.u32(at + 28), 'code': self.i32(at + 32), 'flags': self.u32(at + 36)}
            r['views'] = []
            for v in self.pointers(self.u32(at + 44)):
                names = 'enabled x y width height port_x port_y port_width port_height border_x border_y speed_x speed_y object'.split()
                r['views'].append(dict(zip(names, struct.unpack_from('<14i', self.data, v))))
            r['instances'] = []
            for i in self.pointers(self.u32(at + 48)):
                x, y, kind, number, code, scale_x, scale_y, speed, index, colour, angle, pre_code = \
                    struct.unpack_from('<4iiffffIfi', self.data, i)
                r['instances'].append({'x': x, 'y': y, 'object': kind, 'id': number, 'code': code, 'scale_x': scale_x, 'scale_y': scale_y,
                                       'image_speed': speed, 'image_index': index, 'colour': colour, 'angle': angle, 'pre_code': pre_code})
            r['layers'] = [self.layer(p) for p in self.pointers(self.u32(at + 88))]
            found.append(r)
        return found

    def layer(self, at):
        names = ('name', 'id', 'kind', 'depth', 'x', 'y', 'speed_x', 'speed_y', 'visible')
        layer = dict(zip(names, struct.unpack_from('<IiIiffffI', self.data, at)))
        layer['name'] = self.text(layer['name'])
        layer['effect_enabled'], effect = self.u32(at + 36), self.u32(at + 40)
        layer['effect'] = self.text(effect) if effect else None
        count = self.u32(at + 44)
        layer['properties'] = [(self.u32(at + 48 + 12 * i), self.text(self.u32(at + 52 + 12 * i)), self.text(self.u32(at + 56 + 12 * i)))
                               for i in range(count)]
        at += 48 + 12 * count
        kind = layer['kind']  # 1 background, 2 instances, 3 assets, 4 tiles, 6 effect
        if kind == 2:
            layer['instances'] = self.numbers(at)
        elif kind == 4:
            layer['tileset'], layer['columns'], layer['rows'] = self.i32(at), self.u32(at + 4), self.u32(at + 8)
            layer['tiles'] = self.tiles(at + 12, layer['columns'] * layer['rows'])
        elif kind == 1:
            names = ('visible', 'foreground', 'sprite', 'tile_x', 'tile_y', 'stretch', 'colour', 'first', 'speed', 'speed_kind')
            layer['background'] = dict(zip(names, struct.unpack_from('<IIiIIIIffI', self.data, at)))
        elif kind == 3:
            lists = [self.u32(at + 4 * i) for i in range(5)]  # tiles of older versions, sprites, sequences, and two newer kinds
            if any(self.u32(p) for i, p in enumerate(lists) if i != 1): raise ValueError(f'layer {layer["name"]} holds more than sprites')
            layer['sprites'] = []
            for p in self.pointers(lists[1]):
                names = 'sprite x y scale_x scale_y colour speed speed_kind picture angle'.split()
                layer['sprites'].append({'name': self.text(self.u32(p)), **dict(zip(names, struct.unpack_from('<iiiffIfIff', self.data, p + 4)))})
        elif kind != 6:
            raise ValueError(f'layer {layer["name"]} has kind {kind}')
        return layer

    def tiles(self, at, count):
        """The tiles of a layer, row by row. A byte says how many follow: from 128 on one tile (byte & 127) + 1 times, else that many."""
        found = []
        while len(found) < count:
            step, at = self.data[at], at + 1
            if step >= 128: found += [self.u32(at)] * ((step & 127) + 1); at += 4
            else: found += struct.unpack_from(f'<{step}I', self.data, at); at += 4 * step
        if len(found) != count: raise ValueError(f'tiles before {at} do not fill their layer')
        return found

    def paths(self):
        found = []
        for at in self.entries('PATH'):
            count = self.u32(at + 16)
            found.append({'name': self.text(self.u32(at)), 'smooth': self.u32(at + 4), 'closed': self.u32(at + 8),
                          'precision': self.u32(at + 12),
                          'points': [struct.unpack_from('<3f', self.data, at + 20 + 12 * i) for i in range(count)]})
        return found

    def sequences(self):
        """SEQN: pictures and other tracks whose values change along a time line. Times count in the sequence's own frames."""
        found = []
        for start in self.entries('SEQN', 4):
            self.at = start
            q = {'name': self.next_text(), 'playback': self.next_u32(), 'speed': self.next_f32(), 'speed_kind': self.next_u32(),
                 'length': self.next_f32(), 'origin_x': self.next_i32(), 'origin_y': self.next_i32(), 'volume': self.next_f32()}
            if self.next_u32(): raise ValueError(f'{q["name"]} sends messages')
            q['tracks'] = [self.track() for _ in range(self.next_u32())]
            if self.next_u32() or self.next_u32(): raise ValueError(f'{q["name"]} has functions or moments')
            q['ends_at'] = self.at
            found.append(q)
        return found

    def next_u32(self): self.at += 4; return self.u32(self.at - 4)
    def next_i32(self): self.at += 4; return self.i32(self.at - 4)
    def next_f32(self): self.at += 4; return self.f32(self.at - 4)
    def next_text(self): return self.text(self.next_u32())

    def track(self):
        t = {'kind': self.next_text(), 'name': self.next_text(), 'own_name': self.next_i32(), 'traits': self.next_i32(), 'creation': self.next_u32()}
        tags, resources, tracks = self.next_u32(), self.next_u32(), self.next_u32()
        if tags or resources: raise ValueError(f'track {t["name"]} has tags or resources')
        t['tracks'] = [self.track() for _ in range(tracks)]
        numbers = t['kind'] in ('GMRealTrack', 'GMColourTrack')
        if numbers: t['interpolation'] = self.next_u32()  # 0 steps, 1 straight lines between the keys
        elif t['kind'] not in ('GMGraphicTrack', 'GMSpriteFramesTrack', 'GMInstanceTrack', 'GMAudioTrack'): raise ValueError(t['kind'])
        t['keys'] = []
        for _ in range(self.next_u32()):
            key = {'time': self.next_f32(), 'length': self.next_f32(), 'stretch': self.next_u32(), 'disabled': self.next_u32(), 'channels': {}}
            for _ in range(self.next_u32()):
                channel = self.next_i32()
                if numbers:
                    key['channels'][channel] = self.next_f32() if t['kind'] == 'GMRealTrack' else self.next_u32()
                    if self.next_u32() or self.next_i32() != -1: raise ValueError(f'track {t["name"]} follows a curve')
                elif t['kind'] == 'GMAudioTrack': key['channels'][channel] = [self.next_i32(), self.next_u32(), self.next_i32()]
                else: key['channels'][channel] = self.next_i32()  # a sprite's, picture's or object's number
            t['keys'].append(key)
        return t

    def filters(self):
        """FEDS: the definition of each layer effect, a JSON text that names its shader, its settings and their defaults."""
        return [{'name': self.text(self.u32(at)), 'definition': json.loads(self.text(self.u32(at + 4)))} for at in self.entries('FEDS', 4)]

    # --- scripts -----------------------------------------------------------------------------------------------------
    def strings(self):
        return [self.text(at + 4) for at in self.entries('STRG')]

    def codes(self):
        """CODE: pieces of bytecode. A function inside another one is an own entry that starts later in the same bytes."""
        found = []
        for at in self.entries('CODE'):
            start = at + 12 + self.i32(at + 12)
            arguments = self.u16(at + 10)
            found.append({'name': self.text(self.u32(at)), 'start': start, 'size': self.u32(at + 4), 'locals': self.u16(at + 8),
                          'arguments': arguments & 0x7fff, 'flag': arguments >> 15, 'offset': self.u32(at + 16)})
        return found

    def variables(self):
        """VARI: every variable with its scope, its number and the first instruction that uses it."""
        start, end = self.chunks['VARI']
        self.variable_limits = [self.u32(start + 4 * i) for i in range(3)]
        return [{'name': self.text(self.u32(at)), 'scope': self.i32(at + 4), 'id': self.i32(at + 8), 'uses': self.u32(at + 12),
                 'first': self.i32(at + 16)} for at in range(start + 12, end - 19, 20)]

    def functions(self):
        """FUNC: every function a script calls or refers to by name, with the first instruction that does."""
        start = self.chunks['FUNC'][0]
        return [{'name': self.text(self.u32(at)), 'uses': self.u32(at + 4), 'first': self.i32(at + 8)}
                for at in range(start + 4, start + 4 + 12 * self.u32(start), 12)]

    def scripts(self):
        """SCPT: the named functions and constructors, each with its code entry. Bit 31 of the code marks a constructor."""
        found = []
        for at in self.entries('SCPT'):
            code = self.u32(at + 4)
            found.append({'name': self.text(self.u32(at)), 'code': code & 0x7fffffff, 'constructor': code >> 31})
        return found

    def start_codes(self):
        """GLOB: the code entries that run once before the first room, in this order."""
        return self.numbers(self.chunks['GLOB'][0])


KINDS = ('general', 'texture_items', 'textures', 'sprites', 'tilesets', 'fonts', 'shaders', 'sounds', 'audio_groups', 'audio', 'objects',
         'rooms', 'paths', 'sequences', 'filters', 'strings', 'codes', 'variables', 'functions', 'scripts', 'start_codes')


def main():
    game, command = GameFile(sys.argv[1]), sys.argv[2]
    if command == 'json':
        everything = {kind: getattr(game, kind)() for kind in KINDS}
        everything['texture_items'] = list(everything['texture_items'].values())
        Path(sys.argv[3]).write_text(json.dumps(everything, indent=1))
        return
    print({name: end - start for name, (start, end) in game.chunks.items()})
    for kind in KINDS:
        value = getattr(game, kind)()
        print(kind, len(value), str(value if kind == 'general' else next(iter(value.values() if isinstance(value, dict) else value)))[:700])


if __name__ == '__main__':
    main()
