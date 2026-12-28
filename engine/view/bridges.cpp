#include "view/bridges.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/snow_caps.h"
#include "view/soft_noise.h"
#include "view/solids.h"
#include "view/village_models.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Knot = Modeller::Knot;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

constexpr int tile_number(int column, int row) { return row * Sheet::kColumns + column; }
// Where the sheet has the stakes of a bank: one at a corner, two one behind the other, and two side by side.
constexpr int kCorner = tile_number(113, 34), kBehind = tile_number(113, 35), kBeside = tile_number(113, 36);
// The parts of a bridge from west to east, and then those of one from north to south
constexpr int kAcross = 26, kAlong = 30, kTop = 76;
constexpr int kLastColumn = 29, kLastRow = 79;

constexpr double kBoardHigh = 1.1, kBoardThick = 4.6;  // of the boards over the ground, and how thick their ends look over the water
constexpr double kRailHigh = 8.6, kPostHigh = 12.4;

Paint wood(PaintBox::Colour colour, double light = 1, uint8_t flags = 0) { return painted(colour, Matter::kWood, light, 0.75, flags); }

PropCell& cell_of(Props& props, int plane, int column, int row) {
    return props.cells[static_cast<size_t>((plane * props.height + row) * props.width + column)];
}
bool is_stake(int tile) { return tile == kCorner || tile == kBehind || tile == kBeside; }
// The tile of a bridge that lies there, or 0. Where a bank ends, its last stake lies below that.
int bridge_tile(const PropCell& cell) {
    if (cell.prop.shape != Prop::kBuilt) return 0;
    const int tile = is_stake(cell.tile) ? cell.decor : cell.tile, column = tile % Sheet::kColumns;
    return column >= kAcross && column < kAlong + 5 ? tile : 0;  // others are of a track (tracks.h)
}

// What one bridge or one piece of a bank is made with.
class BridgeMaker {
public:
    BridgeMaker(PropBuilder& builder, const Props& props, int plane, bool fine)
        : builder_(builder), props_(props), fine_(fine), low_(plane == Props::kLower), group_(low_ ? Props::kOnLower : Props::kOnUpper) {}
    Rectangle make(const Bridge& bridge);  // the place of its boards
    void add_stakes(int column, int row, int tile);

private:
    double floor() const { return low_ ? kLowerFloor : 0; }
    // Between two boards one sees a dark gap. On a small screen it would be thinner than a pixel and come and go with every step, so in the lighter qualities
    // they touch.
    bool has_gaps() const { return fine_ || AllAround::is_on(); }
    template <typename Model>
    void put(double x, double y, double order, double light, Model&& model, const SnowCap& cap = {});
    Rectangle add_boards(const Bridge& bridge);
    void add_board(Modeller& to, bool along, double at, double size, double back, double front, double high, Paint paint) const;
    void add_rail(const Bridge& bridge, double from, double to, double beside, int which);
    void add_stake(double x, double y, double thick, double high);

    PropBuilder& builder_;
    const Props& props_;
    const bool fine_, low_;
    const int group_;
};

// Builds something whose own room begins there. `order` is where it comes among what stands.
template <typename Model>
void BridgeMaker::put(double x, double y, double order, double light, Model&& model, const SnowCap& cap) {
    std::vector<Corner> corners;
    ModelSpace space = space_on_floor(x, y, floor(), 0, 0);
    space.light = light;
    Modeller to(space, fine_, corners);
    model(to);
    builder_.add_body({group_, builder_.row_of(order), PropBuilder::kBodyTurn, order, x}, corners, cap);
}

