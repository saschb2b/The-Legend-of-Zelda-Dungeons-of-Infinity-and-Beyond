// Layers, their tile maps and sequences, and the cameras that look at the room: layer_*, tilemap_*, tile_*, camera_*, view_*.
#include <cmath>

#include "library/library.h"
#include "library/world.h"
#include "script/convert.h"

namespace beyond {

Layer* find_layer(Call& call, int i) {
    const Layers& layers = world(call).layers;
    const Text* const name = call[i].text();
    return name ? layers.find(*name) : layers.find(call.whole(i));
}

namespace {

// --- Layers ----------------------------------------------------------------------------------------------------------

Value layer_get_id(Call& call) {
    const Layer* const layer = world(call).layers.find(call.text(0));
    return Value::reference(Thing::kLayer, layer ? layer->id : -1);
}
Value layer_exists(Call& call) { return find_layer(call, 0) ? 1 : 0; }
Value layer_get_visible(Call& call) {
    const Layer* const layer = find_layer(call, 0);
    return layer && layer->visible ? 1 : 0;
}
Value layer_set_visible(Call& call) {
    if (Layer* const layer = find_layer(call, 0)) layer->visible = call.yes(1);
    return {};
}

// --- Sequences -------------------------------------------------------------------------------------------------------

Value layer_sequence_create(Call& call) {
    Layer* const layer = find_layer(call, 0);
    const int sequence = call.whole(3);
    if (!layer) return -1;
    if (static_cast<size_t>(sequence) >= call.engine().game.sequences.size()) return call.fail("there is no sequence %d", sequence);
    return world(call).layers.add_sequence(*layer, call.single(1), call.single(2), sequence).id;
}

SequenceThing* find_sequence(Call& call) {
    SequenceThing* const sequence = world(call).layers.find_sequence(call.whole(0));
    if (!sequence && !call.failed()) call.fail("there is no sequence %d on a layer", call.whole(0));
    return sequence;
}
Value layer_sequence_play(Call& call) {
    if (SequenceThing* const sequence = find_sequence(call)) sequence->paused = false;
    return {};
}
Value layer_sequence_pause(Call& call) {
    if (SequenceThing* const sequence = find_sequence(call)) sequence->paused = true;
    return {};
}
Value layer_sequence_speedscale(Call& call) {
    if (SequenceThing* const sequence = find_sequence(call)) sequence->pace = call.real(1);
    return {};
}
Value layer_sequence_is_finished(Call& call) {
    const SequenceThing* const sequence = find_sequence(call);
    return sequence && sequence->finished ? 1 : 0;
}

// --- Tile maps -------------------------------------------------------------------------------------------------------

Value layer_tilemap_get_id(Call& call) {
    const Layer* const layer = find_layer(call, 0);
    const TileMapThing* const map = layer ? world(call).layers.tile_map_of(*layer) : nullptr;
    return map ? map->id : -1;
}

TileMapThing* find_tile_map(Call& call, int i) {
    TileMapThing* const map = world(call).layers.find_tile_map(call.whole(i));
    if (!map && !call.failed()) call.fail("there is no tile map %d", call.whole(i));
    return map;
}

struct Cell {
    int column, row;
};
// Which tile covers a place of the room, given by two arguments from `i` on.
Cell cell_at(Call& call, const TileMapThing& map, int i) {
    const double x = call.real(i) - (map.layer->x + map.x), y = call.real(i + 1) - (map.layer->y + map.y);
    return {cut_to_int32(std::floor(x / map.tile_width)), cut_to_int32(std::floor(y / map.tile_height))};
}

Value tilemap_get(Call& call) {
    const TileMapThing* const map = find_tile_map(call, 0);
    return map ? map->map.get(call.whole(1), call.whole(2)) : -1;
}
Value tilemap_get_at_pixel(Call& call) {
    const TileMapThing* const map = find_tile_map(call, 0);
    if (!map) return {};
    const Cell cell = cell_at(call, *map, 1);
    return map->map.get(cell.column, cell.row);
}
Value tilemap_set_at_pixel(Call& call) {
    TileMapThing* const map = find_tile_map(call, 0);
    if (!map) return {};
    const Cell cell = cell_at(call, *map, 2);
    if (map->map.get(cell.column, cell.row) < 0) return false;
    map->map.put(cell.column, cell.row, static_cast<uint32_t>(call.int64(1)));
    return true;
}
Value tilemap_clear(Call& call) {
    if (TileMapThing* const map = find_tile_map(call, 0)) map->map.fill(static_cast<uint32_t>(call.int64(1)));
    return {};
}

template <uint32_t kBit>
Value set_tile_bit(Call& call) {
    const uint32_t tile = static_cast<uint32_t>(call.int64(0));
    return call.yes(1) ? tile | kBit : tile & ~kBit;
}

// --- Cameras ---------------------------------------------------------------------------------------------------------

template <float Camera::*kField>
Value camera_get(Call& call) {
    const Camera* const camera = world(call).cameras.find(call.whole(0));
    return camera ? camera->*kField : -1;
}
Value camera_set_view_pos(Call& call) {
    if (Camera* const camera = world(call).cameras.find(call.whole(0))) camera->x = call.single(1), camera->y = call.single(2);
    return {};
}
Value camera_set_view_size(Call& call) {
    if (Camera* const camera = world(call).cameras.find(call.whole(0))) camera->width = call.single(1), camera->height = call.single(2);
    return {};
}

// --- Views -----------------------------------------------------------------------------------------------------------

View* find_view(Call& call, int i) {
    const int number = call.whole(i, 0);
    if (static_cast<size_t>(number) < Room::kViews) return &world(call).room.views[number];
    call.fail("there is no view %d", number);
    return nullptr;
}
template <int View::*kField>
Value view_get(Call& call) {
    const View* const view = find_view(call, 0);
    return view ? view->*kField : 0;
}
template <int View::*kField>
Value view_set(Call& call) {
    if (View* const view = find_view(call, 0)) view->*kField = call.whole(1);
    return {};
}

// As variables their number comes last, and they are read for view 0 without one.
template <int View::*kField>
void write_view(Call& call) {
    if (View* const view = find_view(call, 1)) view->*kField = call.whole(0);
}
Value read_view_visible(Call& call) {
    const View* const view = find_view(call, 0);
    return view && view->visible;
}
void write_view_visible(Call& call) {
    if (View* const view = find_view(call, 1)) view->visible = call.yes(0);
}
Value read_view_enabled(Call& call) { return world(call).room.views_enabled; }
void write_view_enabled(Call& call) { world(call).room.views_enabled = call.yes(0); }

const Function layer_functions[] = {
    {"layer_get_id", 1, 1, layer_get_id},
    {"layer_exists", 1, 1, layer_exists},
    {"layer_get_visible", 1, 1, layer_get_visible},
    {"layer_set_visible", 2, 2, layer_set_visible},
    {"layer_sequence_create", 4, 4, layer_sequence_create},
    {"layer_sequence_play", 1, 1, layer_sequence_play},
    {"layer_sequence_pause", 1, 1, layer_sequence_pause},
    {"layer_sequence_speedscale", 2, 2, layer_sequence_speedscale},
    {"layer_sequence_is_finished", 1, 1, layer_sequence_is_finished},
    {"layer_tilemap_get_id", 1, 1, layer_tilemap_get_id},
    {"tilemap_get", 3, 3, tilemap_get},
    {"tilemap_get_at_pixel", 3, 3, tilemap_get_at_pixel},
    {"tilemap_set_at_pixel", 4, 4, tilemap_set_at_pixel},
    {"tilemap_clear", 2, 2, tilemap_clear},
    {"tile_set_mirror", 2, 2, set_tile_bit<kTileMirrored>},
    {"tile_set_flip", 2, 2, set_tile_bit<kTileFlipped>},
    {"tile_set_rotate", 2, 2, set_tile_bit<kTileTurned>},
    {"camera_get_view_x", 1, 1, camera_get<&Camera::x>},
    {"camera_get_view_y", 1, 1, camera_get<&Camera::y>},
    {"camera_get_view_width", 1, 1, camera_get<&Camera::width>},
    {"camera_get_view_height", 1, 1, camera_get<&Camera::height>},
    {"camera_get_view_angle", 1, 1, camera_get<&Camera::angle>},
    {"camera_set_view_pos", 3, 3, camera_set_view_pos},
    {"camera_set_view_size", 3, 3, camera_set_view_size},
    {"view_get_xport", 1, 1, view_get<&View::port_x>},
    {"view_get_yport", 1, 1, view_get<&View::port_y>},
    {"view_get_wport", 1, 1, view_get<&View::port_width>},
    {"view_get_hport", 1, 1, view_get<&View::port_height>},
    {"view_set_wport", 2, 2, view_set<&View::port_width>},
    {"view_set_hport", 2, 2, view_set<&View::port_height>},
};

const Variable view_variables[] = {
    {"view_enabled", read_view_enabled, write_view_enabled},
    {"view_visible", read_view_visible, write_view_visible},
    {"view_camera", view_get<&View::camera>, write_view<&View::camera>},
    {"view_xport", view_get<&View::port_x>, write_view<&View::port_x>},
    {"view_yport", view_get<&View::port_y>, write_view<&View::port_y>},
    {"view_wport", view_get<&View::port_width>, write_view<&View::port_width>},
    {"view_hport", view_get<&View::port_height>, write_view<&View::port_height>},
};

}  // namespace

void add_layer_functions(Scripts& scripts) {
    scripts.add(layer_functions);
    scripts.add(view_variables);
}

}  // namespace beyond
