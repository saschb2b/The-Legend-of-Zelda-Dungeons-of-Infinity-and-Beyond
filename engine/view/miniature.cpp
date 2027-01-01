#include "view/miniature.h"

#if defined(__3DS__)

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/lighting.h"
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
    if (page) graphics.fill_texture(page, 0, kSide, pixels);
    return page;
}

}  // namespace

Miniature::Miniature(World& world, Graphics& graphics, Picture& picture, RoomModels& rooms, Things& things, TiltedCamera& camera, Lighting& lighting)
    : world_(world), graphics_(graphics), picture_(picture), rooms_(rooms), things_(things), eye_(camera), lighting_(lighting) {}

Miniature::~Miniature() { release(); }

void Miniature::release() {
    rooms_.clear();
    room_ = nullptr;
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
    if (!world_.room.drawn) rooms_.clear();
    room_ = rooms_.outline();
    if (!room_) return false;
    eye_.aim(RoomModels::rim(*room_));
    eye_.look_at(0, 0);
    light_.aim(eye_);
    things_.begin();
    left_ = camera->x;
    top_ = camera->y;
    for (int map = 0; map < Tiles::kMaps; ++map) maps_[map] = level.find_map(map);
    count_ = 0;
    finished_ = false;
    const bool rain = level.first(things_.intro()) != nullptr;
    if (serial_ != room_->serial || rain_ != rain) {
        serial_ = room_->serial;
        for (auto& cached : floors_) cached.frame = -1;
        floor_ = level.floor();
    }
    if (rain || rain_) {
        // The storm and the player's flash setting come from the same clock as the full view.
        const int passed = static_cast<int>(std::clamp<int64_t>(world_.steps_taken - last_, 0, 1000));
        lighting_.look_at_sky(world_.steps_taken, passed);
        last_ = world_.steps_taken;
    }
    rain_ = rain;
    dark_ = level.is_dark(level.here()) && read_whole(globals.find("GlobalLighting"), 1);
    light_.begin(floor_, rain_, dark_, read_whole(globals.find("NovaDarkRooms"), 0), lighting_.night().flash());
    daylight();
    lights(level.here());
    if (level.next() >= 0) lights(level.next());
    if (Instance* hero = level.first(things_.link()); hero && !dark_) {
        const float x = hero->x - left_, foot = hero->y - top_;
        const float y = down(foot, standing(x, foot, things_.is_on_lower(*hero))) - 5;
        if (rain_) {
            light_.lamp(static_cast<int>(x), static_cast<int>(y), 70, 141, 98, 36);
            if (count_ < glows_.size()) glows_[count_++] = {x, y, 38, 0xff061534u};
        } else light_.lamp(static_cast<int>(x), static_cast<int>(y), 37, 25, 23, 18);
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
    const float at_x = number(at, 0), at_y = number(at, 1);
    float x = at_x - left_, y = down(at_y - top_, carried ? standing(x, at_y - top_, false) : 0);
    Vector flame;
    const bool torch = !carried && width > 1.2f && rooms_.find_flames(*room_, at_x, at_y, flame);
    if (torch) {
        x = static_cast<float>(flame.x) - left_;
        y = down(static_cast<float>(flame.y) - top_, static_cast<float>(flame.z)) - 3;
    }
    const float reach = std::min(128.0f, width * (dark_ ? 41 : 31));
    if (x + reach < 0 || x - reach >= Light::kWidth || y + reach < 0 || y - reach >= Light::kHeight) return;
    const bool warm = carried || torch || (strength - std::min({r, g, b}) < 0.1f && width > 1.2f);
    const float power = carried ? 245 : dark_ ? 302 : 197;
    const auto scale = [power](float value) { return static_cast<int>(std::clamp(power * value, 0.0f, 340.0f)); };
    light_.lamp(static_cast<int>(x), static_cast<int>(y), static_cast<int>(reach), scale(r), scale(g * (warm ? 0.76f : 1)), scale(b * (warm ? 0.52f : 1)));
    if (!carried && warm) {
        light_.lamp(static_cast<int>(x), static_cast<int>(y) + 22, 42, 75, 43, 16);
    }
    if (count_ < glows_.size()) {
        const auto channel = [carried](float value) { return static_cast<uint32_t>(std::clamp(value * (carried ? 43 : 161), 0.0f, 152.0f)); };
        const uint32_t ink = channel(r) | (channel(g * (warm ? 0.55f : 1)) << 8) | (channel(b * (warm ? 0.23f : 1)) << 16);
        glows_[count_++] = {x, y, std::min(26.0f, reach * 0.45f), ink | 0xff000000u};
    }
}

float Miniature::down(float y, float height) const {
    return static_cast<float>(eye_.project(128, y, height).y);
}

float Miniature::standing(float x, float y, bool low) const {
    const Relief& relief = room_->relief;
    if (!relief.walls) return low && !room_->place.is_outdoors ? kLowerFloor : 0;
    return static_cast<float>(relief.height_at(left_ + x, top_ + y, low));
}

// Let the original Draw event run once. As on the other surfaces, keep its opening fade and light the storm in the view.
void Miniature::curtain(Layer& layer, const Element& element) {
    inside_ = true;
    graphics_.begin_recording();
    picture_.draw_element(layer, element);
    graphics_.end_recording();
    inside_ = false;
    const auto alpha = static_cast<uint32_t>(std::clamp(read_number(element.instance->find(world_.memory.names.number("DarkScreenAlpha")), 0), 0.0, 1.0) * 255);
    if (!alpha) return;
    const auto plain = graphics_.plain();
    const float u[] = {plain.u, plain.u, plain.u, plain.u}, v[] = {plain.v, plain.v, plain.v, plain.v};
    quad(graphics_.quads(1, plain.texture), left_, top_, left_ + Light::kWidth, top_ + Light::kHeight, alpha << 24, u, v);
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
        for (int row = 0; row < kRows; ++row) {
            uint32_t* pixels = strip_[row];
            light_.illuminate(first + row, pixels);
            light_.project(first + row, pixels);
            shine(first + row, pixels);
        }
        graphics_.fill_texture(strip_page_, 0, kRows, strip_);
        picture(graphics_, strip_page_, 0, static_cast<float>(first), Light::kWidth, kRows, 0xffffffffu);
    }
    graphics_.set_settings(saved);
}

