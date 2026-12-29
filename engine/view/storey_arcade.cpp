#include "view/storey_arcade.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <tuple>
#include <utility>
#include <vector>

#include "view/all_around.h"
#include "view/arcade_spots.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/corner_light.h"
#include "view/paint_box.h"
#include "view/storey_mason.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Knot = Modeller::Knot;

constexpr double kPi = 3.14159265358979;
constexpr StoreyMason::Dusk kDusk{0.0062, 0.002, 0.02};
constexpr int kBays = 7, kSignBay = 5;  // from corner to corner. The tower with the bell hides those in the middle from whoever comes in
// Over the crown of the wall below
constexpr double kSill = 2.4, kDeckLow = 25.4, kDeck = ArcadeGallery::kFloor, kKerb = 31.6, kRail = ArcadeGallery::kRail, kPipe = ArcadeGallery::kDuct, kRing = 90, kRoof = 98;
constexpr double kPost = 3.5, kPostOut = 4.2;  // half as wide as a post of steel, and how far it stands out
constexpr double kSignFoot = 54.5, kSignApart = 37;  // where the feet of the cucco run, and how far each of its pictures is from the next
constexpr double kLampBack = 4.5;  // so far from the edge of the gallery its lamps stand

// One tube, as one sees it from the front: to the right and up from between its feet
struct Tube {
    PaintBox::Colour colour;
    double thick;
    std::vector<Dot> line;
};

// The same cucco at three moments of a step
std::vector<Tube> cucco(int step) {
    constexpr PaintBox::Colour kBody = PaintBox::kNeonTeal, kRed = PaintBox::kNeonPink;
    const double up = step == 1 ? 1.6 : 0;
    std::vector<Tube> tubes{
        {kBody, 0.85, {{-14.2, 18.4}, {-9.4, 12.8}, {-3, 11.6}, {2.6, 13.6}, {5.4, 19.2}, {8.8, 22.0}, {12.2, 20.6}, {13.0, 17.4}, {11.2, 13.8}, {10.6, 8}, {6.2, 3.2}, {-1, 1.6}, {-8, 4.2}, {-12.8, 10.4}, {-14.2, 18.4}}},
        {kRed, 0.7, {{6.4, 22.4}, {5.8, 25.8}, {8.2, 24.2}, {9.4, 27.4}, {10.9, 24.4}, {13.2, 25.4}, {12.6, 22.4}}},
        {kRed, 0.65, {{13.6, 19.8}, {17.6, 18.0}, {13.8, 16.6}}},
        {kRed, 0.6, {{13.4, 15.4}, {14.4, 12.9}, {12.6, 12.6}}},
    };
    const std::vector<Dot> wings[] = {{{-6, 9.4}, {-0.4, 9.8}, {4.6, 7.6}, {0.6, 5.2}, {-4.6, 6.2}}, {{3.6, 8.4}, {-1.6, 13.6}, {-7.6, 21.0}, {-8.4, 14.6}, {-4.4, 7.4}}, {{-6.4, 7.6}, {-0.8, 9.2}, {4.4, 8.6}, {1.2, 5.4}, {-4.2, 4.8}}};
    const std::vector<Dot> front[] = {{{3.4, 2.0}, {8.2, -1.4}, {7.2, -6.4}, {11.2, -6.4}}, {{2.6, 1.6}, {3.8, -3.0}, {1.4, -8.0}, {5.4, -8.0}}, {{3.4, 2.0}, {8.8, 0.6}, {8.6, -4.0}, {12.0, -3.2}}};
    const std::vector<Dot> behind[] = {{{-2.0, 1.0}, {-6.4, -2.4}, {-11.4, -1.6}, {-13.4, -4.6}}, {{-1.6, 0.8}, {-3.2, -3.4}, {-7.4, -3.6}, {-7.0, -7.0}}, {{-2.0, 1.0}, {-4.4, -3.0}, {-8.0, -6.4}, {-4.4, -6.4}}};
    tubes.push_back({kBody, 0.7, wings[step]});
    tubes.push_back({kRed, 0.65, front[step]});
    tubes.push_back({kRed, 0.65, behind[step]});
    for (Tube& tube : tubes) {
        for (Dot& at : tube.line) at.y += up;
    }
    return tubes;
}

// From where to where the floor of the hall goes, to the east or to the south. The bays are counted from there, so for both eyes all of it is at the same places.
std::pair<double, double> floor_along(const Walls& walls, bool across) {
    const int count = across ? walls.width() : walls.height(), middle = (across ? walls.height() : walls.width()) / 2;
    const auto is_open = [&](int at) { return (across ? walls.kind(at, middle) : walls.kind(middle, at)) == Walls::kOpen; };
    int first = 0, last = count;
    while (first < last && !is_open(first)) first++;
    while (last > first && !is_open(last - 1)) last--;
    const double start = across ? walls.x() : walls.y();
    return {start + first * kTile, start + last * kTile};
}