// A square timber with the two upper edges planed off. The ends close against the same six corners.
void add_timber(Modeller& to, Vector from, Vector till, double worn, const Paint& paint) {
    const bool along = till.y - from.y > till.x - from.x;
    const auto at = [&](int i, double end) {
        const double side = i == 0 || i >= 4 ? 0 : 1;
        const double inset = i == 0 ? worn : i == 1 ? -worn : 0;
        const double z = i < 2 ? till.z : i == 3 || i == 4 ? from.z : till.z - worn;
        if (along) return Vector{from.x + side * (till.x - from.x) + inset, from.y + end * (till.y - from.y), z};
        return Vector{till.x - end * (till.x - from.x), from.y + side * (till.y - from.y) + inset, z};
    };
    for (int i = 0; i < 6; i++) {
        to.surface(1, 1, paint, [&](double across, double down) { return at((i + (across > 0)) % 6, down); });
    }
    for (double end : {0.0, 1.0}) {
        to.surface(1, 2, paint, [&](double across, double down) {
            const int row = static_cast<int>(down * 2);
            return at(across == end ? 1 + row : (6 - row) % 6, end);
        });
    }
}

// One of them. It begins there on the way, and lies from its back to its front across it.
void BridgeMaker::add_board(Modeller& to, bool along, double at, double size, double back, double front, double high, Paint paint) const {
    if (has_gaps()) {
        constexpr double kGap = 0.2;
        if (AllAround::is_on()) {
            const double start = at + kGap, end = at + size - kGap;
            if (along) add_timber(to, {back, start, high - kBoardThick}, {front, end, high}, 0.45, paint);
            else add_timber(to, {start, back, high - kBoardThick}, {end, front, high}, 0.5, paint);
        } else if (along) to.block({back, at + kGap, 0.2}, {front, at + size - kGap, high}, 0.45, paint);
        else to.block({at + kGap, back, high - kBoardThick}, {at + size - kGap, front, high}, 0.5, paint);  // One sees their ends over the water.
        return;
    }
    // Its two edges are worn round, and dark where it meets the next one, all at the same height: on the smallest screen a joint is two pixels wide, so no step
    // lets it come or go.
    constexpr double kJoint = kBoardHigh - 1;
    const double worn = along ? 0.6 : 0.45;
    paint.foot = 0.3;
    const auto place = [&](double way, double across) {
        const int row = static_cast<int>(std::lround(way * 3));
        const double on = at + (row == 0 ? 0 : row == 1 ? worn : row == 2 ? size - worn : size);
        return Vector{along ? back + across * (front - back) : on, along ? on : back + across * (front - back), row == 0 || row == 3 ? kJoint : high};
    };
    if (along) return to.surface(1, 3, paint, [&](double right, double down) { return place(down, right); });
    to.surface(3, 1, paint, place);
    to.surface(3, 1, paint, [&](double right, double down) {
        const Vector top = place(right, 1);
        return Vector{top.x, top.y, down == 0 ? top.z : high - kBoardThick};
    });
}

