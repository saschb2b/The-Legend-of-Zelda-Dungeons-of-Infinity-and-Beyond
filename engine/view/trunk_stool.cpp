// The stool of the village that is a piece of a thick trunk: sawn off, put up, and its bark is still on. No trunk is round. This one has swellings all around, and between
// two of them a deep furrow goes down its bark. On its cut one sees the pale young wood below the bark, and inside of that the rings.

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/furniture.h"
#include "view/matter.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Skin = Modeller::Skin;
using Paint = Modeller::Paint;
using Box = PaintBox;

constexpr double kHigh = 8.3;  // as all stools (furniture_tables.cpp)
double line_of(double row) { return (row - 2.74 + kHigh * 0.559) / 0.829; }  // of a row of the drawing that lies on the cut

// The edge of the cut, as the hands of a clock go. Where `bark` is thin there is a furrow. Far away the places without `far` are left out.
struct Edge {
    double x, row, bark;
    bool far;
};
constexpr Edge kEdge[] = {
    {4.2, 1.5, 1, true}, {6.2, 1.3, 1, false}, {8, 1.5, 0.75, true}, {9.8, 1.2, 1, false}, {11.8, 1.5, 1, true}, {13.3, 2.3, 1.05, false}, {14, 3.8, 1.05, true},
    {13.8, 5.1, 0.8, false}, {13.2, 6, 0.3, true}, {13.6, 6.8, 0.8, false}, {14, 7.8, 1.05, true}, {13.6, 9.1, 1.05, false}, {12.2, 10.1, 1, true},
    {11.1, 10.2, 0.9, false}, {10.5, 9.9, 0.1, true}, {9.8, 10.3, 0.9, false}, {8, 10.5, 1.05, true}, {6.2, 10.2, 0.9, false}, {5.5, 9.9, 0.1, true},
    {4.9, 10.2, 0.9, false}, {3.8, 10.1, 1, true}, {2.4, 9, 1.05, false}, {1.9, 7.6, 1.05, true}, {2.4, 6.1, 0.8, false}, {2.9, 5.3, 0.2, true}, {2.4, 4.6, 0.8, false},
    {2, 3.6, 1.05, true}, {2.8, 2.3, 1.05, false}};

}  // namespace

