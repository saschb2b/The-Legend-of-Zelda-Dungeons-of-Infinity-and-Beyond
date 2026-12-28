#include "view/counters.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "view/all_around.h"
#include "view/counter_leaf.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/prop_builder.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846, kSize = kTile, kHigh = kCounterHigh;
constexpr int kLeft = 80, kTopRow = 80, kColumns = 6, kRows = 3;  // where the sheet has them
constexpr uint8_t kN = CounterTile::kNorth, kE = CounterTile::kEast, kS = CounterTile::kSouth, kW = CounterTile::kWest;

Paint cloth(double light = 1) { return painted(Box::kRust, Matter::kCloth, light, 1); }
Paint braid(double light = 1) { return painted(Box::kRose, Matter::kCloth, light, 1); }
Paint wood(double light = 1) { return painted(Box::kOchre, Matter::kVarnish, light, 0.9); }
Paint pale_wood(double light = 1) { return painted(Box::kCopper, Matter::kVarnish, light, 0.9); }
Paint shade() { return painted(Box::kUmber, Matter::kWood, 0.55, 1); }

// --- The cloth -------------------------------------------------------------------------------------------------------

// A line along the ends of the cloth, so far inside of them, as one goes around the counter with the cloth at one's left hand. At a corner of the
// counter it is bent, and at a corner of the floor it is broken.
std::vector<Dot> line_at(const CounterTile& tile, double near, int bends) {
    const double far = kSize - near;
    const auto bent = [&](const Dot& from, const Dot& corner, const Dot& till) {
        constexpr double kRound = 1.5;
        const double round = std::max(kRound - near, 0.35);
        const auto way = [&](const Dot& other) {
            const double long_ = std::max(std::hypot(other.x - corner.x, other.y - corner.y), 1e-9);
            return Dot{(other.x - corner.x) / long_ * round, (other.y - corner.y) / long_ * round};
        };
        const Dot back = way(from), on = way(till);
        std::vector<Dot> line{from};
        for (int i = 0; i <= bends; i++) {
            const double angle = kPi / 2 * i / bends, a = 1 - std::sin(angle), b = 1 - std::cos(angle);
            line.push_back({corner.x + back.x * a + on.x * b, corner.y + back.y * a + on.y * b});
        }
        line.push_back(till);
        return line;
    };
    switch (tile.ends) {
        case kS: return {{0, far}, {kSize, far}};
        case kE: return {{far, kSize}, {far, 0}};
        case kN: return {{kSize, near}, {0, near}};
        case kW: return {{near, 0}, {near, kSize}};
        case kS | kE: return bent({0, far}, {far, far}, {far, 0});
        case kN | kE: return bent({far, kSize}, {far, near}, {0, near});
        case kN | kW: return bent({kSize, near}, {near, near}, {near, kSize});
        case kS | kW: return bent({near, 0}, {near, far}, {kSize, far});
        default: break;
    }
    switch (tile.corner) {
        case kS | kE: return {{far, kSize}, {far, far}, {kSize, far}};
        case kS | kW: return {{0, far}, {near, far}, {near, kSize}};
        case kN | kE: return {{kSize, near}, {far, near}, {far, 0}};
        case kN | kW: return {{near, 0}, {near, near}, {0, near}};
        default: return {};
    }
}

struct Fold {
    double inside, z;
};
// The cloth between such lines, from the inner one to the outer one.
void add_strip(Modeller& to, const CounterTile& tile, const std::vector<Fold>& folds, const Paint& paint) {
    const int bends = to.is_fine() ? 3 : 1;
    std::vector<std::vector<Dot>> lines;
    for (const Fold& fold : folds) lines.push_back(line_at(tile, fold.inside, bends));
    if (lines.empty() || lines[0].empty()) return;
    const int columns = static_cast<int>(lines[0].size()) - 1, rows = static_cast<int>(folds.size()) - 1;
    to.surface(columns, rows, paint, [&](double across, double below) {
        const size_t row = static_cast<size_t>(std::lround(below * rows));
        const Dot& dot = lines[row][static_cast<size_t>(std::lround(across * columns))];
        return Vector{dot.x, dot.y, folds[row].z};
    });
}

void add_level(Modeller& to, double left, double top, double right, double bottom, double z, const Paint& paint) {
    if (right <= left || bottom <= top) return;
    to.surface(1, 1, paint, [&](double across, double below) { return Vector{left + (right - left) * across, top + (bottom - top) * below, z}; });
}