// No two of them are as wide or as long, and some have been replaced. All lie on the ground, so that whoever walks there throws his shadow on them.
Rectangle BridgeMaker::add_boards(const Bridge& bridge) {
    const double x = props_.x + bridge.left * kTile, y = props_.y + bridge.top * kTile, wide = bridge.columns * kTile, deep = bridge.rows * kTile;
    const int seed = static_cast<int>(chance(static_cast<int>(x), static_cast<int>(y), 161) * 4096);
    const double from = bridge.along ? 7 : 8.4, till = bridge.along ? wide - 7 : deep - 2.6;  // across the way
    // Snow lies beside its rails. Where people walk little of it is left.
    SnowCap cap;
    cap.thick = 1.1;
    // Where the boards touch, it lies over their joints.
    if (!has_gaps()) cap.broad = 2.5;
    const NoiseField uneven(16, 16, 646);
    cap.much = [&](const Vector& at) {
        const double across = bridge.along ? at.x - x : at.y - y, along = bridge.along ? at.y : at.x, inside = std::min(across - from, till - across) / (till - from);
        const double patches = 0.6 * uneven.at((at.x + 512) / 11, (at.y + 512) / 11) + 0.4 * uneven.at((at.x + 512) / 4.5, (at.y + 512) / 4.5);
        return std::clamp((0.30 + 0.05 * std::sin(along * 0.13) - inside + 0.55 * (patches - 0.5)) / 0.05, 0.0, 1.0);
    };
    // The lens blurs a body as if all of it stood where it begins. So a long bridge is made of several where one sees far beyond the game's picture.
    const double length = bridge.along ? deep - 1.4 : wide, piece = bridge.along && props_.seen_beside ? 3 * kTile : length;
    double at = 0.2;
    for (int i = 0; at < length - 1;) {
        const double begin = at;
        // It comes before everybody who is about to step on it from the north, or the first board would hide his feet.
        put(x, y, bridge.along ? y - kTile + (begin - 0.2) : y + 1, 0.94, [&](Modeller& to) {
            const Paint dark = wood(Box::kHollow, 1, kLies);
            const bool begins = i == 0 && has_gaps();
            if (begins && AllAround::is_on()) {
                // Both banks carry the beams. Leave the water visible through the gaps between planks.
                const Paint oak = wood(Box::kBrown, 0.73, bridge.along ? kGrownUp : 0);
                if (bridge.along) {
                    for (double side : {6.0, wide - 6}) add_timber(to, {side - 2.3, 0, -8}, {side + 2.3, deep, -3.2}, 0.45, oak);
                } else {
                    for (double side : {11.4, deep - 5.6}) add_timber(to, {0, side - 2.3, -8}, {wide, side + 2.3, -3.2}, 0.45, oak);
                }
            } else if (begins && bridge.along) to.block({from + 1.4, 1, 0}, {till - 1.4, length - 0.6, 0.5}, 0.1, dark);
            else if (begins) to.block({0.6, from + 1.4, 0}, {length - 0.6, till - 1.4, 0.5}, 0.1, dark);
            for (; at < std::min(begin + piece, length - 1); i++) {
                const double rest = length - at, size = rest < 7.6 ? rest : 4.7 + 1.7 * chance(seed, i, 162), own = chance(seed, i, 163);
                const uint8_t lies = bridge.along ? kLies : kLies | kGrownUp;
                const double back = from - 1.1 * chance(seed, i, 164), front = till + (bridge.along ? 1.1 : 0.7) * chance(seed, i, 165), high = kBoardHigh - 0.45 * chance(seed, i, 166);
                const PaintBox::Colour colour = own < 0.14 ? Box::kStraw : own < 0.5 ? Box::kTan : Box::kBrown;
                const double light = (own < 0.14 ? 0.80 : own < 0.5 ? 0.80 : 0.92) + 0.14 * chance(seed, i, 167);
                add_board(to, bridge.along, at, size, back, front, high, wood(colour, light, lies));
                at += size;
            }
        }, cap);
    }
    const double left = bridge.along ? x + from : x, top = bridge.along ? y : y + from, right = bridge.along ? x + till : x + wide, bottom = bridge.along ? y + deep : y + till;
    return {static_cast<float>(left), static_cast<float>(top), static_cast<float>(right), static_cast<float>(bottom)};
}

// Two edges to a face, so the end of the log has no slivers at its centre.
template <typename Rim>
void add_cut(Modeller& to, int pairs, const Paint& cut, Vector centre, Rim rim) {
    const auto at = [&](int i) {
        const Vector point = rim(static_cast<double>(i) / (2 * pairs));
        return Modeller::Skin{point, {0, 0, 1}, 1, {point.x - centre.x, point.y - centre.y}};
    };
    for (int i = 0; i < 2 * pairs; i += 2) {
        to.face({{centre, {0, 0, 1}, 1, {}}, at(i + 2), at(i + 1), at(i)}, cut);
    }
}