bool Miniature::take(Layer& layer, const Element& element) {
    if (inside_) return false;
    if (rain_ && element.kind == Element::kInstance && element.instance->object == things_.intro()) {
        curtain(layer, element);
        return true;
    }
    if (finished_) return false;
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
    if (type.kind == ThingType::kSorter || type.kind == ThingType::kSky || type.kind == ThingType::kCover) return false;
    const float x = instance.x - left_, y = instance.y - top_;
    // A room-sized drawing in a different room already lies outside the game camera. Projecting
    // its distant origin as if it were the foot of a figure can bring that whole room back in.
    if (x < -64 || x > 320 || y < -64 || y > 288) return false;
    const bool low = things_.is_on_lower(instance);
    const float to = down(y, standing(x, y, low));
    if (type.casts && type.kind == ThingType::kStanding && instance.image_alpha > 0 && x > -16 && x < 272 && y > -16 && y < 240) {
        const auto saved = graphics_.settings();
        graphics_.set_shader(-1);
        graphics_.set_blend_mode(0);
        graphics_.set_filter(true);
        // The soft end falls away from the closest flame. The dark end stays at the foot.
        float side = 5, reach = 3, nearest = 84 * 84;
        for (size_t i = 0; i < count_; ++i) {
            const float dx = x - glows_[i].x, dy = to - glows_[i].y;
            const float distance = dx * dx + dy * dy;
            if (distance >= nearest || distance < 10 * 10) continue;
            nearest = distance;
            side = std::clamp(dx * 0.18f, -7.0f, 7.0f);
            reach = std::clamp(dy * 0.11f, -4.0f, 4.0f);
        }
        spot(instance.x + side, top_ + to + reach, 34, 15, 0xa62c130du);
        spot(instance.x, top_ + to, 21, 8, 0xd0180e09u);
        graphics_.set_settings(saved);
    }
    const auto before = graphics_.matrix(Graphics::kView);
    auto view = before;
    // A card sees just the scale at its feet. Undo the sideways lean of the rows above them.
    if (type.kind == ThingType::kStanding) {
        const float scale = light_.width_at(to);
        const float lean = (128 - x) * light_.step;
        view.at[4] += lean;
        view.at[12] -= lean * instance.y;
        view.at[5] *= scale;
        view.at[13] -= (scale - 1) * instance.y;
    }
    view.at[13] += to - y;
    graphics_.set_matrix(Graphics::kView, view);
    inside_ = true;
    picture_.draw_element(layer, element);
    inside_ = false;
    graphics_.set_matrix(Graphics::kView, before);
    return true;
}

