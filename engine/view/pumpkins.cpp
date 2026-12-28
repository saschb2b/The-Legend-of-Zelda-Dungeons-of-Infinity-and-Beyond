#include "view/pumpkins.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>
#include <vector>

#include "view/all_around.h"
#include "view/arcade_joinery.h"
#include "view/burning.h"
#include "view/gleams.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/turn.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;
constexpr double kLeansBack = 0.30;  // so that one sees its face from above
constexpr double kFaceHigh = 0.42;   // the middle of that over the widest part, as an angle
constexpr double kLowest = -0.40;    // where it ends below, of half a circle
constexpr Matter::Kind kSkin = Matter::kBone;  // It is as dull as that.

struct Kind {
    double wide, high;               // half its size
    int ribs;
    Box::Colour skin, groove;
    double light;
    double bends;                    // where its stalk leans to
};
constexpr Kind kKinds[kPumpkins] = {
    {6.15, 4.9, 8, Box::kPumpkin, Box::kDeepPumpkin, 1.0, 0.7},
    {5.55, 5.5, 7, Box::kDeepPumpkin, Box::kPumpkinShade, 1.12, -0.6},
    {6.45, 4.35, 9, Box::kPalePumpkin, Box::kPumpkin, 1.0, -0.9},
    {5.95, 4.75, 8, Box::kPumpkin, Box::kPumpkinShade, 0.90, 0.3},
};

// --- What is cut out -------------------------------------------------------------------------------------------------

// From its left end to its right one: where that place is, and its upper and its lower edge. In pixels from the middle of the face, up and to the right
struct Cut {
    double at, top, foot;
};
using Hole = std::vector<Cut>;

Hole mirror(const Hole& hole) {
    Hole other;
    for (auto cut = hole.rbegin(); cut != hole.rend(); ++cut) other.push_back({-cut->at, cut->top, cut->foot});
    return other;
}
Hole round_hole(double x, double y, double wide, double high, int parts) {
    Hole hole;
    for (int i = 0; i <= parts; i++) {
        const double angle = kPi * (1 - static_cast<double>(i) / parts), up = std::sin(angle) * high;
        hole.push_back({x + std::cos(angle) * wide, y + up, y - up});
    }
    return hole;
}

std::vector<Hole> face_of(int which, bool fine) {
    std::vector<Hole> face;
    const auto both = [&](const Hole& hole) { face.push_back(hole), face.push_back(mirror(hole)); };
    switch (which) {
        case 0:
            // Three corners each, and a wide grin with two teeth
            both({{-3.5, 0.55, 0.45}, {-2.3, 2.75, 0.35}, {-1.05, 0.55, 0.45}});
            face.push_back({{-0.62, -0.55, -0.65}, {0, 0.45, -0.70}, {0.62, -0.55, -0.65}});
            face.push_back({{-4.2, -0.35, -0.50}, {-3.2, -1.15, -2.10}, {-2.05, -1.55, -2.75}, {-2.0, -2.20, -2.78}, {-1.0, -2.40, -3.08}, {-0.95, -1.72, -3.08}, {0.55, -1.75, -3.10}, {0.6, -1.75, -2.45},
                            {1.6, -1.65, -2.32}, {1.65, -1.62, -2.90}, {3.2, -1.15, -2.10}, {4.2, -0.35, -0.50}});
            break;
        case 1:
            // One that is up to something: its eyes come down to the middle, and its mouth goes up and down
            both({{-3.7, 2.7, 2.45}, {-2.9, 2.15, 0.85}, {-1.9, 1.45, 0.45}, {-0.85, 0.65, 0.35}});
            face.push_back({{-4.1, -0.25, -0.40}, {-3.2, -1.75, -2.35}, {-2.3, -1.05, -2.0}, {-1.4, -2.05, -2.95}, {-0.45, -1.30, -2.4}, {0.45, -2.1, -3.1}, {1.4, -1.25, -2.3}, {2.3, -1.85, -2.75}, {3.2, -0.85, -1.65},
                            {4.1, -0.25, -0.40}});
            break;
        case 2:
            // One that is surprised
            both(round_hole(-2.3, 1.45, 1.0, 1.1, fine ? 5 : 3));
            face.push_back({{-0.5, -0.10, -0.20}, {0, 0.50, -0.25}, {0.5, -0.10, -0.20}});
            face.push_back(round_hole(0, -1.55, 1.35, 0.95, fine ? 6 : 4));
            break;
        default:
            // And one that has just woken up, with a tooth
            both({{-3.6, 2.05, 1.85}, {-3.05, 2.15, 0.75}, {-2.2, 2.10, 0.25}, {-1.35, 1.95, 0.65}, {-0.8, 1.80, 1.60}});
            face.push_back({{-0.62, -0.72, -0.82}, {0, 0.02, -0.86}, {0.62, -0.72, -0.82}});
            face.push_back({{-3.7, -1.35, -1.55}, {-2.6, -1.60, -2.35}, {-0.55, -1.75, -2.70}, {-0.5, -1.75, -2.10}, {0.6, -1.75, -2.10}, {0.65, -1.75, -2.70}, {2.6, -1.60, -2.35}, {3.7, -1.35, -1.55}});
            break;
    }
    return face;
}