class ArcadeWall : public StoreyMason {
public:
    ArcadeWall(const StoreySite& site, const Run& run, std::vector<Corner>& to) : StoreyMason(site, run, to, kDusk), around_(AllAround::is_on()), wide_(ArcadeGallery::wide(run, around_)) {
        std::tie(first_, last_) = floor_along(site.walls, run.is_across());
    }
    void wall() const;
    void steel() const;
    void gallery() const;
    void air() const;
    void add_lights(std::vector<Lamp>& to) const;

private:
    static Paint iron(PaintBox::Colour colour, double light) { return painted(colour, Matter::kIron, light, 1); }
    static Paint sheet(double light) { return painted(PaintBox::kPaleIron, Matter::kIron, light, 1); }
    double dice(int x, int y, int which) const { return chance(x + static_cast<int>(run_.side) * 977, y, which); }
    double post(int number) const { return first_ + (last_ - first_) * number / kBays; }  // 0 and the last are the corners of the floor
    double middle(int bay) const { return (post(bay) + post(bay + 1)) / 2; }
    // Every post, both ends and `pieces` between them
    std::vector<double> places(int pieces) const;
    bool has_sign() const { return is_north() && !run_.between; }
    void bricks(double low, double high, double out) const;
    void rivets(double x, double out, double low, double high, double apart) const;
    void bracket(double place, bool at_post) const;
    void rails() const;
    void tubes() const;
    void flood(int bay) const;
    void spots() const;
    void sign() const;
    void ladder(double place) const;
    void truss(double place) const;
    void pipe(const std::vector<Knot>& knots, const Vector& across, int sides, const Paint& paint) const;
    void strap(const Vector& at, const Vector& way, const Vector& across, double thick) const;
    std::vector<Knot> bent(const std::vector<Vector>& corners, double thick, double round, double apart) const;
    void outlet(double place, double out, double high) const;
    bool has_lamp(int bay) const { return !has_sign() || bay != kSignBay; }
    static bool is_pink(const Run& run, int bay) { return (bay % 2 == 0) == run.is_across(); }

    const bool around_;
    const double wide_;  // of the gallery
    double first_ = 0, last_ = 0;
};

std::vector<double> ArcadeWall::places(int pieces) const {
    std::vector<double> all{run_.from};
    for (int i = 0; i <= kBays * pieces; i++) {
        const double at = first_ + (last_ - first_) * i / (kBays * pieces);
        if (at > run_.from + 2 && at < run_.to - 2) all.push_back(at);
    }
    all.push_back(run_.to);
    return all;
}

// No two bricks are quite alike. In the lighter qualities one stands for four, and as plaster: their shader breaks stone like rock wherever a hall has a beat.
void ArcadeWall::bricks(double low, double high, double out) const {
    constexpr PaintBox::Colour kColours[] = {PaintBox::kSlateViolet, PaintBox::kSlateViolet, PaintBox::kIron, PaintBox::kMauve};
    const double tall = site_.fine ? 4.7 : 9.4, wide = site_.fine ? 10.3 : 20.6, joint = site_.fine ? 0.30 : 0;
    const int rows = std::max(static_cast<int>(std::lround((high - low) / tall)), 1);
    const double from = meets(run_.from, out), to = meets(run_.to, out), high_one = (high - low) / rows;
    const int whole = std::max(static_cast<int>(std::lround((to - from) / wide)), 1);
    if (joint > 0) flat(run_.from, run_.to, low, high, out - 0.45, painted(PaintBox::kDarkIron, Matter::kPlaster, 0.52, 1));
    Modeller model = at(0.9);
    for (int row = 0; row < rows; row++) {
        const bool moved = row % 2;
        const double foot = low + row * high_one + joint, top = foot + high_one - 2 * joint;
        for (int i = 0; i < whole + moved; i++) {
            const double begin = std::max(i - (moved ? 0.5 : 0.0), 0.0), end = std::min(i + (moved ? 0.5 : 1.0), static_cast<double>(whole));
            const double one = from + (to - from) * begin / whole + (begin > 0 ? joint : 0), other = from + (to - from) * end / whole - (end < whole ? joint : 0);
            const double left = std::min(right_of(one), right_of(other)), right = std::max(right_of(one), right_of(other));
            const Paint own = site_.fine ? painted(kColours[static_cast<int>(dice(i, row, 1) * 4)], Matter::kStone, 0.62 + 0.30 * dice(i, row, 2), 1) : painted(PaintBox::kSlateViolet, Matter::kPlaster, 0.66 + 0.16 * dice(i, row, 2), 1);
            model.surface(1, 1, own, [&](double across, double below) { return Vector{left + (right - left) * across, out, top + (foot - top) * below}; });
        }
    }
}

// The wall goes up into the dark, where one guesses a purlin or two.
void ArcadeWall::wall() const {
    bricks(kSill - 1, kRoof - 2, 0);
    finish();
    const std::vector<double> all = places(1);
    moulding({{0.05, UpperStorey::kBehind + 0.5}, {0.05, 3.4}, {kSill - 0.5, 3.4}, {kSill, 2.9}, {kSill, -1}}, all, iron(PaintBox::kIron, 0.62));
    const Paint dark = painted(PaintBox::kSlateViolet, Matter::kWood, 0.62, 1);
    moulding({{kRoof - 2, -0.3}, {kRoof + 26, -0.3}, {top(), -0.3}}, all, dark);
    if (!site_.fine) return;
    for (const double high : {kRoof + 15.0, kRoof + 33.0}) moulding({{high, 1}, {high, 4.6}, {high + 3.4, 5}, {high + 3.4, 1}}, all, iron(PaintBox::kIron, 0.55));
}

