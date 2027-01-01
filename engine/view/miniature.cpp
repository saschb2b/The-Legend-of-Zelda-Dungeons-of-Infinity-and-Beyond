#include "view/miniature.h"

#if defined(__3DS__)

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/read.h"
#include "view/rooms.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

using Light = MiniatureLight;
using Tiles = RoomTiles;

void quad(Vertex* to, float left, float top, float right, float bottom, uint32_t ink, const float* u, const float* v) {
    to[0] = {left, top, ink, u[0], v[0]};
    to[1] = {right, top, ink, u[1], v[1]};
    to[2] = {right, bottom, ink, u[2], v[2]};
    to[3] = {left, bottom, ink, u[3], v[3]};
}

void picture(Graphics& graphics, int texture, float left, float top, float width, float height, uint32_t ink) {
    constexpr float u[] = {0, 1, 1, 0}, v[] = {0, 0, 1, 1};
    quad(graphics.quads(1, texture), left, top, left + width, top + height, ink, u, v);
}

int soft_spot(Graphics& graphics) {
    constexpr int kSide = 16;
    uint32_t pixels[kSide][kSide];
    for (int row = 0; row < kSide; ++row) {
        const int y = row * 2 + 1 - kSide;
        for (int column = 0; column < kSide; ++column) {
            const int x = column * 2 + 1 - kSide, light = std::max(0, 256 - x * x - y * y);
            const auto alpha = static_cast<uint32_t>(light * light / 256);
            pixels[row][column] = 0xffffffu | (alpha << 24);
        }
    }
    const int page = graphics.add_empty_texture(kSide, kSide, false);
    graphics.fill_texture(page, 0, kSide, pixels);
    return page;
}

}  // namespace

Miniature::Miniature(World& world, Graphics& graphics, Picture& picture, const RoomModels& rooms, Things& things)
    : world_(world), graphics_(graphics), picture_(picture), rooms_(rooms), things_(things) {}

Miniature::~Miniature() { release(); }

void Miniature::release() {
    for (Cached& cached : floors_) {
        if (cached.surface) graphics_.remove_texture(cached.surface);
        cached = {};
    }
    for (int& block : blocks_) if (block) graphics_.remove_block(std::exchange(block, 0));
    if (strip_page_) graphics_.remove_texture(std::exchange(strip_page_, 0));
    if (spot_) graphics_.remove_texture(std::exchange(spot_, 0));
    std::vector<Vertex>().swap(corners_);
}

Picture::Other Miniature::part() {
    Picture::Other other;
    other.self = this;
    other.begin = [](void* self) { return static_cast<Miniature*>(self)->begin(); };
    other.before = [](void*, Layer&) {};
    other.after = [](void* self, Layer& layer) {
        // The curtain, the weather and any writing above the ceiling are already in screen space.
        if (layer.name == "Tiles_Ceiling") static_cast<Miniature*>(self)->finish();
    };
    other.element = [](void* self, Layer& layer, const Element& element) { return static_cast<Miniature*>(self)->take(layer, element); };
    other.end = [](void* self) { static_cast<Miniature*>(self)->finish(); };
    return other;
}

bool Miniature::begin() {
    if (world_.room.current_view != 1) return false;
    auto& globals = world_.scripts.globals();
    const Level& level = rooms_.level();
    const Camera* camera = world_.cameras.find(world_.room.views[1].camera);
    const Area port = graphics_.detail(graphics_.target()).pixels(graphics_.port());
    if (port.width != Light::kWidth || port.height != Light::kHeight || !camera || camera->width != Light::kWidth || camera->height != Light::kHeight || level.here() < 0 ||
        !things_.complete() || !world_.first(things_.camera()) || read_whole(globals.find("NovaSmallHD"), 0) != 1) {
        if (strip_page_) release();
        return false;
    }
    if (!strip_page_) {
        strip_page_ = graphics_.add_empty_texture(Light::kWidth, kRows, false);
        spot_ = soft_spot(graphics_);
        if (!strip_page_ || !spot_) {
            release();
            return false;
        }
    }
    things_.begin();
    left_ = camera->x;
    top_ = camera->y;
    for (int map = 0; map < Tiles::kMaps; ++map) maps_[map] = level.find_map(map);
    count_ = 0;
    finished_ = false;
    if (!world_.room.drawn || floor_ != level.floor()) {
        for (auto& cached : floors_) cached.frame = -1;
        floor_ = level.floor();
    }
    const bool night = level.first(things_.intro()) != nullptr;
    dark_ = level.is_dark(level.here()) && read_whole(globals.find("GlobalLighting"), 1);
    light_.begin(floor_, night, dark_, read_whole(globals.find("NovaDarkRooms"), 0));
    lights(level.here());
    if (level.next() >= 0) lights(level.next());
    if (night) {
        // The storm already draws its blue curtain. Keep a little light in its opening around the traveller.
        if (const Instance* hero = level.first(things_.link())) {
            const float x = hero->x - left_, y = Light::down(hero->y - top_) - 5;
            light_.lamp(static_cast<int>(x), static_cast<int>(y), 74, 160, 120, 84);
            if (count_ < glows_.size()) glows_[count_++] = {x, y, 55, 0xff0a1f30u};
        }
    }
    if (dark_) lamp(globals.find("LinkLight_Pos"), globals.find("LinkLight_RGB"), 0, true);
    return true;
}

