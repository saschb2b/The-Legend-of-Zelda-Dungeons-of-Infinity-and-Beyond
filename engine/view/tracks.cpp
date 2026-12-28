#include "view/tracks.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/chance.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

constexpr int kFirst = 122, kTop = 76, kBends = 124;  // where the sheet has them
constexpr double kGauge[2] = {4.4, 11.6};             // of the rails, from the edge of a piece
constexpr double kSleeperHigh = 0.8, kRailHigh = 2.3;
constexpr int kTogether = 4;                          // tiles of a run that are built as one, so that things find their place among them
constexpr int kBetweenTrestles = 6;                   // tiles
constexpr int kOfMines = 9, kWorn = 3, kDull = 2;     // rails and sleepers have the lightest brown of the rock around them, as in the game

Paint wood(PaintBox::Colour colour, double light = 1, uint8_t flags = 0) { return painted(colour, Matter::kWood, light, 0.75, flags); }
Paint iron(PaintBox::Colour colour, double light = 1, uint8_t flags = 0) { return painted(colour, Matter::kIron, light, 0.75, flags); }

PropCell& cell_of(Props& props, int plane, int column, int row) {
    return props.cells[static_cast<size_t>((plane * props.height + row) * props.width + column)];
}
Track track_at(const Props& props, int plane, int column, int row) {
    const PropCell& cell = props.cell(plane, column, row);
    return cell.prop.shape == Prop::kBuilt ? track_of(cell.tile % Sheet::kColumns, cell.tile / Sheet::kColumns) : Track{};
}

class TrackLayer {
public:
    TrackLayer(PropBuilder& builder, const Props& props, int plane, bool fine) : builder_(builder), props_(props), fine_(fine), low_(plane == Props::kLower) {}
    void lay(const TrackRun& run);

private:
    // Places are along the track and from its left or its upper edge. This turns them into those of a model.
    static Vector at(bool along, double way, double aside, double z) { return along ? Vector{aside, way, z} : Vector{way, aside, z}; }
    static void add_block(Modeller& to, bool along, const Vector& from, const Vector& till, double round, const Paint& paint) {
        to.block(at(along, from.x, from.y, from.z), at(along, till.x, till.y, till.z), round, paint);
    }
    template <typename Model>
    void put(double x, double y, double order, Model&& model);
    void add_sleeper(Modeller& to, bool along, double way, int seed) const;
    void add_rails(Modeller& to, bool along, double from, double till) const;
    void lay_straight(const TrackRun& run);
    void lay_bend(const TrackRun& run);
    std::vector<double> find_trestles(double x, double y, double length, bool along) const;
    double ground_at(double x, double y) const;
    void add_trestle(double x, double y, bool along) const;
    void add_brace(double x, double y, double wide) const;

    PropBuilder& builder_;
    const Props& props_;
    const bool fine_, low_;
};

template <typename Model>
void TrackLayer::put(double x, double y, double order, Model&& model) {
    std::vector<Corner> corners;
    Modeller to(space_on_floor(x, y, low_ ? kLowerFloor : 0, 0, 0), fine_, corners);
    model(to);
    builder_.add_body({low_ ? Props::kOnLower : Props::kOnUpper, builder_.row_of(order), PropBuilder::kBodyTurn, order, x}, corners);
}

// Split, worn and none exactly where it should be.
void TrackLayer::add_sleeper(Modeller& to, bool along, double way, int seed) const {
    const auto own = [&](int which) { return chance(seed, which, 251); };
    const double middle = way + 0.8 * (own(0) - 0.5), half = 1.25 + 0.3 * own(1), from = 0.9 + 0.9 * own(2), till = 15.1 - 0.9 * own(3);
    add_block(to, along, {middle - half, from, 0}, {middle + half, till, kSleeperHigh + 0.25 * own(5)}, 0.4, wood(Box::of_wall(kOfMines, kWorn), 0.70 + 0.24 * own(6), static_cast<uint8_t>(kLies | (along ? 0 : kGrownUp))));
    if (!to.is_fine()) return;
    for (const double rail : kGauge) {
        for (const double side : {-1.5, 1.5}) to.ball(at(along, middle, rail + side, kSleeperHigh + 0.4), {0.42, 0.42, 0.3}, iron(Box::kSoot, 1.2, kLies));
    }
}

// Dull below, and bright above where the wheels run
void TrackLayer::add_rails(Modeller& to, bool along, double from, double till) const {
    for (const double rail : kGauge) {
        add_block(to, along, {from, rail - 0.85, 0.5}, {till, rail + 0.85, 1.2}, 0.2, iron(Box::of_wall(kOfMines, kDull), 0.8, kLies));
        add_block(to, along, {from, rail - 0.5, 1.0}, {till, rail + 0.5, kRailHigh}, 0.3, iron(Box::of_wall(kOfMines, kWorn), 0.95, kLies));
        if (to.is_fine()) add_block(to, along, {from, rail - 0.28, kRailHigh - 0.1}, {till, rail + 0.28, kRailHigh + 0.08}, 0.05, painted(Box::of_wall(kOfMines, kWorn), Matter::kSteel, 1.25, 1, kLies));
    }
}

