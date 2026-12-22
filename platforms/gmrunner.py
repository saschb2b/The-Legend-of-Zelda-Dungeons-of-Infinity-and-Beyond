"""Fit the patched game to the engine in this repository and to gmRunner 0.3.1, which it is based on."""
import struct

# SequenceLib.cpp initIds reserves these slots *before* VM.cpp imports VARI.
# JSON fields such as "type" then land in slot 11, but obj.type reads 935.
# Keep the loader's slots and the compiled references in agreement. This is
# only for gmRunner. Never pass the result to GameMaker or GMLoader.
SEQUENCE_FIELDS = """name loopmode playbackSpeed playbackSpeedType length volume xorigin yorigin tracks
messageEventKeyframes momentKeyframes type traits enabled visible keyframes interpolation frame
stretch disabled channels channel spriteIndex value curve hasEmbeddedCurve colour color
objectIndex sequence soundIndex mode imageIndex events event headPosition headDirection
speedScale paused finished elementID activeTracks event_create event_destroy event_clean_up
event_step event_step_begin event_step_end event_broadcast_message particleSystemIndex""".split()
SLOTS = {field: index for index, field in enumerate(SEQUENCE_FIELDS)}
# Use an existing patch-specific string for the save directory on phones and
# Switch, where gmRunner derives it from GEN8.name (otherwise simply "Zelda").
SAVE_NAME = 'NovaAdventureStep'
CONFIG = b'title = Dungeons of Infinity and Beyond\ngamepad_to_keyboard = 0\n'
SWITCH_CONFIG = b'map_a = gp_face2\nmap_b = gp_face1\n'


def changes(game):
    """Return checked 32-bit substitutions, also used to build the Android installer."""
    def integer(offset):
        return struct.unpack_from('<I', game, offset)[0]

    def string(pointer):
        size = integer(pointer - 4)
        if pointer + size >= len(game) or game[pointer + size] != 0:
            raise ValueError('Invalid GameMaker string')
        return game[pointer:pointer + size].decode('utf-8')

    if game[:4] != b'FORM' or integer(4) != len(game) - 8:
        raise ValueError('Invalid GameMaker file')
    chunks = {}
    pos = 8
    while pos < len(game):
        size = integer(pos + 4)
        end = pos + 8 + size
        if end > len(game):
            raise ValueError('Invalid GameMaker chunk')
        chunks[game[pos:pos + 4]] = (pos + 8, end)
        pos = end

    start, end = chunks[b'VARI']
    entries = []
    builtins = []
    for pos in range(start + 12, end - 19, 20):
        pointer, scope, slot = struct.unpack_from('<Iii', game, pos)
        if scope == -6 and slot >= 0:
            builtins.append((pos + 8, string(pointer)))
        # Locals and built-ins have different lookup rules in VM::init.
        if scope not in (-7, -6) and slot >= 0:
            entries.append((pos + 8, string(pointer), slot))
    # Displace other fields beyond the highest compiled slot, preserving aliases.
    first_free = max(slot for _, _, slot in entries) + 1
    edits = {}
    for offset, name, slot in entries:
        if name in SLOTS:
            edits[offset] = SLOTS[name]
        elif slot < len(SLOTS):
            edits[offset] = first_free + slot
    if not {'type', 'name', 'value'} <= {name for _, name, _ in entries}:
        raise ValueError('Unexpected GameMaker variables')
    # Arguments and one stale GemCount entry are compiled as built-ins in slot 0.
    # VM.cpp still labels the slot after the last of them, so struct_get_names
    # returned "GemCount" for "name" and every copied room lost its properties.
    slots = {name: edits.get(offset, slot) for offset, name, slot in entries}
    for offset, name in builtins:
        edits[offset] = slots.get(name, -6) & 0xffffffff

    # In the pre-draw event the first ds_grid_add starts on a cleared
    # cell containing -1. gmRunner adds numerically to the instance ID,
    # so event_perform draws the preceding instance instead of the player.
    # Start the two sums at zero. Assert the exact event and command sequence.
    code, end = chunks[b'CODE']
    events = []
    for index in range(integer(code)):
        entry = integer(code + 4 + 4 * index)
        if entry and string(integer(entry)) == 'gml_Object_oDepthDrawObjs_Draw_76':
            events.append(entry)
    if len(events) != 1:
        raise ValueError('Expected one depth drawing event')
    entry = events[0]
    start = entry + 12 + struct.unpack_from('<i', game, entry + 12)[0]
    clear = start + 48
    if (integer(entry + 4) != 528 or not code <= start < end - 528
            or game[clear:clear + 12] != bytes.fromhex('ffff0f84 00005207 faff05c0')
            or integer(clear + 16) != 0xd9020002):
        raise ValueError('Unexpected depth grid clear operation')
    edits[clear] = 0x840f0000  # pushi.e 0

    name_field = chunks[b'GEN8'][0] + 40
    if string(integer(name_field)) != 'Zelda':
        raise ValueError('Unexpected GameMaker save name')
    strings, end = chunks[b'STRG']
    for index in range(integer(strings)):
        pointer = integer(strings + 4 + 4 * index) + 4
        if string(pointer) == SAVE_NAME:
            edits[name_field] = pointer
            return edits
    raise ValueError('Missing patch-specific save name')


def adapt(game):
    result = bytearray(game)
    for offset, value in changes(game).items():
        struct.pack_into('<I', result, offset, value)
    return bytes(result)
