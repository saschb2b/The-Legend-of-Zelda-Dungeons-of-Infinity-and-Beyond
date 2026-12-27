// Wood in one colour says where on its piece every corner is (view/wood_grain.h). Its lines have to run along each piece, as long as they are in the
// room and drawn out over nothing, and a cut end has rings. What it says must not change its colour, and a body that is turned around keeps it.
//
//   test_view_wood_grain
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "view/atlas.h"
#include "view/camera.h"
#include "view/furniture.h"
#include "view/planed_wood.h"
#include "view/props.h"
#include "view/village_models.h"
#include "view/wood_grain.h"
#include "view_bodies.h"

using namespace beyond;

namespace {

constexpr double kColumn = 500, kRow = 700;

Modeller::Paint wood_of(int flags = 0, Modeller::Fibres fibres = Modeller::kByItself) {
    Modeller::Paint paint;
    paint.column = kColumn, paint.row = kRow, paint.matter = Matter::kWood, paint.flags = static_cast<uint8_t>(flags), paint.fibres = fibres;
    return paint;
}

Vector place_of(const Corner& corner) { return {static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)}; }

struct Told {
    size_t faces = 0, told = 0, cut = 0;
    double worst = 1, along[3] = {};  // how much is drawn out, and how far the fibres run in the ways of the room
    bool level = true;                // nothing but its colour is lost
};

// Whether lengths on the wood are those in the room. A round face is a little shorter than the way around it.
Told read(const Corners& corners) {
    // So much is lost at most, because a corner tells it in quarters and eighths of a pixel, and on the outside of a bend a line is a little longer.
    constexpr double kStep = 0.7;
    Told all;
    for (size_t first = 0; first + 4 <= corners.size(); first += 4) {
        all.faces++;
        if (!WoodGrain::is_told(corners[first])) continue;
        all.told++;
        WoodPlace places[4];
        bool cut = false;
        for (size_t i = 0; i < 4; i++) {
            places[i] = WoodGrain::place_of(corners[first + i], cut);
            const Corner plain = WoodGrain::without(corners[first + i]);
            all.level = all.level && !WoodGrain::is_told(plain) && plain.u - std::floor(plain.u) == 0.5f && plain.v - std::floor(plain.v) == 0.5f;
        }
        all.cut += cut;
        constexpr int kSides[][2] = {{0, 1}, {2, 3}, {0, 2}, {1, 3}};
        for (const auto& [a, b] : kSides) {
            const Vector way = place_of(corners[first + static_cast<size_t>(b)]) - place_of(corners[first + static_cast<size_t>(a)]);
            const double along = places[b].along - places[a].along, across = places[b].across - places[a].across, far = length(way), said = std::hypot(along, across);
            if (far - said > kStep) all.worst = std::max(all.worst, far / std::max(said, 0.1));
            if (cut || std::fabs(along) < 0.9 * said) continue;
            all.along[0] += std::fabs(way.x), all.along[1] += std::fabs(way.y), all.along[2] += std::fabs(way.z);
        }
    }
    return all;
}

int way_of(const Told& told) { return static_cast<int>(std::max_element(told.along, told.along + 3) - told.along); }

