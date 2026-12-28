// The light in the corners of a mesh, as Modeller makes them: less of it where something stands before a wall, or where that goes into the dark.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/matter.h"
#include "view/solids.h"

namespace beyond {

// The colour of a shade: one pixel of the paint box (haze_of), or nothing for the dark
struct ShadePaint {
    float u = 0, v = 0;
};

// From this row of the canvas of colours on (PaintBox::kOfWood) a shade is haze, which hides things with its own colour. The shader of bodies knows it as HAZES.
int first_haze();

// 0 at 0 and 1 at 1, and level at both ends
inline double eased(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// Roots that go out of sight say two things with one number, each in so many steps: how much light they have, and how much of them is there.
struct FadingRoot {
    static constexpr uint32_t kSteps = 16;
    static bool is(const Corner& corner) { return (corner.colour >> 24 & (31 | kIsCard | kFadingRoot)) == (static_cast<uint32_t>(Matter::kRoots) | kFadingRoot); }
    static uint32_t number(double light, double there) { return static_cast<uint32_t>(std::lround(light * (kSteps - 1))) * kSteps + static_cast<uint32_t>(std::lround(there * (kSteps - 1))); }
    static double light_in(uint32_t number) { return static_cast<double>(number / kSteps) / (kSteps - 1); }
    static double there_in(uint32_t number) { return static_cast<double>(number % kSteps) / (kSteps - 1); }
};

// `part(corner)` says how much of its light each one keeps, from this one on. What only swallows light (Matter::kShade) swallows more of it there. On something polished
// the last digit stays as it is: it says whether the face shows a small light (find_small_light), and a face whose corners do not agree on that is strewn with bright dots.
template <typename Part>
void darken(std::vector<Corner>& corners, size_t first, Part&& part) {
    constexpr uint32_t kLight = 16, kMatter = 24;  // where the light from above is in their colour, and what they are made of
    for (size_t i = first; i < corners.size(); i++) {
        Corner& corner = corners[i];
        const uint32_t matter = corner.colour >> kMatter, digits = is_polished(matter) ? 254 : 255;
        const uint32_t before = corner.colour >> kLight & digits;
        const double light = before, keeps = std::clamp(static_cast<double>(part(corner)), 0.0, 1.0);
        const double left = matter == Matter::kShade ? 255 - (255 - light) * keeps : light * keeps;
        const uint32_t now = FadingRoot::is(corner) ? FadingRoot::number(FadingRoot::light_in(before) * keeps, FadingRoot::there_in(before)) : static_cast<uint32_t>(std::lround(left));
        corner.colour = (corner.colour & ~(digits << kLight)) | (now & digits) << kLight;
    }
}

// Roots and the shades below them, from this corner on, go out of sight: `left(corner)` says how much of each is still there. What is behind them is as light or as dark as
// it is, so nothing that lies over them could have its colour. It comes after all that changes their light, and leaves out the faces of which nobody would see anything.
template <typename Left>
void dissolve(std::vector<Corner>& corners, size_t first, Left&& left) {
    constexpr uint32_t kLight = 16;
    size_t kept = first;
    for (size_t face = first; face + 3 < corners.size(); face += 4) {
        double there[4], least = 1, most = 0;
        for (size_t i = 0; i < 4; i++) there[i] = std::clamp(static_cast<double>(left(corners[face + i])), 0.0, 1.0), least = std::min(least, there[i]), most = std::max(most, there[i]);
        if (most * (FadingRoot::kSteps - 1) < 0.5) continue;
        const bool is_root = (corners[face].colour >> 24 & 31) == Matter::kRoots;
        for (size_t i = 0; i < 4; i++) {
            Corner corner = corners[face + i];
            const uint32_t light = corner.colour >> kLight & 255, now = is_root ? FadingRoot::number(light / 255.0, there[i]) : static_cast<uint32_t>(std::lround(light * there[i]));
            if (least < 1) corner.colour = (corner.colour & ~(255u << kLight)) | now << kLight | (is_root ? static_cast<uint32_t>(kFadingRoot) << 24 : 0);
            corners[kept++] = corner;
        }
    }
    corners.resize(kept);
}

// That only takes the light from above. What really goes into the dark, for whoever sees where it ends, needs dark that lies over its faces from this one on, or
// the haze of this colour: `part(corner)` says how much of each corner that hides.
template <typename Part>
void cover_with(const ShadePaint& paint, std::vector<Corner>& corners, size_t first, Part&& part) {
    constexpr double kSeen = 0.01;  // With less of it nobody sees any.
    const size_t last = corners.size();
    for (size_t face = first; face + 3 < last; face += 4) {
        double dark[4], most = 0;
        for (size_t i = 0; i < 4; i++) most = std::max(most, dark[i] = std::clamp(static_cast<double>(part(corners[face + i])), 0.0, 1.0));
        for (size_t i = 0; i < 4 && most > kSeen; i++) {
            Corner over = corners[face + i];
            over.colour = body_colour(0, 0, 255 * dark[i], Matter::kShade), over.u = paint.u, over.v = paint.v;
            corners.push_back(over);
        }
    }
}
template <typename Part>
void cover_with_dark(std::vector<Corner>& corners, size_t first, Part&& part) { cover_with({}, corners, first, part); }

}  // namespace beyond
