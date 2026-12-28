#include "view/fairy_pool.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/fairy_pool_picture.h"
#include "view/light_map.h"
#include "view/mirror.h"
#include "view/shade_maps.h"
#include "view/shader_tools.h"
#include "view/shadows.h"
#include "view/stage.h"
#include "view/thinning.h"
#include "view/water.h"

namespace beyond {

namespace {

using Picture = FairyPoolPicture;

// What of the room its picture shows
Rectangle place_of(const FairyPoolPlace& pool) {
    const float left = pool.x + Picture::kLeft, top = pool.y + Picture::kTop;
    return {left, top, left + Picture::kWidth, top + Picture::kHeight};
}

// In a narrow room the stones around it end at the foot of a wall.
Rectangle between_walls(const RoomModel& room, Rectangle place) {
    constexpr float kLeast = 48, kStep = 0.5f, kLow = 4;
    const FairyPoolPlace& pool = room.fairy_pool;
    const HeightMap& heights = pool.upper ? room.heights.upper : room.heights.lower;
    const auto is_wall = [&](float x) { return heights.at(static_cast<double>(x), static_cast<double>(pool.y)) > kLow; };
    for (float far = pool.x - place.left; far >= kLeast; far -= kStep) {
        if (is_wall(pool.x - far)) place.left = pool.x - far + kStep / 2;
        if (is_wall(pool.x + far)) place.right = pool.x + far - kStep / 2;
    }
    return place;
}

// Some petals float on it. Each goes around a place of its own as slowly as such water moves, and turns a little.
struct Petal {
    float x, y, wide, high;      // the middle of its way from that of the pool, and how far that goes
    float pace, turns, phase;    // in turns of a circle for a step, and where it began
    float size;                  // half of its length
};
constexpr Petal kPetals[] = {{-31, -3, 9, 4, 0.00050f, 0.00041f, 0.07f, 2.0f}, {34, -13, 8, 5, -0.00042f, -0.00055f, 0.33f, 1.6f}, {-13, 16, 7, 3, 0.00056f, 0.00047f, 0.64f, 1.8f}};

}  // namespace

void FairyPool::lay(Water& water) const {
    rooms_.each([&](const RoomModel& room) {
        // Whole tiles, with the bands that the game draws around it
        constexpr float kHalf = 64, kHigh = 32;
        const FairyPoolPlace& pool = room.fairy_pool;
        if (pool.picture) water.add_plate(pool.upper, {pool.x - kHalf, pool.y - kHigh, pool.x + kHalf, pool.y + kHigh});
    });
}

void FairyPool::draw(const Frame& frame, const Around& around, bool upper) const {
    const Look look(graphics_, shaders_, frame);
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const FairyPoolPlace& pool = room.fairy_pool;
        Rectangle place = place_of(pool);
        if (!pool.picture || pool.upper != upper || room.present <= 0 || place.bottom < frame.camera.north() || place.top > frame.camera.south()) return;
        place = between_walls(room, place);
        if (!begun) begin(frame, look, around, upper);
        begun = true;
        look.put_room(frame.lighting.room(room.index), room.present);
        look.put_ways(room);
        around.shades.put(room, upper);
        put(graphics_, "Middle", {pool.x, pool.y});
        // Who floats over it, seen from its middle
        float hers[4 * Stage::kFairies] = {}, *to = hers;
        for (const Stage::Fairy& fairy : frame.stage.fairies) {
            if (to == std::end(hers)) break;
            for (const float value : {fairy.at.x - pool.x, fairy.at.y - pool.y, fairy.at.z - (upper ? 0 : kLowerFloor), fairy.light * room.present}) *to++ = value;
        }
        put(graphics_, "Hers", hers);
        constexpr int kCells = 12;  // so that a dark room is dark where it should be
        const bool is_around = frame.camera.is_around();
        if (is_around) put(graphics_, "Stands", {0, 1});
        put_picture(graphics_, pool.picture, place, kCells);
        if (!is_around) return;
        // From there the front of a basin hides most of its water. So that is a piece of its own, as high as it stands, and goes with the basin.
        constexpr Picture::Basin kBasin = Picture::kBasin;
        constexpr float kStones = 0.6f, kWide = kBasin.wide + kStones, kDeep = kBasin.deep + kStones;
        for (const float x : {pool.x - kBasin.x, pool.x + kBasin.x}) {
            const float y = pool.y + kBasin.y, left = around.thinning ? around.thinning->left_at(static_cast<double>(x), static_cast<double>(y)) : 1;
            if (left <= 0) continue;
            put(graphics_, "Stands", {kBasin.filled, left});
            put_picture(graphics_, pool.picture, {x - kWide, y - kDeep, x + kWide, y + kDeep}, 1);
        }
    });
    if (!begun) return;
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