// All of the top that lies further inside than that
void add_level_part(Modeller& to, const CounterTile& tile, double inside, double z) {
    const auto end = [&](int side) { return tile.ends & side ? inside : 0; };
    const Paint paint = cloth();
    if (!tile.corner) return add_level(to, end(kW), end(kN), kSize - end(kE), kSize - end(kS), z, paint);
    const bool south = tile.corner & kS, east = tile.corner & kE;
    const double line = south ? kSize - inside : inside;
    add_level(to, 0, south ? 0 : line, kSize, south ? line : kSize, z, paint);
    add_level(to, east ? 0 : inside, south ? line : 0, east ? kSize - inside : kSize, south ? kSize : line, z, paint);
}

// It hangs down over the edge as far as it is seen there in the drawing, not quite straight.
constexpr double kHem = 2, kFlat = 1.1;
void add_hem(Modeller& to, const CounterTile& tile) {
    const int columns = to.is_fine() ? 4 : 1;
    const auto hang = [&](const Dot& from, const Dot& way, const Dot& out) {
        to.surface(columns, 1, cloth(0.94), [&](double across, double below) {
            const double wave = below * (0.12 - 0.16 * std::cos(across * 2 * kPi));
            return Vector{from.x + way.x * across * kSize + out.x * wave, from.y + way.y * across * kSize + out.y * wave, kHigh - 0.7 - (kHem - 0.7 + 0.12 * std::cos(across * 2 * kPi)) * below};
        });
    };
    constexpr double kIn = 0.1;
    if (tile.ends & kE) hang({kSize - kIn, kSize}, {0, -1}, {1, 0});
    if (tile.ends & kW) hang({kIn, 0}, {0, 1}, {-1, 0});
    if (tile.ends & kS) hang({0, kSize - kIn}, {1, 0}, {0, 1});
    if (tile.ends & kN && AllAround::is_on()) hang({kSize, kIn}, {-1, 0}, {0, -1});
}

// --- The chest -------------------------------------------------------------------------------------------------------

constexpr double kBack = -1.5;  // the dark between its boards

// A board that runs on past the tile. Its rows go down from the top of the counter, and out of its front.
void add_board(Modeller to, double left, double right, std::initializer_list<Dot> line, const Paint& paint) {
    const int rows = static_cast<int>(line.size()) - 1;
    to.surface(1, rows, paint, [&](double across, double below) {
        const Dot& dot = line.begin()[std::lround(below * rows)];
        return Vector{left + (right - left) * across, dot.y, dot.x};
    });
}

// The four slopes of a sunk panel. Only the bottom one faces the light.
void panel(Modeller& front, double left, double right) {
    constexpr double kIn = -1.38, kOut = -0.5, kBevel = 0.79;
    add_board(front, left, right, {{kIn, 5.12}, {kIn, 8.6}}, wood(0.82));
    // The bevels meet at a mitre, so no light leaks through the corners of the frame.
    for (bool lower : {false, true}) {
        front.surface(1, 1, lower ? pale_wood() : shade(), [&](double across, double below) {
            const bool outside = lower == (below > 0);
            const double x = across > 0 ? right : left, sign = across > 0 ? 1 : -1;
            return Vector{x + (outside ? sign * kBevel : 0), lower ? 8.6 + 1.15 * below : 4 + 1.12 * below, outside ? kOut : kIn};
        });
    }
    for (bool end : {false, true}) {
        const double edge = end ? right : left, sign = end ? 1 : -1;
        front.surface(1, 1, wood(0.53), [&](double across, double below) {
            const bool outside = end == (across > 0);
            return Vector{edge + (outside ? sign * kBevel : 0), outside ? 4 + 5.75 * below : 5.12 + 3.48 * below, outside ? kOut : kIn};
        });
        front.surface(1, 1, wood(), [&](double across, double below) {
            const bool joint = end == (across > 0);
            return Vector{joint ? (end ? kSize : 0) : edge + sign * kBevel, 4 + 5.75 * below, joint ? -0.34 : kOut};
        });
    }
}

// The same rails and panels continue around the ends to the seller's shelves.
void add_side(Modeller& to, bool is_east) {
    const double sign = is_east ? 1 : -1;
    Modeller side = to.set({is_east ? kSize : 0, is_east ? kSize : 0, kHigh}, {0, -sign, 0}, {0, 0, -1}, {sign, 0, 0});
    add_board(side, 0, kSize, {{-0.64, 1.4}, {-0.38, 3.7}, {kBack, 4.4}, {kBack, 9.6}, {-0.22, 9.69},
                              {0, 11.6}, {-0.91, 11.9}, {-0.91, kHigh}}, wood(0.91));
    panel(side, 1.93, kSize - 1.93);
}