// --- The body --------------------------------------------------------------------------------------------------------

class Body {
public:
    Body(Modeller& to, const Kind& kind, double turned) : to_(to), kind_(kind), turned_(turned) {}

    // Its ribs, and the dark grooves between them: they share their edges, and those in the north come first. It begins below its stalk and ends just above the ground.
    void skin() {
        constexpr double kNarrow = 0.11;
        const bool fine = to_.is_fine();
        const std::vector<double> ups = rows_of(fine);
        const int rows = static_cast<int>(ups.size()) - 1;
        const Paint paint = painted(kind_.skin, kSkin, kind_.light, 0.62), dark = painted(kind_.groove, kSkin, kind_.light * 0.90, 0.62);
        const double half = kPi / kind_.ribs;
        const auto lay = [&](double middle, double wide, int columns, const Paint& colour) {
            cover(columns, rows, colour, [&](double across, double below) { return on(middle + wide * (1 - 2 * across), kPi * ups[static_cast<size_t>(std::lround(below * rows))], 0); });
        };
        for (int k = 0; k < kind_.ribs; k++) {
            const double middle = kPi / 2 + turned_ + half * 2 * ((kind_.ribs - k) / 2) * (k % 2 ? -1 : 1);
            lay(middle + half, half * kNarrow, 1, dark);
            lay(middle, half * (1 - kNarrow), fine ? 2 : 1, paint);
        }
    }
    // What it stands on. One sees that when it flies.
    void foot() {
        const Paint dark = painted(kind_.groove, kSkin, kind_.light * 0.90, 0.62);
        cover(kind_.ribs / 2, 1, dark, [&](double across, double below) { return on(kPi * (below < 0.5 ? 2 - across : across), kPi * kLowest, 0); });
    }
    // Where it has grown on it spreads to five sides, and its end is dry.
    void stalk() {
        const bool fine = to_.is_fine();
        const Paint green = painted(Box::kStalk, Matter::kWood, 1, 0.7), dry = painted(Box::kOlive, Matter::kWood, 1.05);
        const double top = on(0, kPi / 2, 0).z, side = kind_.bends;
        const struct { Vector at; double wide, spreads; } kRings[] = {{{0, 0, top}, fine ? 2.2 : 1.7, fine ? 0.9 : 0}, {{side * 0.35, 0.15, top + 1.35}, 0.86, 0.06}, {{side * 1.75, 0.75, top + 3.3}, 0.86, 0}};
        const int sides = fine ? 10 : 6, rows = static_cast<int>(std::size(kRings)) - 1;
        // Its foot lies on the skin all around.
        const auto foot = [&](double around) {
            const double up = kPi * rows_of(fine)[0], next = kPi * rows_of(fine)[1], wide = kRings[0].wide + kRings[0].spreads * std::cos(around * 5);
            const Vector inner = on(around, up, 0), outer = on(around, next, 0);
            const double from = std::hypot(inner.x, inner.y), part = (wide - from) / (std::hypot(outer.x, outer.y) - from);
            return inner + (outer - inner) * part + Vector{0, 0, 0.12};
        };
        const auto at = [&](size_t ring, double around) {
            if (ring == 0) return foot(around);
            const Vector way = unit(kRings[std::min(ring + 1, std::size(kRings) - 1)].at - kRings[ring > 0 ? ring - 1 : 0].at), aside = unit(Vector{way.z, 0, -way.x}), other = cross(way, aside);
            const double wide = kRings[ring].wide + (fine ? kRings[ring].spreads * std::cos(around * 5) : 0);
            return kRings[ring].at + aside * (std::cos(around) * wide) + other * (std::sin(around) * wide);
        };
        cover(sides, rows, green, [&](double across, double below) { return at(static_cast<size_t>(rows - std::lround(below * rows)), kPi * (1.5 - 2 * across)); });
        cover(sides / 2, 1, dry, [&](double across, double below) { return at(static_cast<size_t>(rows), kPi * (below < 0.5 ? 1 + across : 1 - across)); });
    }
    // The candle shines through its skin: most around what is cut open, less further away, and not where a groove is, because it is thickest there.
    void glow() {
        constexpr double kWide = 7.6, kHigh = 6.4, kStrong = 0.88, kLess = 0.60;  // of it at the edges of a rib
        const Paint light = painted(Box::kDeepPumpkin, Matter::kShade, kStrong, 1, kGleams | kLies);
        const double half = kPi / kind_.ribs * 0.88;
        for (int i = 0; i < kind_.ribs; i++) {
            const double middle = kPi / 2 + turned_ + kPi * 2 * i / kind_.ribs, aside = std::remainder(kPi / 2 + turned_ - middle, 2 * kPi) * kind_.wide;
            if (std::fabs(aside) > kWide) continue;
            const auto up = [&](double below) { return kHigh * (0.95 - 1.9 * below); };
            to_.glow(to_.is_fine() ? 2 : 1, to_.is_fine() ? 3 : 2, light, [&](double across, double below) { return on(middle + half * (1 - 2 * across), kFaceHigh + up(below) / kind_.high * 0.95, 0.06); },
                     [&](double across, double below) { return Vector{(aside - half * (1 - 2 * across) * kind_.wide) / kWide, -up(below) / kHigh, std::fabs(across - 0.5) > 0.4 ? kLess : 1}; });
        }
    }
    // Every hole has a dark line around it and the light of the candle in it. They lie beside each other, none on another one, and nothing in the face is as bright as that light.
    void face(int which) {
        const Paint line = painted(Box::kPumpkinShade, Matter::kClay, 0.45);
        const Paint bright = of_window(painted(Box::kCandle, Matter::kFire, 1, 1), Burning::last_with(which));  // brighter as soon as it is dark
        constexpr Rim kOver{0.40, 0.36}, kEdge{0, 0}, kUnder{0.40, 0.30};
        for (const Hole& hole : face_of(which, to_.is_fine())) {
            lay(hole, true, kOver, true, kEdge, line);
            lay(hole, true, kEdge, false, kEdge, bright);
            if (to_.is_fine()) lay(hole, false, kEdge, false, kUnder, line);
        }
    }

private:
    // The heights of its rows of faces, as parts of half a circle. One is where it is widest, and one where its outline is below, as it leans back.
    static std::vector<double> rows_of(bool fine) { return fine ? std::vector<double>{0.455, 0.31, 0.16, 0, -0.15, -0.285, kLowest} : std::vector<double>{0.455, 0.24, 0, -0.285, kLowest}; }
    // So far around it from the south (half of pi) and so far up from its widest part, `over` its skin
    Vector on(double around, double up, double over) const {
        const double rib = std::fabs(std::cos((around - kPi / 2 - turned_) * kind_.ribs / 2)), shoulder = std::pow(std::max(std::cos(up), 0.0), 0.82);
        const double far = kind_.wide * shoulder * (1 - 0.11 * (1 - rib) * (1 - rib)) + over * std::cos(up);
        // Where its stalk is, and below it, it goes in.
        const double hollow = 0.30 * std::exp(-square(far / (0.34 * kind_.wide))), high = kind_.high * std::sin(up) * (1 - hollow) + over * std::sin(up);
        return {std::cos(around) * far, std::sin(around) * far * 0.96, kind_.high * 0.96 + high};
    }
    static double square(double number) { return number * number; }
    // Only what is turned to us, or all of it for an eye that goes around it
    template <typename Place>
    void cover(int columns, int rows, const Paint& paint, Place&& place) {
        if (AllAround::is_on()) to_.surface(columns, rows, paint, place);
        else to_.shell(columns, rows, paint, place);
    }
    // A line along the upper or the lower edge of a hole, so far outside of it at its ends and everywhere else
    struct Rim {
        double aside, out;
    };
    // What lies between two of them, from one side of a tooth to the next: there the hole begins and ends at once
    void lay(const Hole& hole, bool is_upper, const Rim& from, bool to_upper, const Rim& to, const Paint& paint) {
        constexpr double kAtOnce = 0.06;
        for (size_t first = 0, last = 1; first + 1 < hole.size(); first = last + 1) {
            last = first + 1;
            while (last + 1 < hole.size() && hole[last + 1].at - hole[last].at > kAtOnce) last++;
            lay(hole, first, last, is_upper, from, to_upper, to, paint);
        }
    }
    void lay(const Hole& hole, size_t first, size_t last, bool is_upper, const Rim& from, bool to_upper, const Rim& to, const Paint& paint) {
        const auto columns = static_cast<int>(last - first);
        to_.surface(columns, 1, paint, [&](double across, double below) {
            const size_t i = first + static_cast<size_t>(std::lround(across * columns));
            const Cut& cut = hole[i];
            const bool upper = below < 0.5 ? is_upper : to_upper;
            const Rim& rim = below < 0.5 ? from : to;
            const double side = i == 0 ? -rim.aside : i + 1 == hole.size() ? rim.aside : 0, out = std::max(rim.out, (cut.foot - cut.top) / 2);
            const double at = cut.at + side, high = upper ? cut.top + out : cut.foot - out;
            return on(kPi / 2 + turned_ - at / kind_.wide, kFaceHigh + high / kind_.high * 0.95, 0.06);
        });
    }