// Two rows of them, each a light dot with a dark one below it
void ArcadeWall::rivets(double x, double out, double low, double high, double apart) const {
    if (!site_.fine) return;
    Modeller model = at(1);
    for (double z = low; z < high; z += apart) {
        for (const int side : {-1, 1}) {
            const double middle = x + side * (kPost - 1.1);
            for (const bool lit : {false, true}) {
                const double half = lit ? 0.42 : 0.62, down = lit ? 0 : -0.28;
                model.surface(1, 1, iron(lit ? PaintBox::kPaleIron : PaintBox::kSoot, lit ? 1 : 0.4), [&](double across, double below) { return Vector{middle + (2 * across - 1) * half, out + (lit ? 0.12 : 0.06), z + down + (1 - 2 * below) * half}; });
            }
        }
    }
}

// What carries all of it: a post of two flanges and a web between every two bays, and a beam on them.
void ArcadeWall::steel() const {
    Modeller model = at(0.95);
    const Paint flange = iron(PaintBox::kIron, 0.86), web = iron(PaintBox::kDarkIron, 0.6);
    const std::vector<double> levels = site_.fine ? std::vector<double>{0, 26, 60, kRing} : std::vector<double>{0, 26, 44, 66, kRing};
    const auto stand = [&](double x) {
        for (size_t i = 0; i + 1 < levels.size(); i++) {
            const double low = levels[i], high = levels[i + 1];
            if (site_.fine) model.block({x - 0.7, 0, low}, {x + 0.7, kPostOut - 1, high}, 0.2, web);
            model.block({x - kPost, kPostOut - 1, low}, {x + kPost, kPostOut, high}, 0.2, flange);
        }
        rivets(x, kPostOut, kSill + 3, kDeckLow, 5.5);
        rivets(x, kPostOut, kRing - 16, kRing - 1, 5.5);
    };
    for (int i = 1; i < kBays; i++) {
        if (post(i) > run_.from + 8 && post(i) < run_.to - 8) stand(right_of(post(i)));
    }
    // In a corner stands a square one, half of it at each wall.
    for (const auto& [end, meets_there] : {std::pair{run_.from, run_.begins}, {run_.to, run_.ends}}) {
        if (meets_there == 0) continue;
        const double inner = end + (end == run_.from ? kPostOut + 0.6 : -kPostOut - 0.6), left = std::min(right_of(end), right_of(inner)), right = std::max(right_of(end), right_of(inner));
        for (size_t i = 0; i + 1 < levels.size(); i++) model.block({left, -0.5, levels[i]}, {right, kPostOut + 0.6, levels[i + 1]}, 0.3, flange);
    }
    const std::vector<double> all = places(site_.fine ? 1 : 3);
    moulding({{kRing, -0.5}, {kRing, 5.4}, {kRing + 1.3, 5.4}, {kRing + 1.3, 1.6}, {kRoof - 1.3, 1.6}, {kRoof - 1.3, 5.4}, {kRoof, 5.4}, {kRoof, -0.5}}, all, flange);
    for (int i = 1; i < kBays; i++) truss(post(i));
}

// The beginning of a truss, that goes over to the other side. One sees no more of it than its first field. From above there is only its foot, for nothing may hang over the floor there.
void ArcadeWall::truss(double place) const {
    if (place < run_.from + 8 || place > run_.to - 8) return;
    const double long_way = around_ ? 64 : 9, x = right_of(place);
    const size_t first = to_.size();
    Modeller model = at(0.9);
    const Paint paint = iron(PaintBox::kIron, 0.8);
    model.block({x - 1.7, 1, kRoof - 0.2}, {x + 1.7, long_way, kRoof + 2.2}, 0.3, paint);
    if (around_) {
        model.rod({{{x, 4, kRing - 17}, 1.2}, {{x, 24, kRoof + 0.5}, 1.2}}, paint);
        model.rod({{{x, 24, kRoof + 1}, 1.0}, {{x, 43, kRoof + 17}, 1.0}}, paint);
        model.rod({{{x, 43, kRoof + 17}, 1.0}, {{x, 62, kRoof + 1}, 1.0}}, paint);
        model.rod({{{x, 2, kRoof + 10}, 1.4}, {{x, 64, kRoof + 22}, 1.4}}, paint);
    }
    darken(to_, first, [&](const Corner& corner) {
        const double out = run_.out() * ((run_.is_across() ? static_cast<double>(corner.y) : static_cast<double>(corner.x)) - run_.at);
        return 1 - 0.92 * eased((out - 6) / 56);
    });
}

// An arm below the floor of the gallery, and a strut from its end down to the wall
void ArcadeWall::bracket(double place, bool at_post) const {
    const double x = right_of(place), back = at_post ? kPostOut : 0;
    Modeller model = at(0.92);
    const Paint paint = iron(PaintBox::kIron, 0.8);
    model.block({x - 2.4, back - 0.3, 5}, {x + 2.4, back + 0.9, 13}, 0.3, paint);
    model.rod({{{x, back + 0.8, 9}, 1.15}, {{x, wide_ - 2, kDeckLow + 0.4}, 1.15}}, paint);
    model.block({x - 1.2, back - 0.5, kDeckLow - 1.2}, {x + 1.2, wide_ - 0.8, kDeckLow + 1.6}, 0.3, paint);
}