void add_trunk_stool(Modeller& to, int seed) {
    const bool fine = to.is_fine();
    std::vector<Edge> edge;
    for (const Edge& one : kEdge) {
        if (fine || one.far) edge.push_back(one);
    }
    const size_t count = edge.size();
    const Dot heart{7.7 + 0.6 * chance(seed, 1, 481), line_of(5.6 + 0.4 * chance(seed, 2, 481))};
    const auto around = [&](size_t i) { return Dot{edge[i % count].x, line_of(edge[i % count].row)}; };
    // The way out of it there
    const auto outwards = [&](size_t i) {
        const Dot before = around(i + count - 1), after = around(i + 1);
        const double x = after.y - before.y, y = before.x - after.x, size = std::hypot(x, y);
        return Dot{x / size, y / size};
    };
    const auto is_furrow = [&](size_t i) { return edge[i % count].bark < 0.5; };

    // One line all around it, from the first place to the same one again
    using Line = std::vector<Skin>;
    const auto line = [&](auto&& place) {
        Line to_it;
        for (size_t i = 0; i <= count; i++) to_it.push_back(place(i % count));
        return to_it;
    };
    // On the cut, so far out of its heart, which is 0. Where it has cracked while it dried it is dark.
    const size_t crack = fine ? 7 : count;
    const auto on_cut = [&](double part, double light) {
        return line([&](size_t i) {
            constexpr double kRound = 5.6;  // The first years of a trunk are round, and only the last ones follow its swellings.
            const Dot at = around(i);
            const double x = at.x - heart.x, y = at.y - heart.y, far = part * (1 + (kRound / std::hypot(x, y) - 1) * (1 - part * part));
            const Vector from{heart.x + x * far, heart.y + y * far, kHigh - (i == crack && part > 0.3 ? 0.35 : 0)};
            return Skin{from, {0, 0, 1}, i == crack && part > 0.3 ? 0.35 * light : light, {from.x - heart.x, from.y - heart.y}};
        });
    };
    // On its bark at so high, and so much further out than at its upper edge
    double way_around = 0;
    std::vector<double> along(count + 1, 0);
    for (size_t i = 0; i <= count; i++) {
        along[i] = way_around;
        const Dot one = around(i), other = around(i + 1);
        way_around += std::hypot(other.x - one.x, other.y - one.y);
    }
    const auto fibres_at = [&](size_t i, double z) { return WoodPlace{z + 16 + 9 * chance(seed, 3, 481), along[i]}; };
    const auto on_bark = [&](double out, double z, double looks_up, double light) {
        const auto at = [&](size_t i) {
            const Dot from = around(i), way = outwards(i);
            const double thick = std::max(edge[i % count].bark, fine ? 0.0 : 0.4), far = thick * (1 + 0.12 * (chance(seed, static_cast<int>(i % count), 482) - 0.5)) + out;
            return Vector{from.x + way.x * far, from.y + way.y * far, z};
        };
        Line to_it;
        for (size_t i = 0; i <= count; i++) {
            const size_t here = i % count;
            const Vector side = at((here + 1) % count) - at((here + count - 1) % count);
            to_it.push_back({at(here), unit({side.y, -side.x, looks_up * length(side)}), light * (is_furrow(here) ? 0.45 : 1), fibres_at(i, z)});
        }
        return to_it;
    };

    const auto of = [&](Box::Colour colour, double light, Modeller::Fibres fibres, uint8_t flags = 0) {
        Paint paint = painted(colour, Matter::kWood, light, 1, flags);
        paint.fibres = fibres;
        paint.young = 2.2;
        return paint;
    };
    const Paint bark = of(Box::kDark, 1, Modeller::kBark, kGrownUp), young = of(Box::kPine, 0.95, Modeller::kCutEnd), old = of(Box::kHoney, 0.94, Modeller::kCutEnd);
    // Every line lies further out and further down than the one before it. From above the higher ones hide a part of the lower ones, so they come later.
    const auto skin = [&](const std::vector<Line>& lines, const Paint& paint) {
        for (size_t i = lines.size() - 1; i > 0; i--) to.row(lines[i], lines[i - 1], paint);
    };
    if (fine) skin({on_bark(0, 7.6, 0.6, 1), on_bark(0.1, 5.4, 0.1, 0.95), on_bark(0.04, 2.4, 0, 0.8), on_bark(0.16, 0, 0.1, 0.5)}, bark);
    else skin({on_bark(0, 7.4, 0.2, 1), on_bark(0, 0, 0, 0.6)}, bark);
    // The bark's upper edge lies on the cut, and its fibres still run down.
    Line brim = on_cut(1, 0.95);
    for (size_t i = 0; i <= count; i++) brim[i].wood = fibres_at(i, kHigh);
    skin({brim, on_bark(0, fine ? 7.6 : 7.4, 0.9, 0.95)}, bark);
    // Pale and dark rings by turns, each of many years, and the last of them is dark. The young wood around that is the palest.
    constexpr double kMiddle = 0.22, kYoung = 0.8;
    if (fine) skin({on_cut(kMiddle, 0.95), on_cut(0.41, 0.52), on_cut(0.59, 1), on_cut(0.68, 0.55), on_cut(kYoung, 0.42)}, old);
    else skin({on_cut(kMiddle, 0.95), on_cut(0.42, 0.5), on_cut(0.6, 1), on_cut(kYoung, 0.42)}, old);
    skin({on_cut(kYoung, 1), on_cut(1, 1)}, young);
    // Its middle, whose faces go from side to side
    const Line middle = on_cut(kMiddle, 0.95);
    for (size_t low = 0, high = count - 1; low + 1 < high; low++, high--) {
        if (low + 2 == high) to.face({middle[low], middle[low + 1], middle[high], middle[high]}, old);
        else to.face({middle[low], middle[low + 1], middle[high - 1], middle[high]}, old);
    }
}

}  // namespace beyond