// At the opening the camera follows the path. Keep rows in world coordinates, so a moving camera
// paints just the ground that enters the view. A slot in the surface is free once its row is behind us.
bool Miniature::scroll(TileMapThing& tiles, int map, Cached& cache, float x, float y, int first, int last, int start, int end) {
    constexpr int width = Light::kWidth, height = Light::kHeight;
    const auto at = [&](int row) { return down(y + static_cast<float>(row * kTile) - top_); };
    while (start < end && at(start + 1) <= 0) ++start;
    while (end > start && at(end - 1) >= height) --end;
    if (start >= end) return true;
    if (end - start > kSlots || last - first > 64) return false;
    const auto& grid = tiles.map;
    const TileSet& set = grid.set();
    if (!cache.surface) cache.surface = graphics_.add_surface(width, height);
    if (!cache.surface) return false;
    if (cache.frame < 0 || cache.id != tiles.id || cache.texture != set.texture || cache.version != grid.changes() || cache.x != x - left_ || cache.y != y) {
        cache = {cache.surface, set.texture, tiles.id, 0, x - left_, y, grid.changes()};
    }
    const int extra = std::min(2, (kSlots - (end - start)) / 2);
    const int low = std::max(0, start - extra), high = std::min(grid.rows(), end + extra);
    // Keep the frame of a moving tile out of the paint. It still moves on top, at its own rate.
    const auto slot = [](int row) { return (row % kSlots) * kCell; };
    const auto left = [&](int column) { return x + static_cast<float>(column * kTile); };
    const int frame = set.frame_at(picture_.time());
    bool fresh = false;
    corners_.clear();
    for (int row = low; row < high; ++row) {
        Row& place = cache.rows[row % kSlots];
        if (place.number == row) continue;
        if (!fresh) {
            if (!graphics_.set_target(cache.surface)) return false;
            graphics_.set_view(0, 0, width, height, {0, 0, width, height});
            graphics_.submit();
            for (int i = 0; i < kCell; ++i) std::fill_n(strip_[i], width, 0u);
            fresh = true;
        }
        graphics_.fill_texture(cache.surface, slot(row), kCell, strip_);
        place = {};
        const float top = static_cast<float>(slot(row));
        for (int column = first; column < last; ++column) {
            float u[4], v[4];
            const uint32_t tile = static_cast<uint32_t>(grid.get(column, row));
            if (!tile || !set.find(tile, frame, u, v)) continue;
            if (set.moving[tile & kTileNumber]) {
                place.live |= uint64_t{1} << (column - first);
                continue;
            }
            const float across = left(column) - left_;
            const size_t n = corners_.size();
            corners_.resize(n + 4);
            quad(corners_.data() + n, across, top, across + kTile, top + kCell, 0xffffffffu, u, v);
        }
    }
    int& block = blocks_[map];
    if (!block) block = graphics_.add_block();
    if (fresh) {
        if (!corners_.empty()) {
            graphics_.fill_block(block, corners_.data(), static_cast<int>(corners_.size() / 4));
            graphics_.draw_block(block, set.texture);
            graphics_.submit();
        }
        for (int row = low; row < high; ++row) {
            Row& place = cache.rows[row % kSlots];
            if (place.number == row) continue;
            place.opaque = wet(slot(row), static_cast<int>(y) + row * kTile, map == Tiles::kHighest);
            place.number = row;
        }
        graphics_.reset_target();
    }
    cache.solid = true;
    cache.first = y + static_cast<float>(low * kTile);
    cache.last = y + static_cast<float>(high * kTile);
    for (int row = low; row < high; ++row) cache.solid = cache.solid && cache.rows[row % kSlots].opaque;
    copy_rows(map, cache, start, end);
    for (int row = start; row < end; ++row) {
        uint64_t live = cache.rows[row % kSlots].live;
        for (int column = first; live; ++column, live >>= 1) {
            if (!(live & 1)) continue;
            float s[4], t[4];
            if (set.find(static_cast<uint32_t>(grid.get(column, row)), frame, s, t)) {
                quad(graphics_.quads(1, set.texture), left(column), top_ + at(row), left(column + 1), top_ + at(row + 1), 0xffffffffu, s, t);
            }
        }
    }
    return true;
}