void Miniature::lights(int room) {
    const auto member = [&](const Value* owner, const char* name) { return read_member(owner, world_.memory.names.number(name)); };
    const Value* data = read_item(member(world_.scripts.globals().find("Level"), "Rooms"), room);
    const Value *at = member(data, "Lights_Pos"), *colour = member(data, "Lights_RGB");
    const int last = std::min(47, read_whole(member(data, "Lights_LastIndex"), -1));
    for (int i = 0; i <= last; ++i) lamp(at, colour, i * 3, false);
}

void Miniature::lamp(const Value* at, const Value* colour, int first, bool carried) {
    const auto number = [first](const Value* from, int index) { return static_cast<float>(read_number(read_item(from, first + index), 0)); };
    const float r = number(colour, 0), g = number(colour, 1), b = number(colour, 2), strength = std::max({r, g, b});
    const float width = number(at, 2);
    if (strength < 0.02f || width < 0.02f) return;
    const float x = number(at, 0) - left_, y = Light::down(number(at, 1) - top_);
    const float reach = std::min(128.0f, width * (dark_ ? 64 : 34));
    if (x + reach < 0 || x - reach >= Light::kWidth || y + reach < 0 || y - reach >= Light::kHeight) return;
    const bool warm = carried || (strength - std::min({r, g, b}) < 0.1f && width > 1.2f);
    const float power = dark_ ? 480 : 190;
    const auto scale = [power](float value) { return static_cast<int>(std::clamp(power * value, 0.0f, 340.0f)); };
    light_.lamp(static_cast<int>(x), static_cast<int>(y), static_cast<int>(reach), scale(r), scale(g * (warm ? 0.76f : 1)), scale(b * (warm ? 0.52f : 1)));
    if (count_ < glows_.size()) {
        const auto channel = [](float value) { return static_cast<uint32_t>(std::clamp(value * 100, 0.0f, 115.0f)); };
        const uint32_t ink = channel(r) | (channel(g * (warm ? 0.55f : 1)) << 8) | (channel(b * (warm ? 0.23f : 1)) << 16);
        glows_[count_++] = {x, y, std::min(26.0f, reach * 0.45f), ink | 0xff000000u};
    }
}

void Miniature::spot(float x, float y, float width, float height, uint32_t ink) {
    picture(graphics_, spot_, x - width / 2, y - height / 2, width, height, ink);
}

void Miniature::finish() {
    if (finished_) return;
    finished_ = true;
    const auto saved = graphics_.settings();
    graphics_.set_view(0, 0, Light::kWidth, Light::kHeight, graphics_.port());
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_blending(false);
    light_.edges();
    // SDL already holds the room in system memory. Apply the light to sixteen physical rows at a time.
    // Send the previous strip before refilling its texture. The pixels here are not the script's 4x coordinates.
    const int target = graphics_.target();
    const Area port = graphics_.detail(target).pixels(graphics_.port());
    for (int first = 0; first < Light::kHeight; first += kRows) {
        graphics_.submit();
        graphics_.read_sent(target, {port.x, port.y + first, Light::kWidth, kRows}, reinterpret_cast<uint8_t*>(strip_));
        for (int row = 0; row < kRows; ++row) light_.illuminate(first + row, strip_[row]);
        graphics_.fill_texture(strip_page_, 0, kRows, strip_);
        picture(graphics_, strip_page_, 0, static_cast<float>(first), Light::kWidth, kRows, 0xffffffffu);
    }
    graphics_.set_filter(true);
    graphics_.set_blending(true);
    graphics_.set_blend_mode(1);
    for (size_t i = 0; i < count_; ++i) {
        const Glow& glow = glows_[i];
        spot(glow.x, glow.y, glow.radius * 2, glow.radius * 2, glow.ink);
    }
    graphics_.set_settings(saved);
}