// A floor of grating between two beams. One looks through it into the dark, and what is below it has stripes of light.
void ArcadeWall::gallery() const {
    Modeller model = at(0.95);
    for (int i = 0; i <= 2 * kBays; i++) {
        const double place = first_ + (last_ - first_) * i / (2 * kBays);
        if (place > run_.from + 8 && place < run_.to - 8) bracket(place, i % 2 == 0);
    }
    const std::vector<double> all = places(site_.fine ? 1 : 3);
    const Paint frame = iron(PaintBox::kIron, 0.92), below = iron(PaintBox::kSoot, 0.34), bars = iron(PaintBox::kPaleIron, 0.66);
    moulding({{kDeckLow + 1.7, -0.5}, {kDeckLow + 1.7, wide_ - 1.6}}, all, site_.fine ? below : iron(PaintBox::kDarkIron, 0.42));
    const double from = std::min(right_of(run_.from), right_of(run_.to)), to = std::max(right_of(run_.from), right_of(run_.to));
    const auto grate = [&](double z, double light, bool faces_up) {
        constexpr double kApart = 4.12, kHalf = 0.55;
        Paint paint = bars;
        paint.light *= light;
        const int count = static_cast<int>((to - from) / kApart);
        for (int i = 1; i < count; i++) {
            const double x = from + (to - from) * i / count;
            model.surface(1, 1, paint, [&](double across, double under) { return Vector{x + (2 * across - 1) * kHalf, faces_up ? 0.3 + (wide_ - 1.2) * under : wide_ - 0.9 - (wide_ - 1.2) * under, z}; });
        }
    };
    if (site_.fine && around_) grate(kDeckLow + 1.55, 0.8, false);
    moulding({{kDeckLow, wide_ - 1.6}, {kDeckLow, wide_}, {kKerb, wide_}, {kKerb, wide_ - 0.7}, {kDeck, wide_ - 0.7}, {kDeck, -0.5}}, all, frame);
    if (site_.fine) {
        moulding({{kDeck + 0.05, wide_ - 0.8}, {kDeck + 0.05, -0.3}}, all, below);
        grate(kDeck + 0.12, 1, true);
    }
    if (has_sign()) ladder(first_ + (last_ - first_) * 0.683);
    for (int i = 0; i < kBays; i++) flood(i);
    tubes();
    rails();
    spots();
}

// Round bars, and a rail over them that hands have polished
void ArcadeWall::rails() const {
    constexpr int kEach = 3;  // posts in a bay
    const double out = wide_ - 1.3;
    const Paint iron_paint = iron(PaintBox::kPaleIron, 0.72), polished = painted(PaintBox::kPaleSteel, Matter::kSteel, 0.86, 1);
    Modeller model = at(1);
    const std::vector<double> all = places(site_.fine ? 1 : 3);
    const auto rail = [&](double high, double thick, const Paint& paint) {
        std::vector<Knot> knots;
        for (const double place : all) knots.push_back({{right_of(meets(place, out)), out, high}, thick});
        if (is_turned()) std::reverse(knots.begin(), knots.end());
        if (site_.fine) return model.rod(knots, paint);
        for (size_t i = 0; i + 1 < knots.size(); i++) {
            const double left = knots[i].at.x, right = knots[i + 1].at.x;
            model.surface(1, 1, paint, [&](double across, double below) { return Vector{left + (right - left) * across, out, high + thick * (1 - 2 * below)}; });
        }
    };
    if (site_.fine) rail(kDeck + 5.2, 0.42, iron_paint);
    rail(kDeck + 10.2, site_.fine ? 0.42 : 0.6, iron_paint);
    for (int i = 0; i <= kBays * kEach; i++) {
        const double place = first_ + (last_ - first_) * i / (kBays * kEach);
        if (place < run_.from + wide_ || place > run_.to - wide_) continue;
        const double x = right_of(place);
        if (site_.fine) model.rod({{{x, out, kDeck}, 0.62}, {{x, out, kRail}, 0.62}}, iron_paint);
        else model.surface(1, 1, iron_paint, [&](double across, double below) { return Vector{x + 1.3 * (across - 0.5), out, kRail + (kDeck - kRail) * below}; });
    }
    rail(kRail, site_.fine ? 0.95 : 0.9, polished);
}

// Along the edge of the gallery, one in each bay. Their ends are painted black and go into the beam.
void ArcadeWall::tubes() const {
    constexpr double kGap = 2.6, kHigh = 27.6, kThick = 0.85, kBefore = 1.5;
    const PaintBox::Colour colour = run_.is_across() ? PaintBox::kNeonPink : PaintBox::kNeonTeal;
    const Paint light = steady_glow(colour, 0.62), cap = iron(PaintBox::kSoot, 0.6);
    Paint soft = painted(colour, Matter::kShade, 0.30, 1);
    Modeller model = at(1), glows = at(1.17);
    for (int i = 0; i < kBays; i++) {
        double from = post(i) + kGap / 2, to = post(i + 1) - kGap / 2;
        if (i == 0) from = std::max(from, meets(run_.from, wide_) + kGap);
        if (i == kBays - 1) to = std::min(to, meets(run_.to, wide_) - kGap);
        const double left = std::min(right_of(from), right_of(to)), right = std::max(right_of(from), right_of(to)), middle_x = (left + right) / 2, out = wide_ + kBefore;
        model.gleam({middle_x, wide_ + 0.06, kHigh + 0.6}, {(right - left) / 2 + 3, 0, 0}, {0, 0, -4.4}, soft, 0.9);
        for (const double end : {left, right}) model.block({end - 0.9, wide_ - 0.3, kHigh - 1.1}, {end + 0.9, out + 0.5, kHigh + 1.1}, 0.4, cap);
        if (!site_.fine) {
            for (int piece = 0; piece < 3; piece++) {
                const double one = left + (right - left) * piece / 3, other = left + (right - left) * (piece + 1) / 3;
                glows.surface(1, 1, light, [&](double across, double below) { return Vector{one + (other - one) * across, out, kHigh + 1.1 * (1 - 2 * below)}; });
            }
            continue;
        }
        glows.rod({{{left + 0.8, out, kHigh}, kThick}, {{middle_x, out, kHigh}, kThick}, {{right - 0.8, out, kHigh}, kThick}}, light);
    }
}

