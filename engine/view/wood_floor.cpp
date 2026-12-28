#include "view/wood_floor.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/cells.h"
#include "view/corner_light.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/vector.h"
#include "view/walls.h"

namespace beyond {

namespace {

constexpr int kWidest = 4;  // tiles of the largest face

// As good as std::sin for the shape of a patch, and it takes a tenth of its time: each half of it is a parabola, bent a little.
double wave(double at) {
    constexpr double kWhole = 6.283185307179586, kBent = 0.225;
    const double part = at / kWhole, turn = part - std::floor(part) - 0.5, bow = turn * (16 * std::fabs(turn) - 8);
    return bow * (1 - kBent + kBent * std::fabs(bow));
}

}  // namespace

RoomPlan RoomPlan::of(const Walls& walls) {
    RoomPlan plan{walls.width(), walls.height(), walls.x(), walls.y(), {}};
    plan.tiles.reserve(static_cast<size_t>(plan.width * plan.height));
    // In a wide window one to a side goes on to the last tile.
    const auto is_way = [&](int column, int row) { return walls.tile(column, row).way == Walls::kInside || walls.tile(column, row).way == Walls::kOutside; };
    const auto ends = [&](int column, int row) { return walls.tile(column, row).way == Walls::kWayEnds || !walls.has(column, row); };
    const auto leads_aside = [&](int column, int row) {
        for (const int step : {-1, 1}) {
            int at = column;
            while (is_way(at, row)) at += step;
            if (ends(at, row)) return true;
        }
        return false;
    };
    const auto leads_north = [&](int column, int row) {
        int at = row;
        while (is_way(column, at)) at--;
        return ends(column, at) && is_way(column, at + 1);
    };
    for (int row = 0; row < plan.height; row++) {
        for (int column = 0; column < plan.width; column++) {
            const Walls::Kind kind = walls.kind(column, row);
            const Walls::Way way = kind == Walls::kHigh && leads_aside(column, row) ? walls.tile(column, row).way : Walls::kNoWay;
            plan.tiles.push_back(leads_north(column, row) ? kBehind : kind == Walls::kEmpty || kind == Walls::kBeyond ? kNothing : way ? kWay : kind == Walls::kLow ? kLow : kBuilt);
        }
    }
    return plan;
}

RoomPlan::Tile RoomPlan::tile_at(double at_x, double at_y) const {
    return tile(static_cast<int>(std::floor((at_x - x) / kTile)), static_cast<int>(std::floor((at_y - y) / kTile)));
}

double RoomPlan::south_of(double at_x) const {
    const int column = static_cast<int>(std::floor((at_x - x) / kTile));
    for (int row = height; row-- > 0;) {
        if (!is_ground(column, row)) return y + (row + 1) * kTile;
    }
    return 1e9;
}

bool RoomPlan::is_over_way(int column, int row) const {
    constexpr int kDeep = 4;  // such a wall, as one sees it from above: more than those of a hall, because a way may begin on the lower floor
    if (!is_ground(column, row)) return false;
    const bool is_inside = column >= kRim - 1 && column <= width - kRim;  // a tile more, because those tops are a little higher
    for (int up = 0; up <= kDeep; up++) {
        if (is_inside && tile(column, row - up) == kWay) return true;
        // An eye that is not right before one to the north sees a wall of it as well.
        for (int across = -1; across <= 1; across++) {
            if (tile(column + across, row - up) == kBehind) return true;
        }
    }
    return false;
}

bool RoomPlan::is_at_end(int column, int row) const {
    constexpr int kDeep = 3;  // Its outer side goes down below the floor.
    if (!is_ground(column, row)) return false;
    for (int up = 1; up <= kDeep + 1; up++) {
        for (int across = -1; across <= 1; across++) {
            const int at = column + across;
            if (tile(at, row - up) != kBuilt || !is_ground(at, row - up + 1)) continue;
            if (up <= kDeep) return true;
            // Where the room turns back around the bank one can look from farther south and see the tip in the fourth row.
            for (int next = row + 1; next < height; next++) {
                if (!is_ground(at, next)) return true;
            }
        }
    }
    return false;
}

bool RoomPlan::comes_last(int column, int row) const {
    return is_at_end(column, row) || (!is_ground(column, row - 1) && is_ground(column, row) && is_ground(column - 1, row) && is_ground(column + 1, row));
}

bool RoomPlan::has_last(double left, double top, double right, double bottom) const {
    const auto tile_of = [](double place, double from) { return static_cast<int>(std::floor((place - from) / kTile)); };
    for (int row = std::max(tile_of(top, y), 0); row <= std::min(tile_of(bottom, y), height); row++) {
        for (int column = std::max(tile_of(left, x), 0); column <= std::min(tile_of(right, x), width - 1); column++) {
            if (comes_last(column, row) || is_over_way(column, row)) return true;
        }
    }
    return false;
}

double RoomPlan::last_before(double left, double right, double at_y) const {
    const auto tile_of = [](double place, double from) { return static_cast<int>(std::floor((place - from) / kTile)); };
    int last = -1000;
    for (int column = std::max(tile_of(left, x), 0); column <= std::min(tile_of(right, x), width - 1); column++) {
        for (int row = std::min(tile_of(at_y, y), height); row > last && row >= 0; row--) {
            if (comes_last(column, row) || is_over_way(column, row)) last = row;
        }
    }
    return y + (last + 1) * kTile;
}

WoodFloor::WoodFloor(const RoomPlan& plan, double crown, double low) : plan_(plan), crown_(crown), columns_(plan.width + 1), rows_(plan.height + 1), way_(measure_way()) {
    // The hollow rises so slowly that one sees all of it over the wall: nothing in it stands before the rest.
    constexpr double kSlope = 44, kSteepest = 2.3, kHumps = 1.6, kSunk = 0.3;
    const std::vector<float> hollow = measure_hollow();
    high_.reserve(hollow.size());
    for (int row = 0; row < rows_; row++) {
        for (int column = 0; column < columns_; column++) {
            const double x = plan.x + column * kTile, y = plan.y + row * kTile, way = static_cast<double>(way_[index(column, row)]);
            const double hump = way > 0 ? wave(x * 0.13 + 1.6 * wave(y * 0.09)) * wave(y * 0.15 + 1.2 * wave(x * 0.07)) : 0;
            const double rises = eased(static_cast<double>(hollow[index(column, row)]) / std::max(kSlope, kSteepest * (crown - low)));
            high_.push_back(static_cast<float>(low + (crown - low) * rises + kHumps * hump * eased(way / 14) - kSunk));
        }
    }
}

// From one place to the next, there and back again over all of them
std::vector<float> WoodFloor::measure_way() const {
    constexpr float kStraight = kTile, kAcross = kTile * 1.4142f, kFar = 1000;
    std::vector<float> far(static_cast<size_t>(columns_ * rows_), kFar);
    const auto pass = [&](int column, int row, int way) {
        float& here = far[index(column, row)];
        if (here <= 0) return;
        const auto from = [&](int across, int down, float length) {
            const int x = column + across * way, y = row + down * way;
            if (x >= 0 && y >= 0 && x < columns_ && y < rows_) here = std::min(here, far[index(x, y)] + length);
        };
        from(-1, 0, kStraight);
        from(0, -1, kStraight);
        from(-1, -1, kAcross);
        from(1, -1, kAcross);
    };
    for (int row = 0; row < rows_; row++) {
        for (int column = 0; column < columns_; column++) {
            if (!plan_.is_ground(column - 1, row - 1) || !plan_.is_ground(column, row - 1) || !plan_.is_ground(column - 1, row) || !plan_.is_ground(column, row)) far[index(column, row)] = 0;
        }
    }
    for (int i = 0; i < columns_ * rows_; i++) pass(i % columns_, i / columns_, 1);
    for (int i = columns_ * rows_; i-- > 0;) pass(i % columns_, i / columns_, -1);
    return far;
}

// Straight to the north, so a hollow is as wide as its wall. Where a high one ends beside that, its ground is as high as that at once: a bank between the two hides the end.
std::vector<float> WoodFloor::measure_hollow() const {
    constexpr float kFar = 1000;
    std::vector<float> hollow(static_cast<size_t>(columns_ * rows_), kFar);
    for (int column = 0; column < plan_.width; column++) {
        float south = kFar;
        for (int row = 1; row < rows_; row++) {
            const RoomPlan::Tile above = plan_.tile(column, row - 1);
            south = above == RoomPlan::kLow ? 0 : above == RoomPlan::kNothing ? std::min(south + kTile, kFar) : kFar;
            for (const int side : {column, column + 1}) hollow[index(side, row)] = std::min(hollow[index(side, row)], south);
        }
    }
    return hollow;
}

double WoodFloor::at(const std::vector<float>& all, double x, double y) const {
    const double across = std::clamp((x - plan_.x) / kTile, 0.0, columns_ - 1.001), down = std::clamp((y - plan_.y) / kTile, 0.0, rows_ - 1.001);
    const int column = static_cast<int>(across), row = static_cast<int>(down);
    const double right = across - column, below = down - row;
    const auto one = [&](int i, int j) { return static_cast<double>(all[index(column + i, row + j)]); };
    return (one(0, 0) * (1 - right) + one(1, 0) * right) * (1 - below) + (one(0, 1) * (1 - right) + one(1, 1) * right) * below;
}

double WoodFloor::way_out(double x, double y) const {
    const double right = plan_.x + plan_.width * kTile, bottom = plan_.y + plan_.height * kTile;
    return at(way_, x, y) + std::hypot(std::max({plan_.x - x, x - right, 0.0}), std::max({plan_.y - y, y - bottom, 0.0}));
}

double WoodFloor::light_of(double way) {
    constexpr double kLightest = 0.86, kLeast = 0.8, kFalls = 50;
    return kLightest * (1 - (1 - kLeast) * eased(way / kFalls));
}

double WoodFloor::haze_of(double way) {
    constexpr double kBegins = 3, kThick = 30;
    return 1 - std::exp(-std::max(way - kBegins, 0.0) / kThick);
}

double WoodFloor::moss_at(double x, double y) {
    const double damp = wave(x * 0.107 + 1.7 * wave(y * 0.071 + 0.6)) * wave(y * 0.129 + 1.4 * wave(x * 0.083)), small = wave(x * 0.31 + 1.2 * wave(y * 0.23)) * wave(y * 0.37 + 0.8);
    return std::clamp(0.62 + 0.9 * damp + 0.35 * small, 0.0, 1.0);
}

void WoodFloor::add_to(bool fine, std::vector<Corner>& corners, int band) const {
    if (band <= 0) go_on(fine, corners);
    lay(fine, 0, band == kAll ? Rows{0, plan_.height} : Rows{band * kBand, std::min((band + 1) * kBand, plan_.height)}, corners);
}

namespace {
constexpr int kOverWay = 1, kAtEnd = 2;
}  // namespace

int WoodFloor::part_of(int column, int row) const { return (plan_.is_over_way(column, row) ? kOverWay : 0) + (plan_.is_at_end(column, row) ? kAtEnd : 0); }
void WoodFloor::add_over_ways(bool fine, std::vector<Corner>& corners) const { lay_again(fine, kOverWay, corners); }
void WoodFloor::add_at_ends(bool fine, std::vector<Corner>& corners) const { lay_again(fine, kAtEnd, corners); }

// Only the rows in which there is something of that
void WoodFloor::lay_again(bool fine, int part, std::vector<Corner>& corners) const {
    Rows rows{plan_.height, 0};
    for (int i = 0; i < plan_.width * plan_.height; i++) {
        const int row = i / plan_.width;
        if (part_of(i % plan_.width, row) & part) rows = {std::min(rows.first, row), row + 1};
    }
    if (rows.first < rows.end) lay(fine, part, {rows.first / kWidest * kWidest, std::min((rows.end + kWidest - 1) / kWidest * kWidest, plan_.height)}, corners);
}

double WoodFloor::least_way(const Face& face) const {
    float least = 1000;
    for (int i = 0; i < 4; i++) least = std::min(least, way_[index(face.column + i % 2 * face.wide, face.row + i / 2 * face.wide)]);
    return static_cast<double>(least);
}

// Whether all of its tiles are as good as one. Not where a wall ends: what lies there and right before that is drawn after it, tile by tile (WallMass::comes_last).
bool WoodFloor::is_flat(const Face& face) const {
    constexpr double kMost = 2.5;
    const auto high = [&](int across, int down) { return static_cast<double>(high_[index(face.column + across, face.row + down)]); };
    for (int i = 0; i < face.wide * face.wide; i++) {
        const int column = face.column + i % face.wide, row = face.row + i / face.wide;
        if ((plan_.is_ground(column, row) && plan_.tile(column, row - 1) == RoomPlan::kBuilt) || plan_.comes_last(column, row) || plan_.comes_last(column, row + 1)) return false;
    }
    for (int i = 0; i < (face.wide + 1) * (face.wide + 1); i++) {
        const int across = i % (face.wide + 1), down = i / (face.wide + 1);
        const double right = static_cast<double>(across) / face.wide, below = static_cast<double>(down) / face.wide;
        const double even = (high(0, 0) * (1 - right) + high(face.wide, 0) * right) * (1 - below) + (high(0, face.wide) * (1 - right) + high(face.wide, face.wide) * right) * below;
        if (std::fabs(high(across, down) - even) > kMost) return false;
    }
    return true;
}

// The faces of all tiles that want one, as few as it takes: the further from the walls, the larger. None has only some of its tiles in a part that is laid once more: that
// would not be the same ground there.
std::vector<WoodFloor::Face> WoodFloor::cut(bool fine, const Rows& rows) const {
    std::vector<uint8_t> wanted, parts;
    const int tiles = plan_.width * (rows.end - rows.first);
    wanted.reserve(static_cast<size_t>(tiles)), parts.reserve(static_cast<size_t>(tiles));
    for (int i = 0; i < tiles; i++) {
        const int column = i % plan_.width, row = rows.first + i / plan_.width;
        bool is_wanted = false;
        // The model ends a little before its last tiles do, so this goes on below them.
        for (int j = 0; j < 9 && !is_wanted; j++) is_wanted = plan_.is_ground(column + j % 3 - 1, row + j / 3 - 1);
        wanted.push_back(is_wanted), parts.push_back(static_cast<uint8_t>(part_of(column, row)));
    }
    // No wall is in a face whose corners are all further away than half of its diagonal.
    const auto is_one = [&](const Face& face) { return least_way(face) >= (face.wide == kWidest ? fine ? 40 : 26 : fine ? 14 : 0) && is_flat(face); };
    std::vector<Face> faces;
    const auto add = [&](const Face& face, const auto& again) -> void {
        int count = 0;
        bool is_even = true;
        const auto tile = [&](int column, int row) { return static_cast<size_t>((row - rows.first) * plan_.width + column); };
        const uint8_t part = parts[tile(face.column, face.row)];
        for (int row = face.row; row < std::min(face.row + face.wide, rows.end); row++) {
            for (int column = face.column; column < std::min(face.column + face.wide, plan_.width); column++) {
                const size_t at = tile(column, row);
                count += wanted[at], is_even = is_even && parts[at] == part;
            }
        }
        if (!count) return;
        const bool is_inside = face.column + face.wide <= plan_.width && face.row + face.wide <= plan_.height;
        if (face.wide == 1 || (is_inside && is_even && is_one(face))) return faces.push_back(face);
        const int half = face.wide / 2;
        for (int i = 0; i < 4; i++) {
            const Face quarter{face.column + i % 2 * half, face.row + i / 2 * half, half};
            if (quarter.column < plan_.width && quarter.row < plan_.height) again(quarter, again);
        }
    };
    for (int row = rows.first; row < rows.end; row += kWidest) {
        for (int column = 0; column < plan_.width; column += kWidest) add({column, row, kWidest}, add);
    }
    return faces;
}

namespace {

// Moss and earth lie side by side in the box of paints, and from the last pixel of the one to the first of the other one gets the mixture. So bare earth shows
// through the moss, and nowhere it ends in an edge.
Corner ground_corner(const Vector& at, const Dot& leans, double light, double moss) {
    constexpr double kBarest = 0.45, kToMoss = PaintBox::kField / 2.0;  // so much of the earth is in its middle, and the way from one paint to where the next is pure
    const Modeller::Paint earth = painted(PaintBox::kWoodEarth, Matter::kGrass);
    static_assert(PaintBox::kWoodMoss == PaintBox::kWoodEarth + 1);
    return {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(leans.x, leans.y, 255 * light, earth.matter),
            static_cast<float>(earth.column + kToMoss - kBarest * (1 - moss)), static_cast<float>(earth.row + Modeller::kPlain)};
}
// Haze over that. The better qualities have it as a second face. For the others that would be half of the picture once more, so there the ground itself gets as
// green and as dark: in this light moss has the colour of it.
Corner hazy_corner(const Vector& at, const Dot& leans, double light, double moss, double haze) {
    constexpr double kAsHaze = 0.45;
    return ground_corner(at, {leans.x * (1 - haze), leans.y * (1 - haze)}, light + (kAsHaze - light) * haze, moss + (1 - moss) * haze);
}
Corner haze_corner(const Vector& at, double much) {
    const ShadePaint haze = haze_of(PaintBox::kGreenHaze);
    return {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(0, 0, 255 * much, Matter::kShade), haze.u, haze.v};
}

}  // namespace

// Beyond the plan, in a few large faces: a strip in which the ground is lost in the haze, and then nothing but that. The plan lies on their inner edge.
void WoodFloor::go_on(bool fine, std::vector<Corner>& corners) const {
    constexpr double kLost = 56, kUnder = 2, kBelow = 0.6;
    constexpr int kWide = 2;  // tiles. With fewer lines one would see an edge where the patches of moss go on beyond the plan
    const double left = plan_.x, top = plan_.y, right = left + plan_.width * kTile, bottom = top + plan_.height * kTile;
    const auto haze = [&](double from_x, double from_y, double to_x, double to_y) {
        for (int i = 0; i < 4; i++) corners.push_back(haze_corner({i % 2 ? to_x : from_x, i / 2 ? to_y : from_y, crown_}, 1));
    };
    haze(left - kGoesOn, top - kGoesOn, right + kGoesOn, top - kLost);
    haze(left - kGoesOn, bottom + kLost, right + kGoesOn, bottom + kGoesOn);
    haze(left - kGoesOn, top - kLost, left - kLost, bottom + kLost);
    haze(right + kLost, top - kLost, right + kGoesOn, bottom + kLost);
    // Lines from outside to inside, from inside to outside, and all along the plan
    const auto lines = [&](double from, int tiles) {
        std::vector<double> all{from - kLost, from + kUnder};
        for (int tile = kWide; tile + kWide / 2 < tiles; tile += kWide) all.push_back(from + tile * kTile);
        all.push_back(from + tiles * kTile - kUnder), all.push_back(from + tiles * kTile + kLost);
        return all;
    };
    const std::vector<double> across = lines(left, plan_.width), down = lines(top, plan_.height);
    for (size_t row = 0; row + 1 < down.size(); row++) {
        for (size_t column = 0; column + 1 < across.size(); column++) {
            const bool is_plan = row > 0 && row + 2 < down.size() && column > 0 && column + 2 < across.size();
            if (is_plan) continue;
            Vector around[4];
            double lost[4];
            for (size_t i = 0; i < 4; i++) {
                const size_t x = column + i % 2, y = row + i / 2;
                const bool is_end = x == 0 || y == 0 || x + 1 == across.size() || y + 1 == down.size();
                around[i] = {across[x], down[y], is_end ? crown_ : high_at(across[x], down[y]) - kBelow};
                lost[i] = is_end ? 1 : haze_at(across[x], down[y]);
            }
            for (size_t i = 0; i < 4; i++) corners.push_back(hazy_corner(around[i], {0, 0}, light_at(around[i].x, around[i].y), moss_at(around[i].x, around[i].y), fine ? 0 : lost[i]));
            for (size_t i = 0; i < 4 && fine; i++) corners.push_back(haze_corner(around[i], lost[i]));
        }
    }
}

void WoodFloor::lay(bool fine, int part, Rows rows, std::vector<Corner>& corners) const {
    constexpr double kSeen = 0.01;  // of the haze: with less of it nobody sees any
    // With the large ones beside them, on whose edges some of these end
    std::vector<Face> faces = cut(fine, {std::max(rows.first - kWidest, 0), std::min(rows.end + kWidest, plan_.height)});
    // Every place where faces meet, once
    struct Spot {
        Vector at;
        Dot leans{0, 0};
        double light = -1, haze = 0, moss = 0;  // a light below 0: nobody has asked for it
    };
    std::vector<Spot> spots(static_cast<size_t>(columns_ * rows_));
    const auto spot = [&](int column, int row) -> Spot& {
        Spot& one = spots[index(column, row)];
        if (one.light >= 0) return one;
        const double way = static_cast<double>(way_[index(column, row)]);
        // The bank beside the end of a high wall follows the ledge there, which leans back like its face.
        constexpr double kLeans = 2.4;
        const auto is_end = [&](int high, int low) { return plan_.tile(high, row - 1) == RoomPlan::kBuilt && plan_.tile(low, row - 1) == RoomPlan::kLow && plan_.is_ground(high, row) && plan_.is_ground(low, row); };
        // Behind a low wall it begins at the southern edge of the pale line that the game has drawn on its rim, and not before that.
        constexpr double kLine = 0.5;
        const auto is_rim = [&](int beside) { return plan_.tile(beside, row) == RoomPlan::kLow && plan_.is_ground(beside, row + 1); };
        one.at = {plan_.x + column * kTile + (is_end(column, column - 1) ? kLeans : is_end(column - 1, column) ? -kLeans : 0), plan_.y + row * kTile + (is_rim(column - 1) || is_rim(column) ? kLine : 0),
                  static_cast<double>(high_[index(column, row)])};
        one.light = light_of(way), one.haze = haze_of(way), one.moss = moss_at(one.at.x, one.at.y);
        const auto beside = [&](int right, int down) { return static_cast<double>(high_[index(std::clamp(column + right, 0, columns_ - 1), std::clamp(row + down, 0, rows_ - 1))]); };
        const double size = 2.0 * kTile, east = (beside(-1, 0) - beside(1, 0)) / size, south = (beside(0, -1) - beside(0, 1)) / size, up = 1 / std::sqrt(east * east + south * south + 1);
        one.leans = {east * up, south * up};
        // Less of the sky gets to a steep bank.
        constexpr double kSteep = 0.45;
        one.light *= 1 - kSteep * (1 - up);
        return one;
    };
    // Small ones beside a large one end on its edge.
    for (const int wide : {4, 2}) {
        for (const Face& face : faces) {
            if (face.wide != wide) continue;
            const auto straighten = [&](int column, int row, int right, int down) {
                const Spot from = spot(column, row), to = spot(column + right * wide, row + down * wide);
                for (int i = 1; i < wide; i++) {
                    Spot& one = spot(column + right * i, row + down * i);
                    const double along = static_cast<double>(i) / wide;
                    const auto mixed = [&](double a, double b) { return a + (b - a) * along; };
                    one.at.z = mixed(from.at.z, to.at.z), one.leans = {mixed(from.leans.x, to.leans.x), mixed(from.leans.y, to.leans.y)};
                    one.light = mixed(from.light, to.light), one.haze = mixed(from.haze, to.haze), one.moss = mixed(from.moss, to.moss);
                }
            };
            straighten(face.column, face.row, 1, 0), straighten(face.column, face.row + wide, 1, 0), straighten(face.column, face.row, 0, 1), straighten(face.column + wide, face.row, 0, 1);
        }
    }
    const auto is_other = [&](const Face& face) { return face.row < rows.first || face.row >= rows.end || (part && !(part_of(face.column, face.row) & part)); };
    faces.erase(std::remove_if(faces.begin(), faces.end(), is_other), faces.end());
    const auto spot_of = [&](const Face& face, int i) -> const Spot& { return spot(face.column + i % 2 * face.wide, face.row + i / 2 * face.wide); };
    for (const Face& face : faces) {
        for (int i = 0; i < 4; i++) {
            const Spot& here = spot_of(face, i);
            corners.push_back(hazy_corner(here.at, here.leans, here.light, here.moss, fine ? 0 : here.haze));
        }
    }
    if (!fine) return;
    for (const Face& face : faces) {
        double most = 0;
        for (int i = 0; i < 4; i++) most = std::max(most, spot_of(face, i).haze);
        for (int i = 0; i < 4 && most > kSeen; i++) corners.push_back(haze_corner(spot_of(face, i).at, spot_of(face, i).haze));
    }
}

}  // namespace beyond