void test_numbers() {
    bool same = true, moved = true, kept = true;
    for (const double more : {0.0, static_cast<double>(Props::kOverhead), static_cast<double>(Props::kOnCanvas), static_cast<double>(Props::kOnCanvas) + static_cast<double>(Props::kOverhead)}) {
        for (int test = 0; test < 6; test++) {
            const bool is_cut = test % 2 == 1;
            const int part = test / 2 * 2;  // of something that moves (Modeller::moving). Its numbers are larger, and have fewer digits left.
            Corner corners[4] = {};
            const WoodPlace places[4] = {{is_cut ? -6.5 : 3.25, is_cut ? 7.875 : 111.875}, {is_cut ? 6.5 : 320, is_cut ? 7.875 : 111.875}, {is_cut ? -6.5 : 3.25, is_cut ? -7.0 : 127.0}, {is_cut ? 6.5 : 320, is_cut ? -7.0 : 127.0}};
            const double row = more < static_cast<double>(Props::kOnCanvas) ? kRow : Atlas::kPaints + 2;
            for (Corner& corner : corners) corner.u = static_cast<float>(more + kColumn + 0.5), corner.v = static_cast<float>(Modeller::kPlain * (1 + part) + row + 0.5);
            const Corner before = corners[0];
            WoodGrain::tell(corners, places, is_cut);
            for (int i = 0; i < 4; i++) {
                bool cut = false;
                const WoodPlace got = WoodGrain::place_of(corners[i], cut), first = WoodGrain::place_of(corners[0], cut);
                const double along = got.along - first.along - (places[i].along - places[0].along), across = got.across - first.across - (places[i].across - places[0].across);
                (part ? moved : same) = (part ? moved : same) && cut == is_cut && std::fabs(along) < 0.01 && std::fabs(across) < (part ? 0.51 : 0.01);
                const Corner plain = WoodGrain::without(corners[i]);
                kept = kept && WoodGrain::is_told(corners[i]) && plain.u == before.u && plain.v == before.v;
            }
        }
    }
    check(same, "a corner says where on its wood it is");
    check(moved, "one of something that moves does so in halves of a pixel");
    check(kept, "and the pixel of its colour is still in there, on the canvas of the game and on that of the view");
}

// A room may lie anywhere on its floor, and a body is built once and then put into all of them.
void test_places() {
    bool same = true, kept = true;
    for (const double canvas : {0.0, static_cast<double>(Props::kOverhead)}) {
        for (const Vector& to : {Vector{0, 0, 0}, Vector{1900, 30, 0}, Vector{2047, 2048, 0}, Vector{5120, 4000, 0}}) {
            Corner corners[4] = {};
            const WoodPlace places[4] = {{3.25, 40}, {320, 40}, {3.25, 127}, {320, 127}};
            for (Corner& corner : corners) corner.u = static_cast<float>(kColumn + 0.5), corner.v = static_cast<float>(Modeller::kPlain + kRow + 0.5);
            WoodGrain::tell(corners, places, false);
            for (Corner& corner : corners) {
                bool cut = false;
                const WoodPlace before = WoodGrain::place_of(corner, cut);
                WoodGrain::move(corner, canvas + to.x, to.y);
                const WoodPlace after = WoodGrain::place_of(corner, cut);
                const Corner plain = WoodGrain::without(corner);
                same = same && WoodGrain::is_told(corner) && before.along == after.along && before.across == after.across;
                kept = kept && plain.u == static_cast<float>(canvas + std::fmod(kColumn + to.x, 2048) + 0.5) && plain.v == static_cast<float>(Modeller::kPlain + std::fmod(kRow + to.y, 2048) + 0.5);
            }
        }
    }
    check(same, "it says the same wherever it is put");
    check(kept, "and has the pixel from there");
}

