#include "view/own_light.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/matter.h"
#include "view/solids.h"
#include "view/wood_grain.h"

namespace beyond {

namespace {

// A part of a face, what each of its corners has of the light, and how much of any light comes to it: a corner that is darker than the others of its face lies deeper.
struct Piece {
    Vector at[4], facing[4];
    double lit[4] = {}, open[4] = {1, 1, 1, 1};
    int halved = 0;
};

Vector place_of(const Corner& corner) { return {static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)}; }
Vector facing_of(const Corner& corner) {
    const auto turned = [&](int from) { return (static_cast<double>(corner.colour >> from & 255) - 128) / 127; };
    return {turned(0), turned(8), std::sqrt(std::max(1 - turned(0) * turned(0) - turned(8) * turned(8), 0.0))};
}

// The left or the right one of its halves, or the upper or the lower one
Piece half_of(const Piece& whole, bool is_across, bool is_second, const OwnLight::Known& known) {
    Piece half = whole;
    half.halved++;
    constexpr size_t kAcross[2][2] = {{0, 1}, {2, 3}}, kDown[2][2] = {{0, 2}, {1, 3}};
    for (const auto& [first, last] : is_across ? kAcross : kDown) {
        const size_t moved = is_second ? first : last;
        half.at[moved] = (whole.at[first] + whole.at[last]) * 0.5;
        half.facing[moved] = (whole.facing[first] + whole.facing[last]) * 0.5;
        half.open[moved] = (whole.open[first] + whole.open[last]) * 0.5;
        half.lit[moved] = known(half.at[moved], half.facing[moved]);
    }
    return half;
}

}  // namespace

double OwnLight::at(const Vector& place, const Vector& facing) const {
    double light = 0;
    for (const Source& source : sources_) {
        const Vector way = source.at - place;
        const double far = length(way), part = far / source.reach, turned = std::max(dot(facing, way) / std::max(far, 1.0), 0.0);
        if (part < 1) light += source.strong * (1 - part * part) * (1 - part * part) * (0.30 + 0.70 * turned);
    }
    return std::min(light, 1.0);
}

uint32_t OwnLight::light_of(double strong, double across, double down, bool lies) const {
    return body_colour(across, down, 255 * std::clamp(strong, 0.0, 1.0), static_cast<int>(Matter::kShade) | kGleams | (lies ? kLies : 0));
}

bool OwnLight::is_near(const Corner* face) const {
    Vector middle;
    double wide = 0;
    for (size_t i = 0; i < 4; i++) middle = middle + place_of(face[i]) * 0.25;
    for (size_t i = 0; i < 4; i++) wide = std::max(wide, length(place_of(face[i]) - middle));
    return std::any_of(sources_.begin(), sources_.end(), [&](const Source& source) { return length(source.at - middle) < source.reach + wide; });
}

void OwnLight::lay(std::vector<Corner>& to, size_t first) const {
    if (!sources_.empty()) lay(to, first, {});
}

void OwnLight::lay(std::vector<Corner>& to, size_t first, const Known& known) const {
    constexpr uint32_t kKinds = 31, kMatter = 24;
    const std::vector<Corner> faces(to.begin() + static_cast<std::ptrdiff_t>(first), to.end());
    to.resize(first);
    for (size_t i = 0; i + 3 < faces.size(); i += 4) {
        const Corner* const face = &faces[i];
        to.insert(to.end(), face, face + 4);
        const uint32_t kind = face->colour >> kMatter & kKinds;
        const bool is_joint = std::any_of(joints_.begin(), joints_.end(), [&](const auto& joint) { return first + i >= joint.first && first + i < joint.second; });
        if (kind == Matter::kShade || kind == Matter::kFire || is_joint) continue;
        if (known) lay_on(to, face, known);
        else if (kind != Matter::kGlass && is_near(face)) lay_on(to, face, [this](const Vector& place, const Vector& facing) { return at(place, facing); });
    }
}