// The boxes on the rail whose light turns (arcade_spots.h). Each is held by a clamp, and before its glass stands a small mirror on an arm.
void ArcadeWall::spots() const {
    if (run_.between) return;
    const double corner = first_ - ArcadeGallery::kEdge;
    for (const ArcadeSpots::Box& box : ArcadeSpots::boxes()) {
        if (box.side != run_.side) continue;
        const double x = right_of(corner + box.along), front = wide_ + 1.6, mirror = wide_ + ArcadeGallery::kMirror, high = ArcadeGallery::kBox;
        const PaintBox::Colour colour = box.colour.red > box.colour.blue ? PaintBox::kNeonPink : PaintBox::kNeonTeal;
        const Paint black = iron(PaintBox::kSoot, 0.9);
        Modeller model = at(1), glows = at(1.4);
        model.block({x - 4.4, front - 9, kRail + 1.2}, {x + 4.4, front, kRail + 7.6}, 0.6, black);
        glows.surface(1, 1, steady_glow(colour, 0.95), [&](double across, double below) { return Vector{x + 3.4 * (across - 0.5), mirror - 0.5 + 1.6 * below, high + 1.5 - 3 * below}; });
        if (!site_.fine) continue;
        model.block({x - 1.4, front - 6.4, kRail - 2.6}, {x + 1.4, front - 2.6, kRail + 1.4}, 0.3, black);
        glows.surface(1, 1, steady_glow(colour, 0.9), [&](double across, double below) { return Vector{x + 4.4 * (across - 0.5), front + 0.08, high + 2.2 - 4.4 * below}; });
        for (const double side : {-1.0, 1.0}) model.rod({{{x + side * 2.6, front - 0.4, high - 2.4}, 0.35}, {{x + side * 2.2, mirror + 0.3, high - 0.4}, 0.35}}, black);
    }
}

// A lamp on the floor of the gallery that looks up the wall, up to where the hall gets lost in the dark
void ArcadeWall::flood(int bay) const {
    if (!has_lamp(bay)) return;
    const double x = right_of(middle(bay)), out = wide_ - kLampBack;
    const PaintBox::Colour colour = is_pink(run_, bay) ? PaintBox::kNeonPink : PaintBox::kNeonTeal;
    Modeller model = at(1);
    model.block({x - 3.4, out - 2, kDeck + 0.2}, {x + 3.4, out + 2, kDeck + 3}, 0.5, iron(PaintBox::kSoot, 0.8));
    model.surface(1, 1, steady_glow(colour, 0.8), [&](double across, double below) { return Vector{x + 5.6 * (across - 0.5), out - 1.5 + 3 * below, kDeck + 3.1}; });
    // Its light gets wider and weaker on the way up. The brick right behind it has most of that.
    for (const auto& [up, half_wide, half_high, light] : {std::array{31.0, 29.0, 33.0, 0.30}, {9.0, 19.0, 12.0, 0.30}}) model.gleam({x, 0.2, kDeck + up}, {half_wide, 0, 0}, {0, 0, -half_high}, painted(colour, Matter::kShade, light, 1), 1);
}

void ArcadeWall::add_lights(std::vector<Lamp>& to) const {
    const ModelSpace& space = at(1).space();
    const auto add = [&](double place, double out, double high, const Colour& colour, double reach) {
        const Vector there = space.place({right_of(place), out, high});
        Lamp lamp;
        lamp.x = static_cast<float>(there.x), lamp.y = static_cast<float>(there.y), lamp.z = static_cast<float>(there.z);
        lamp.reach = static_cast<float>(reach);
        lamp.colour = colour;
        lamp.fixed = true;
        to.push_back(lamp);
    };
    constexpr Colour kPink{1.75f, 0.27f, 1.24f}, kTeal{0.16f, 1.24f, 1.38f};
    for (int bay = 0; bay < kBays; bay++) {
        if (has_lamp(bay)) add(middle(bay), wide_ - kLampBack, kDeck + 5, is_pink(run_, bay) ? kPink : kTeal, 104);
        else add(middle(bay), 16, kSignFoot + 10, kTeal * 0.5f, 74);
    }
}