    Modeller& to_;
    const Kind& kind_;
    const double turned_;
};

// Where one has its own space: it lies on its foot, and leans back around its middle.
Modeller lean_back(const Modeller& to, const Kind& kind) {
    const double low = std::sin(kLeansBack), high = std::cos(kLeansBack), middle = kind.high * 0.96;
    return to.set({0, low * middle, middle - high * middle}, {1, 0, 0}, {0, high, low}, {0, -low, high});
}

// The middle of what burns there
bool find_face(const std::vector<Corner>& corners, Vector& face) {
    double count = 0;
    face = {};
    for (const Corner& corner : corners) {
        if (static_cast<int>(corner.colour >> 24 & 31) == Matter::kFire) face = face + Vector{corner.x, corner.y, corner.z}, count++;
    }
    if (count > 0) face = face * (1 / count);
    return count > 0;
}

// Its light in the air
void add_halo(std::vector<Corner>& corners, const Vector& face, double strong) {
    add_gleam(corners, face + Vector{0, 1.5, 0}, {13, 0, 0}, {0, -12 * 0.829, 12 * 0.559}, Box::kHotGlow, strong, true);
}

// As somebody sees it who looks from there (SolidPlace::eye). It is made as it would be if it were turned so far that one sees it as one sees everything here, and then turned back.
void add_turned(int which, double turned_left, const Vector& foot, const Vector& eye, bool fine, ShapeFaces& to) {
    constexpr Vector kViewer{0, 0.559, 0.829};
    const Vector axis = cross(eye, kViewer);
    const Turn there = turn_around(length(axis) > 1e-6 ? unit(axis) : Vector{1, 0, 0}, std::atan2(length(axis), dot(eye, kViewer))), back{-there.x, -there.y, -there.z, there.w};
    const Kind& kind = kKinds[which % kPumpkins];
    std::vector<Corner> corners, seen;
    Modeller room(space_on_floor(foot.x, foot.y, foot.z, 0, 0), fine, corners);
    Modeller at = lean_back(room.laid({0, 0, 0}, {0, 1, 0}, {0, 0, 1}).set({0, 0, 0}, turned(Vector{1, 0, 0}, there), turned(Vector{0, 1, 0}, there), turned(Vector{0, 0, 1}, there)), kind);
    Body pumpkin(at, kind, turned_left);
    // Its stalk may stand before it or behind it, or rise from the hollow in its top. What lies on its skin comes later than that.
    constexpr double kLast = 1000;
    std::vector<std::pair<double, size_t>> order;
    const auto place_of = [&](size_t i) { return Vector{corners[i].x, corners[i].y, corners[i].z}; };
    const auto keep = [&](size_t first, double over) {
        for (size_t i = first; i + 3 < corners.size(); i += 4) {
            if (dot(cross(place_of(i + 3) - place_of(i), place_of(i + 2) - place_of(i + 1)), kViewer) <= 0) continue;
            order.push_back({over < kLast ? dot(place_of(i) + place_of(i + 1) + place_of(i + 2) + place_of(i + 3), kViewer) / 4 + over : over, i});
        }
        return corners.size();
    };
    pumpkin.skin();
    pumpkin.foot();
    pumpkin.stalk();
    const size_t next = keep(0, 0);
    pumpkin.glow();
    pumpkin.face(which % kPumpkins);
    keep(next, kLast);
    std::stable_sort(order.begin(), order.end(), [](const auto& one, const auto& other) { return one.first < other.first; });
    for (const auto& [depth, i] : order) seen.insert(seen.end(), corners.begin() + static_cast<std::ptrdiff_t>(i), corners.begin() + static_cast<std::ptrdiff_t>(i) + 4);
    // Up there it lights no ground.
    if (Vector face; find_face(seen, face)) add_halo(seen, face, 0.15);
    for (Corner& corner : seen) {
        const Vector place = foot + turned(Vector{corner.x, corner.y, corner.z} - foot, back);
        corner.x = static_cast<float>(place.x), corner.y = static_cast<float>(place.y), corner.z = static_cast<float>(place.z);
        const int matter = static_cast<int>(corner.colour >> 24);
        if ((matter & 31) == Matter::kShade) continue;  // Light has no side to which it faces.
        const double across = (static_cast<int>(corner.colour & 255) - 128) / 127.0, down = (static_cast<int>(corner.colour >> 8 & 255) - 128) / 127.0;
        const Vector facing = turned(Vector{across, down, std::sqrt(std::max(1 - across * across - down * down, 0.0))}, back);
        corner.colour = body_colour(facing.x, facing.y, static_cast<double>(corner.colour >> 16 & 255), matter);
    }
    to.seen.insert(to.seen.end(), seen.begin(), seen.end());
}

}  // namespace

