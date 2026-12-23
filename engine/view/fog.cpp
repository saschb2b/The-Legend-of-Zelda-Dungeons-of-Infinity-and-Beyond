#include "view/fog.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

#include "view/shader_tools.h"
#include "view/wind.h"

namespace beyond {

namespace {
constexpr double kApart = 32;               // rows between two sheets
constexpr double kDeep = 44, kHigh = 40;    // so far one reaches to the north and up
constexpr double kColumn = 24;              // its light is worked out so often across,
constexpr int kRows = 3;                    // and so often up
constexpr double kAside = 24;               // beyond the edges of the picture

double smooth(double from, double to, double x) {
    const double part = std::clamp((x - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
}  // namespace

void Fog::begin(const Frame& frame) {
    // Where one sees the horizon there is another mist (backdrop.h).
    const bool there = frame.lighting.rain() && frame.lighting.mood().mist > 0 && !frame.camera.is_low() && shaders_.has(ShaderSet::kFog);
    clear_.clear();
    next_ = there ? (std::floor((frame.camera.north() - kDeep) / kApart) + 1) * kApart : std::numeric_limits<double>::infinity();
    if (!there) return;
    constexpr std::size_t kMost = 8;
    for (const Stand& stand : frame.stands) {
        const bool is_figure = stand.type->kind == ThingType::kStanding && !stand.form && !stand.type->falls && stand.level == kLevelUpper;
        if (is_figure && clear_.size() < kMost) clear_.push_back({stand.middle, stand.spot.y});
    }
    graphics_.set_shader(shaders_[ShaderSet::kFog]);
    const Look look(graphics_, shaders_, frame);
    look.put_lamps();
    look.put_room(frame.lighting.room_at(frame.camera.x + frame.camera.width() / 2, frame.camera.y + frame.camera.height() / 2), 1);
    look.put_wind();
    put(graphics_, "Fog", frame.lighting.mood().mist);
    graphics_.set_shader(-1);
}

// Most of it lies at the far end and under the trees at both sides. The player always stands in a clear place, and little of it is before
// anybody else.
double Fog::strength_at(const Frame& frame, double x, double y) const {
    const TiltedCamera::Point at = frame.camera.project(x, y, 0);
    const double far = 1 - smooth(0, 0.75, at.y / frame.camera.height());
    const double aside = smooth(0.18, 0.50, std::fabs(at.x / frame.camera.width() - 0.5));
    double much = 0.14 + 0.62 * far + 0.26 * aside;
    if (frame.has_link) much *= 0.25 + 0.75 * smooth(16, 62, std::hypot(x - frame.link_x, (y - frame.link_y) * 1.2));
    for (const Place& place : clear_) much *= 0.35 + 0.65 * smooth(12, 40, std::hypot(x - place.x, y - place.y));
    // Fire dries the air.
    for (const Torches::Torch& torch : frame.lighting.torches().all()) much *= 0.45 + 0.55 * smooth(24, 80, std::hypot(x - torch.x, y - torch.y));
    return much * (0.80 + 0.40 * Wind::gust(static_cast<float>(x), static_cast<float>(y), frame.time));
}

void Fog::draw(const Frame& frame) {
    const double from = std::floor((frame.camera.x - kAside) / kColumn) * kColumn;
    const int columns = static_cast<int>((frame.camera.width() + 2 * kAside) / kColumn) + 1;
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kFog]);
    Look(graphics_, shaders_, frame).put_patterns();
    // Where it is hardly seen the light quality has none: every sheet costs time there.
    const double least = shaders_.has(ShaderSet::kStructure) ? 0 : 0.20;
    corners_.clear();
    for (int row = 0; row <= kRows; row++) {
        const double up = static_cast<double>(row) / kRows, y = next_ - up * kDeep;
        for (int column = 0; column <= columns; column++) {
            const double x = from + column * kColumn, much = std::clamp((strength_at(frame, x, y) - least) / (1 - least), 0.0, 1.0);
            corners_.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<uint32_t>(std::lround(much * 255)) << 24 | 0xffffff,
                                static_cast<float>(up * kHigh), static_cast<float>(up)});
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
    next_ += kApart;
    if (next_ - kDeep > frame.camera.south()) next_ = std::numeric_limits<double>::infinity();
}

}  // namespace beyond
