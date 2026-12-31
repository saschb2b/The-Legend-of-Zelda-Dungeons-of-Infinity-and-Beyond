#include "view/water.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/shader_tools.h"

namespace beyond {

namespace {

// deep, shallow, web, stream, on, takes, ground, lit, stones
constexpr LiquidLook kNothing = {{}, {}, {}, {}, 0};
constexpr LiquidLook kRiver = {{0.08f, 0.18f, 0.50f, 0.06f}, {0.24f, 0.42f, 0.76f, 0.8f}, {0.94f, 0.86f, 0.72f, 0}, {0.006f, 0.10f, 0.9f, 0.70f}, 0.60f,
    {0.09f, 0.03f, 0.003f, 3, 0.064f, 0.0445f, 0.003f, 14}, {0.62f, 0.53f, 0.38f, 1}, {1, 1, 0.34f, 1.9f}};
constexpr LiquidLook kPool = {{0.08f, 0.14f, 0.54f, 0.08f}, {0.25f, 0.36f, 0.82f, 0.3f}, {0.55f, 0.78f, 0.98f, 0}, {0, 0, 0.45f, 0.4f}, 1.0f,
    {0.09f, 0.03f, 0.003f, 3, 0.064f, 0.0445f, 0.003f, 14}, {0.3f, 0.29f, 0.31f, 1}, {1, 1, 0.42f, 2.2f}};
constexpr LiquidLook kMoat = {{0.02f, 0.09f, 0.18f, 0.10f}, {0.09f, 0.27f, 0.38f, 0}, {0.42f, 0.62f, 0.76f, 0}, {0, 0, 0.25f, 0.12f}, 0.60f,
    {0.09f, 0.03f, 0.003f, 3, 0.064f, 0.0445f, 0.003f, 14}, {0.3f, 0.29f, 0.31f, 1}, {1, 1, 0.34f, 1.9f}};
constexpr LiquidLook kStillMoat = {{0.02f, 0.09f, 0.18f, 0.10f}, {0.09f, 0.27f, 0.38f, 0}, {0.42f, 0.62f, 0.76f, 0}, {0, 0, 0.20f, 0.6f}, 0.60f,
    {0.09f, 0.03f, 0.003f, 3, 0.064f, 0.0445f, 0.003f, 14}, {0.3f, 0.29f, 0.31f, 1}, {1, 1, 0.34f, 1.9f}};
// It stands on a whole floor, and all of that is blue also in the dark.
constexpr LiquidLook kPrison = {{0.12f, 0.21f, 0.62f, 0.10f}, {0.22f, 0.36f, 0.76f, 0}, {0.52f, 0.70f, 0.94f, 0.6f}, {0.03f, 0, 0.5f, 0.45f}, 2.0f,
    {0.09f, 0.04f, 0.003f, 2, 0.1f, 0.053f, 0.004f, 6}, {}, {1.25f, 0.85f, 0.8f, 1.8f}};
constexpr LiquidLook kSewer = {{0.14f, 0.21f, 0.71f, 0.10f}, {0.38f, 0.53f, 1.05f, 0.5f}, {0.60f, 0.78f, 0.96f, 0}, {0.02f, 0, 0.4f, 0.6f}, 0.90f,
    {0.09f, 0.055f, 0.003f, 2, 0.1f, 0.069f, 0.004f, 6}, {}, {1.1f, 0.85f, 0.78f, 3.1f}, 0.3f};
constexpr LiquidLook kTemple = {{0.11f, 0.15f, 0.70f, 0.12f}, {0.36f, 0.42f, 1.0f, 0}, {0.74f, 0.90f, 1.0f, 1}, {0, 0, 0.45f, 0.35f}, 0.60f,
    {0.09f, 0.055f, 0.003f, 2, 0.113f, 0.075f, 0.004f, 6}, {}, {1.1f, 0.85f, 0.84f, 2.9f}};
constexpr LiquidLook kLair = {{0.10f, 0.21f, 0.56f, 0.10f}, {0.22f, 0.43f, 0.80f, 0}, {0.57f, 0.78f, 0.98f, 0}, {0, 0, 0.5f, 0.5f}, 1.0f,
    {0.09f, 0.04f, 0.003f, 2, 0.1f, 0.053f, 0.004f, 6}, {}, {1.25f, 0.85f, 0.8f, 1.8f}};
// Old water in the rock, of the green by which one knows the mines. It has hardly any light of its own: a lamp or a crystal shows it, and
// in a dark room one sees it further than the rock around it, as in the game.
constexpr LiquidLook kMine = {{0.03f, 0.31f, 0.16f, 0.035f}, {0.13f, 0.50f, 0.27f, 0.4f}, {0.34f, 0.88f, 0.50f, 0}, {0, 0.01f, 0.5f, 0.35f}, 1.9f,
    {0.075f, 0.004f, 0.035f, 2, 0.1f, 0.0053f, 0.047f, 6}, {}, {1.1f, 0.85f, 0.6f, 1.4f}};
// The basins into which one throws gems. The game draws them unlike all other water, as a bright net over deep colour, and one knows them by that.
constexpr LiquidLook kBlueBasin = {{0.04f, 0.15f, 0.50f, 0.10f}, {0.04f, 0.24f, 0.95f, 0}, {0.30f, 0.72f, 1.0f, 0}, {0, 0, 0.26f, 0.4f}, 1.0f,
    {0.085f, 0.034f, 0.018f, 6, 0.09f, 0.038f, 0.02f, 14}, {0.26f, 0.24f, 0.24f, 2}, {1.2f, 1.2f, 1, 0.7f}};
constexpr LiquidLook kTempleBasin = {{0.04f, 0.15f, 0.50f, 0.10f}, {0.09f, 0.31f, 0.76f, 0}, {0.30f, 0.72f, 1.0f, 0}, {0, 0, 0.26f, 0.4f}, 1.0f,
    {0.085f, 0.034f, 0.018f, 6, 0.09f, 0.038f, 0.02f, 14}, {0.34f, 0.34f, 0.44f, 2}, {1.4f, 1.2f, 1.05f, 0.7f}};
constexpr LiquidLook kCobbleBasin = {{0.04f, 0.15f, 0.50f, 0.10f}, {0.04f, 0.24f, 0.95f, 0}, {0.30f, 0.72f, 1.0f, 0}, {0, 0, 0.26f, 0.4f}, 1.0f,
    {0.085f, 0.034f, 0.018f, 6, 0.09f, 0.038f, 0.02f, 14}, {0.34f, 0.28f, 0.22f, 2}, {1.2f, 1.2f, 1, 0.7f}};
constexpr LiquidLook kGreenBasin = {{0.03f, 0.27f, 0.15f, 0.08f}, {0.08f, 0.46f, 0.26f, 0}, {0.36f, 0.94f, 0.58f, 0}, {0, 0, 0.26f, 0.4f}, 1.0f,
    {0.075f, 0.018f, 0.035f, 6, 0.07f, 0.02f, 0.035f, 14}, {0.3f, 0.28f, 0.24f, 2}, {1.2f, 1.2f, 1.25f, 1}};
constexpr LiquidLook kBlood = {{0.34f, 0.03f, 0.08f, 0.12f}, {0.66f, 0.13f, 0.14f, 0}, {1.0f, 0.50f, 0.38f, 1}, {0, 0, 0.45f, 0.35f}, 0.60f,
    {0.05f, 0.25f, 0.25f, 2, 0.067f, 0.267f, 0.267f, 6}, {0, 0, 0, -1}, {0.6f, 1.1f, 1.5f, 0.35f}, 0.1f};

const LiquidLook& basin_of(Liquid liquid, int floor) {
    if (liquid == Liquid::kGreen) return kGreenBasin;
    return floor == 9 ? kTempleBasin : floor == 10 ? kCobbleBasin : kBlueBasin;
}

}  // namespace

const LiquidLook& look_of(Liquid liquid, int floor, bool outdoors) {
    switch (liquid) {
        case Liquid::kNone: return kNothing;
        case Liquid::kGreen: return kMine;
        case Liquid::kRed: return kBlood;
        case Liquid::kBlue: break;
    }
    switch (floor) {
        case kTitlePlace: return kStillMoat;
        case 0: return kMoat;
        case 3: return kPrison;
        case 5: return kSewer;
        case 6: return outdoors ? kRiver : kPool;
        case 9: return kTemple;
        case 11: return kLair;
        default: return kPool;
    }
}

void Water::open(const Size& part) {
    close();
    part_ = part;
    for (int i = 0; i < kCanvases; i++) canvases_[i] = graphics_.add_surface(width() / kCoarse[i], part_.height / kCoarse[i]);
}

void Water::close() {
    for (int& canvas : canvases_) {
        if (canvas) graphics_.remove_texture(canvas);
        canvas = 0;
    }
}

void Water::begin(const Atlas& atlas, uint32_t version) {
    constexpr SheetWay::Slack kSlack{16, 16};
    constexpr float kSoon = 4;  // pictures before the camera has gone past the canvas. The parts of the next one need three, and one of these may have too much else to do
    across_.go_to(atlas.above.left, kSlack);
    down_.go_to(atlas.above.top, kSlack);
    if (graphics_.is_blank(canvases_[kShores])) stale_ = true, clear_ = false;
    // Mostly only a room far outside of it has changed.
    if (version != version_ && rooms_in(ahead_.above) != rooms_there_) stale_ = true;
    version_ = version;
    if (stale_ || is_past(ahead_)) done_ = 0;  // also where somebody has turned round
    if (is_past(atlas_) && done_ == 0) stale_ = true;
    begins_ = done_ == 0 && (stale_ || lasts() <= kSoon);
    if (begins_) {
        // From room to room the camera surely goes on, but whoever walks may turn round. Always at even places, as the picture itself (Atlas::look_at)
        const auto begin = [](const SheetWay& way) { return way.begin(std::fabs(way.speed) > 3 ? 4 : 10); };
        ahead_ = atlas;
        ahead_.x = begin(across_);
        ahead_.y = begin(down_);
        ahead_.above = {ahead_.x, ahead_.y, ahead_.x + static_cast<float>(part_.width), ahead_.y + static_cast<float>(part_.height)};
    }
    shapes_.clear();
    pond_ = {};
    plates_.clear();
}

void Water::see_shapes() const {
    graphics_.set_view(ahead_.x, ahead_.y, static_cast<float>(part_.width), static_cast<float>(part_.height), {0, 0, part_.width, part_.height});
}

std::vector<int> Water::rooms_in(const Rectangle& part) const {
    std::vector<int> rooms;
    rooms_.each([&](const RoomModel& room) {
        const Level::Room& place = room.place;
        if (place.x < part.right && place.right() > part.left && place.y < part.bottom && place.bottom() > part.top) rooms.push_back(room.serial);
    });
    return rooms;
}

void Water::add_pond(bool upper, const Rectangle& place, Liquid liquid) { pond_ = {upper, place, liquid}; }

void Water::add_plate(bool upper, const Rectangle& place) { plates_.push_back({upper, place, Liquid::kNone}); }

void Water::draw(bool is_busy) {
    if (stale_ || done_ > 0 || begins_) {
        const int left = kParts - done_;
        for (int due = stale_ || is_past(atlas_) ? left : parts_due(left, lasts(), is_busy); due > 0; due--) paint_part();
    }
    // Only the next picture knows the tiles again.
    stale_ = !(pond_ == drawn_pond_ && plates_ == drawn_plates_);
}

// The next one of the canvas that comes. With the last one it takes the place of the old canvas.
void Water::paint_part() {
    constexpr Canvas kFirst[kParts] = {kWideAcross, kSoftAcross, kShores}, kLast[kParts] = {kWide, kSoft, kShores};
    if (done_ == 0) {
        drawn_pond_ = pond_;
        drawn_plates_ = plates_;
        rooms_there_ = rooms_in(ahead_.above);
        parts_ahead_ = find_parts();
        if (parts_ahead_.any()) draw_shapes();
    }
    const int part = done_++;
    const bool ends = done_ == kParts;
    if (parts_ahead_.any() || (ends && !clear_)) draw_canvases(kFirst[part], kLast[part]);
    if (!ends) return;
    done_ = 0;
    atlas_ = ahead_;
    parts_ = parts_ahead_;
    clear_ = parts_.none();
}

void Water::draw_canvases(Canvas first, Canvas last) {
    graphics_.set_filter(true);
    graphics_.set_blending(false);
    struct Pass { ShaderSet::Kind shader; Canvas from; bool across; };
    constexpr Pass kPasses[kCanvases] = {{}, {ShaderSet::kShoreWide, kShapes, true}, {ShaderSet::kShoreWide, kWideAcross, false},
                                         {ShaderSet::kShoreAcross, kShapes, true}, {ShaderSet::kShoreDown, kSoftAcross, false},
                                         {ShaderSet::kShore, kShapes, false}};
    for (int i = first; i <= last; i++) {
        const Pass& pass = kPasses[i];
        const float step = i <= kWide ? static_cast<float>(kCoarse[kWide]) : 1;
        graphics_.set_target(canvases_[i]);
        graphics_.clear(0);
        graphics_.set_shader(shaders_[pass.shader]);
        put(graphics_, "Step", {pass.across ? step / static_cast<float>(width()) : 0, pass.across ? 0 : step / static_cast<float>(part_.height)});
        if (i == kShores) {
            put_texture(graphics_, "Soft", canvases_[kSoft], Graphics::kFiltered);
            put_texture(graphics_, "Wide", canvases_[kWide], Graphics::kFiltered);
        }
        draw_parts(pass.from, static_cast<Canvas>(i));
        graphics_.reset_target();
    }
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.set_filter(false);
}

Water::Parts Water::find_parts() const {
    constexpr float kReach = 28;  // of the softest edge, in pixels of the canvas
    Parts parts;
    const Rectangle& seen = ahead_.above;
    const float across = static_cast<float>(part_.width) / (seen.right - seen.left), down = static_cast<float>(part_.height) / (seen.bottom - seen.top);
    const auto part_of = [](float at) { return static_cast<int>(std::floor(at / kPart)); };
    const auto add = [&](Place place, const Rectangle& liquid) {
        const int left = std::max(part_of((liquid.left - seen.left) * across - kReach), 0);
        const int top = std::max(part_of((liquid.top - seen.top) * down - kReach), 0);
        const int right = std::min(part_of((liquid.right - seen.left) * across + kReach), columns() - 1);
        const int bottom = std::min(part_of((liquid.bottom - seen.top) * down + kReach), rows() - 1);
        for (int row = top; row <= bottom; row++) {
            for (int column = left; column <= right; column++) parts.set(number_of(place, row, column));
        }
    };
    rooms_.each_liquid(seen, [&](int map, const Rectangle& tile) { add(place_of(map), tile); });
    if (pond_.liquid != Liquid::kNone) add(pond_.upper ? kOnUpper : kOnLower, pond_.place);
    return parts;
}

bool Water::reaches(bool upper, double top, double bottom) const {
    const Rectangle& seen = atlas_.above;
    const double down = part_.height / static_cast<double>(seen.bottom - seen.top);
    // Beyond its edges the canvas goes on as it is there.
    const auto row_of = [&](double y) { return std::clamp(static_cast<int>(std::floor((y - static_cast<double>(seen.top)) * down / kPart)), 0, rows() - 1); };
    for (int row = row_of(top), last = row_of(bottom); row <= last; row++) {
        for (int column = 0; column < columns(); column++) {
            if (parts_.test(number_of(upper ? kOnUpper : kOnLower, row, column))) return true;
        }
    }
    return false;
}

// Those beside each other in one piece.
void Water::draw_parts(Canvas from, Canvas to) {
    const float size = static_cast<float>(kPart) / static_cast<float>(kCoarse[to]);
    const float high = static_cast<float>(part_.height) / static_cast<float>(kCoarse[to]), wide = size * static_cast<float>(columns() * kPlaces);
    for (int number = 0; number < kPlaces * rows(); number++) {
        const int place = number / rows(), row = number % rows();
        const auto has = [&](int column) { return column < columns() && parts_ahead_.test(number_of(place, row, column)); };
        for (int first = 0; first < columns(); first++) {
            if (!has(first)) continue;
            int last = first;
            while (has(last)) last++;
            const float start = static_cast<float>(place * columns()), top = static_cast<float>(row) * size;
            const Rectangle there{(start + static_cast<float>(first)) * size, top, (start + static_cast<float>(last)) * size, std::min(top + size, high)};
            put_part(graphics_, canvases_[from], there, {there.left / wide, there.top / high, there.right / wide, there.bottom / high});
            first = last;
        }
    }
}

void Water::draw_shapes() {
    graphics_.set_target(canvases_[kShapes]);
    graphics_.clear(0);
    const Rectangle& seen = ahead_.above;
    for (int place = 0; place < kPlaces; place++) {
        graphics_.set_view(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top,
                           {place * part_.width, 0, part_.width, part_.height});
        // The colours of the game's tiles are no part of it. Leave RGB untouched through blending so shd_PixelRender keeps its colour mask.
        graphics_.set_blend_factors(1, 2, 2, 6);
        for (const Shape& shape : shapes_) {
            if (shape.place == place) graphics_.draw_recording(shape.tiles, {-1, -1, Graphics::Retouch::kNew, false});
        }
        if (pond_.liquid != Liquid::kNone && place == (pond_.upper ? kOnUpper : kOnLower)) {
            const Graphics::Plain plain = graphics_.plain();
            put_part(graphics_, plain.texture, pond_.place, {plain.u, plain.v, plain.u, plain.v});
        }
        if (place == kLava) continue;
        graphics_.set_colour_writes(true, true, true, false);
        graphics_.set_blending(false);
        graphics_.set_filter(true);
        rooms_.each([&](const RoomModel& room) {
            const RoomModel::Pools& pools = room.pools[place == kOnUpper];
            if (pools.texture) put_part(graphics_, pools.texture, pools.place, {0, 0, 1, 1});
        });
        graphics_.set_filter(false);
        // A plate is like a floor on which nothing lies.
        constexpr uint32_t kDry = 0x0000ff00;
        const Graphics::Plain plain = graphics_.plain();
        graphics_.set_colour_writes(true, true, true, true);
        for (const Patch& plate : plates_) {
            if (place == (plate.upper ? kOnUpper : kOnLower)) put_part(graphics_, plain.texture, plate.place, {plain.u, plain.v, plain.u, plain.v}, kDry);
        }
        graphics_.set_blending(true);
    }
    graphics_.set_blend_factors(2, 6, 2, 6);
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.reset_target();
}

FloorPair::Mapping Water::mapping(Place place) const { return FloorPair::mapping(atlas_, place, kPlaces); }

// --- Waves -----------------------------------------------------------------------------------------------------------

bool Water::is_at(float x, float y) const {
    const Rectangle& pond = pond_.place;
    return rooms_.has_liquid(x, y) || (pond_.liquid != Liquid::kNone && x >= pond.left && x < pond.right && y >= pond.top && y < pond.bottom);
}

// The highest ones of each floor. With more than those the first that is left out has just come to nothing, so none of them ever comes or goes at once.
void Water::follow(const std::vector<Particle>& particles) {
    struct Wave { float x, y, wide, high; };
    for (const bool upper : {false, true}) {
        Wave highest[kWaves + 1] = {};
        for (const Particle& particle : particles) {
            constexpr float kBetween = -11;  // the lower floor lies further down
            if (particle.age <= 0 || !carries(particle) || (particle.z > kBetween) != upper) continue;
            const Wave wave{particle.x, particle.y, particle.size * particle.part(), particle.strength * particle.there()};
            const auto lower = [&](const Wave& other) { return other.high < wave.high; };
            Wave* const place = std::find_if(std::begin(highest), std::end(highest), lower);
            if (place == std::end(highest)) continue;
            for (Wave* to = std::end(highest) - 1; to > place; --to) *to = *(to - 1);
            *place = wave;
        }
        for (int i = 0; i < kWaves; i++) {
            const Wave& wave = highest[i];
            const float values[4] = {wave.x, wave.y, wave.wide, wave.high - highest[kWaves].high};
            std::copy_n(values, 4, waves_[upper] + 4 * i);
        }
    }
}

void Water::put_waves(bool upper) const { put(graphics_, "Waves", waves_[upper]); }

// --- Lava ------------------------------------------------------------------------------------------------------------

// It needs no light and takes none.
void Water::draw_lava(const Frame& frame) const {
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        // The tilted camera sees more than the flat picture shows.
        constexpr float kAbove = 56, kBelow = 40;
        const float left = frame.atlas.x, top = static_cast<float>(frame.camera.north()) - kAbove, bottom = static_cast<float>(frame.camera.south()) + kBelow;
        const Rectangle seen{std::max(room.lava.left, left), std::max(room.lava.top, top), std::min(room.lava.right, left + static_cast<float>(part_.width)),
                             std::min(room.lava.bottom, bottom)};
        if (seen.right <= seen.left || seen.bottom <= seen.top) return;
        if (!begun) {
            graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
            graphics_.set_matrix(Graphics::kWorld, {});
            graphics_.set_filter(true);
            graphics_.set_blend_factors(2, 6, 1, 2);
            graphics_.set_shader(shaders_[ShaderSet::kLava]);
            put(graphics_, "OnWater", mapping(kLava).numbers);
            put(graphics_, "Time", frame.time);
            const Look look(graphics_, shaders_, frame);
            look.put_flat(Atlas::kLower, frame.density);
            look.put_patterns();
            put_texture(graphics_, "Water", canvas(), Graphics::kFiltered);
        }
        begun = true;
        graphics_.set_matrix(Graphics::kView, frame.camera.ground(room.grid.pits.empty() ? kLowerFloor : kLavaFloor));
        put(graphics_, "Present", room.present);
        put_part(graphics_, frame.flat, seen, seen);
    });
    if (!begun) return;
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

Liquid Water::liquid_of(const RoomModel& room, bool upper) const {
    const Liquid own = room.liquids[upper ? 1 : 0];
    if (own != Liquid::kNone || pond_.upper != upper) return own;
    const Rectangle& pond = pond_.place;
    return pond.left < room.right && pond.right > room.left && pond.top < room.bottom && pond.bottom > room.top ? pond_.liquid : own;
}

const LiquidLook& Water::look_in(const RoomModel& room, bool upper) const {
    const Liquid liquid = liquid_of(room, upper);
    if (liquid != Liquid::kNone && room.liquids[upper ? 1 : 0] == Liquid::kNone) return basin_of(liquid, room.floor);
    return look_of(liquid, room.floor, room.place.is_outdoors);
}

}  // namespace beyond
