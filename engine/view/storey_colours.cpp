#include "view/storey_colours.h"

#include <algorithm>
#include <cmath>

#include "view/atlas.h"
#include "view/corner_light.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/solids.h"
#include "view/wood_grain.h"

namespace beyond {
namespace {

constexpr double kSteps = 2048, kPlace = 4096, kMost = kPlace - 1;  // of each number, and where the second one of both begins (storey_shaders.h)

double smooth(double from, double to, double at) {
    at = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return at * at * (3 - 2 * at);
}

}  // namespace

bool StoreyColour::is_known(const Corner& corner) { return corner.u >= Props::kOnCanvas && static_cast<double>(corner.v) >= Modeller::kPlain; }

bool StoreyColour::runs(const Corner& corner) {
    const uint32_t matter = corner.colour >> 24;
    return (matter & 31) == Matter::kWet && (matter & kFlames);
}

StoreyColour StoreyColour::of(const Corner& corner) {
    static const Pixels kBox = PaintBox::picture();
    const uint32_t matter = corner.colour >> 24;
    const Corner bare = WoodGrain::without(corner);
    const double row = std::fmod(bare.v, Modeller::kPlain);
    const int line = std::clamp(static_cast<int>(row) - Atlas::kPaints, 0, kBox.height - 1);
    const double column = static_cast<double>(bare.u - Props::kOnCanvas), mark = std::fmod(column, PaintBox::kField);
    const uint8_t* const pixel = &kBox.rgba[static_cast<size_t>(line * kBox.width + std::clamp(static_cast<int>(column), 0, kBox.width - 1)) * 4];
    StoreyColour colour{pixel[0] / 255.0, pixel[1] / 255.0, pixel[2] / 255.0};
    // As own_stone and from_above do it (stone_shaders.h). Nothing says how much of that light the wall over it keeps away, so all of it has a fifth less. Light that lies there has none of that.
    if (std::fabs(mark - 1.875) < 0.475 && (matter & 31) != Matter::kShade) {
        const double x = ((corner.colour & 255) - 128.0) / 127, y = ((corner.colour >> 8 & 255) - 128.0) / 127, up = std::sqrt(std::max(1 - x * x - y * y, 0.0));
        const double much = smooth(0.35, 0.85, up) * (std::fabs(mark - 1.75) < 0.12 ? 1.6 : 1), dusted = 1.1 * much, grey = 0.30 * colour.red + 0.59 * colour.green + 0.11 * colour.blue;
        for (double* const one : {&colour.red, &colour.green, &colour.blue}) *one = (*one + (grey - *one) * 0.4 * much) * (1 + dusted) * (1 - 0.18 * dusted);
    }
    // A coloured shade has no glow of its own. Use that number to distinguish haze from black before its row is lost.
    if (matter == Matter::kShade && is_known(corner) && row >= first_haze()) colour.lit = 1;
    bool cut = false;
    constexpr double kAll = 60;  // StoreyMason::lit
    if ((matter & kBeats) && (matter & 31) != Matter::kFire && WoodGrain::is_told(corner)) colour.lit = std::clamp(WoodGrain::place_of(corner, cut).along / kAll, 0.0, 1.0);
    return colour;
}

void StoreyColour::tell(Corner& corner) const {
    const auto step = [](double much, double steps) { return std::clamp(std::round(much * steps), 0.0, kMost); };
    corner.u = static_cast<float>(step(red, kSteps) * kPlace + step(green, kSteps));
    corner.v = static_cast<float>(step(blue, kSteps) * kPlace + step(lit, kMost));
}

StoreyColour StoreyColour::told_by(const Corner& corner) {
    const double u = static_cast<double>(corner.u), v = static_cast<double>(corner.v);
    return {std::floor(u / kPlace) / kSteps, std::fmod(u, kPlace) / kSteps, std::floor(v / kPlace) / kSteps, std::fmod(v, kPlace) / kMost};
}

bool tell_colours(std::vector<Corner>& corners, size_t from, size_t count) {
    bool runs = false;
    for (size_t i = from; i < std::min(from + count, corners.size()); i++) {
        if (StoreyColour::runs(corners[i])) runs = true;
        else StoreyColour::of(corners[i]).tell(corners[i]);
    }
    return runs;
}

}  // namespace beyond
