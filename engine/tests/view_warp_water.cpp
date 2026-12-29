// Exercises the real HdView warp-in-water decision: a visible oWarp on water tiles opens a dry plate in Water
// while surrounding water stays wet; hidden, zero-alpha, dry and adjacent warps leave the water untouched.
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "draw_context.h"
#include "system_checks.h"
#include "view/hd_view.h"
#include "view/sheet.h"
#include "world/picture.h"
#include "world/world.h"

using namespace beyond;

namespace beyond {
struct Engine {};
}  // namespace beyond

namespace {

constexpr int kColumns = 40, kRows = 30, kTile = 8;
constexpr int kWidth = kColumns * kTile, kHeight = kRows * kTile;  // 320 x 240
constexpr int kSheetCols = 156, kSheetRows = 4;
constexpr uint32_t kBlueWater = 1 * kSheetCols + 87;  // framed blue water tile in Sheet
constexpr uint32_t kFloorTile = 2 * kSheetCols + 52;

uint8_t shore_red(Graphics& graphics, const Water& water, Water::Place place, int x, int y) {
    uint8_t rgba[4] = {};
    const FloorPair::Mapping map = water.mapping(place);
    const int width = graphics.width(water.canvas()), height = graphics.height(water.canvas());
    const int px = static_cast<int>((map.numbers[0] + static_cast<float>(x) * map.numbers[2]) * static_cast<float>(width));
    const int py = static_cast<int>((map.numbers[1] + static_cast<float>(y) * map.numbers[3]) * static_cast<float>(height));
    graphics.read(water.canvas(), {px, py, 1, 1}, rgba);
    return rgba[0];
}

Game make_game() {
    Game game;
    const int page_w = kSheetCols * kTile, page_h = kSheetRows * kTile;
    Game::Texture page;
    page.width = page_w, page.height = page_h;
    page.patches.push_back({0, 0, {page_w, page_h, std::vector<uint8_t>(static_cast<size_t>(page_w * page_h * 4), 255)}});
    game.textures.push_back(std::move(page));

    // Texture item 0: sWarp (16x16), item 1: tile sheet.
    Game::TextureItem warp_item;
    warp_item.page = 0;
    warp_item.source_width = 16, warp_item.source_height = 16;
    warp_item.target_width = 16, warp_item.target_height = 16;
    warp_item.bound_width = 16, warp_item.bound_height = 16;
    game.texture_items.push_back(warp_item);

    Game::TextureItem sheet_item;
    sheet_item.page = 0;
    sheet_item.source_width = page_w, sheet_item.source_height = page_h;
    sheet_item.target_width = page_w, sheet_item.target_height = page_h;
    sheet_item.bound_width = page_w, sheet_item.bound_height = page_h;
    game.texture_items.push_back(sheet_item);

    Game::Sprite warp_sprite;
    warp_sprite.name = "sWarp";
    warp_sprite.width = 16, warp_sprite.height = 16;
    warp_sprite.right = 15, warp_sprite.bottom = 15;
    warp_sprite.pictures = {0};
    game.sprites.push_back(warp_sprite);

    Game::Tileset tileset;
    tileset.name = "tsRoom";
    tileset.picture = 1;
    tileset.tile_width = kTile, tileset.tile_height = kTile;
    tileset.columns = kSheetCols;
    tileset.frames = 1;
    tileset.tiles = kSheetCols * kSheetRows;
    tileset.tile_ids.resize(static_cast<size_t>(tileset.tiles));
    for (int i = 0; i < tileset.tiles; i++) tileset.tile_ids[static_cast<size_t>(i)] = static_cast<uint32_t>(i);
    game.tilesets.push_back(tileset);

    const auto add_obj = [&](const char* name, int sprite = -1) {
        Game::Object obj;
        obj.name = name;
        obj.sprite = sprite;
        obj.visible = true;
        game.objects.push_back(obj);
    };
    add_obj("oCamera");
    add_obj("oLink");
    add_obj("oWarp", 0);

    Game::Room room;
    room.name = "rTest";
    room.width = kWidth, room.height = kHeight;
    Game::View view;
    view.enabled = true;
    view.width = kWidth, view.height = kHeight;
    view.port_width = kWidth, view.port_height = kHeight;
    room.views.push_back(view);
    room.views.push_back(view);

    int next_layer = 1;
    const auto add_tile_layer = [&](const char* name, int depth, std::vector<uint32_t> tiles) {
        Game::Layer layer;
        layer.name = name;
        layer.id = next_layer++;
        layer.kind = Game::Layer::kTiles;
        layer.depth = depth;
        layer.visible = true;
        layer.tileset = 0;
        layer.columns = kColumns, layer.rows = kRows;
        layer.tiles = std::move(tiles);
        room.layers.push_back(std::move(layer));
    };
    const auto add_inst_layer = [&](const char* name, int depth) {
        Game::Layer layer;
        layer.name = name;
        layer.id = next_layer++;
        layer.kind = Game::Layer::kInstances;
        layer.depth = depth;
        layer.visible = true;
        room.layers.push_back(std::move(layer));
    };

    std::vector<uint32_t> floor_lower(static_cast<size_t>(kColumns * kRows), kFloorTile);
    std::vector<uint32_t> water_lower(static_cast<size_t>(kColumns * kRows), 0);
    // Lower-floor water pool at x=136..168, y=120..136 (columns 17..20, rows 15..16).
    for (int r = 15; r <= 16; r++) {
        for (int c = 17; c <= 20; c++) water_lower[static_cast<size_t>(r * kColumns + c)] = kBlueWater;
    }
    std::vector<uint32_t> empty(static_cast<size_t>(kColumns * kRows), 0);
    std::vector<uint32_t> water_upper(static_cast<size_t>(kColumns * kRows), 0);
    // Upper-floor water pool at x=40..72, y=40..56 (columns 5..8, rows 5..6).
    for (int r = 5; r <= 6; r++) {
        for (int c = 5; c <= 8; c++) water_upper[static_cast<size_t>(r * kColumns + c)] = kBlueWater;
    }

    // Depth order: larger depth draws first (lower floor -> upper floor -> ceiling).
    add_tile_layer("Tiles_Ceiling", 10, empty);
    add_tile_layer("Tiles_Highest", 20, empty);
    add_tile_layer("Tiles_Higher", 30, empty);
    add_inst_layer("ObjsFloor_Upper", 40);
    add_tile_layer("Tiles_Water_Upper", 45, water_upper);
    add_tile_layer("Tiles_Floor_Upper", 50, empty);
    add_inst_layer("ObjsFloor_Lower", 60);
    add_tile_layer("Tiles_Water_Lower", 65, water_lower);
    add_tile_layer("Tiles_Floor_Lower", 70, floor_lower);

    game.rooms.push_back(std::move(room));
    game.general.room_order = {0};
    return game;
}

void set_level_globals(World& world, Scripts& scripts) {
    Memory& mem = world.memory;
    Ref<Struct> room_data = mem.make_struct();
    room_data->set(mem.names.number("x"), 0.0);
    room_data->set(mem.names.number("y"), 0.0);
    room_data->set(mem.names.number("TileX"), 0.0);
    room_data->set(mem.names.number("TileY"), 0.0);
    room_data->set(mem.names.number("TileW"), static_cast<double>(kColumns));
    room_data->set(mem.names.number("TileH"), static_cast<double>(kRows));
    room_data->set(mem.names.number("Lighting"), 0.0);

    Ref<Array> rooms_arr = mem.make_array();
    rooms_arr->values.push_back(Value(room_data));

    Ref<Struct> level = mem.make_struct();
    level->set(mem.names.number("Index"), 9.0);
    level->set(mem.names.number("Rooms"), Value(rooms_arr));

    scripts.globals().set("NovaHDView", 1.0);
    scripts.globals().set("NovaHDQuality", 3.0);
    scripts.globals().set("CurrentRoomIndex", 0.0);
    scripts.globals().set("Level", Value(level));

    const auto bind_map = [&](const char* global_name, const char* layer_name) {
        if (const Layer* const layer = world.layers.find(layer_name)) {
            if (const TileMapThing* const tiles = world.layers.tile_map_of(*layer)) {
                scripts.globals().set(global_name, static_cast<double>(tiles->id));
            }
        }
    };
    bind_map("TMID_Floor_Lower", "Tiles_Floor_Lower");
    bind_map("TMID_Water_Lower", "Tiles_Water_Lower");
    bind_map("TMID_Floor_Upper", "Tiles_Floor_Upper");
    bind_map("TMID_Water_Upper", "Tiles_Water_Upper");
}

void draw_steps(Picture& picture, int count) {
    for (int i = 0; i < count; i++) picture.draw(static_cast<int64_t>(i + 1) * 16667);
}

void test_warp_decision() {
    Game game = make_game();
    Drawing drawing;
    std::string error;
    if (!drawing.start(game, test::find, error)) {
        check(false, "drawing failed to start: " + error);
        return;
    }

    Memory memory;
    Engine engine;
    Scripts scripts(memory, engine);
    World world(game, memory, scripts, drawing);
    scripts.load(game);
    scripts.set_instances(world);
    world.start();
    set_level_globals(world, scripts);

    // Camera and Link so HdView enters room mode.
    world.create(0, 0, 0, 0);
    world.create(1, 144, 168, 0);

    Picture picture(world, scripts, drawing);
    picture.start(kWidth, kHeight);
    auto view = std::make_unique<HdView>(world, drawing, picture);
    view->settle();

    Layer* const lower_layer = world.layers.find("ObjsFloor_Lower");
    Layer* const upper_layer = world.layers.find("ObjsFloor_Upper");
    check(lower_layer && upper_layer, "object layers exist");

    // 1. Place a hidden warp inside lower-floor water (136,120): must leave water wet.
    Instance& warp = world.create(2, 136, 120, *lower_layer);
    warp.visible = false;
    draw_steps(picture, 4);
    check(view->on(), "HdView is active on the synthetic room");
    check(view->rooms().has_liquid({136, 120, 152, 136}, true), "lower warp overlaps lower water");
    check(!view->rooms().has_liquid({136, 120, 152, 136}, false), "lower water does not count on upper floor");
    check(!view->rooms().has_liquid({120, 120, 136, 136}, true), "adjacent dry tile does not count as water");
    check(!view->rooms().has_liquid({16, 16, 32, 32}, true), "far dry tile does not count as water");
    check(shore_red(drawing.graphics, view->water(), Water::kOnLower, 144, 128) > 200, "hidden warp leaves lower water covered");
    check(shore_red(drawing.graphics, view->water(), Water::kOnLower, 160, 128) > 200, "water beside hidden warp is wet");

    // 2. Make the warp visible with image_alpha == 0: must still leave water wet.
    warp.visible = true;
    warp.image_alpha = 0.0f;
    draw_steps(picture, 3);
    check(shore_red(drawing.graphics, view->water(), Water::kOnLower, 144, 128) > 200, "zero-alpha warp leaves lower water covered");

    // 3. Make the warp visible and opaque: HdView must open a dry plate at (136..152, 120..136) while keeping water beside it.
    warp.image_alpha = 1.0f;
    draw_steps(picture, 3);
    check_same(static_cast<int>(shore_red(drawing.graphics, view->water(), Water::kOnLower, 144, 128)), 0,
               "visible warp in lower water opens a dry plate");
    check(shore_red(drawing.graphics, view->water(), Water::kOnLower, 160, 128) > 200,
          "water beside the visible warp remains wet");

    // 4. Move the visible warp to an adjacent dry tile (120,120): the water at (144,128) must close again.
    warp.x = 120;
    draw_steps(picture, 3);
    check(shore_red(drawing.graphics, view->water(), Water::kOnLower, 144, 128) > 200,
          "adjacent dry warp does not open a plate in neighbouring water");

    // 5. Place a visible warp inside upper-floor water (40,40): must open upper water only.
    Instance& upper_warp = world.create(2, 40, 40, *upper_layer);
    upper_warp.visible = true;
    upper_warp.image_alpha = 1.0f;
    draw_steps(picture, 3);
    check(view->rooms().has_liquid({40, 40, 56, 56}, false), "upper warp overlaps upper water");
    check_same(static_cast<int>(shore_red(drawing.graphics, view->water(), Water::kOnUpper, 48, 48)), 0,
               "visible warp in upper water opens an upper dry plate");
    check(shore_red(drawing.graphics, view->water(), Water::kOnUpper, 64, 48) > 200,
          "water beside upper warp remains wet");

    // 6. Hide upper warp: upper water must close back over (48,48).
    upper_warp.visible = false;
    draw_steps(picture, 3);
    check(shore_red(drawing.graphics, view->water(), Water::kOnUpper, 48, 48) > 200,
          "hiding upper warp closes its plate again");

    picture.stop();
    world.stop();
    drawing.stop();
}

}  // namespace

int main() {
    if (!test::open_context(kWidth, kHeight)) return 1;
    test_warp_decision();
    test::close_context();
    return result();
}