void FairyPool::begin(const Frame& frame, const Look& look, const Around& around, bool upper) const {
    graphics_.set_shader(shaders_[ShaderSet::kFairyPool]);
    graphics_.set_filter(true);
    look.put_lamps(upper ? Lamps::kUpper : Lamps::kLower);
    look.put_night();
    look.put_patterns();
    put_texture(graphics_, "Shadow", around.shadows.canvas(), Graphics::kFiltered);
    put_texture(graphics_, "Light", around.light.canvas(), Graphics::kFiltered);
    put_texture(graphics_, "Mirror", around.mirror.canvas(), Graphics::kFiltered);
    put(graphics_, "OnFloor", around.shadows.mapping(frame.atlas, upper).numbers);
    put(graphics_, "Screen", {1 / static_cast<float>(around.size.width), 1 / static_cast<float>(around.size.height), upper ? 1.0f : 0.0f, 0});
    put(graphics_, "Lies", upper ? 0 : kLowerFloor);
    around.water.put_waves(upper);
    constexpr float kAcross = 1.0f / Picture::kWidth, kDown = 1.0f / Picture::kHeight;
    put(graphics_, "OnPool", {-Picture::kLeft * kAcross, -Picture::kTop * kDown, kAcross, kDown});
    // To an eye behind the player it is as wide as he sees it from there: this is that of what is one pixel away.
    put(graphics_, "Pixel", {1 / (frame.density.across * (frame.camera.is_around() ? static_cast<float>(frame.camera.focal()) : 1)), frame.time});
    put(graphics_, "Depths", {Picture::kWater, Picture::kStepDeep, Picture::kBedDeep, Picture::kStep});
    put(graphics_, "Rim", Picture::kRim);
    // Along the stone of a basin: where its water begins, the way that it takes, and how far that is
    constexpr Picture::Run kRun = Picture::kRun;
    const float across = kRun.to_x - kRun.from_x, down = kRun.to_y - kRun.from_y, far = std::hypot(across, down);
    put(graphics_, "Run", {kRun.from_x, kRun.from_y, across / far, down / far});
    put(graphics_, "RunsFor", far);
    constexpr Picture::Basin kBasin = Picture::kBasin;
    put(graphics_, "Basin", {kBasin.x, kBasin.y, kBasin.wide, kBasin.deep});
    put(graphics_, "Filled", {kBasin.filled, kBasin.cut, kBasin.goes_down});
    float petals[4 * std::size(kPetals)], *to = petals;
    for (const Petal& petal : kPetals) {
        constexpr float kCircle = 6.2831853f;
        const float turn = (petal.phase + frame.time * petal.pace) * kCircle, lies = (petal.phase * 3 + frame.time * petal.turns + 0.06f * std::sin(frame.time * 0.02f + petal.x)) * kCircle;
        for (const float value : {petal.x + petal.wide * std::cos(turn), petal.y + petal.high * std::sin(turn), std::cos(lies) / petal.size, std::sin(lies) / petal.size}) *to++ = value;
    }
    put(graphics_, "Petals", petals);
}

}  // namespace beyond
