"""The names that a script can use without defining them: the game's assets, GameMaker's own variables and its constants."""
import fnmatch
import re
from pathlib import Path

import additions
import kinds


# Kinds of assets in names.json and what a reference to one of them is called in script/value.h.
THINGS = {'objects': 'kObject', 'sprites': 'kSprite', 'sounds': 'kSound', 'rooms': 'kRoom', 'paths': 'kPath', 'fonts': 'kFont', 'shaders': 'kShader',
          'sequences': 'kSequence', 'tilesets': 'kTileset'}


class Asset:
    __slots__ = ('name', 'thing', 'number')

    def __init__(self, name, thing, number):
        self.name, self.thing, self.number = name, thing, number


class Names:
    """What the original game file and our additions hold. `known` is what tools/asset_names.py finds in the game file. `libraries` and
    `leave_out` are patterns for scripts that stay there, those of a library only as long as game/ has none of the same name."""

    def __init__(self, known, additions_file=None, libraries=(), leave_out=()):
        entries = additions.read(additions_file) if additions_file else []
        for kind, name, _, _ in entries:
            if kind + 's' in THINGS and name not in known[kind + 's']:
                known[kind + 's'].append(name)
        self.assets = {name: Asset(name, THINGS[kind], number) for kind in THINGS for number, name in enumerate(known[kind])}
        self.objects = known['objects']
        self.audio_groups = {name: number for number, name in enumerate(known['audio_groups'])}
        self.libraries, self.leave_out = libraries, leave_out
        self.left_out = {name for name in known['scripts'] if self.is_left_out(name)}
        self.used_outside = set()  # every word in the scripts that are left out. Those of a library can be missing
        self.start_codes = {name: f'gml_GlobalScript_{name}' for name in known['start_codes']}

    def is_left_out(self, name, is_ours=False):
        patterns = self.leave_out if is_ours else [*self.libraries, *self.leave_out]
        return any(fnmatch.fnmatchcase(name, pattern) for pattern in patterns)

    def instance(self, number):
        """An instance that stands in a room of the original from the start."""
        return Asset(f'inst_{number}', 'kInstance', number)


# --- GameMaker's own variables -------------------------------------------------------------------------------------------------------


class Own:
    """A variable of an instance, or one that belongs to nobody.

    `field` is its place in InstanceFields and `type` how it lies there, if scripts read it without a function.
    `write` says how it is changed: '=' for the field itself, 'note WHAT' if the world has to hear of it, a method of Motion, 'call' for a
    function, or nothing at all."""
    __slots__ = ('name', 'kinds', 'field', 'type', 'write', 'of_instance', 'length')

    def __init__(self, name, answer, field, type, write, of_instance, length=0):
        self.name, self.kinds, self.field, self.type = name, kinds.of(answer), field, type
        self.write, self.of_instance, self.length = write, of_instance, length


def own_variables():
    found = {}

    def add(names, answer, type='', write='', of_instance=True, length=0):
        for name in names.split():
            name, _, field = name.partition('=')
            found[name] = Own(name, answer, (field or name) if type else '', type, write, of_instance, length)

    add('x y', 'R', 'float', 'note kMoved')
    add('xstart ystart xprevious yprevious friction gravity gravity_direction image_speed image_alpha', 'R', 'float', '=')
    add('image_index image_xscale image_yscale image_angle', 'R', 'float', 'note kReshaped')
    add('hspeed=motion.hspeed vspeed=motion.vspeed speed=motion.speed direction=motion.direction', 'R', 'float', 'motion')
    add('visible solid persistent', 'R', 'bool', '=')
    add('image_blend', 'R', 'uint32_t', '=')
    add('alarm', 'R', 'int', '=', length=12)
    add('depth', 'R', 'float', 'call')
    add('sprite_index=sprite', 'F', 'kSprite', 'call')
    add('mask_index=mask', 'F', 'kSprite', 'call')
    add('layer', 'F', 'kLayer', 'call')
    add('object_index=object', 'F', 'kObject')
    add('id', 'F', 'kInstance')
    add('image_number bbox_left bbox_right bbox_top bbox_bottom', 'R')
    add('sprite_width sprite_height sprite_xoffset sprite_yoffset', 'R', write='call')
    add('path_index path_position path_speed path_scale path_orientation path_endaction timeline_running timeline_loop in_sequence', '?')
    # These belong to nobody.
    add('instance_count mouse_button view_current keyboard_key current_time delta_time room_speed fps event_type '
        'event_number debug_mode', 'R', of_instance=False)
    add('room_width room_height', 'R', write='call', of_instance=False)
    add('application_surface', 'R', of_instance=False)
    add('keyboard_lastchar', 'T', of_instance=False)
    add('event_object', 'F', of_instance=False)
    add('room', 'F', write='call', of_instance=False)
    add('view_enabled', 'B', write='call', of_instance=False)
    add('view_visible', 'B', write='call', of_instance=False, length=8)
    add('view_camera view_xport view_yport view_wport view_hport', 'R', write='call', of_instance=False, length=8)
    return found