void test_shapes() {
    const auto told_of = [](const auto& add) { return read(build_grown(true, add)); };
    const Told beam = told_of([](Modeller& to) { to.block({2, 3, 0}, {30, 7, 5}, 0.6, wood_of()); }), deep = told_of([](Modeller& to) { to.block({2, 3, 0}, {6, 30, 5}, 0.6, wood_of()); }),
        post = told_of([](Modeller& to) { to.block({2, 3, 0}, {6, 7, 20}, 0.6, wood_of()); }), log = told_of([](Modeller& to) { to.turned(8, 8, {{3.4, 0}, {3.4, 20}, {3, 21}, {0.01, 21.1}}, wood_of(kGrownUp)); }),
        rail = told_of([](Modeller& to) { to.rod({{{0, 8, 9}, 1.8}, {{12, 9, 8}, 2}, {{24, 8, 9}, 1.8}}, wood_of()); }),
        chest = told_of([](Modeller& to) { to.block({2, 3, 0}, {30, 24, 18}, 0.6, wood_of(kGrownUp)); }),
        eaves = told_of([](Modeller& to) { to.surface(6, 5, wood_of(kGrownUp, Modeller::kAlongFirst), [](double across, double below) { return Vector{4, 40 * across, 20 + 3 * std::cos(3.1 * below)}; }); });
    const struct { const char* name; const Told& told; int way; bool has_ends; } kAll[] = {{"a beam from west to east", beam, 0, true}, {"one from north to south", deep, 1, true}, {"a post", post, 2, true},
                                                                                       {"a log", log, 2, true}, {"a rail", rail, 0, false}, {"a chest of upright boards", chest, 2, false}, {"the eaves of a house", eaves, 1, false}};
    for (const auto& [name, told, way, has_ends] : kAll) {
        check(told.told == told.faces && told.level, std::string("every face of ") + name + " says where on its wood it is");
        check(way_of(told) == way, "the lines run along it");
        check((told.cut > 0) == has_ends, has_ends ? "and its ends have rings" : "and nothing of it is cut off");
        check(told.worst < 1.45, "nothing is drawn out: " + std::to_string(told.worst));
    }
    const Told coarse = read(build_grown(false, [](Modeller& to) { to.block({2, 3, 0}, {30, 7, 5}, 0.6, wood_of()); }));
    check(coarse.told == 0, "the lighter qualities do without");
}

// What stands in the village, in its houses and in dungeons
void test_bodies() {
    struct Worst {
        double drawn_out = 1;
        std::string what;
        int bodies = 0;
        size_t faces = 0;
        bool level = true;

        void add(const std::string& name, const Corners& corners) {
            const Told told = read(corners);
            bodies += told.told > 0;
            faces += told.told;
            level = level && told.level;
            if (told.worst > drawn_out) drawn_out = told.worst, what = name;
        }
    } all;
    constexpr int kColumns = 170, kRows = 100;
    const auto place = [](const char* name, int column, int row) { return std::string(name) + " at " + std::to_string(column) + ", " + std::to_string(row); };
    for (int row = 0; row < kRows; row++) {
        for (int column = 0; column < kColumns; column++) {
            const struct { const char* name; const VillageBody* body; } kVillage[] = {{"a body of the village", find_village_body(column, row)}, {"a table", find_table(column, row)}, {"a bed", find_bed(column, row)},
                                                                                       {"a shelf", find_shelf(column, row)}, {"a stove", find_stove(column, row)}, {"a heavy thing", find_heavy(column, row)}, {"a thing on a table", find_table_thing(column, row)}};
            for (const auto& one : kVillage) {
                if (one.body && one.body->model) all.add(place(one.name, column, row), build_grown(true, [&](Modeller& to) { one.body->model(to, 5); }));
            }
            if (const Model model = find_piece_model(column, row)) all.add(place("a piece of furniture", column, row), build_grown(true, model));
            if (const Model model = find_upon_model(column, row)) all.add(place("something on furniture", column, row), build_grown(true, model));
        }
    }
    all.add("a stake of a palisade", build_grown(true, [](Modeller& to) { add_stake(to, 6, 3); }));
    all.add("a post", build_grown(true, [](Modeller& to) { add_post(to, 4, 11, 12); }));
    check(all.bodies > 40, std::to_string(all.bodies) + " bodies of the game have wood in one colour, on " + std::to_string(all.faces) + " faces");
    check(all.level, "and all of them keep their colours");
    check(all.drawn_out < 1.6, "nowhere it is drawn out: " + std::to_string(all.drawn_out) + " on " + all.what);
}