// Posts with a log between each two of them. `beside` is its line, from the west or the north.
void BridgeMaker::add_rail(const Bridge& bridge, double from, double to_end, double beside, int which) {
    const double x = props_.x + bridge.left * kTile, y = props_.y + bridge.top * kTile;
    const int count = std::max(static_cast<int>(std::lround((to_end - from) / 17)), 1), seed = static_cast<int>(chance(static_cast<int>(x) + which, static_cast<int>(y), 169) * 4096);
    const auto at = [&](double part) { return from + (to_end - from) * part / count; };
    const Paint log = wood(Box::kStraw, 0.92, bridge.along ? kGrownUp : 0);
    // Two rooms that one always sees beside each other have a single post on the edge between them.
    const bool shares = props_.seen_beside && !bridge.along;
    const auto post = [&](Modeller& to, double post_x, double post_y, int i) {
        const bool last = (i == 0 && bridge.begins) || (i == count && bridge.ends);
        const double high = kPostHigh + (last ? 2.2 : 0) - 0.9 * chance(seed, i, 170);
        if (!AllAround::is_on()) {
            const double foot = bridge.along ? 0 : kBoardHigh - 0.5;
            Modeller on = to.laid({0, 0, foot}, {0, 1, 0}, {0, 0, 1});
            return add_post(on, post_x, post_y, high - foot);
        }
        // The posts stand on the beams. Only the cut end closes the top.
        const int pairs = fine_ ? 6 : 4;
        const auto ring = [&](double across, double radius, double z) {
            const double turn = 2 * kPi * across;
            return Vector{post_x + radius * std::sin(turn), post_y + radius * std::cos(turn), z};
        };
        to.surface(2 * pairs, 3, wood(Box::kOlive, 0.82, kGrownUp), [&](double across, double down) {
            if (down == 0) return ring(across, 2.9, high);
            if (down < 0.5) return ring(across, 3.5, high - 1);
            if (down < 1) return ring(across, 3.2, high - 4.4);
            return ring(across, 3.5, -3.5);
        });
        Paint cut = wood(Box::kStraw);
        cut.fibres = Modeller::kCutEnd;
        add_cut(to, pairs, cut, {post_x, post_y, high + 0.3}, [&](double across) { return ring(across, 2.9, high); });
    };
    for (int i = 0; i <= count; i++) {
        const double here = at(i), sag = 0.7 * chance(seed, i, 171), aside = chance(seed, i, 172) - 0.5;
        const bool is_next = shares && i == 0 && !bridge.begins;  // The post there is the last one of the room in the west.
        // Of one that goes south, each piece has its own place among those who pass.
        const double order = bridge.along ? y + here + 1 : y + beside + 1;
        put(x, y, order, 0.72, [&](Modeller& to) {
            const auto rail = [&](double begin, double end) {
                std::vector<Knot> knots;
                const int steps = AllAround::is_on() ? 2 : 4;
                for (int k = 0; k <= steps; k++) {
                    const double part = static_cast<double>(k) / steps, bent = std::sin(kPi * part), way = begin + (end - begin) * part;
                    const double thick = 1.55 + 0.25 * bent, high = kRailHigh - sag * bent;
                    knots.push_back({bridge.along ? Vector{beside + aside * bent, way, high} : Vector{way, beside + aside * bent * 0.5, high}, thick});
                }
                to.rod(knots, log);
            };
            // Beyond the edge of the room the next one goes on.
            if (bridge.along) {
                if (i > 0) rail(at(i - 1) + 3, here - 1);
                else if (!bridge.begins) rail(here - 8, here - 1);
                post(to, beside, here, i);
                if (i == count && !bridge.ends) rail(here + 3, here + 8);
            } else {
                if (i == 0 && !bridge.begins && !shares) rail(here - 8, here);
                if (i < count) rail(is_next ? here + 2 : here, at(i + 1));
                else if (!bridge.ends && !shares) rail(here, here + 8);
                if (!is_next) post(to, here, beside + 0.8, i);
            }
        });
        if (is_next) continue;
        const double foot_x = bridge.along ? x + beside : x + here, foot_y = bridge.along ? y + here : y + beside;
        builder_.add_foot(builder_.row_of(foot_y + 1), foot_x, foot_y + 0.6, floor(), 5.4, 3.8, 170, true);
    }
}