OWN = own_variables()
# Variables of GameMaker that this engine does not have, because no script of the game asked for them so far.
NOT_THERE = set('''mouse_x mouse_y mouse_lastbutton keyboard_lastkey keyboard_string current_year current_month current_day current_weekday
current_hour current_minute current_second score lives health room_persistent room_first room_last view_surface_id background_color background_colour
async_load event_data os_type os_device os_version os_browser browser_width browser_height working_directory program_directory temp_directory
game_id game_display_name game_project_name game_save_id display_aa webgl_enabled cursor_sprite sequence_instance instance_id
timeline_index timeline_position timeline_speed path_positionprevious fps_real'''.split())

# --- Constants -----------------------------------------------------------------------------------------------------------------------

CONSTANTS = {'pi': 3.141592653589793, 'infinity': float('inf'), 'NaN': float('nan'), 'noone': -4.0, 'all': -3.0, 'audiogroup_default': 0.0}
for line in Path(__file__).with_name('constants.txt').read_text(encoding='utf-8').splitlines():
    words = line.split('#')[0].split()
    CONSTANTS.update(zip(words[::2], map(float, words[1::2])))
CONSTANTS.update({name.replace('color', 'colour'): value for name, value in CONSTANTS.items() if 'color' in name})
LOOKS_LIKE_A_CONSTANT = re.compile(rf'({"|".join(sorted({name.split("_")[0] for name in CONSTANTS if "_" in name}))})_[a-z0-9_]+$')

# Members of structs that do not come from the scripts: from the game's JSON files with the room templates and dungeon plans, with the kinds
# that they have there, then from beyond_update_state(), beyond_device(), beyond_languages(), beyond_bench_result() and NovaTouchEdit_State(), from saves
# of the original game, and from the library Input.
FROM_DATA = {}
for line in '''
    A Altars Carpets CarpetsFull Crystals DoorCode Doors Enemies ExtraCeilings FloorObjs GuruBars Holes Jails Kinstones LowerFloor Monuments
    A MovingSpikeBlocks Objs OutOfBounds Pit PotTreasures Pots RollingSpikes RoomTransformationsAllowed Rooms SectionArea SectionWalls Sections
    A Spikes SplitConnections Split_MainSectionIDs Stairs Torches Treasures WallsCommon WallsLower WallsUpper Water ZoneCodes Zones properties
    R ConnectedDoorPos ConnectedRoomIndex GridH GridW GridX GridY Position Section_Color Section_ID Section_WallType SizeIndex SpecialObj
    R SpecialObjSection Status Template WarpDest_WarpRoomIndex Warp_DestGridPosition Warp_DestRoomIndex gid height id rotation width x y
    B visible
    RB Lighting
    RT value
    T Level Location name type
    R percent
    T available installed message notes state
    A lines device places
    B copies log_before ours preview
    A picked
    B busy can_undo carried
    R better drawing longest picture_time rate shader_time slowest
    T by code last_end verdict
    T longMessage
    R pos_accel_x pos_accel_y pos_accel_z rot_vel_x rot_vel_y rot_vel_z
    A __source_gamepad
    S __source_keyboard
    ? Inventory_ItemData Inventory_SlotIndexEquiped gamepad keyboard
    '''.split('\n'):
    words = line.split()
    FROM_DATA.update((name, kinds.of(words[0])) for name in words[1:])