// Whether the camera sees something of it at a place of the picture, which has x as the room and its rows downwards
bool is_covered(const Corners& corners, const Dot& at) {
    const auto shown = [](const Corner& corner) {
        const Vector place = place_of(corner);
        return Dot{place.x, place.y * TiltedCamera::kCosine - place.z * TiltedCamera::kSine};
    };
    for (size_t first = 0; first + 4 <= corners.size(); first += 4) {
        constexpr size_t kHalves[][3] = {{0, 1, 2}, {1, 3, 2}};
        for (const auto& half : kHalves) {
            const Dot a = shown(corners[first + half[0]]), b = shown(corners[first + half[1]]), c = shown(corners[first + half[2]]);
            const double whole = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (std::fabs(whole) < 1e-6) continue;
            const double along = ((at.x - a.x) * (c.y - a.y) - (at.y - a.y) * (c.x - a.x)) / whole, across = ((b.x - a.x) * (at.y - a.y) - (b.y - a.y) * (at.x - a.x)) / whole;
            if (along > -1e-6 && across > -1e-6 && along + across < 1 + 1e-6) return true;
        }
    }
    return false;
}

// The point of a stake is narrower than its bark. Nobody may look into it there, so in the picture it is in one piece from its tip downwards.
void test_stakes() {
    int gaps = 0;
    for (const bool fine : {false, true}) {
        for (int seed = 0; seed < 30; seed++) {
            const Corners corners = build(fine, [&](Modeller& to) { add_stake(to, 6, seed); });
            double left = 1e9, right = -1e9, high = 0;
            for (const Corner& corner : corners) left = std::min(left, place_of(corner).x), right = std::max(right, place_of(corner).x), high = std::max(high, place_of(corner).z);
            const double top = -4 * TiltedCamera::kCosine - high * TiltedCamera::kSine;
            for (double x = left + 0.3; x < right - 0.3; x += 0.2) {
                bool begun = false;
                for (double row = top; row < top + 12; row += 0.1) {
                    const bool here = is_covered(corners, {x, row});
                    gaps += begun && !here;
                    begun = begun || here;
                }
            }
        }
    }
    check(gaps == 0, "the stakes of a palisade are closed above: " + std::to_string(gaps) + " places to look into them");
}

// How strong the lines of a small ring around the middle of a cut end are, if the rings begin there in the picture (body_shaders.h)
double rings_at(const PlanedWood& wood, int from) {
    constexpr int kFar = 12, kAround = 13;  // 3 pixels, and half around
    double strong = 0;
    for (int x = 0; x < kAround; x++) {
        double sum = 0, squares = 0;
        for (int y = 0; y < kFar; y++) {
            const double here = wood.at(x, (from + y) % PlanedWood::kSide);
            sum += here, squares += here * here;
        }
        strong += std::sqrt(std::max(squares / kFar - sum * sum / (kFar * kFar), 0.0)) / kAround;
    }
    return strong;
}

// Every line is as wide on a large thing as on a small one.
void test_picture() {
    const PlanedWood wood;
    double sum = 0, squares = 0, along = 0, across = 0;
    constexpr int kSide = PlanedWood::kSide;
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            const double here = wood.at(x, y), right = wood.at((x + 6) % kSide, y), below = wood.at(x, (y + 6) % kSide);
            sum += here, squares += here * here, along += (right - here) * (right - here), across += (below - here) * (below - here);
        }
    }
    constexpr double kCount = kSide * kSide;
    check(std::fabs(sum / kCount) < 0.002, "the picture of wood makes nothing darker or lighter on the whole");
    check(std::sqrt(squares / kCount) > 0.06 && std::sqrt(squares / kCount) < 0.2, "one sees its lines: " + std::to_string(std::sqrt(squares / kCount)));
    check(across > 2 * along, "and they run in one way: " + std::to_string(across / along));
    double usual = 0;
    for (int from = 0; from < kSide; from++) usual += rings_at(wood, from) / kSide;
    const double rings = rings_at(wood, static_cast<int>(PlanedWood::kRings * kSide / WoodGrain::kPeriod));
    check(rings > 1.5 * usual, "the rings of a post are clearer than lines are elsewhere: " + std::to_string(rings / usual));
}

}  // namespace

int main() {
    test_numbers();
    test_places();
    test_shapes();
    test_bodies();
    test_stakes();
    test_picture();
    return result();
}