void TrackLayer::lay_straight(const TrackRun& run) {
    const bool along = run.kind == Track::kAlong;
    const double x = props_.x + run.left * kTile, y = props_.y + run.top * kTile;
    for (int first = 0; first < run.length; first += kTogether) {
        const int count = std::min(kTogether, run.length - first);
        const double from = first * kTile, till = (first + count) * kTile;
        put(x, y, along ? y + from + 1 : y + 1, [&](Modeller& to) {
            if (run.carried) {
                // Two beams below the rails
                for (const double rail : kGauge) add_block(to, along, {from, rail - 1.6, -3.6}, {till, rail + 1.6, 0.1}, 0.5, wood(Box::kUmber, 0.95, along ? kGrownUp : 0));
            }
            for (int i = first; i < first + count; i++) add_sleeper(to, along, i * kTile + 4, static_cast<int>(chance(static_cast<int>(x) + (along ? 0 : i), static_cast<int>(y) + (along ? i : 0), 252) * 4096));
            add_rails(to, along, from, till);
        });
    }
    if (!run.carried) return;
    const std::vector<double> ways = find_trestles(x, y, run.length * kTile, along);
    for (size_t i = 0; i < ways.size(); i++) {
        add_trestle(along ? x : x + ways[i], along ? y + ways[i] : y, along);
        if (!along && i + 1 < ways.size()) add_brace(x + ways[i], y, ways[i + 1] - ways[i]);
    }
}

// The first one stands a little away from the edge that the track comes from. And nobody puts a post into lava, but on the rock beside it.
std::vector<double> TrackLayer::find_trestles(double x, double y, double length, bool along) const {
    constexpr double kFirstOne = 10, kLastOne = 6, kBetween = kBetweenTrestles * kTile, kBeside = 8;
    const double start = along ? y : x;
    std::vector<double> ways;
    for (double way = kFirstOne; way < length - kLastOne; way += kBetween) {
        double at = start + way;
        for (const LavaPit& pit : props_.pits) {
            const double before = (along ? pit.top : pit.left) - kBeside, behind = (along ? pit.bottom : pit.right) + kBeside;
            const bool is_in = along ? pit.from_lava(x + kTile, at) < kBeside : pit.from_lava(at, y + kTile) < kBeside;
            if (is_in) at = at - before < behind - at ? before : behind;
        }
        if (ways.empty() || at - start > ways.back() + kTile) ways.push_back(at - start);
    }
    return ways;
}

double TrackLayer::ground_at(double x, double y) const {
    double low = kLowerFloor;
    for (const LavaPit& pit : props_.pits) low = std::min(low, pit.height_at(x, y));
    return low;
}

// Two posts with a beam on them. Those of a track that goes south stand wide apart, so that one sees them beside it.
void TrackLayer::add_trestle(double x, double y, bool along) const {
    constexpr double kUnder = -3;  // the beam
    const double order = along ? y + 1 : y + 14;
    std::vector<Corner> corners;
    Modeller to(space_on_floor(x, y, 0, 0, 0), fine_, corners);
    const Paint post = wood(Box::kDark, 0.9, kGrownUp), beam = wood(Box::kUmber, 1.1);
    if (along) {
        for (const double side : {-1.0, 1.0}) {
            const double foot = ground_at(x + 8 + side * 10.4, y), out = 7 + 3.4 * (kUnder - foot) / (kUnder - kLowerFloor);
            to.rod({{{8 + side * out, 0, foot}, 1.5}, {{8 + side * 7, 0, kUnder}, 1.4}}, post);
        }
        to.block({-1, -1.6, -5.6}, {17, 1.6, kUnder}, 0.5, beam);
    } else {
        for (const double aside : {3.4, 13.4}) {
            const double ground = ground_at(x, y + aside), foot = ground - (ground < kLowerFloor ? 1.5 : 6);
            to.rod({{{0, aside, foot}, 1.6}, {{0, aside, kUnder}, 1.4}}, post);
        }
        to.block({-1.6, 0.6, -5.4}, {1.6, 16, kUnder}, 0.5, wood(Box::kUmber, 1.1, kGrownUp));
    }
    builder_.add_body({Props::kOnUpper, builder_.row_of(along ? y : y + 1), PropBuilder::kSideTurn, order, x}, corners);
}

// Two thin ones, crossed between the posts of the front
void TrackLayer::add_brace(double x, double y, double wide) const {
    std::vector<Corner> corners;
    Modeller to(space_on_floor(x, y, 0, 0, 0), fine_, corners);
    const Paint paint = wood(Box::kBark, 0.8);
    to.rod({{{0, 13.6, -20}, 0.8}, {{wide, 13.8, -5}, 0.8}}, paint);
    to.rod({{{0, 14.4, -5}, 0.85}, {{wide, 14.6, -20}, 0.85}}, paint);
    builder_.add_body({Props::kOnUpper, builder_.row_of(y + 1), PropBuilder::kSideTurn, y + 13, x}, corners);
}