void Miniature::copy_rows(int map, const Cached& cache, int start, int end) {
    constexpr int width = Light::kWidth, height = Light::kHeight;
    const auto at = [&](int row) { return static_cast<int>(std::lround(down(cache.y + static_cast<float>(row * kTile) - top_))); };
    const auto slot = [](int row) { return (row % kSlots) * kCell; };
    const int block = blocks_[map];
    const auto saved = graphics_.settings();
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    if (cache.solid) graphics_.set_blending(false);
    corners_.clear();
    const Instance* hero = map == Tiles::kHighest ? rooms_.level().first(things_.link()) : nullptr;
    const int center = hero ? static_cast<int>(hero->x - left_) : 0;
    const int head = hero ? static_cast<int>(down(hero->y - top_)) - 10 : 0;
    for (int row = start; row < end; ++row) {
        const int to = at(row), lines = at(row + 1) - to;
        // An unscaled copy can blend a whole run of pixels at once. The general SDL stretcher
        // spends more than the rest of the picture doing the same thing one pixel at a time.
        const auto source = [&](int i) { return slot(row) + (2 * i + 1) * kCell / (2 * lines); };
        const int distance = std::abs(to + lines / 2 - head);
        for (int first_line = 0; first_line < lines;) {
            const int from = source(first_line);
            int after = first_line + 1;
            while (after < lines && source(after) == from + after - first_line) ++after;
            const float top = top_ + static_cast<float>(to + first_line), bottom = top_ + static_cast<float>(to + after);
            const float v0 = static_cast<float>(from) / height, v1 = static_cast<float>(from + after - first_line) / height;
            const float v[] = {v0, v0, v1, v1};
            const auto part = [&](int l, int r, uint32_t ink) {
                if (l >= r) return;
                const float a = static_cast<float>(l), b = static_cast<float>(r);
                const float u[] = {a / width, b / width, b / width, a / width};
                const size_t n = corners_.size();
                corners_.resize(n + 4);
                quad(corners_.data() + n, left_ + a, top, left_ + b, bottom, ink, u, v);
            };
            // Let the player show through the nearest branches.
            if (hero && distance < 20) {
                const int radius = 19 - distance / 2;
                const int l = std::clamp(center - radius, 0, width), r = std::clamp(center + radius, 0, width);
                part(0, l, 0xffffffffu);
                part(l, r, 0xffffffu | (static_cast<uint32_t>(49 + distance * 10) << 24));
                part(r, width, 0xffffffffu);
            } else part(0, width, 0xffffffffu);
            first_line = after;
        }
    }
    graphics_.fill_block(block, corners_.data(), static_cast<int>(corners_.size() / 4));
    graphics_.draw_block(block, cache.surface);
    graphics_.set_settings(saved);
}

