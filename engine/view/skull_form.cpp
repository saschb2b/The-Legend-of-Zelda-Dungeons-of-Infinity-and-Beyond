#include "view/skull_form.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace beyond {

namespace {

using Point = SkullForm::Point;
using Face = SkullForm::Face;

constexpr double kTurn = 3.14159265358979 / 180;
constexpr double kHeart = 0.20, kInJaw = 0.36;     // so far before the middle of its ears lies the line from which one sees all of its skin, in its jaw a little further,
constexpr double kCrown = -0.28, kBehind = -0.06;  // and here the middle of its crown

double mix(double a, double b, double part) { return a + (b - a) * part; }
double far_from(const Vector& place, const Vector& middle, const Vector& size) {  // a ball that is not round
    const Vector way = place - middle;
    const double a = length({way.x / size.x, way.y / size.y, way.z / size.z}), b = length({way.x / (size.x * size.x), way.y / (size.y * size.y), way.z / (size.z * size.z)});
    return b < 1e-9 ? -std::min({size.x, size.y, size.z}) : a * (a - 1) / b;
}
double far_from_block(const Vector& place, const Vector& middle, const Vector& size, double round) {
    const Vector way{std::fabs(place.x - middle.x) - size.x + round, std::fabs(place.y - middle.y) - size.y + round, std::fabs(place.z - middle.z) - size.z + round};
    return length({std::max(way.x, 0.0), std::max(way.y, 0.0), std::max(way.z, 0.0)}) + std::min(std::max({way.x, way.y, way.z}), 0.0) - round;
}
// Two bodies that have grown together, softly over this way
double grown(double a, double b, double soft) {
    const double part = std::clamp(0.5 + 0.5 * (b - a) / soft, 0.0, 1.0);
    return mix(b, a, part) - soft * part * (1 - part);
}

// In the game's drawing only the edge of the crown is darker than the rest of it, and the chin a little.
double light_at(double down) {
    constexpr double kLight[][2] = {{-1.1, 0.52}, {-0.70, 0.74}, {-0.1, 0.88}, {0.40, 1}, {0.95, 1}, {1.40, 0.62}};
    for (size_t i = 1; i < std::size(kLight); i++) {
        if (down < kLight[i][0]) return mix(kLight[i - 1][1], kLight[i][1], std::clamp((down - kLight[i - 1][0]) / (kLight[i][0] - kLight[i - 1][0]), 0.0, 1.0));
    }
    return kLight[std::size(kLight) - 1][1];
}
Point on_skin(const Vector& at) {
    constexpr double kStep = 0.02;
    const auto across = [&](const Vector& step) { return SkullForm::way_to(at + step) - SkullForm::way_to(at - step); };
    return {at, unit({across({kStep, 0, 0}), across({0, kStep, 0}), across({0, 0, kStep})}), light_at(at.y)};
}
// Where the skin is for whoever looks out from inside
Point skin_towards(const Vector& from, const Vector& way) {
    double low = 0, high = 2;
    for (int i = 0; i < 24; i++) (SkullForm::way_to(from + way * ((low + high) / 2)) < 0 ? low : high) = (low + high) / 2;
    return on_skin(from + way * low);
}
Point front_at(double right, double down) { return skin_towards({right, down, 0.3}, {0, 0, 1}); }
Point mirrored(Point point) {
    point.at.x *= -1, point.way.x *= -1;
    return point;
}

struct Dot {
    double right, down;
};
// Its right socket, all around from its upper outer corner on: as wide as high, and it hangs down beside the nose. With fewer corners from further away
constexpr Dot kSocket[] = {{0.66, -0.09}, {0.77, 0.03}, {0.77, 0.32}, {0.67, 0.46}, {0.50, 0.49}, {0.44, 0.64}, {0.30, 0.66}, {0.23, 0.48}, {0.23, 0.05}, {0.33, -0.08}};
constexpr Dot kSimple[] = {{0.66, -0.10}, {0.80, 0.13}, {0.74, 0.44}, {0.40, 0.67}, {0.22, 0.46}, {0.26, -0.06}}, kPlain[] = {{0.78, -0.08}, {0.74, 0.44}, {0.26, 0.60}, {0.24, -0.08}};
// The hole of its nose, narrower above than below and half as wide as high, so without it one would see masks. And the gaps between its teeth
constexpr Dot kNose[] = {{0.08, 0.56}, {0.21, 0.84}, {0.15, 0.98}, {-0.15, 0.98}, {-0.21, 0.84}, {-0.08, 0.56}}, kSimpleNose[] = {{0.12, 0.56}, {0.23, 0.98}, {-0.23, 0.98}, {-0.12, 0.56}};
constexpr double kGaps[] = {-0.24, 0, 0.24};
// Where a line of the net goes through that hole both have a corner on it, and a socket ends where the front of the smallest form does.
constexpr Dot kPartedNose[] = {{0.12, 0.56}, {0.183, 0.80}, {0.23, 0.98}, {-0.23, 0.98}, {-0.183, 0.80}, {-0.12, 0.56}}, kNarrow[] = {{0.78, -0.08}, {0.69, 0.44}, {0.26, 0.60}, {0.24, -0.08}};

// Moves four corners in or out, each as little as it takes until they lie in one plane.
void flatten(Point& a, Point& b, Point& c, Point& d) {
    Point* const all[] = {&a, &b, &c, &d};
    const auto area = [&](int i, int j, int k) { return cross(all[j]->at - all[i]->at, all[k]->at - all[i]->at).z; };
    const double parts[] = {area(1, 2, 3), -area(0, 2, 3), area(0, 1, 3), -area(0, 1, 2)};
    double off = 0, whole = 0;
    for (int i = 0; i < 4; i++) off += parts[i] * all[i]->at.z, whole += parts[i] * parts[i];
    for (int i = 0; i < 4; i++) all[i]->at.z -= parts[i] * off / whole;
}
// How far out the net is at a place of the face
double net_at(const std::vector<Face>& faces, const Dot& dot) {
    double out = -1;
    for (const Face& face : faces) {
        for (const int half : {1, 2}) {
            const Vector &a = face.around[0].at, b = face.around[half].at - a, c = face.around[half + 1].at - a;
            const double x = dot.right - a.x, y = dot.down - a.y, all = b.x * c.y - b.y * c.x, first = x * c.y - y * c.x, second = b.x * y - b.y * x;
            constexpr double kOnEdge = 1e-9;
            if (std::fabs(all) > kOnEdge && first / all > -kOnEdge && second / all > -kOnEdge && (first + second) / all < 1 + kOnEdge) out = std::max(out, a.z + (first * b.z + second * c.z) / all);
        }
    }
    return out;
}

}  // namespace