void build_pumpkin(Modeller& to, int which, double turned, bool glows) {
    const Kind& kind = kKinds[which % kPumpkins];
    Modeller at = lean_back(to, kind);
    Body pumpkin(at, kind, turned);
    pumpkin.skin();
    pumpkin.stalk();
    if (glows) pumpkin.glow();
    pumpkin.face(which % kPumpkins);
}

void add_candle_light(std::vector<Corner>& corners, double floor) {
    Vector face;
    if (!find_face(corners, face)) return;
    std::vector<Corner> below;
    add_gleam(below, {face.x, face.y + 8, floor + 0.3}, {14, 0, 0}, {0, -9, 0}, Box::kHotGlow, 0.30, true);
    corners.insert(corners.begin(), below.begin(), below.end());
    add_halo(corners, face, 0.18);
}

void add_pumpkin(int which, const SolidPlace& place, bool fine, ShapeFaces& to) {
    constexpr double kX = 8, kY = -3.9, kTurned[kPumpkins] = {0.10, -0.16, 0.05, -0.08};
    const Vector middle{place.x + kX, place.y + kY, place.z};
    if (const Vector eye{place.eye[0], place.eye[1], place.eye[2]}; length(eye) > 0) return add_turned(which, kTurned[which % kPumpkins], middle, unit(eye), fine, to);
    const auto build = [&](bool is_fine, bool glows, std::vector<Corner>& corners) {
        Modeller room(space_on_floor(place.x, place.y, place.z, place.u, place.v), is_fine, corners);
        Modeller at = room.laid({kX, kY, 0}, {0, 1, 0}, {0, 0, 1});
        build_pumpkin(at, which, kTurned[which % kPumpkins], glows);
    };
    // Its light on the ground, brightest at its foot, and in the air around it: with that in its skin all of this is one light.
    add_gleam(to.seen, middle + Vector{0, 4.6, 0.3}, {13, 0, 0}, {0, -9.5, 0}, Box::kHotGlow, 0.40, true);
    build(fine, true, to.seen);
    add_gleam(to.seen, middle + Vector{0, 6.5, 5}, {13, 0, 0}, {0, -12 * 0.829, 12 * 0.559}, Box::kHotGlow, 0.15, true);
    ShapeFaces rough;
    build(false, false, rough.seen);
    finish_joinery(rough, to);
    to.feet.push_back({place.x + kX, place.y + kY, place.z, 5.6, 4.8, true});
}

}  // namespace beyond
