"""Look for names in the game's scripts that nothing defines. Typing errors in GML show only when the line runs.

  check_source.py GAME_FOLDER --original GAME_FILE [--functions FILE.json] [--unused]

Reports functions that nobody defines, variables that nobody sets, pictures, sounds and objects that don't exist, members that an
enum lacks, functions defined twice, calls with more arguments than a function takes. `--functions` names a JSON file whose keys are
the engine's functions. Without it, unknown functions are listed as such.
"""
import argparse
import collections
import json
import re
import sys
from pathlib import Path

import gamefile
import gml

BUILT_IN = set('''x y xprevious yprevious xstart ystart hspeed vspeed direction speed friction gravity gravity_direction id object_index
sprite_index sprite_width sprite_height sprite_xoffset sprite_yoffset image_index image_speed image_number image_xscale image_yscale image_angle
image_alpha image_blend mask_index depth layer visible solid persistent alarm bbox_left bbox_right bbox_top bbox_bottom path_index path_position
path_speed path_scale path_orientation path_endaction path_positionprevious in_sequence sequence_instance timeline_index timeline_position
self other global all noone true false undefined pi infinity NaN argument argument_count room room_width room_height room_speed room_persistent
room_first room_last fps fps_real delta_time current_time current_year current_month current_day current_weekday current_hour current_minute
current_second score lives health mouse_x mouse_y mouse_button mouse_lastbutton keyboard_key keyboard_lastkey keyboard_lastchar keyboard_string
view_enabled view_current view_visible view_camera view_wport view_hport view_xport view_yport view_surface_id background_colour background_color
background_showcolour application_surface async_load event_data os_type os_device os_version os_browser browser_width browser_height
event_type event_number event_object working_directory program_directory temp_directory game_id game_display_name game_project_name game_save_id display_aa webgl_enabled debug_mode
GM_version GM_build_date GM_runtime_version GM_build_type instance_count instance_id cursor_sprite gamemaker_pro iap_data
_GMLINE_ _GMFILE_ _GMFUNCTION_ audiogroup_default'''.split())
# fields that come from the dungeon plans and room templates, which the scripts read as JSON
FROM_DATA = set('''Rooms Doors Sections Spikes Stairs Holes Pit Carpets CarpetsFull ExtraCeilings Water WallsUpper WallsLower WallsCommon LowerFloor
FloorObjs OutOfBounds RoomTransformationsAllowed SizeIndex SplitConnections Split_MainSectionIDs ZoneCodes Zones DoorCode Objs PotTreasures
RoomTemplate SpecialItem SpecialObjSection PackPoints Levels Item LimitMin LimitStart Section_Color gid id name value type properties rotation
width height'''.split())
CONSTANT = re.compile(r'(c|fa|vk|gp|bm|ev|os|mb|cr|tf|pr|dll|ty|buffer|audio|ds_type|gamepad|browser|device|display|timezone|vertex|cull|cmpfunc|'
                      r'path_action|audiogroup|tm|spritespeed|seqplay|seqdir|text_type|layerelementtype|asset|lighttype|matrix|video_status|achievement|of|time_source|'
                      r'kbv|leaderboard|surface|phy|m|animcurvetype|nineslice|tile|bboxmode|bboxkind|effect|ef|gpu|stencilop|pt|ps)_\w+$')


class Reader:
    """Walks through one file and notes what it defines and uses."""

    def __init__(self, where, facts):
        self.where, self.facts, self.locals = where, facts, [set()]

    def place(self, node):
        text = self.facts.texts[self.where]
        return f'{self.where}:{text.count(chr(10), 0, node.at) + 1}'

    def names_in(self, node, found):
        """The local names of a function: `var` counts for the whole function in GameMaker."""
        if isinstance(node, (list, tuple)):
            for part in node: self.names_in(part, found)
        elif isinstance(node, gml.Node):
            if node.kind == 'var': found.update(name for name, _ in node.parts[0])
            if node.kind == 'try' and node.parts[1]: found.add(node.parts[1][0])
            if node.kind != 'function': self.names_in(node.parts, found)

    def file(self, tree):
        self.names_in(tree.parts, self.locals[0])
        self.walk(tree)

    def walk(self, node):
        if isinstance(node, (list, tuple)):
            for part in node: self.walk(part)
            return
        if not isinstance(node, gml.Node): return
        kind, facts = node.kind, self.facts
        if kind == 'function':
            name, wanted, parent, constructor, body = node.parts
            if name:
                if name in facts.functions and len(self.locals) == 1: facts.report('defined twice', name, self.place(node))
                facts.functions.setdefault(name, (len(wanted), 'argument' in repr(body), self.where))
                facts.set.add(name)
            scope = {n for n, _ in wanted}
            self.names_in(body, scope)
            for _, default in wanted: self.walk(default)
            self.locals.append(scope); self.walk(parent); self.walk(body); self.locals.pop()
        elif kind == 'enum':
            facts.enums[node.parts[0]] = {n for n, _ in node.parts[1]}
            for _, value in node.parts[1]: self.walk(value)
        elif kind in ('var', 'static'):
            for name, value in node.parts[0]:
                if kind == 'static': facts.set.add(name); self.locals[-1].add(name)
                self.walk(value)
        elif kind == 'globalvar': facts.set.update(node.parts[0])
        elif kind == 'struct':
            for name, value in node.parts[0]: facts.set.add(name); self.walk(value)
        elif kind == 'set':
            _, target, value = node.parts
            if target.kind == 'name' and not self.known(target.parts[0]): facts.set.add(target.parts[0])
            elif target.kind == 'dot': facts.set.add(target.parts[1]); self.walk(target.parts[0])
            else:
                while target.kind == 'at':
                    self.walk(target.parts[2]); target = target.parts[1]
                    if target.kind == 'name' and not self.known(target.parts[0]): facts.set.add(target.parts[0])
                    elif target.kind == 'dot': facts.set.add(target.parts[1])
                self.walk(target)
            self.walk(value)
        elif kind in ('call', 'new'):
            what, given = node.parts[0], node.parts[1]
            if what.kind == 'name' and not self.known(what.parts[0]): facts.calls.append((what.parts[0], len(given), self.place(node)))
            else: self.walk(what)
            for part in given: self.walk(part)
            if what.kind == 'name' and what.parts[0] in ('variable_struct_set', 'variable_instance_set', 'variable_global_set', 'struct_set') and len(given) > 1:
                for part in given[:2]:
                    if part.kind == 'text': facts.set.add(part.parts[0])
        elif kind == 'dot':
            who, name = node.parts
            if who.kind == 'name': facts.members.append((who.parts[0], name, self.place(node), self.known(who.parts[0])))
            else: self.walk(who); facts.reads.append((name, self.place(node), True))
        elif kind == 'name':
            if not self.known(node.parts[0]): facts.reads.append((node.parts[0], self.place(node), False))
        else: self.walk(node.parts)

    def known(self, name):
        return name in self.locals[-1]