// Its rails are quarters of two circles, and its sleepers turn with them.
void TrackLayer::lay_bend(const TrackRun& run) {
    const double x = props_.x + run.left * kTile, y = props_.y + run.top * kTile;
    put(x, y, y + 1, [&](Modeller& to) {
        // Around that corner of the piece which both ends touch
        const double corner_x = run.east ? 16 : 0, corner_y = run.south ? 16 : 0, side_x = run.east ? -1 : 1, side_y = run.south ? -1 : 1;
        const auto place = [&](double turn, double far, double z) {
            const double angle = turn * 3.14159265 / 2;
            return Vector{corner_x + side_x * std::cos(angle) * far, corner_y + side_y * std::sin(angle) * far, z};
        };
        const int sleepers = 3;
        for (int i = 0; i < sleepers; i++) {
            const double turn = (i + 0.5) / sleepers;
            to.rod({{place(turn, 1.6, 0.2), 1}, {place(turn, 8, 0.3), 1.15}, {place(turn, 15, 0.2), 1.3}}, wood(Box::of_wall(kOfMines, kWorn), i == 1 ? 0.76 : 0.88, kLies));
        }
        const int steps = to.is_fine() ? 8 : 4;
        for (const double gauge : kGauge) {
            const double far = 16 - gauge;
            for (const bool bright : {false, true}) {
                if (bright && !to.is_fine()) continue;
                const double half = bright ? 0.28 : 0.6, z = bright ? kRailHigh + 0.05 : kRailHigh - 0.05;
                to.surface(steps, 1, bright ? painted(Box::of_wall(kOfMines, kWorn), Matter::kSteel, 1.25, 1, kLies) : iron(Box::of_wall(kOfMines, kWorn), 0.92, kLies),
                           [&](double across, double below) { return place(side_x * side_y > 0 ? 1 - across : across, far + (below - 0.5) * 2 * half * side_y, z); });
                if (!bright) {
                    // The side that one sees from the south
                    to.surface(steps, 1, iron(Box::of_wall(kOfMines, kDull), 0.8, kLies), [&](double across, double below) {
                        Vector side = place(side_x * side_y > 0 ? 1 - across : across, far + half * side_y, below < 0.5 ? z : 0.4);
                        return side;
                    });
                }
            }
        }
    });
}

void TrackLayer::lay(const TrackRun& run) { run.kind == Track::kBend ? lay_bend(run) : lay_straight(run); }

}  // namespace

Track track_of(int column, int row) {
    if (row < kTop || row >= kTop + 4 || column < kFirst || column >= kBends + 4) return {};
    if (column >= kBends) {
        const int across = column - kBends, down = row - kTop;
        return {Track::kBend, across % 2, down % 2, across < 2, down < 2};
    }
    if (row == kTop) return {Track::kAlong, column - kFirst, 0, false, false};
    return column == kFirst && row < kTop + 3 ? Track{Track::kAcross, 0, row - kTop - 1, false, false} : Track{};
}

std::vector<TrackRun> find_tracks(const Props& props, int plane) {
    std::vector<TrackRun> runs;
    for (int row = 0; row < props.height; row++) {
        for (int column = 0; column < props.width; column++) {
            const Track here = track_at(props, plane, column, row);
            if (here.kind == Track::kNone || here.column || here.row) continue;
            const bool cover = props.cell(plane, column, row).cover;
            const auto goes_on = [&](int steps) {
                const int across = column + (here.kind == Track::kAcross ? steps : 0), down = row + (here.kind == Track::kAlong ? steps : 0);
                const Track next = track_at(props, plane, across, down);
                return next.kind == here.kind && !next.column && !next.row && props.cell(plane, across, down).cover == cover;
            };
            TrackRun run{here.kind, column, row, 1, here.east, here.south, plane == Props::kUpper && !cover};
            if (here.kind != Track::kBend) {
                if (goes_on(-1)) continue;
                while (goes_on(run.length)) run.length++;
            }
            runs.push_back(run);
        }
    }
    return runs;
}

void build_tracks(PropBuilder& builder, Props& props, bool fine) {
    for (const int plane : {Props::kLower, Props::kUpper}) {
        TrackLayer layer(builder, props, plane, fine);
        for (const TrackRun& run : find_tracks(props, plane)) layer.lay(run);
        for (int row = 0; row < props.height; row++) {
            for (int column = 0; column < props.width; column++) {
                if (track_at(props, plane, column, row).kind != Track::kNone) cell_of(props, plane, column, row).whole = true;
            }
        }
    }
}

}  // namespace beyond