bool Miniature::take(Layer& layer, const Element& element) {
    if (inside_ || finished_) return false;
    if (element.kind == Element::kTileMap) {
        TileMapThing& map = *element.tile_map;
        if (map.tile_width != kTile || map.tile_height != kTile) return false;
        int which = 0;
        while (which < Tiles::kMaps && maps_[which] != &map) ++which;
        if (which == Tiles::kMaps && layer.name != "Tiles_Pit") return false;
        tiles(layer, map, which);
        return true;
    }
    if (element.kind != Element::kInstance) return false;
    Instance& instance = *element.instance;
    const ThingType& type = things_.type_of(instance);
    // The sorter calls back for each figure. Keep nested drawings by a figure together at its feet.
    if (type.kind == ThingType::kSorter || type.kind == ThingType::kSky || type.kind == ThingType::kCover || instance.object == things_.intro()) return false;
    const float x = instance.x - left_, y = instance.y - top_;
    const bool low = things_.is_on_lower(instance);
    const float to = Light::down(y, low ? -Light::kLower : 0);
    if (type.casts && type.kind == ThingType::kStanding && instance.image_alpha > 0 && x > -16 && x < 272 && y > -16 && y < 240) {
        const auto saved = graphics_.settings();
        graphics_.set_shader(-1);
        graphics_.set_blend_mode(0);
        graphics_.set_filter(true);
        // The soft end falls away from the closest flame. The dark end stays at the foot.
        float side = 4, reach = 2, nearest = 72 * 72;
        for (size_t i = 0; i < count_; ++i) {
            const float dx = x - glows_[i].x, dy = to - glows_[i].y;
            const float distance = dx * dx + dy * dy;
            if (distance >= nearest || distance < 10 * 10) continue;
            nearest = distance;
            side = std::clamp(dx * 0.18f, -7.0f, 7.0f);
            reach = std::clamp(dy * 0.11f, -4.0f, 4.0f);
        }
        spot(instance.x + side, top_ + to + reach, 28, 12, 0x762c130du);
        spot(instance.x, top_ + to, 17, 7, 0xa0180e09u);
        graphics_.set_settings(saved);
    }
    const auto before = graphics_.matrix(Graphics::kView);
    auto view = before;
    view.at[13] += to - y;
    graphics_.set_matrix(Graphics::kView, view);
    inside_ = true;
    picture_.draw_element(layer, element);
    inside_ = false;
    graphics_.set_matrix(Graphics::kView, before);
    return true;
}