class Facts:
    def __init__(self):
        self.texts, self.functions, self.set, self.enums = {}, {}, set(), {}
        self.calls, self.reads, self.members, self.troubles = [], [], [], collections.defaultdict(lambda: collections.defaultdict(list))

    def report(self, kind, name, place): self.troubles[kind][name].append(place)


def texts_of(folder):
    """{name to show: text} for every script and event"""
    return {str(p.relative_to(folder)): p.read_text(encoding='utf-8') for part in ('scripts', 'objects') for p in sorted((folder / part).rglob('*.gml'))}


def names_of(path, folder):
    """The names of everything that isn't a script: in the original and in what we add."""
    game, names = gamefile.GameFile(path), {}
    for kind in ('sprites', 'objects', 'rooms', 'sounds', 'fonts', 'shaders', 'paths', 'sequences', 'tilesets'):
        for item in getattr(game, kind)(): names[item['name']] = kind[:-1]
    for line in (folder / 'additions.txt').read_text().splitlines():
        words = line.split()
        if words and words[0] in ('sprite', 'sound', 'shader', 'object', 'room'): names.setdefault(words[1], words[0])
    return game, names


def main():
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument('folder', type=Path); options.add_argument('--original', type=Path, required=True)
    options.add_argument('--functions', type=Path); options.add_argument('--unused', action='store_true')
    options = options.parse_args()
    game, assets = names_of(options.original, options.folder)
    facts = Facts(); facts.texts = texts_of(options.folder)
    ours = json.loads(options.functions.read_text()) if options.functions else {}
    old = {name.removeprefix('gml_Script_') for name in (s['name'] for s in game.scripts())} if hasattr(game, 'scripts') else set()
    macros, trees = {}, {}
    for name, text in facts.texts.items(): gml.read_macros(text, macros, name)
    for name, text in facts.texts.items():
        try: trees[name] = gml.parse(text, macros, name)
        except gml.Trouble as trouble: facts.report('unreadable', str(trouble), name)
    for name, tree in trees.items(): Reader(name, facts).file(tree)
    library = lambda name: name in ours or name in BUILT_IN
    for name, count, place in facts.calls:
        if name in facts.functions:
            most, open_end, _ = facts.functions[name]
            if count > most and not open_end: facts.report('too many arguments', name, place)
        elif name in old: facts.report('only in the original', name, place)
        elif not library(name) and name not in facts.set: facts.report('unknown function', name, place)
    everything = FROM_DATA | facts.set | set(facts.functions) | set(assets) | set(facts.enums) | BUILT_IN | old
    for name, place, member in facts.reads:
        if name not in everything and not library(name) and not CONSTANT.match(name): facts.report('never set', name, place)
    for who, name, place, local in facts.members:
        if not local and who in facts.enums:
            if name not in facts.enums[who]: facts.report('not in the enum', f'{who}.{name}', place)
            continue
        if not local and who not in everything: facts.report('never set', who, place)
        if name not in everything: facts.report('never set', f'.{name}', place)
    if options.unused:
        used = {n for n, *_ in facts.calls} | {n for n, *_ in facts.reads} | {m[1] for m in facts.members}
        for name, (_, _, where) in facts.functions.items():
            if name not in used and not any(f'"{name}"' in text for text in facts.texts.values()): facts.report('unused function', name, where)
    for kind, found in sorted(facts.troubles.items()):
        print(f'{kind}: {len(found)}')
        for name, places in sorted(found.items()): print(f'  {name:42} {len(places):4}  {", ".join(places[:3])}')
    print(f'{len(trees)} texts, {len(facts.functions)} functions, {len(facts.enums)} enums, {len(macros)} macros')
    return any(kind not in ('only in the original', 'unused function') for kind in facts.troubles)


if __name__ == '__main__':
    sys.exit(main())