Rectangle BridgeMaker::make(const Bridge& bridge) {
    const double wide = bridge.columns * kTile, deep = bridge.rows * kTile, x = props_.x + bridge.left * kTile, y = props_.y + bridge.top * kTile;
    // Its boards are not one with the rails: they stay where one of those is in the way of the eye behind the player, or he would walk on the air.
    builder_.deck(((low_ ? 0 : props_.height) + bridge.top) * props_.width + bridge.left);
    const Rectangle boards = add_boards(bridge);
    builder_.deck(-1);
    if (bridge.along) {
        const double from = bridge.begins ? 9 : 4, to = bridge.ends ? deep - 4 : deep - 4;
        add_rail(bridge, from, to, 6, 0);
        add_rail(bridge, from, to, wide - 6, 1);
        // The water is dark below it.
        for (double at = 4; at < deep; at += 8) {
            for (const double side : {2.0, wide - 2}) builder_.add_foot(builder_.row_of(y + 1), x + side, y + at, floor(), 8, 7, 200, false);
        }
    } else {
        const double inset = props_.seen_beside ? 0 : 3;
        const double from = bridge.begins ? 5 : inset, to = bridge.ends ? wide - 5 : wide - inset;
        add_rail(bridge, from, to, 11.4, 0);
        add_rail(bridge, from, to, deep - 5.6, 1);
        for (double at = 4; at < wide; at += 8) builder_.add_foot(builder_.row_of(y + 1), x + at, y + deep + 2, floor(), 7, 6, 230, false);
    }
    return boards;
}

// The front half of a round stake and its cut end. Nobody sees more of it but an eye that goes around it.
void BridgeMaker::add_stake(double x, double y, double thick, double high) {
    const int seed_x = static_cast<int>(x), seed_y = static_cast<int>(y);
    // Paired stakes have four pixels apiece. Leave room for their lean below the cut.
    const bool paired = AllAround::is_on() && thick < 3;
    if (paired) thick = 1.95;
    const double own = chance(seed_x, seed_y, 173), lean = (paired ? 0.2 : 1.1) * (chance(seed_x, seed_y, 174) - 0.5), top = high + 2.4 * chance(seed_x, seed_y, 175) - 1.2;
    const double light = 0.60 + 0.24 * own;
    put(x, y, y, 0.70, [&](Modeller& to) {
        const int columns = fine_ ? (AllAround::is_on() ? 4 : 6) : 3;
        const double first = AllAround::is_on() ? 1.5 : 1.06, wound = AllAround::is_on() ? 2 : 1.12;
        const auto around = [&](double across, double radius, double z) {
            const double angle = kPi * (first - wound * across);
            return Vector{std::cos(angle) * radius + lean * z / top, std::sin(angle) * radius * 0.95, z};
        };
        const auto rim = [&](double across) {
            Vector at = around(across, thick * 0.88, top);
            at.z += 0.35 * (at.x - lean) / (thick * 0.88) * (own - 0.5);
            return at;
        };
        to.surface(AllAround::is_on() ? 2 * columns : columns, 2, painted(own < 0.6 ? Box::kOlive : Box::kBrown, Matter::kWood, light, 0.35, kGrownUp), [&](double across, double below) {
            if (AllAround::is_on() && below == 0) return rim(across);
            return around(across, below == 0 ? thick * 0.88 : thick, below == 0 ? top : below < 0.75 ? top - (AllAround::is_on() ? 1.3 : 1.1) : -5);
        });
        // Its end has weathered, and is no longer level.
        Paint cut = painted(own < 0.3 ? Box::kStraw : Box::kCream, Matter::kWood, 0.74 + 0.22 * chance(seed_x, seed_y, 176), 1);
        cut.fibres = Modeller::kCutEnd;
        if (AllAround::is_on()) {
            // Use the very same ring on the cut as on the bark, including the lean and the slant.
            return add_cut(to, columns, cut, {lean, 0, top + 0.35}, rim);
        }
        to.surface(columns, 2, cut, [&](double across, double below) {
            const double angle = kPi * (1.06 - 1.12 * across), side = std::cos(angle), deep = std::sin(angle) * (2 * below - 1);
            return Vector{side * thick * 0.88 + lean, deep * thick * 0.84, top + 0.35 * side * (own - 0.5) + (std::fabs(below - 0.5) < 0.1 ? 0.35 : 0)};
        });
    });
}