// The map supplies the material. The camera supplies the two ends of each row, joined before the lens
// brings the columns together. A standing piece has the scale of its foot all the way up.
void Miniature::tiles(Layer& layer, TileMapThing& tiles, int map) {
    const TileMap& grid = tiles.map;
    const TileSet& set = grid.set();
    const float x = layer.x + tiles.x, y = layer.y + tiles.y;
    const int first = std::max(0, static_cast<int>(std::floor((left_ - x) / kTile)));
    const int last = std::min(grid.columns(), static_cast<int>(std::ceil((left_ + Light::kWidth - x) / kTile)));
    const int start = std::max(0, static_cast<int>(std::floor((top_ - y) / kTile)) - 4);
    const int end = std::min(grid.rows(), static_cast<int>(std::ceil((top_ + Light::kHeight - y) / kTile)) + 6);
    if (first >= last || start >= end) return;
    const bool pit = map == Tiles::kMaps, low = pit || Tiles::plane_of(map) == Props::kLower;
    const auto use = pit ? Sheet::kFloor : Tiles::use_of(map);
    const int frame = set.frame_at(picture_.time());
    // Where the upper map covers every pixel of this camera, nothing below it can show through.
    // Recheck the room and tile version before leaving out even a single tile.
    if (rain_ && (map == Tiles::kFloorLower || map == Tiles::kWaterLower)) {
        const Cached& cover = floors_[0];
        const auto* above = maps_[Tiles::kFloor];
        if (cover.solid && cover.frame >= 0 && !cover.moving && above && cover.id == above->id && cover.version == above->map.changes() &&
            cover.x == above->x - left_ && cover.y == above->y && down(cover.first - top_) <= 0 && down(cover.last - top_) >= Light::kHeight) return;
    }
    const int front = rain_ ? Tiles::kHighest : room_->snows ? Tiles::kWaterLower : Tiles::kCeiling;
    const int back = rain_ ? Tiles::kWater : Tiles::kFloorLower;
    Cached* cached = map == Tiles::kFloor ? &floors_[0] : map == back ? &floors_[1] : map == front ? &floors_[2] : nullptr;
    if (rain_ && cached) {
        if (scroll(tiles, map, *cached, x, y, first, last, start, end)) return;
        cached->frame = -1;
        cached = nullptr;
    }
    const auto show = [&] {
        const auto saved = graphics_.settings();
        graphics_.set_shader(-1);
        graphics_.set_filter(false);
        if (cached->solid) graphics_.set_blending(false);
        picture(graphics_, cached->surface, left_, top_, Light::kWidth, Light::kHeight, 0xffffffffu);
        graphics_.set_settings(saved);
    };
    if (cached && cached->frame >= 0 && cached->id == tiles.id && cached->texture == set.texture &&
        cached->x == x - left_ && cached->y == y - top_ && cached->version == grid.changes() && (!cached->moving || cached->frame == frame)) {
        show();
        return;
    }
    if (cached) cached->frame = -1;
    Instance* hero = map == Tiles::kDecor ? rooms_.level().first(things_.link()) : nullptr;
    if (hero && !things_.is_on_lower(*hero)) hero = nullptr;
    bool moving = false, see_through = false;
    corners_.clear();
    const auto add = [&](float left, float top, float bottom, uint32_t ink, const float* u, const float* v) {
        const size_t old = corners_.size();
        corners_.resize(old + 4);
        quad(corners_.data() + old, left, top, left + kTile, bottom, ink, u, v);
    };
    for (int row = start; row < end; ++row) {
        const float depth = y + static_cast<float>(row * kTile) - top_;
        const float z = low && !room_->place.is_outdoors ? kLowerFloor : 0;
        const float at = top_ + down(depth, z), next = top_ + down(depth + kTile, z);
        const float cap = top_ + down(depth, kWallHeight), end_cap = top_ + down(depth + kTile, kWallHeight);
        if (next < top_ && use != Sheet::kWall) continue;
        for (int column = first; column < last; ++column) {
            const uint32_t tile = static_cast<uint32_t>(grid.get(column, row));
            float u[4], v[4];
            if (!tile || !set.find(tile, frame, u, v)) continue;
            const float left = x + static_cast<float>(column * kTile);
            moving = moving || set.moving[tile & kTileNumber];
            float top = at, foot = next;
            const int px = static_cast<int>(left - left_), py = static_cast<int>(at - top_);
            uint32_t ink = low ? 0xffe6dbcbu : 0xffffffffu;
            const bool edge = row + 1 == end || grid.get(column, row + 1) <= 0;
            // The logs are on the wall sheet. As in the raised view, show the crossing below the boards.
            if (hero && std::abs(hero->x - left - 4) < 16 && std::abs(hero->y - top_ - depth - 4) < 24 && rooms_.sheet().prop(tile, use).shape == Prop::kLog) {
                see_through = true;
                ink = 0x5cffffffu;
            } else if (map == Tiles::kCeiling) {
                top = cap;
                foot = end_cap;
                ink = 0xff3d3027u;
            } else if (use == Sheet::kWall && Sheet::is_wall(tile)) {
                const int mark = Sheet::wall_mark(tile, low) - WallMark::kStraight;
                if (mark >= 0 && mark / 6 == WallMark::kNorth) {
                    const int course = mark % 6 / 2;
                    const float base = depth + static_cast<float>((3 - course) * kTile);
                    const float crown = down(base - kTile, low && !room_->place.is_outdoors ? 0 : kWallHeight);
                    const float span = (down(base, z) - crown) / 3;
                    top = top_ + crown + span * static_cast<float>(course);
                    foot = top + span;
                    if (course == 2) light_.shade(px + 2, py + 7, 8, 8, 93);
                } else if (mark >= 0 && mark / 6 == WallMark::kWest) {
                    ink = 0xffa99088u;
                    if (mark % 6 >= 4) light_.shade(px + 8, py + 2, 8, 9, 93);
                } else if (mark >= 0 && mark / 6 == WallMark::kEast) {
                    if (mark % 6 >= 4) light_.shade(px - 5, py, 5, 9, 56);
                }
            } else if (use != Sheet::kFloor) {
                const Prop prop = rooms_.sheet().prop(tile, use);
                if (prop.shape == Prop::kStairs) {
                    const float center = left - left_ + 4;
                    top = top_ + down(depth, standing(center, depth + 0.1f, low));
                    foot = top_ + down(depth + kTile, standing(center, depth + 7.9f, low));
                } else if (prop.stands() || prop.shape == Prop::kFront) {
                    const float rows = static_cast<float>(std::max(1, static_cast<int>(prop.rows)));
                    const float floor = down(depth + rows * kTile, z);
                    const float size = kTile * light_.width_at(floor);
                    top = top_ + floor - rows * size;
                    foot = top + size;
                    if (prop.rows == 1) light_.shade(px + 4, py + 4, 8, 8, 94);
                } else if (prop.is_top()) {
                    top -= static_cast<float>(prop.rows) * 2;
                    foot -= static_cast<float>(prop.rows) * 2;
                }
            }
            if (map == Tiles::kWalls && rooms_.sheet().prop(tile, use).shape == Prop::kLow) {
                top -= 4;
                add(left, foot - 4, foot + 2, 0xff694537u, u, v);
                foot -= 4;
            }
            if (edge && map == Tiles::kFloor && !room_->place.is_outdoors) {
                add(left, foot, top_ + down(depth + kTile, kLowerFloor), 0xff735040u, u, v);
            }
            if (foot <= top_ || top >= top_ + Light::kHeight) continue;
            add(left, top, foot, ink, u, v);
        }
    }
    if (corners_.empty()) return;
    int& block = blocks_[map];
    if (!block) block = graphics_.add_block();
    graphics_.fill_block(block, corners_.data(), static_cast<int>(corners_.size() / 4));
    // Tile and animation changes invalidate only their own layer. Draw events still run in the same order every time.
    if (cached && (corners_.size() >= 4 * 80 || map == Tiles::kCeiling)) {
        if (!cached->surface) cached->surface = graphics_.add_surface(Light::kWidth, Light::kHeight);
        if (graphics_.set_target(cached->surface)) {
            graphics_.set_view(left_, top_, Light::kWidth, Light::kHeight, {0, 0, Light::kWidth, Light::kHeight});
            graphics_.clear(0);
            graphics_.draw_block(block, set.texture);
            const bool solid = season(map);
            graphics_.reset_target();
            *cached = {cached->surface, set.texture, tiles.id, frame, x - left_, y - top_, grid.changes(), moving, solid};
            show();
            return;
        }
    }
    if (see_through) {
        const auto saved = graphics_.settings();
        graphics_.set_shader(-1);
        graphics_.draw_block(block, set.texture);
        graphics_.set_settings(saved);
    } else graphics_.draw_block(block, set.texture);
}

}  // namespace beyond
#endif
