#include "view/fog.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

#include "view/kept_floor.h"
#include "view/shader_tools.h"
#include "view/stage.h"
#include "view/valley.h"
#include "view/wind.h"

namespace beyond {

namespace {
struct Sheets {
    double apart;       // rows between two of them
    double deep, high;  // so far one reaches to the north and up
    double column;      // its light is worked out so often across,
    double aside;       // and so far beyond the edges of the picture
};
constexpr int kRows = 3;  // and so often up
constexpr Sheets kVillage{32, 44, 40, 24, 24}, kValley{64, 84, 78, 48, 0};

double smooth(double from, double to, double x) {
    const double part = std::clamp((x - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
}  // namespace

bool Fog::begin(const Frame& frame, int level) {
    is_village_ = !frame.lighting.rain();
    const float mist = is_village_ ? frame.lighting.mist() : frame.camera.is_low() ? frame.lighting.mood().mist : 0;
    const bool there = level == (is_village_ ? kLevelLower : kLevelUpper) && mist > 0 && shaders_.has(ShaderSet::kFog);
    clear_.clear();
    const Sheets& sheets = is_village_ ? kVillage : kValley;
    next_ = there ? (std::floor((frame.camera.north() - sheets.deep) / sheets.apart) + 1) * sheets.apart : std::numeric_limits<double>::infinity();
    if (!there) return false;
    constexpr std::size_t kMost = 8;
    for (const Stand& stand : frame.stands) {
        const bool is_figure = stand.type->kind == ThingType::kStanding && !stand.form && !stand.type->falls && stand.level == level;
        if (is_village_ && is_figure && clear_.size() < kMost) clear_.push_back({stand.middle, stand.spot.y});
    }
    graphics_.set_shader(shaders_[ShaderSet::kFog]);
    const Look look(graphics_, shaders_, frame);
    look.put_lamps();
    look.put_room(frame.lighting.room_at(frame.camera.x + frame.camera.width() / 2, frame.camera.y + frame.camera.height() / 2), 1);
    look.put_wind();
    put(graphics_, "Fog", mist);
    put(graphics_, "Low", static_cast<float>(frame.camera.low()));
    if (is_village_) {
        // It has the colour of the air there, a low sun shines through it, and it hardly moves. Steam is paler than that air, or it would be dust. In the
        // light of the winter it would dazzle.
        constexpr float kCalm = 0.22f, kThick = 0.86f, kThrough = 0.26f, kPale = 0.42f, kInWinter = 0.76f;
        const Hour& hour = frame.lighting.hour();
        const Colour warm = hour.air * kThick + Colour{1.00f, 0.92f, 0.78f} * (kThrough * hour.sun.much * (1 - part_of(hour.sun.way[2], 0.15f, 0.60f)));
        const Colour air = mix(warm, Colour{warm.green, warm.green, warm.green}, kPale * hour.sun.much) * (hour.winter ? mix(1.0f, kInWinter, hour.sun.much) : 1);
        put(graphics_, "Air", {air.red, air.green, air.blue, 1});
        put(graphics_, "Wind", {frame.time * kCalm, 0});
    } else {
        put(graphics_, "Air", {0, 0, 0, 0});
    }
    graphics_.set_shader(-1);
    return true;
}

// It lies on the water and flows over its banks, and when there is much of it also between the houses. Whoever walks there is always seen. It comes in long
// clouds that drift, with more open water between them than there is of it: a river has to look like one at every hour.
double Fog::in_the_village(const Frame& frame, double x, double y) {
    constexpr double kOnLand = 0.34, kFrom = 0.30;  // of that over water, and from how much on there is some
    const double near = near_.at(x, y), mist = frame.lighting.mist(), drifts = frame.time * 0.0011;  // about as fast as its wisps (fog_shaders.h)
    const double cloud = smooth(0.1, 1.5, std::sin(x * 0.026 + y * 0.033 + drifts) + 0.7 * std::sin(x * -0.019 + y * 0.051 - 1.5 * drifts));
    double much = near + (1 - near) * kOnLand * smooth(kFrom, 1, mist);
    for (const Heroes::Place& hero : frame.heroes) much *= 0.22 + 0.78 * smooth(14, 58, std::hypot(x - hero.seen_x, (y - hero.seen_y) * 1.2));
    for (const Place& place : clear_) much *= 0.42 + 0.58 * smooth(10, 36, std::hypot(x - place.x, y - place.y));
    return much * cloud;
}

double Fog::strength_at(const Frame& frame, double x, double y) const {
    const double gust = 0.80 + 0.40 * Wind::gust(static_cast<float>(x), static_cast<float>(y), frame.time);
    // Nobody sees the mist in which he is himself. It would cost the lighter qualities most of all.
    const double low = frame.camera.low(), clear = shaders_.have_all() ? 420 : 560;
    return Valley::fog(x, y) * smooth(90, clear, frame.camera.eye().y - y) * low * gust;
}

void Fog::draw(const Frame& frame) {
    const TiltedCamera& camera = frame.camera;
    const Sheets& sheets = is_village_ ? kVillage : kValley;
    const double left = is_village_ ? camera.x : (KeptFloor::kLeft + KeptFloor::kRight) / 2 - Valley::kFoggy, wide = is_village_ ? camera.width() : 2 * Valley::kFoggy;
    const float ground = is_village_ ? kLowerFloor : 0;
    const double from = std::floor((left - sheets.aside) / sheets.column) * sheets.column;
    const int columns = static_cast<int>((wide + 2 * sheets.aside) / sheets.column) + 1;
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kFog]);
    Look(graphics_, shaders_, frame).put_patterns();
    // Where it is hardly seen the light quality has none: every sheet costs time there.
    const double least = shaders_.have_all() ? 0 : 0.20;
    corners_.clear();
    for (int row = 0; row <= kRows; row++) {
        const double up = static_cast<double>(row) / kRows, y = next_ - up * sheets.deep;
        for (int column = 0; column <= columns; column++) {
            const double x = from + column * sheets.column;
            const double much = std::clamp(((is_village_ ? in_the_village(frame, x, y) : strength_at(frame, x, y)) - least) / (1 - least), 0.0, 1.0);
            corners_.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<uint32_t>(std::lround(much * 255)) << 24 | 0xffffff,
                                ground + static_cast<float>(up * sheets.high), static_cast<float>(up)});
        }
    }
    for (int row = 0; row < kRows; row++) {
        for (int column = 0; column < columns; column++) {
            const Vertex* const lower = &corners_[static_cast<size_t>(row * (columns + 1) + column)];
            const Vertex* const upper = lower + columns + 1;
            const Vertex corners[] = {upper[0], upper[1], lower[1], lower[0]};
            constexpr uint32_t kMuch = 0xff000000;
            if (((corners[0].colour | corners[1].colour | corners[2].colour | corners[3].colour) & kMuch) == 0) continue;
            std::copy(std::begin(corners), std::end(corners), graphics_.quads(1, graphics_.plain().texture));
        }
    }
    graphics_.set_shader(-1);
    next_ += sheets.apart;
    if (next_ - sheets.deep > camera.south()) next_ = std::numeric_limits<double>::infinity();
}

}  // namespace beyond