void BridgeMaker::add_stakes(int column, int row, int tile) {
    const double x = props_.x + column * kTile, y = props_.y + row * kTile;
    if (tile == kBeside) {
        for (const double aside : {2.0, 6.0}) add_stake(x + aside, y + 5.4, 2.15, 4.2);
    } else if (tile == kBehind) {
        for (const double down : {3.4, 7.4}) add_stake(x + 4, y + down, 2.4, 4.0);
    } else {
        add_stake(x + 4, y + 5.6, 3.2, 6.4);
    }
    builder_.add_foot(builder_.row_of(y + 6), x + 4, y + 5.4, floor(), 6, 4.4, 150, false);
}

}  // namespace

std::vector<Bridge> find_bridges(const Props& props, int plane) {
    std::vector<Bridge> bridges;
    const auto tile_at = [&](int column, int row) { return bridge_tile(props.cell(plane, column, row)); };
    const auto is_there = [&](int column, int row) { return tile_at(column, row) != 0; };
    for (int row = 0; row < props.height; row++) {
        for (int column = 0; column < props.width; column++) {
            if (!is_there(column, row) || is_there(column - 1, row) || is_there(column, row - 1)) continue;
            Bridge bridge;
            bridge.left = column;
            bridge.top = row;
            while (is_there(column + bridge.columns, row)) bridge.columns++;
            while (is_there(column, row + bridge.rows)) bridge.rows++;
            const int first = tile_at(column, row), last = tile_at(column + bridge.columns - 1, row + bridge.rows - 1);
            bridge.along = first % Sheet::kColumns >= kAlong;
            bridge.begins = bridge.along ? first / Sheet::kColumns == kTop : first % Sheet::kColumns == kAcross;
            bridge.ends = bridge.along ? last / Sheet::kColumns == kLastRow : last % Sheet::kColumns == kLastColumn;
            if (bridge.columns >= 4 && bridge.rows >= 4) bridges.push_back(bridge);
        }
    }
    return bridges;
}

bool build_bridges(PropBuilder& builder, Props& props, int part, bool fine) {
    constexpr int kRows = 16;  // of tiles for a part of the banks
    for (const int plane : {Props::kLower, Props::kUpper}) {
        const std::vector<Bridge> bridges = find_bridges(props, plane);
        const int count = static_cast<int>(bridges.size()), parts = count + (props.height + kRows - 1) / kRows;
        if (part >= parts) {
            part -= parts;
            continue;
        }
        BridgeMaker maker(builder, props, plane, fine);
        if (part < count) {
            const Bridge& bridge = bridges[static_cast<size_t>(part)];
            props.boards.push_back({maker.make(bridge), plane == Props::kLower});
            for (int at = 0; at < bridge.columns * bridge.rows; at++) cell_of(props, plane, bridge.left + at % bridge.columns, bridge.top + at / bridge.columns).whole = true;
            return true;
        }
        const int from = (part - count) * kRows;
        for (int at = from * props.width; at < std::min(from + kRows, props.height) * props.width; at++) {
            const int column = at % props.width, row = at / props.width;
            PropCell& cell = cell_of(props, plane, column, row);
            if (cell.prop.shape != Prop::kBuilt || cell.whole || cell.inside || !is_stake(cell.tile)) continue;
            cell.whole = true;
            maker.add_stakes(column, row, cell.tile);
        }
        return true;
    }
    return false;
}

}  // namespace beyond