double SkullForm::way_to(const Vector& place) {
    const Vector at{std::fabs(place.x), place.y, place.z};
    const double crown = far_from(at, {0, kCrown, kBehind}, {1.03, 0.86, 1.06}), face = far_from_block(at, {0, 0.41, 0.42}, {1.0, 0.56, 0.46}, 0.30);
    return grown(grown(crown, face, 0.14), far_from_block(at, {0, 1.0, 0.50}, {0.54, 0.42, 0.36}, 0.16), 0.16);
}

const SkullForm& SkullForm::of(Detail detail, bool all_around) {
    static const SkullForm kForms[2][kDetails] = {{{kNear, false}, {kMiddle, false}, {kFar, false}, {kLeast, false}, {kBare, false}}, {{kNear, true}, {kMiddle, true}, {kFar, true}, {kLeast, true}, {kBare, true}}};
    return kForms[all_around][detail];
}

SkullForm::SkullForm(Detail detail, bool all_around) {
    // Its net: arches over the crown from one ear to the other, turned up from the face, then rows all around it, each so far down, and the columns of its right half, turned
    // away from the face. The first arch is its outline for whoever looks down on it.
    // For an eye that goes around the rows of the face are others, whose lines keep out of what is hollow: their corners on the front, from the middle outwards, and how far down the one
    // at its side is.
    struct Row {
        std::vector<Dot> front;
        double side;
    };
    struct Net {
        std::vector<double> ups, downs, turns;
        std::vector<Row> rows;
    };
    static const Net kNets[kDetails] = {
        {{114, 68, 30}, {0.02, 0.46, 0.94, 1.18, 1.40}, {12, 38, 64, 90},
         {{{{0.22, -0.12}, {0.80, -0.12}, {0.94, -0.09}}, -0.06}, {{{0.22, 0.84}, {0.80, 0.82}, {0.92, 0.80}}, 0.78}, {{{0.12, 1.10}, {0.40, 1.10}, {0.50, 1.08}}, 1.06}, {{{0.12, 1.40}, {0.36, 1.40}, {0.44, 1.40}}, 1.40}}},
        {{114, 58}, {0.04, 0.94, 1.18, 1.40}, {18, 54, 90},
         {{{{0.20, -0.12}, {0.82, -0.12}}, -0.05}, {{{0.236, 0.99}, {0.82, 0.76}}, 0.72}, {{{0.22, 1.14}, {0.46, 1.06}}, 1.04}, {{{0.20, 1.40}, {0.40, 1.40}}, 1.40}}},
        {{114}, {0.10, 0.94, 1.40}, {18, 54, 90}, {{{{0.20, -0.12}, {0.82, -0.12}}, -0.05}, {{{0.236, 0.99}, {0.82, 0.80}}, 0.80}, {{{0.24, 1.40}, {0.42, 1.40}}, 1.40}}},
        {{114}, {0, 0.94, 1.40}, {34, 90}, {{{{0.82, -0.12}}, -0.05}, {{{0.82, 0.80}}, 0.80}, {{{0.40, 1.40}}, 1.40}}},
        {{114}, {0.84, 1.40}, {34, 90}, {{{{0.84, -0.10}}, 0.30}, {{{0.44, 1.40}}, 1.40}}}};
    const Net& net = kNets[detail];
    std::vector<std::vector<Point>> rows;
    const auto add_row = [&](const Vector& from, const auto& way_at) {
        rows.emplace_back();
        for (const double turn : net.turns) rows.back().push_back(skin_towards(from, way_at(std::sin(turn * kTurn), std::cos(turn * kTurn))));
    };
    for (const double up : net.ups) add_row({0, kCrown, kBehind}, [&](double aside, double ahead) { return Vector{aside, -std::sin(up * kTurn) * ahead, std::cos(up * kTurn) * ahead}; });
    const auto heart_at = [](double down) { return Vector{0, down, down > 1 ? kInJaw : kHeart}; };
    if (!all_around) {
        for (const double down : net.downs) add_row(heart_at(down), [](double aside, double ahead) { return Vector{aside, 0, ahead}; });
    } else {
        const size_t first = rows.size();
        for (const Row& row : net.rows) {
            rows.emplace_back();
            for (const Dot& dot : row.front) rows.back().push_back(front_at(dot.right, dot.down));
            rows.back().push_back(skin_towards(heart_at(row.side), {1, 0, 0}));
        }
        // A face in the middle is flat, because its left half is like its right one. One beside that, in which a socket lies, has to become so.
        if (net.rows[0].front.size() > 1) flatten(rows[first][0], rows[first][1], rows[first + 1][1], rows[first + 1][0]);
    }
    const bool has_middle = net.turns[0] == 0;
    const int half = static_cast<int>(net.turns.size());
    const auto at = [&](size_t row, int column) { return column >= 0 ? rows[row][static_cast<size_t>(column)] : mirrored(rows[row][static_cast<size_t>(has_middle ? -column : -1 - column)]); };
    for (size_t row = 0; row + 1 < rows.size(); row++) {
        for (int column = has_middle ? 1 - half : -half; column + 1 < half; column++) faces.push_back({{at(row, column), at(row, column + 1), at(row + 1, column + 1), at(row + 1, column)}});
    }
    // What goes in, from strips
    const std::vector<Face> skin = all_around ? faces : std::vector<Face>();
    const auto hollow = [&](const Dot* dots, size_t count, double much, bool left) {
        for (size_t i = 0; 2 * i + 3 < count; i++) {
            Face face;
            face.is_hollow = true;
            const size_t around[] = {i, i + 1, count - 2 - i, count - 1 - i};
            for (int k = 0; k < 4; k++) {
                Point point = front_at(dots[around[k]].right, dots[around[k]].down);
                if (all_around) point.at.z = net_at(skin, dots[around[k]]) + kBefore;
                point.open = much;
                face.around[k] = left ? mirrored(point) : point;
            }
            faces.push_back(face);
        }
    };
    constexpr double kDeep = 0.87;  // The drawing's sockets have a seventh of the light of its bone.
    for (const bool left : {true, false}) {
        if (detail == kNear) hollow(kSocket, std::size(kSocket), kDeep, left);
        else if (detail == kBare && all_around) hollow(kNarrow, std::size(kNarrow), kDeep, left);
        else if (detail >= kLeast) hollow(kPlain, std::size(kPlain), kDeep, left);
        else hollow(kSimple, std::size(kSimple), kDeep, left);
    }
    if (detail == kNear) hollow(kNose, std::size(kNose), kDeep, false);
    else if (detail == kLeast && all_around) hollow(kPartedNose, std::size(kPartedNose), kDeep, false);
    else hollow(kSimpleNose, std::size(kSimpleNose), kDeep, false);
    if (detail != kNear) return;
    for (const double middle : kGaps) {
        const Dot gap[] = {{middle - 0.025, 1.14}, {middle + 0.025, 1.14}, {middle + 0.03, 1.38}, {middle - 0.03, 1.38}};
        hollow(gap, std::size(gap), 0.62, false);
    }
}

}  // namespace beyond
