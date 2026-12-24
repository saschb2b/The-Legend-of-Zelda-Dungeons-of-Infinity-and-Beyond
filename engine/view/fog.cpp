#include "view/fog.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

#include "view/kept_floor.h"
#include "view/shader_tools.h"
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
constexpr int kRows = 3;                    // and so often up
// In a room, and in the valley around the first floor (valley.h), whose far end one sees
constexpr Sheets kRoom{32, 44, 40, 24, 24}, kValley{64, 84, 78, 48, 0};
const Sheets& sheets_for(const TiltedCamera& camera) { return camera.is_low() ? kValley : kRoom; }

double smooth(double from, double to, double x) {
    const double part = std::clamp((x - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
}  // namespace

void Fog::begin(const Frame& frame) {
    const bool there = frame.lighting.rain() && frame.lighting.mood().mist > 0 && shaders_.has(ShaderSet::kFog);
    clear_.clear();
    const Sheets& sheets = sheets_for(frame.camera);
    next_ = there ? (std::floor((frame.camera.north() - sheets.deep) / sheets.apart) + 1) * sheets.apart : std::numeric_limits<double>::infinity();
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
    put(graphics_, "Low", static_cast<float>(frame.camera.low()));
    graphics_.set_shader(-1);
}

// Most of it lies at the far end and under the trees at both sides. The player always stands in a clear place, and little of it is before
// anybody else.
double Fog::strength_at(const Frame& frame, double x, double y) const {
    const double gust = 0.80 + 0.40 * Wind::gust(static_cast<float>(x), static_cast<float>(y), frame.time);
    // Nobody sees the mist in which he is himself. It would cost the lighter qualities most of all.
    const double low = frame.camera.low(), clear = shaders_.have_all() ? 420 : 560;
    const double valley = low > 0 ? Valley::fog(x, y) * smooth(90, clear, frame.camera.eye().y - y) : 0;
    if (low >= 1) return valley * gust;
    const TiltedCamera::Point at = frame.camera.project(x, y, 0);
    const double far = 1 - smooth(0, 0.75, at.y / frame.camera.height());
    const double aside = smooth(0.18, 0.50, std::fabs(at.x / frame.camera.width() - 0.5));
    double much = 0.14 + 0.62 * far + 0.26 * aside;
    if (frame.has_link) much *= 0.25 + 0.75 * smooth(16, 62, std::hypot(x - frame.link_x, (y - frame.link_y) * 1.2));
    for (const Place& place : clear_) much *= 0.35 + 0.65 * smooth(12, 40, std::hypot(x - place.x, y - place.y));
    // Fire dries the air.
    for (const Torches::Torch& torch : frame.lighting.torches().all()) much *= 0.45 + 0.55 * smooth(24, 80, std::hypot(x - torch.x, y - torch.y));
    return (much + (valley - much) * low) * gust;
}

void Fog::draw(const Frame& frame) {
    const TiltedCamera& camera = frame.camera;
    const Sheets& sheets = sheets_for(camera);
    double left = camera.x, wide = camera.width();
    if (camera.is_low()) {
        left = (KeptFloor::kLeft + KeptFloor::kRight) / 2 - Valley::kFoggy;
        wide = 2 * Valley::kFoggy;
    }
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
            const double much = std::clamp((strength_at(frame, x, y) - least) / (1 - least), 0.0, 1.0);
            corners_.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<uint32_t>(std::lround(much * 255)) << 24 | 0xffffff,
                                static_cast<float>(up * sheets.high), static_cast<float>(up)});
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