// The cucco of the hall runs along the wall in three pictures, and the light goes with it (runs_along). Two bars hold it, before two of the posts.
void ArcadeWall::sign() const {
    const double x = right_of(middle(kSignBay)), out = 8.5;
    Modeller model = at(1), glows = at(1.4);
    const Paint bar = iron(PaintBox::kDarkIron, 0.62);
    for (const double high : {kSignFoot - 3.0, kSignFoot + 14.0}) {
        model.block({x - 63, 6.0, high - 0.8}, {x + 63, 7.0, high + 0.8}, 0.3, bar);
        for (const int number : {kSignBay, kSignBay + 1}) model.block({right_of(post(number)) - 2, kPostOut - 0.3, high - 1.6}, {right_of(post(number)) + 2, 6.6, high + 1.6}, 0.3, bar);
    }
    Paint soft = painted(PaintBox::kNeonTeal, Matter::kShade, 0.20, 1);
    model.gleam({x, 0.25, kSignFoot + 9}, {72, 0, 0}, {0, 0, -30}, soft, 1);
    for (int step = 0; step < 3; step++) {
        const double middle_x = x + (step - 1) * kSignApart;
        for (const Tube& tube : cucco(step)) {
            const Paint light = glow(tube.colour, 0.80);
            std::vector<Knot> knots;
            for (const Dot& at : tube.line) knots.push_back({{middle_x + at.x, out, kSignFoot + at.y}, tube.thick});
            if (site_.fine) {
                glows.rod(knots, light);
                continue;
            }
            for (size_t i = 0; i + 1 < knots.size(); i++) glows.rod({{knots[i].at, 0.85}, {knots[i + 1].at, 0.85}}, light);
        }
        glows.ball({middle_x + 9.8, out, kSignFoot + 19 + (step == 1 ? 1.6 : 0)}, {0.8, 0.6, 0.8}, glow(PaintBox::kNeonPink, 0.8));
    }
}

// Behind the machines, where nobody can get, and like that of a fire stair it ends over the heads: whoever changes the lamps up there lets it down.
void ArcadeWall::ladder(double place) const {
    constexpr double kEnds = 15, kOut = 8;  // so high over the floor of the hall, and so far before the wall
    const double x = right_of(place), foot = floor() + kEnds;
    const Paint paint = iron(PaintBox::kPaleIron, 0.6);
    Modeller model = at(1);
    for (double z = foot + 2; z < kDeckLow; z += 4.6) model.rod({{{x - 4, kOut, z}, 0.5}, {{x + 4, kOut, z}, 0.5}}, paint);
    for (const double side : {-4.0, 4.0}) model.rod({{{x + side, kOut, foot}, 0.75}, {{x + side, kOut, kDeckLow + 1}, 0.75}}, paint);
}

// `across` stands upright on the plane in which it bends.
void ArcadeWall::pipe(const std::vector<Knot>& knots, const Vector& across, int sides, const Paint& paint) const {
    const int last = static_cast<int>(knots.size()) - 1;
    if (last < 1) return;
    at(1).shell(last, sides, paint, [&](double along, double below) {
        const size_t i = static_cast<size_t>(std::lround(along * last)), end = static_cast<size_t>(last);
        size_t before = i ? i - 1 : 0, after = std::min(i + 1, end);
        // Where a seam begins two of them are at one place.
        while (before > 0 && length(knots[before].at - knots[i].at) < 0.01) before--;
        while (after < end && length(knots[after].at - knots[i].at) < 0.01) after++;
        const Vector way = unit(knots[after].at - knots[before].at), up = cross(way, across);
        const double turn = 2 * kPi * below - kPi / 2;  // Its joint lies at the wall.
        return knots[i].at + (up * std::cos(turn) + across * std::sin(turn)) * knots[i].thick;
    });
}

// A band of iron around it
void ArcadeWall::strap(const Vector& at, const Vector& way, const Vector& across, double thick) const {
    pipe({{at - way * 1.4, thick}, {at - way * 1.39, thick + 0.9}, {at + way * 1.39, thick + 0.9}, {at + way * 1.4, thick}}, across, site_.fine ? 12 : 6, iron(PaintBox::kDarkIron, 0.7));
}

// From each of these places to the next one, round in every corner, with a seam at both ends of a bend and every so often
std::vector<Knot> ArcadeWall::bent(const std::vector<Vector>& corners, double thick, double round, double apart) const {
    std::vector<Knot> knots;
    const auto seam = [&](const Vector& at, const Vector& way) {
        if (!site_.fine || apart <= 0) return knots.push_back({at, thick});
        for (const Dot& one : {Dot{-1.1, 0}, {-0.8, 0.6}, {0.8, 0.6}, {1.1, 0}}) knots.push_back({at + way * one.x, thick + one.y});
    };
    for (size_t i = 0; i + 1 < corners.size(); i++) {
        const Vector way = unit(corners[i + 1] - corners[i]);
        const double from = i ? round : 0, to = length(corners[i + 1] - corners[i]) - (i + 2 < corners.size() ? round : 0);
        if (i == 0) knots.push_back({corners[0], thick});
        const int count = std::max(static_cast<int>(std::lround((to - from) / (apart > 0 ? apart : site_.fine ? 60 : 24))), 1);
        for (int k = i ? 0 : 1; k <= count; k++) {
            if (k == count && i + 2 == corners.size()) knots.push_back({corners[i + 1], thick});
            else seam(corners[i] + way * (from + (to - from) * k / count), way);
        }
        if (i + 2 >= corners.size()) break;
        const Vector next = unit(corners[i + 2] - corners[i + 1]), begins = corners[i + 1] - way * round;
        const int pieces = site_.fine ? 6 : 2;
        for (int k = 1; k < pieces; k++) {
            const double turn = kPi / 2 * k / pieces;
            knots.push_back({begins + way * (round * std::sin(turn)) + next * (round * (1 - std::cos(turn))), thick});
        }
    }
    return knots;
}