// Lay each visible cell in the same order as the game. The two planes meet at the risers.
// A north wall is three tiles high. Each row gives up three pixels of height to the next,
// so the last stone ends exactly on the projected floor and the cap can sit above it.
void Miniature::tiles(Layer& layer, TileMapThing& tiles, int map) {
    const TileMap& grid = tiles.map;
    const TileSet& set = grid.set();
    const float x = layer.x + tiles.x, y = layer.y + tiles.y;
    const int first = std::max(0, static_cast<int>(std::floor((left_ - x) / kTile)));
    const int last = std::min(grid.columns(), static_cast<int>(std::ceil((left_ + Light::kWidth - x) / kTile)));
    const int start = std::max(0, static_cast<int>(std::floor((top_ - y) / kTile)));
    const int end = std::min(grid.rows(), static_cast<int>(std::ceil((top_ + Light::kHeight - y) / kTile)));
    if (first >= last || start >= end) return;
    const bool pit = map == Tiles::kMaps, low = pit || Tiles::plane_of(map) == Props::kLower;
    const auto use = pit ? Sheet::kFloor : Tiles::use_of(map);
    const int frame = set.frame_at(picture_.time());
    Cached* cached = map == Tiles::kFloor ? &floors_[0] : map == Tiles::kFloorLower ? &floors_[1] : map == Tiles::kCeiling ? &floors_[2] : nullptr;
    const auto show = [&] {
        const auto saved = graphics_.settings();
        graphics_.set_shader(-1);
        graphics_.set_filter(false);
        picture(graphics_, cached->surface, left_, top_, Light::kWidth, Light::kHeight, 0xffffffffu);
        graphics_.set_settings(saved);
    };
    if (cached && cached->frame >= 0 && cached->id == tiles.id && cached->texture == set.texture &&
        cached->x == x - left_ && cached->y == y - top_ && cached->version == grid.changes() && (!cached->moving || cached->frame == frame)) {
        show();
        return;
    }
    if (cached) cached->frame = -1;
    bool moving = false;
    corners_.clear();
    const auto add = [&](float left, float top, float bottom, uint32_t ink, const float* u, const float* v) {
        const size_t old = corners_.size();
        corners_.resize(old + 4);
        quad(corners_.data() + old, left, top, left + kTile, bottom, ink, u, v);
    };
    for (int row = start; row < end; ++row) {
        const float at = top_ + Light::down(y + static_cast<float>(row * kTile) - top_, low ? -Light::kLower : 0);
        for (int column = first; column < last; ++column) {
            const uint32_t tile = static_cast<uint32_t>(grid.get(column, row));
            float u[4], v[4];
            if (!tile || !set.find(tile, frame, u, v)) continue;
            moving = moving || set.moving[tile & kTileNumber];
            const float left = x + static_cast<float>(column * kTile);
            float top = at, foot = at + 7;
            const int px = static_cast<int>(left - left_), py = static_cast<int>(at - top_);
            uint32_t ink = low ? 0xffe6d3c4u : 0xffffffffu;
            const bool edge = row + 1 == end || grid.get(column, row + 1) <= 0;
            if (map == Tiles::kCeiling) {
                top -= Light::kWall;
                foot -= Light::kWall;
                ink = 0xffd0bdb4u;
            } else if (use == Sheet::kWall && Sheet::is_wall(tile)) {
                const int mark = Sheet::wall_mark(tile, low) - WallMark::kStraight;
                if (mark >= 0 && mark / 6 == WallMark::kNorth) {
                    const int rise = Light::kWall - (mark % 6 / 2) * 3;
                    top -= static_cast<float>(rise);
                    foot = top + 10;
                    if (rise == 3) light_.shade(px + 2, py + 7, 8, 6, 70);
                } else if (mark >= 0 && mark / 6 == WallMark::kWest) {
                    ink = 0xffc7b2abu;
                    if (mark % 6 >= 4) light_.shade(px + 8, py + 2, 6, 7, 64);
                }
            } else if (use != Sheet::kFloor) {
                const Prop prop = rooms_.sheet().prop(tile, use);
                if (prop.stands() || prop.shape == Prop::kFront) {
                    top -= static_cast<float>(prop.rows);
                    foot = top + 8;
                    if (prop.rows == 1) light_.shade(px + 3, py + 6, 8, 5, 65);
                } else if (prop.is_top()) {
                    top -= static_cast<float>(prop.rows);
                    foot -= static_cast<float>(prop.rows);
                }
            }
            if (edge && (map == Tiles::kFloor || map == Tiles::kCeiling || map == Tiles::kFloorLower)) {
                // A vertical return on the exposed edge. Borrow the material, including any transparency, from that same tile.
                add(left, foot, foot + (map == Tiles::kCeiling ? Light::kWall : Light::kLower), 0xff83605au, u, v);
            }
            add(left, top, foot, ink, u, v);
        }
    }
    if (corners_.empty()) return;
    int& block = blocks_[map];
    if (!block) block = graphics_.add_block();
    graphics_.fill_block(block, corners_.data(), static_cast<int>(corners_.size() / 4));
    // Tile and animation changes invalidate only their own layer. Draw events still run in the same order every time.
    if (cached && corners_.size() >= 4 * 80) {
        if (!cached->surface) cached->surface = graphics_.add_surface(Light::kWidth, Light::kHeight);
        if (graphics_.set_target(cached->surface)) {
            graphics_.set_view(left_, top_, Light::kWidth, Light::kHeight, {0, 0, Light::kWidth, Light::kHeight});
            graphics_.clear(0);
            graphics_.draw_block(block, set.texture);
            graphics_.reset_target();
            *cached = {cached->surface, set.texture, tiles.id, frame, x - left_, y - top_, grid.changes(), moving};
            show();
            return;
        }
    }
    graphics_.draw_block(block, set.texture);
}

}  // namespace beyond
#endif
