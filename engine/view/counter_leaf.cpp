#include "view/counter_leaf.h"

#include <cmath>
#include <iterator>

#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kSize = kTile, kHigh = kCounterHigh;
constexpr uint8_t kN = CounterTile::kNorth, kE = CounterTile::kEast, kS = CounterTile::kSouth, kW = CounterTile::kWest;
constexpr double kSeam = 1.4, kHalf = 0.28;  // of its middle from the border of the tile, right beside the post there, and half as wide as it is

double middle_of(const CounterTile& tile) { return tile.seam == kE ? kSize - kSeam : kSeam; }
Paint cloth(double light) { return painted(Box::kRust, Matter::kCloth, light, 1); }
Paint wood(double light) { return painted(Box::kOchre, Matter::kVarnish, light, 0.9); }
Paint brass(double light) { return painted(Box::kDullGold, Matter::kGold, light, 1); }
Paint dark() { return painted(Box::kWine, Matter::kCloth, 0.32, 1); }

// A band along such a line of the counter's middle: how far south a place of it is and how high. It is as wide everywhere.
struct Place { double y, z; };
template <int kPlaces>
void add_band(Modeller& to, double left, double right, const Place (&line)[kPlaces], const Paint& paint) {
    to.surface(1, kPlaces - 1, paint, [&](double across, double below) {
        const Place& place = line[std::lround(below * (kPlaces - 1))];
        return Vector{left + (right - left) * across, place.y, place.z};
    });
}

// Two plates and the barrel between them. From further away it is a plate.
void add_hinge(Modeller& to, double x, double y) {
    constexpr double kDeep = 1.1, kWide = 1.45, kThick = 0.16, kBarrel = 0.46, kHighest = 0.38;
    constexpr Dot kLine[] = {{-kWide, kThick}, {-kBarrel, kThick}, {0, kHighest}, {kBarrel, kThick}, {kWide, kThick}}, kPlain[] = {{-kWide, kThick}, {kWide, kThick}};
    const bool fine = to.is_fine();
    const int columns = static_cast<int>(fine ? std::size(kLine) : std::size(kPlain)) - 1;
    to.surface(columns, 1, brass(fine ? 0.9 : 0.65), [&](double across, double below) {
        const Dot& dot = (fine ? kLine : kPlain)[std::lround(across * columns)];
        return Vector{x + dot.x, y + (below * 2 - 1) * kDeep, kHigh + dot.y};
    });
}

}  // namespace

uint8_t find_seam(const Props& props, int plane, int column, int front) {
    const auto tile = [&](int at, int row) { return counter_tile(props.cell(plane, at, row).tile); };
    const auto is_front = [&](int at) { return tile(at, front).part == CounterTile::kFront; };
    if (!is_front(column)) return 0;
    int first = column, last = column;
    while (is_front(first - 1)) first--;
    while (is_front(last + 1)) last++;
    // A corner of the floor reaches up to its top where it goes on to the north.
    int arms = 0;
    uint8_t corner = 0;
    for (int at = first; at <= last; at++) {
        const uint8_t here = tile(at, front - 2).corner;
        if (here & kN) arms++, corner = here;
    }
    if (arms != 1 || last - first < 2 * kLeafTiles) return 0;
    if (corner & kE) return column == last - kLeafTiles + 1 ? kW : 0;
    return column == first + kLeafTiles - 1 ? kE : 0;
}

// It lies on the cloth like a line: what is sunk into something nobody would see, but for the order in which it is drawn. The cloth is lighter and darker beside it, as it goes
// around both edges there.
void add_leaf_top(Modeller& to, const CounterTile& tile) {
    constexpr double kRound = 0.55, kLevel = kHigh - 0.08;
    const double middle = middle_of(tile);
    const auto line = [&](double left, double right, const Paint& paint) {
        // On a tile with another one north of it, it begins on that.
        if (tile.ends & kS) add_band(to, left, right, {{-0.2, kLevel}, {kSize - 1.1, kLevel}, {kSize - 0.05, kHigh - 0.6}, {kSize + 0.2, kHigh - 2.3}}, paint);
        else add_band(to, left, right, {{0.5, kLevel}, {kSize, kLevel}}, paint);
    };
    line(middle - kHalf, middle + kHalf, dark());
    if (to.is_fine()) line(middle - kHalf - kRound, middle - kHalf, cloth(0.62)), line(middle + kHalf, middle + kHalf + kRound, cloth(1.12));
    // One in every tile, so that both are as far from the braid as from each other
    constexpr double kFromBraid = 2.1, kBraid = 2.1;
    add_hinge(to, middle, tile.ends & kS ? kSize - 1 - kBraid - kFromBraid : kBraid + kFromBraid);
}

void add_leaf_back(Modeller& to, const CounterTile& tile) {
    const double middle = middle_of(tile);
    add_band(to, middle + kHalf, middle - kHalf, {{0.5, kHigh - 0.08}, {-0.12, kHigh - 0.7}, {-0.12, kHigh - 2.2}, {0.35, 0}}, dark());
}

// The post is a board that goes over both rails.
void add_leaf_front(Modeller& to, const CounterTile& tile) {
    constexpr double kPost = 1.4, kUnderCloth = 1.4, kFoot = 11.9, kOut = 0.07;
    const double middle = middle_of(tile), post = tile.seam == kE ? middle - kHalf - kPost : middle + kHalf;
    Modeller front = to.upright({0, 0, kHigh});
    const auto board = [&](double left, double right, double foot, const Paint& paint) {
        front.surface(1, 1, paint, [&](double across, double below) { return Vector{left + (right - left) * across, kUnderCloth + (foot - kUnderCloth) * below, kOut}; });
    };
    board(post, post + kPost, kFoot - 0.2, wood(1));
    board(middle - kHalf, middle + kHalf, kFoot, dark());
}

}  // namespace beyond