// A mouth in the side of the duct, with a grille, that blows down into the hall
void ArcadeWall::outlet(double place, double out, double high) const {
    const double x = right_of(place);
    const Vector way = ArcadeGallery::kBlows, from{x, out, high}, mouth = from + way * ArcadeGallery::kMouth, up = cross(way, {1, 0, 0});
    pipe({{from + way * 3, 4.4}, {from + way * 9, 4.4}, {from + way * 12.6, 6.2}, {mouth, 6.2}, {mouth + way * 0.01, 5.2}}, {1, 0, 0}, site_.fine ? 12 : 6, sheet(0.8));
    Modeller model = at(1);
    const Vector right{1, 0, 0};
    const auto lay = [&](double half_wide, double half_high, double middle_up, double before, const Paint& paint) {
        model.surface(1, 1, paint, [&](double across, double below) { return mouth + right * ((2 * across - 1) * half_wide) - up * (middle_up + (1 - 2 * below) * half_high) + way * before; });
    };
    lay(4.4, 4.4, 0, -0.5, painted(PaintBox::kBlack, Matter::kPlaster, 0.3, 1));
    if (!site_.fine) return;
    for (int i = -2; i <= 2; i++) lay(5.3 * std::sqrt(1 - i * i / 9.0), 0.45, i * 1.9, 0.1, sheet(0.7));
    if (around_) return;
    // Ribbons that somebody has tied to the grille. The air that comes out carries them, and further away they hang down. Those that an eye in the hall sees flutter (ArcadeSpots::draw_ribbons).
    constexpr PaintBox::Colour kRibbons[] = {PaintBox::kNeonPink, PaintBox::kPaleSteel, PaintBox::kNeonTeal};
    for (int i = 0; i < 3; i++) {
        const double aside = (i - 1) * 3.2, long_way = 11 + 4 * dice(static_cast<int>(place), i, 5), turns = 2 * kPi * dice(static_cast<int>(place), i, 6);
        const Vector tied = mouth + right * aside - up * 3.4 + way * 0.4;
        model.surface(6, 1, painted(kRibbons[i], Matter::kCloth, 0.62, 1), [&](double along, double below) {
            const double far = along * long_way, wave = std::sin(turns + 5 * along) * 1.3 * along;
            return tied + way * (far * (1 - 0.35 * along)) + right * (wave + 1.5 * (below - 0.5)) + Vector{0, 0, -0.42 * far * along};
        });
    }
}

// A duct brings the air: out of the wall in the south, along the west and around the corner into the north, and beside the sign up through the roof. Another one comes down in the east and goes on
// along that wall. Pipes for water and wires go beside them.
void ArcadeWall::air() const {
    const double thick = around_ ? 7 : 5.4, out = around_ ? ArcadeGallery::kDuctOut : 9.2, round = thick * 1.9, above_beam = kRing + 0.5;
    const int sides = site_.fine ? 14 : 6;
    const Paint metal = sheet(0.9), wires = iron(PaintBox::kDarkIron, 0.8);
    const Vector to_room{0, 1, 0};
    Modeller model = at(0.95);
    const auto hang = [&](double from, double to) {
        for (int i = 1; i < kBays; i++) {
            if (post(i) < from || post(i) > to) continue;
            const Vector at{right_of(post(i)), out, kPipe};
            strap(at, {1, 0, 0}, to_room, thick);
            model.block({at.x - 0.8, 0, kPipe - 0.8}, {at.x + 0.8, out - thick, kPipe + 0.8}, 0.2, wires);
            model.rod({{{at.x, out, kPipe + thick}, 0.45}, {{at.x, out, above_beam}, 0.45}}, wires);
            model.block({at.x - 1, 0, kRing}, {at.x + 1, out + 1, kRing + 1.2}, 0.2, wires);
        }
    };
    // Along the wall and then up through the roof
    const auto rise = [&](double from, double up) { pipe(bent({{from, out, kPipe}, {up, out, kPipe}, {up, out, top()}}, thick, round, 21), {0, from < up ? 1.0 : -1.0, 0}, sides, metal); };
    const double turn = round + 1;  // The bend in the corner belongs to the wall in the north. From there on both walls have their own.
    if (is_north()) {
        const double corner = run_.from + out, begins = corner + turn + 1, up = post(3) + 13;
        pipe(bent({{corner, out + turn, kPipe}, {corner, out, kPipe}, {begins, out, kPipe}}, thick, round, 0), {0, 0, -1}, sides, metal);
        rise(begins, up);
        hang(begins, up - round);
        return sign();
    }
    if (run_.side == WallFrame::kSouth) {
        // Wires in pipes, from one side to the other
        for (const double high : {kPipe - 13, kPipe - 9}) pipe({{{right_of(run_.to), 3, high}, 1.5}, {{right_of(run_.from), 3, high}, 1.5}}, {0, 1, 0}, site_.fine ? 8 : 4, wires);
        return;
    }
    const bool west = run_.side == WallFrame::kWest;
    const double begins = west ? run_.from + out + turn : post(0) + 24, ends = west ? run_.to : middle(4);
    if (west) {
        std::vector<Vector> line{{right_of(begins), out, kPipe}, {right_of(ends), out, kPipe}};
        if (is_turned()) std::reverse(line.begin(), line.end());
        pipe(bent(line, thick, round, 21), to_room, sides, metal);
    } else {  // Its end is closed.
        rise(right_of(ends), right_of(begins));
        const Vector at{right_of(ends), out, kPipe}, way{is_turned() ? -1.0 : 1.0, 0, 0};
        pipe({{at - way * 0.6, thick}, {at - way * 0.59, thick + 0.8}, {at + way * 0.6, thick + 0.8}, {at + way * 0.8, thick * 0.5}, {at + way * 0.81, 0.05}}, {0, is_turned() ? -1.0 : 1.0, 0}, sides, metal);
    }
    hang(begins + (west ? 0 : round), ends);
    for (const double along : ArcadeGallery::kMouths) outlet(first_ - ArcadeGallery::kEdge + along, out, kPipe);
    // Thin ones below it, and one that goes down at a post
    const double low = kPipe - thick - 5, down = west ? post(5) - 6 : post(2) + 6;
    const auto thin = [&](std::vector<Vector> corners, double wide_one) {
        if (corners.front().x > corners.back().x + 0.01) std::reverse(corners.begin(), corners.end());
        pipe(bent(corners, wide_one, 5, 0), to_room, site_.fine ? 8 : 4, wires);
    };
    thin({{right_of(run_.from), 3.2, low}, {right_of(run_.to), 3.2, low}}, 1.6);
    thin({{right_of(west ? run_.to : run_.from), 3.4, low - 5}, {right_of(down), 3.4, low - 5}}, 1.9);
}