// What the one behind it sees: a board for what is sold here, below the top and in the shade
void add_shelf_behind(Modeller& to, const CounterTile& tile) {
    const auto line = [&](std::initializer_list<Fold> folds, const Paint& paint) {
        const int rows = static_cast<int>(folds.size()) - 1;
        to.mantle(1, rows, paint, [&](double across, double above) {
            const Fold& fold = folds.begin()[std::lround(above * rows)];
            return Vector{kSize * (1 - across), fold.inside, fold.z};
        });
    };
    constexpr double kDeep = 5, kFloor = 2.6, kShelf = 6.4, kRail = kHigh - 3.4;
    line({{kDeep, kFloor}, {kDeep, kRail}}, shade());
    line({{0.9, 0}, {0.9, 1.2}, {0.4, 1.4}, {0.4, kFloor}, {kDeep, kFloor}}, wood(0.9));
    line({{kDeep, kShelf - 0.9}, {0.9, kShelf - 0.9}, {0.9, kShelf}, {kDeep, kShelf}}, wood(0.8));
    line({{kDeep, kRail}, {0.5, kRail}, {0.5, kHigh - 1.4}}, wood(0.9));
    for (const bool is_east : {false, true}) {
        constexpr double kPost = 2.1;
        const double left = is_east ? kSize - 0.1 - kPost : 0.1;
        if (tile.ends & (is_east ? kE : kW)) to.block({left, 0.1, 0}, {left + kPost, kDeep, kHigh - 1.4}, 0.6, wood());
    }
}

// And where that board ends at another arm of the counter, a post
void add_inner_post(Modeller& to, const CounterTile& tile) {
    constexpr double kPost = 2.2, kOut = 0.2, kDeep = 5;
    const double left = tile.corner & kE ? kSize + kOut - kPost : -kOut;
    to.block({left, -kOut, 0}, {left + kPost, kDeep, kHigh - 1.4}, 0.4, wood(0.9));
}

}  // namespace

CounterTile counter_tile(int tile) {
    constexpr CounterTile::Part kTopPart = CounterTile::kTop, kFrontPart = CounterTile::kFront, kNo = CounterTile::kNothing;
    constexpr CounterTile kTiles[kRows][kColumns] = {
        {{kTopPart, 0, kS | kE}, {kTopPart, 0, kS | kW}, {kTopPart, kN | kW, 0}, {kTopPart, kN, 0}, {kTopPart, kN | kE, 0}, {kTopPart, 0, 0}},
        {{kTopPart, kE, 0}, {kTopPart, kW, 0}, {kTopPart, kS | kW, 0}, {kTopPart, kS, 0}, {kTopPart, kS | kE, 0}, {kNo, 0, 0}},
        {{kTopPart, 0, kN | kE}, {kTopPart, 0, kN | kW}, {kFrontPart, kW, 0}, {kFrontPart, 0, 0}, {kFrontPart, kE, 0}, {kNo, 0, 0}},
    };
    const int column = tile % Sheet::kColumns - kLeft, row = tile / Sheet::kColumns - kTopRow;
    return column >= 0 && column < kColumns && row >= 0 && row < kRows ? kTiles[row][column] : CounterTile{};
}

void add_counter_top(Modeller& to, const CounterTile& tile) {
    for (const bool is_east : {false, true}) {
        if (tile.ends & (is_east ? kE : kW)) add_side(to, is_east);
    }
    if (tile.ends & kN && AllAround::is_on()) add_shelf_behind(to, tile);
    if (tile.corner & kN && AllAround::is_on()) add_inner_post(to, tile);
    if (tile.seam && tile.ends & kN && AllAround::is_on()) add_leaf_back(to, tile);
    add_level_part(to, tile, 0.6, kHigh - 0.3);  // no gap between two faces is one
    add_hem(to, tile);
    add_level_part(to, tile, kFlat, kHigh);
    add_strip(to, tile, to.is_fine() ? std::vector<Fold>{{kFlat, kHigh}, {0.5, kHigh - 0.16}, {0.15, kHigh - 0.5}, {0, kHigh - 1}} : std::vector<Fold>{{kFlat, kHigh}, {0, kHigh - 1}}, cloth());
}