void OwnLight::lay_on(std::vector<Corner>& to, const Corner* face, const Known& known) const {
    constexpr double kSmall = 2.4;
    constexpr int kHalved = 6;
    // In the lighter qualities, and there less of it where the room has light of its own, too: nobody sees the rest of it then.
    const double least = is_fine_ ? 0.015 : is_dark_ ? 0.04 : 0.16, even = is_fine_ ? 0.055 : is_dark_ ? 0.16 : 0.24, large = is_fine_ ? 20 : 30;
    const auto light_there = [&](size_t i) { return static_cast<double>(face[i].colour >> 16 & 255); };
    const double lightest = std::max({light_there(0), light_there(1), light_there(2), light_there(3)});
    Piece whole;
    for (size_t i = 0; i < 4; i++) {
        if (lightest > 0) whole.open[i] = light_there(i) / lightest;
        whole.at[i] = place_of(face[i]);
        whole.facing[i] = facing_of(face[i]);
        whole.lit[i] = known(whole.at[i], whole.facing[i]);
    }
    std::vector<Piece> open{whole};
    while (!open.empty()) {
        const Piece piece = open.back();
        open.pop_back();
        const double wide = std::max(length(piece.at[1] - piece.at[0]), length(piece.at[3] - piece.at[2])), high = std::max(length(piece.at[2] - piece.at[0]), length(piece.at[3] - piece.at[1]));
        const double most = *std::max_element(std::begin(piece.lit), std::end(piece.lit)), mean = (piece.lit[0] + piece.lit[1] + piece.lit[2] + piece.lit[3]) / 4;
        const double there = known((piece.at[0] + piece.at[1] + piece.at[2] + piece.at[3]) * 0.25, (piece.facing[0] + piece.facing[1] + piece.facing[2] + piece.facing[3]) * 0.25);
        const double longest = std::max(wide, high);
        if (piece.halved < kHalved && (longest > large || (longest > kSmall && std::fabs(there - mean) > even))) {
            for (const bool is_second : {true, false}) open.push_back(half_of(piece, wide >= high, is_second, known));
            continue;
        }
        if (std::max(most, there) < least) continue;
        for (size_t i = 0; i < 4; i++) {
            Corner corner = WoodGrain::without(face[0]);
            corner.x = static_cast<float>(piece.at[i].x), corner.y = static_cast<float>(piece.at[i].y), corner.z = static_cast<float>(piece.at[i].z);
            corner.colour = light_of(piece.lit[i] * piece.open[i], 0, 0, is_dark_);
            to.push_back(corner);
        }
    }
}

void OwnLight::shine(std::vector<Corner>& to, const Vector (&places)[4], PaintBox::Colour colour, const double (&strong)[4]) const {
    const Modeller::Paint paint = painted(colour, Matter::kShade);
    // One of the two is there where the room is dark, and the other one where it is not.
    for (const bool lies : {false, true}) {
        if (lies && !is_dark_) continue;
        for (size_t i = 0; i < 4; i++) {
            to.push_back({static_cast<float>(places[i].x), static_cast<float>(places[i].y), static_cast<float>(places[i].z), light_of(strong[i], 0, 0, lies), static_cast<float>(paint.column),
                          static_cast<float>(paint.row + Modeller::kPlain)});
        }
    }
}

void OwnLight::glow(std::vector<Corner>& to, const Vector& middle, const Vector& aside, const Vector& up, PaintBox::Colour colour, double strong) const {
    const Modeller::Paint paint = painted(colour, Matter::kShade);
    for (int i = 0; i < 4; i++) {
        const double across = i % 2 ? 1 : -1, down = i / 2 ? 1 : -1;
        const Vector at = middle + aside * across - up * down;
        to.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), light_of(strong, across, down, is_dark_), static_cast<float>(paint.column), static_cast<float>(paint.row + Modeller::kPlain)});
    }
}

}  // namespace beyond