// Whoever stands there has walls on all four sides. From above one looks into it over that in the south. What hangs over the heads has runs of its own then: an eye with its back to
// a wall climbs into that, and so it goes out there (UpperStorey::Eye::among).
std::vector<Run> runs_of(const StoreySite& site) {
    if (!site.walls.is_around()) return site.runs;
    std::vector<Run> runs = find_runs_around(site.walls);
    for (size_t i = 0, count = runs.size(); i < count; i++) {
        Run hangs = runs[i];
        hangs.hangs_out = ArcadeGallery::wide(hangs, true) + ArcadeGallery::kMirror + 1, hangs.hangs_from = site.walls.high() + 14;
        runs.push_back(hangs);
    }
    return runs;
}

// What is built, one after the other, and on which of these runs
struct Piece {
    size_t run;
    void (ArcadeWall::*build)() const;
};
std::vector<Piece> pieces_of(const std::vector<Run>& runs) {
    std::vector<Piece> pieces;
    const bool hangs_apart = std::any_of(runs.begin(), runs.end(), [](const Run& run) { return run.hangs_out > 0; });
    for (size_t i = 0; i < runs.size(); i++) {
        if (runs[i].hangs_out <= 0) pieces.push_back({i, &ArcadeWall::wall});
        if (runs[i].hangs_out <= 0 && hangs_apart) continue;
        for (const auto build : {&ArcadeWall::steel, &ArcadeWall::gallery, &ArcadeWall::air}) pieces.push_back({i, build});
    }
    return pieces;
}

UpperStorey::Stand stands(const StoreySite& site) {
    UpperStorey::Stand stand{runs_of(site), {}, {}};
    for (const Piece& piece : pieces_of(stand.runs)) stand.of_part.push_back(piece.run);
    return stand;
}

bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const std::vector<Run> runs = runs_of(site);
    const std::vector<Piece> pieces = pieces_of(runs);
    const size_t at = static_cast<size_t>(part);
    if (at < pieces.size()) (ArcadeWall(site, runs[pieces[at].run], to).*pieces[at].build)();
    return at + 1 < pieces.size();
}

std::vector<Lamp> lights(const StoreySite& site) {
    std::vector<Lamp> all;
    std::vector<Corner> none;
    for (const Run& run : runs_of(site)) {
        if (run.hangs_out <= 0) ArcadeWall(site, run, none).add_lights(all);
    }
    return all;
}

// The light runs along with the cucco: it takes a third of its time from one picture to the next, and what has just been lit goes out slowly.
StoreyGlow::Beat runs_along(const StoreyGlow::Clock& clock) {
    constexpr int kPeriod = 190;
    StoreyGlow::Beat beat;
    beat.rest = 0.8f;
    if (clock.is_still) return beat;
    beat.part = static_cast<float>(clock.steps % kPeriod) / static_cast<float>(kPeriod);
    beat.per_row = static_cast<float>(1 / (3 * kSignApart)) / StoreyGlow::Beat::kAcross;
    beat.rest = 0.38f, beat.swell = 0.62f;
    return beat;
}

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_slabs;
    hall.closes = true;
    hall.stands = stands;
    hall.raise = raise;
    hall.stands_free = true;
    hall.keeps_air = true;
    hall.lights = lights;
    hall.lights_each = true;
    hall.glow.beats = runs_along;
    hall.back = {0.010f, 0.006f, 0.020f};
    return hall;
}

}  // namespace

const Hall& hall_of_the_arcade() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

}  // namespace beyond