// It lies where the drawing has its line.
void add_counter_braid(Modeller& to, const CounterTile& tile) {
    constexpr double kMiddle = 1.12, kHalf = 0.49, kThick = 0.21;
    if (to.is_fine()) add_strip(to, tile, {{kMiddle + kHalf + 0.1, kHigh}, {kMiddle + 0.28, kHigh + kThick}, {kMiddle - 0.28, kHigh + kThick}, {kMiddle - kHalf - 0.1, kHigh - 0.19}}, braid());
    else add_strip(to, tile, {{kMiddle + kHalf, kHigh + 0.07}, {kMiddle - kHalf, kHigh - 0.03}}, braid());
}

void add_counter_back(Modeller& to, const CounterTile&) {
    const Modeller front = to.upright({0, 0, kHigh});
    add_board(front, 0, kSize, {{kBack, 1.4}, {kBack, 10}}, shade());
    add_board(front, 0, kSize, {{-1.1, 11.6}, {-1.1, kHigh}}, shade());
}

void add_counter_front(Modeller& to, const CounterTile& tile) {
    Modeller front = to.upright({0, 0, kHigh});
    const bool fine = to.is_fine(), west = tile.ends & kW, east = tile.ends & kE;
    constexpr double kLeg = 2.1, kPost = 1.94;
    if (fine) add_board(front, 0, kSize, {{-0.7, 1.4}, {-0.45, 3.4}, {-0.6, 4.1}, {kBack, 4.5}}, wood());
    else add_board(front, 0, kSize, {{-0.6, 1.4}, {-0.6, 4.4}}, wood());
    if (fine) add_board(front, 0, kSize, {{kBack, 9.6}, {-0.35, 9.8}, {0, 10.2}, {0, 11.4}, {-0.35, 11.8}, {-1.1, 11.9}}, wood());
    else add_board(front, 0, kSize, {{-0.8, 9.7}, {0, 10}, {0, 11.9}}, wood());
    panel(front, west ? kLeg : kPost, kSize - (east ? kLeg : kPost));
    const auto leg = [&](double x) { front.block({x, 1.4, -2.4}, {x + kLeg, kHigh, 0.1}, 0.6, wood()); };
    if (west) leg(0.1);
    if (east) leg(kSize - 0.1 - kLeg);
}

void build_counters(PropBuilder& builder, Props& props, bool fine) {
    for (const int plane : {Props::kLower, Props::kUpper}) {
        for (int row = 0; row < props.height; row++) {
            for (int column = 0; column < props.width; column++) {
                PropCell& cell = props.cells[static_cast<size_t>((plane * props.height + row) * props.width + column)];
                CounterTile tile = counter_tile(cell.tile);
                if (cell.whole || cell.prop.shape != (tile.part == CounterTile::kTop ? Prop::kTop : Prop::kFront) || tile.part == CounterTile::kNothing) continue;
                cell.whole = true;
                const bool is_top = tile.part == CounterTile::kTop;
                tile.seam = find_seam(props, plane, column, is_top ? row + (tile.ends & kS ? 1 : 2) : row);
                const bool low = props.is_on_lower(plane, column, props.foot_of(plane, column, row));
                // A top is drawn one row higher up than it stands.
                const double x = props.x + column * kTile, y = props.y + (row + 1) * kTile;
                const int group = !low ? Props::kOnUpper : cell.cover ? Props::kReachingUp : Props::kOnLower;
                const auto build = [&](void (*add)(Modeller&, const CounterTile&), int foot, PropBuilder::Turn turn) {
                    std::vector<Corner> corners;
                    Modeller to(space_on_floor(x, y, low ? kLowerFloor : 0, 0, 0), fine, corners);
                    add(to, tile);
                    PropBuilder::Order order{group, foot, turn, y, x};
                    order.is_part = true;
                    builder.add_body(order, corners);
                };
                if (is_top) {
                    build(add_counter_top, row + 2, PropBuilder::kTopTurn);
                    build(add_counter_braid, row + 2, PropBuilder::kBodyTurn);
                    if (tile.seam) build(add_leaf_top, row + 2, PropBuilder::kBodyTurn);
                } else {
                    build(add_counter_back, row + 1, PropBuilder::kSideTurn);
                    build(add_counter_front, row + 1, PropBuilder::kFrontTurn);
                    if (tile.seam) build(add_leaf_front, row + 1, PropBuilder::kFrontTurn);
                }
            }
        }
    }
}

}  // namespace beyond
