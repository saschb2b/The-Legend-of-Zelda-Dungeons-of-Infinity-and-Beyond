#include "view/kept_floor.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/kept_tiles.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr int kTiles = KeptFloor::kRows * KeptFloor::kColumns;
constexpr const char* kAnyLayer = "Tiles_Floor_Upper";  // of the game's rooms with tiles. All of them have the same pictures

int number_of(char letter) {
    if (letter >= 'A' && letter <= 'Z') return letter - 'A';
    if (letter >= 'a' && letter <= 'z') return letter - 'a' + 26;
    if (letter >= '0' && letter <= '9') return letter - '0' + 52;
    return letter == '+' ? 62 : 63;
}

// Four letters are a run of tiles: how many, less one, and a number of 18 bits with the first tile, whether it is mirrored, and how it goes on.
std::vector<uint32_t> read_tiles(const char* text) {
    enum { kSame, kRising, kAbove };
    std::vector<uint32_t> tiles;
    tiles.reserve(kTiles);
    for (; *text; text += 4) {
        const int count = number_of(text[0]) + 1, number = number_of(text[1]) << 12 | number_of(text[2]) << 6 | number_of(text[3]);
        const uint32_t tile = static_cast<uint32_t>(number & 0x7fff) | (number & 0x8000 ? kTileMirrored : 0);
        const int how = number >> 16;
        for (int i = 0; i < count; i++) {
            if (how == kAbove) tiles.push_back(tiles[tiles.size() - 2 * KeptFloor::kColumns]);
            else tiles.push_back(how == kRising ? tile + static_cast<uint32_t>(i) : tile);
        }
    }
    return tiles;
}

struct Kept {
    const char* object;
    double x, y;
};
constexpr Kept kWall{"oCastleWallDoor", 920, 560};
constexpr Kept kThings[] = {
    {"oFrog", 889, 730}, {"oBush", 944, 615}, {"oBush", 928, 615}, {"oBush", 912, 615}, {"oBush", 896, 615}, {"oBush", 960, 599}, {"oBush", 944, 599},
    {"oBush", 928, 599}, {"oBush", 912, 599}, {"oBush", 896, 599}, {"oBush", 864, 615}, {"oBush", 880, 615}, {"oBush", 880, 599}, {"oBush", 864, 599},
    {"oBush", 848, 615}, {"oBush", 848, 599},
};

}  // namespace

KeptFloor::KeptFloor(World& world, Drawing& drawing)
    : world_(world), drawing_(drawing), light_(world.memory.names.number("GlobalLighting")), is_light_(1.0) {}

std::vector<uint32_t> KeptFloor::tiles(int map) {
    static_assert(std::size(kKeptTiles) == RoomTiles::kMaps);
    return kKeptTiles[map] ? read_tiles(kKeptTiles[map]) : std::vector<uint32_t>();
}

void KeptFloor::open() {
    if (hero_) return;
    const Game::Layer* pictures = nullptr;
    for (const Game::Room& room : world_.game.rooms) {
        for (const Game::Layer& layer : room.layers) {
            if (layer.kind == Game::Layer::kTiles && layer.name == kAnyLayer) pictures = &layer;
        }
    }
    const TileSet* const set = pictures ? drawing_.find_tile_set(pictures->tileset) : nullptr;
    for (int map = 0; set && map < RoomTiles::kMaps; map++) {
        Game::Layer layer;
        layer.columns = kColumns;
        layer.rows = kRows;
        layer.tiles = tiles(map);
        if (layer.tiles.empty()) continue;
        maps_[map] = std::make_unique<TileMapThing>(drawing_.graphics, *set, layer, static_cast<int>(kTile), static_cast<int>(kTile));
    }
    hero_ = make("oLink", kHeroX, kHeroY);
    night_ = make("oIntro", -100, -100);
    wall_ = make(kWall.object, kWall.x, kWall.y);
    for (const Kept& kept : kThings) make(kept.object, kept.x, kept.y);
    open_wall(is_wall_open_);
}

// None of the world's lists has it, and none of its events runs.
Instance* KeptFloor::make(const char* object, double x, double y) {
    constexpr int kNumbers = -1000;  // no instance of the game has one like these
    constexpr float kOnUpper = 600;  // the depth of what stands on the upper floor
    const int number = find_object(world_.game, object);
    if (number < 0) return nullptr;
    things_.push_back(world_.memory.make_instance(number));
    Instance& thing = *things_.back();
    thing.id = kNumbers - static_cast<int>(things_.size());
    thing.x = static_cast<float>(x);
    thing.y = static_cast<float>(y);
    thing.depth = kOnUpper;
    thing.sprite = world_.game.objects[static_cast<size_t>(number)].sprite;
    return &thing;
}

Instance* KeptFloor::first(int object) const {
    const auto found = std::find_if(things_.begin(), things_.end(), [&](const Ref<Instance>& thing) { return thing->object == object; });
    return found == things_.end() ? nullptr : found->get();
}

std::vector<Door> KeptFloor::holes() const {
    if (!wall_ || read_number(wall_->find("Opened"), 0) < 0.5) return {};
    Door door;
    door.x = wall_->x;
    door.y = wall_->y;
    door.down = -1;
    door.hole = true;
    door.id = wall_->id;
    return {door};
}

void KeptFloor::put_hero(double x, double y, const Value& light) {
    if (!hero_) return;
    hero_->set("LanternPlace", light);
    hero_->x = static_cast<float>(x);
    hero_->y = static_cast<float>(y);
}

void KeptFloor::set_night(int wait, bool strikes) {
    constexpr int kNextStroke = 1;  // the alarm of the game that counts down to it
    if (night_) night_->alarm[kNextStroke] = wait;
    is_light_ = Value(strikes ? 0.0 : 1.0);
}

void KeptFloor::open_wall(bool is_open) {
    constexpr double kMiddle = 8, kBlast = 25;  // of a bush, and so far to the side of the hole none is left
    is_wall_open_ = is_open;
    if (!wall_) return;
    wall_->set("Opened", Value(is_open ? 1.0 : 0.0));
    wall_->image_index = is_open ? 1 : 0;
    scenery_.clear();
    for (const Ref<Instance>& thing : things_) {
        if (thing.get() == hero_ || thing.get() == night_) continue;
        const bool is_before_it = thing.get() != wall_ && thing->y < kWallY + 2 * kBlast && std::fabs(thing->x + kMiddle - kWallX) < kBlast;
        if (!is_open || !is_before_it) scenery_.push_back(thing.get());
    }
}

}  // namespace beyond
