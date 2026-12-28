// Wood that has grown and still has its bark on: the palisade of the village and the board over its gate, and the knotted roots on walls. One knows each of
// them by its form, also in the lightest quality, where all that is left is one light and one dark colour for each piece.
//
//   test_view_grown
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "view/knotted_roots.h"
#include "view/matter.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/solids.h"
#include "view/village_models.h"
#include "view_bodies.h"

using namespace beyond;

namespace {

Matter::Kind matter_of(const Corner& corner) { return static_cast<Matter::Kind>(corner.colour >> 24 & 31); }

// Only what is made of one of them
template <class Is>
Corners only(const Corners& all, const Is& is) {
    Corners some;
    for (size_t first = 0; first + 4 <= all.size(); first += 4) {
        if (is(all[first])) some.insert(some.end(), all.begin() + static_cast<std::ptrdiff_t>(first), all.begin() + static_cast<std::ptrdiff_t>(first) + 4);
    }
    return some;
}

bool has_colour(const Corner& corner, PaintBox::Colour colour) {
    const float from = static_cast<float>(Props::kOnCanvas) + static_cast<float>(colour * PaintBox::kField);
    return corner.u >= from && corner.u < from + PaintBox::kField;
}
bool is_pale(const Corner& corner) { return has_colour(corner, PaintBox::kCream) || has_colour(corner, PaintBox::kTan) || has_colour(corner, PaintBox::kBrown); }

struct Extent {
    double left = 1e9, right = -1e9, low = 1e9, high = -1e9;
};
Extent extent_of(const Corners& corners) {
    Extent all;
    for (const Corner& corner : corners) {
        const double x = static_cast<double>(corner.x), z = static_cast<double>(corner.z);
        all = {std::min(all.left, x), std::max(all.right, x), std::min(all.low, z), std::max(all.high, z)};
    }
    return all;
}

double way_across(const Corner& corner) { return (static_cast<int>(corner.colour & 255) - 128) / 127.0; }
double way_down(const Corner& corner) { return (static_cast<int>(corner.colour >> 8 & 255) - 128) / 127.0; }

// Its bark ends below a pale point, and it is dark between two that stand side by side: from the side of the one to that of the other. In winter it has a cap of snow.
void test_stakes() {
    bool pointed = true, closed = true, open = true, slim = true, level = true, soft = true, capped = true;
    size_t most = 0, most_snow = 0;
    for (int seed = 0; seed < 40; seed++) {
        for (const bool fine : {true, false}) {
            const Corners alone = build(fine, [&](Modeller& to) { add_stake(to, 5, seed); }), between = build(fine, [&](Modeller& to) { add_stake(to, 5, seed, {5, seed + 41}); });
            const Corners point = only(alone, is_pale), bark = only(alone, [](const Corner& corner) { return has_colour(corner, PaintBox::kOlive); });
            const auto is_dark = [](const Corner& corner) { return has_colour(corner, PaintBox::kBlack); };
            const Extent top = extent_of(point), body = extent_of(bark), all = extent_of(alone), dark = extent_of(only(between, is_dark));
            pointed = pointed && !point.empty() && !bark.empty() && top.high > body.high + 4 && top.low < body.high + 1 && body.low < 0.1;
            slim = slim && all.right - all.left > 6.4 && all.right - all.left < kTile && all.left > -kTile / 2.0 - 0.6 && all.right < kTile / 2.0 + 0.6;
            closed = closed && dark.left > 2.5 && dark.left < body.right + 0.1 && dark.right > dark.left && dark.right < kTile - 2.5 && dark.high < top.high - 3 && dark.low < 0.1;
            open = open && only(alone, is_dark).empty();
            for (const Corner& corner : only(between, is_dark)) soft = soft && (static_cast<double>(corner.z) < dark.high - 0.01 || (matter_of(corner) == Matter::kShade && (corner.colour >> 16 & 255) == 0));
            const auto is_snow = [](const Corner& corner) { return has_colour(corner, PaintBox::kSnow); };
            const Corners winter = build(fine, [&](Modeller& to) { add_stake(to, 5, seed, {}, true); });
            const Extent cap = extent_of(only(winter, is_snow)), bare = extent_of(only(winter, is_pale));
            capped = capped && only(alone, is_snow).empty() && cap.high > top.high + 0.5 && bare.high < cap.high - 1 && bare.high > cap.low && cap.low > body.high + 1.5 && cap.right - cap.left < all.right - all.left + 0.6;
            // One of the gate is taller than those beside it.
            for (const bool taller : {true, false}) {
                const Corners both = build(fine, [&](Modeller& to) { add_stake(to, taller ? 6 : 5, seed, {taller ? 5 : 6, seed + 41}); }), lower = build(fine, [&](Modeller& to) { add_stake(to, 5, taller ? seed + 41 : seed); });
                const double bark_ends = extent_of(only(lower, [](const Corner& corner) { return has_colour(corner, PaintBox::kOlive); })).high, dark_ends = extent_of(only(both, is_dark)).high;
                level = level && dark_ends < bark_ends + 0.1 && dark_ends > bark_ends - 3;
            }
            if (!fine) most = std::max(most, between.size() / 4), most_snow = std::max(most_snow, winter.size() / 4);
        }
    }
    check(pointed, "every stake has its bark up to a pale point");
    check(slim, "and is a little narrower than a tile");
    check(closed && open, "it is dark between two of them, and nothing stands beside one that is alone");
    check(level, "beside a taller one that dark ends where the bark of the lower one does");
    check(soft, "and light comes in there from above, so it has no edge");
    check(capped, "in winter a cap of snow lies on its point, and below that one sees the pale wood");
    check(most <= 30 && most_snow <= 40, "in the lighter qualities each has " + std::to_string(most) + " faces at most, and " + std::to_string(most_snow) + " with its snow");
}

// A bowed roof and a bowed beam, and signs on a board between them
void test_gate() {
    for (const bool fine : {true, false}) {
        const Corners all = build(fine, [](Modeller& to) { add_gate_board(to, 5); });
        const Extent size = extent_of(all);
        check(size.left > -1 && size.right < 49 && size.right - size.left > 47, "the board over the gate is as wide as its picture");
        const auto high_at = [&](double from, double till) {
            double high = -1e9;
            for (const Corner& corner : all) high = corner.x >= static_cast<float>(from) && corner.x <= static_cast<float>(till) ? std::max(high, static_cast<double>(corner.z)) : high;
            return high;
        };
        check(high_at(20, 28) > high_at(-1, 2) + 3 && high_at(20, 28) > high_at(46, 49) + 3, "and its beams come down on both sides");
        const Corners board = only(all, [](const Corner& corner) { return corner.x < 7 && has_colour(corner, PaintBox::kDark) && way_down(corner) > 0.9; });
        const bool leans = std::any_of(board.begin(), board.end(), [&](const Corner& corner) { return std::fabs(corner.y - board.front().y) > 0.01F; });
        const Extent tall = extent_of(board);
        check(tall.high > tall.low + 10 && !leans, "and stands upright");
        const Extent edge = extent_of(only(all, [](const Corner& corner) { return has_colour(corner, PaintBox::kCream); }));
        check(edge.left < size.left + 1 && edge.right > size.right - 1 && only(all, [](const Corner& corner) { return has_colour(corner, PaintBox::kStraw); }).empty(),
              "its roof is of one wood, with the palest line along its edge");
        bool light = false, dark = true;
        for (const Corner& corner : only(all, [](const Corner& of) { return of.z < 31 && std::fabs(of.x - 24) < 9; })) {
            const double down = way_down(corner);
            light = light || (std::hypot(way_across(corner), down) < 0.05 && has_colour(corner, PaintBox::kBrown));
            dark = dark && (down < 0.95 || has_colour(corner, PaintBox::kDark));
        }
        check(light && dark, "and the plank below it has light on its upper side and none on its front");
        check(fine || all.size() / 4 <= 160, "with fewer faces in the lighter qualities: " + std::to_string(all.size() / 4));
        // One cap, not a lump at each end and a third one between them
        const auto is_snow = [](const Corner& corner) { return has_colour(corner, PaintBox::kSnow); };
        const Corners winter = only(build(fine, [](Modeller& to) { add_snowed_gate_board(to, 5); }), is_snow);
        const Extent cap = extent_of(winter);
        bool whole = !winter.empty();
        for (double x = size.left + 1.5; x < size.right - 1.5; x += 0.5) {
            bool lies = false;
            for (size_t first = 0; first + 4 <= winter.size(); first += 4) {
                const Extent face = extent_of({winter.begin() + static_cast<std::ptrdiff_t>(first), winter.begin() + static_cast<std::ptrdiff_t>(first) + 4});
                lies = lies || (face.left <= x && face.right >= x);
            }
            whole = whole && lies;
        }
        check(whole && cap.high > size.high + 0.5 && only(all, is_snow).empty(), "in winter one cap of snow lies on it from one stake to the other");
        check(fine || winter.size() / 4 <= 100, "that has few faces in the lighter qualities, too: " + std::to_string(winter.size() / 4));
    }
}

// How much of the light all shades together keep from a place on the wall
double dark_at(const Corners& shade, double x, double y) {
    double left = 1;
    for (size_t first = 0; first + 4 <= shade.size(); first += 4) {
        constexpr size_t kHalves[][3] = {{0, 1, 2}, {1, 3, 2}};
        for (const auto& half : kHalves) {
            const Corner &a = shade[first + half[0]], &b = shade[first + half[1]], &c = shade[first + half[2]];
            const double b_x = b.x - a.x, b_y = b.y - a.y, c_x = c.x - a.x, c_y = c.y - a.y, whole = b_x * c_y - b_y * c_x;
            if (std::fabs(whole) < 1e-6) continue;
            const double of_b = ((x - a.x) * c_y - (y - a.y) * c_x) / whole, of_c = (b_x * (y - a.y) - b_y * (x - a.x)) / whole;
            const auto much = [](const Corner& corner) { return static_cast<double>(corner.colour >> 16 & 255) / 255; };
            if (of_b > 0 && of_c >= 0 && of_b + of_c < 1) left *= 1 - much(a) - of_b * (much(b) - much(a)) - of_c * (much(c) - much(a));
        }
    }
    return 1 - left;
}

struct Triangle {
    Vector at[3], looks;
    size_t face;
};
// How long the line is along which two of them run through each other, if they do so deeper than one could see
double runs_through(const Triangle& one, const Triangle& other) {
    constexpr double kDeep = 0.12;  // pixels
    Vector way = cross(one.looks, other.looks);
    if (length(way) < 0.02) return 0;
    way = unit(way);
    double from = -1e9, till = 1e9;
    for (const auto& [own, its] : {std::pair(&one, &other), std::pair(&other, &one)}) {
        double far[3], low = 1e9, high = -1e9;
        for (int i = 0; i < 3; i++) far[i] = dot(own->at[i] - its->at[0], its->looks);
        if (*std::max_element(far, far + 3) < kDeep || *std::min_element(far, far + 3) > -kDeep) return 0;
        for (int i = 0; i < 3; i++) {
            const int next = (i + 1) % 3;
            if ((far[i] > 0) == (far[next] > 0)) continue;
            const double place = dot(own->at[i] + (own->at[next] - own->at[i]) * (far[i] / (far[i] - far[next])), way);
            low = std::min(low, place), high = std::max(high, place);
        }
        from = std::max(from, low), till = std::min(till, high);
    }
    return std::max(till - from, 0.0);
}
// How many faces of something on a wall run through others
size_t crossed_faces(const Corners& corners) {
    constexpr double kLong = 0.35;  // pixels
    std::vector<Triangle> all;
    for (size_t first = 0; first + 4 <= corners.size(); first += 4) {
        const auto at = [&](size_t i) { return Vector{static_cast<double>(corners[first + i].x), static_cast<double>(corners[first + i].y) * kSolidRise, static_cast<double>(corners[first + i].z)}; };
        for (const std::array<size_t, 3>& half : {std::array<size_t, 3>{{0, 1, 2}}, std::array<size_t, 3>{{1, 3, 2}}}) {
            const Vector way = cross(at(half[1]) - at(half[0]), at(half[2]) - at(half[0]));
            if (length(way) > 1e-4) all.push_back({{at(half[0]), at(half[1]), at(half[2])}, unit(way), first / 4});
        }
    }
    std::vector<bool> crossed(corners.size() / 4);
    for (size_t i = 0; i < all.size(); i++) {
        for (size_t k = i + 1; k < all.size(); k++) {
            if (all[i].face != all[k].face && runs_through(all[i], all[k]) > kLong) crossed[all[i].face] = crossed[all[k].face] = true;
        }
    }
    return static_cast<size_t>(std::count(crossed.begin(), crossed.end(), true));
}

// Roots tied into knots, so that one sees the wall through each of them.
void test_knots() {
    const std::pair<const char*, void (*)(Modeller&)> kinds[] = {{"the ruins", add_knotted_roots}, {"Moldorm's floor", add_wet_roots}};
    for (const auto& [name, add] : kinds) {
        for (const bool fine : {true, false}) {
            const std::string where = std::string("the roots of ") + name + (fine ? "" : ", also with fewer faces");
            // They hang on a wall, so one looks right at them. This space lies on its back, and so it has to look up.
            Corners corners = build(fine, add);
            const size_t crossed = crossed_faces(only(corners, [](const Corner& corner) { return matter_of(corner) != Matter::kShade; }));
            check(crossed <= 4, "none of " + where + " runs through the side of another: " + std::to_string(crossed) + " faces do");
            for (Corner& corner : corners) corner.z = 0;
            const Corners roots = only(corners, [&](const Corner& corner) { return matter_of(corner) != Matter::kShade; });
            const auto covered = [&](double x, double y) { return is_covered(roots, {x, y * TiltedCamera::kCosine}); };
            // The largest round hole in some part of the wall: its radius in pixels
            const auto hole_in = [&](double left, double top, double right, double bottom) {
                double largest = 0;
                for (double y = top; y < bottom; y += 0.15) {
                    for (double x = left; x < right; x += 0.1) {
                        const auto is_open = [&](double radius) {
                            for (int i = 0; i < 8; i++) {
                                if (covered(x + radius * std::cos(i * 0.7854), y + radius * std::sin(i * 0.7854))) return false;
                            }
                            return true;
                        };
                        if (covered(x, y)) continue;
                        while (largest < 1 && is_open(largest + 0.05)) largest += 0.05;
                    }
                }
                return largest;
            };
            double least = 1;
            for (const double half : {0.0, 16.0}) least = std::min({least, hole_in(half + 10.4, 3.2, half + 12.8, 6.4), hole_in(half + 10.9, 10.4, half + 13.2, 13.2), hole_in(half + 3.2, 12.4, half + 5.6, 17)});
            check(least > 0.3, "one sees the wall through the three holes in each half of " + where + ": the smallest has a radius of " + std::to_string(least));
            check(covered(1.4, 16) && covered(7.3, 16) && covered(17.4, 16) && covered(23.3, 16), "and there is a root on both sides of each hole");
            const Corners shade = only(corners, [&](const Corner& corner) { return matter_of(corner) == Matter::kShade; });
            check(!roots.empty() && !shade.empty() && std::none_of(shade.begin(), shade.end(), [](const Corner& corner) { return (corner.colour >> 24 & kGrownUp) != 0; }), "all of them lie in their own shade, and that does not glow");
            // Right beside the first root on the way from some place in some direction
            const auto dark_beside = [&](double x, double y, double across, double down) {
                for (int i = 0; i < 200 && !covered(x, y); i++) x += 0.05 * across, y += 0.05 * down;
                return dark_at(shade, x - 0.3 * across, y - 0.3 * down);
            };
            // Left of the long ring, below it, and to the right of the knot at the end
            const double beside = std::min({dark_beside(-4, 16, 1, 0), dark_beside(4.5, 26, 0, -1), dark_beside(36, 4.5, -1, 0)}), away = std::max(dark_at(shade, -3.5, 16), dark_at(shade, 4.5, 26));
            check(beside > 0.45 && away < 0.1, "a dark line parts them from the wall: " + std::to_string(beside) + " beside them and " + std::to_string(away) + " further away");
            check(fine || corners.size() / 4 <= 260, "and they have few faces then: " + std::to_string(corners.size() / 4));
            // Whatever of them looks up does not look to a side as well, so the light on it goes on to where a bend comes down again.
            Corners upper;
            std::copy_if(roots.begin(), roots.end(), std::back_inserter(upper), [](const Corner& corner) { return matter_of(corner) == Matter::kWood && way_down(corner) < -0.85; });
            const auto [first, last] = std::minmax_element(upper.begin(), upper.end(), [](const Corner& a, const Corner& b) { return a.x < b.x; });
            check(!upper.empty() && last->x - first->x > 20 && std::all_of(upper.begin(), upper.end(), [](const Corner& corner) { return std::fabs(way_across(corner)) < 0.4; }), "light lies along their upper sides");
            // At the upper right of each ring, and near the thick end. A face that only touches the rim of one belongs to it, but has the colour of bark there.
            const Corners smooth = only(roots, [](const Corner& corner) { return matter_of(corner) != Matter::kWood; });
            bool gleams = true;
            for (const double half : {0.0, 16.0}) {
                for (const auto& [x, y] : {std::pair(13.5, 3.3), {6.6, 12.5}, {10.6, 20.3}}) gleams = gleams && is_covered(smooth, {half + x, y * TiltedCamera::kCosine});
            }
            check(gleams && smooth.size() * 5 < roots.size() * 2, "in each half a few bends are worn smooth, and all other bark is dull: " + std::to_string(smooth.size() / 4) + " of " + std::to_string(roots.size() / 4) + " faces are");
        }
    }
}

// What has bark says so in the better qualities, and its bark is never drawn out.
void test_bark() {
    const auto barks = [](bool fine, const auto& add) {
        const Corners all = build_grown(fine, add);
        return std::count_if(all.begin(), all.end(), WoodGrain::is_bark);
    };
    const auto stake = [](Modeller& to) { add_stake(to, 5, 3); };
    check(barks(true, stake) > 80 && barks(true, add_knotted_roots) > 700 && barks(true, add_wet_roots) > 700, "stakes and roots have bark");
    check(barks(false, stake) + barks(false, add_knotted_roots) == 0, "the lighter qualities do without");
    check(barks(true, [](Modeller& to) { add_gate_board(to, 3); }) == 0, "and so does what has been planed");
}

}  // namespace

int main() {
    test_stakes();
    test_gate();
    test_knots();
    test_bark();
    return result();
}
