#include "view/storey_mines.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/all_around.h"
#include "view/camera.h"
#include "view/corner_light.h"
#include "view/dim_crystals.h"
#include "view/hall.h"
#include "view/matter.h"
#include "view/mine_carts.h"
#include "view/mines_plan.h"
#include "view/mines_rock.h"
#include "view/mines_street.h"
#include "view/mines_traces.h"
#include "view/modeller.h"
#include "view/own_light.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/storey_mason.h"
#include "view/storey_walker.h"
#include "view/street_timber.h"

namespace beyond {

namespace {

using Box = PaintBox;
using Run = UpperStorey::Run;

// --- The streets -----------------------------------------------------------------------------------------------------

// A part of one street along one wall, or a little more. A picture may have to wait for each of these, so none of them takes long.
struct Portion {
    enum What : uint8_t { kRock, kStreets, kFront, kMouths } what = kRock;  // what is behind all streets of a wall, some of them, what stands at the edge of its lowest one, and in its corners
    const Run* run = nullptr;
    int from = 0, to = 0;                                // these streets,
    int first = 0, last = MinesStreet::kParts;           // and these parts of each (MinesStreet::Part)
};

bool is_same(const Run& a, const Run& b) { return a.side == b.side && a.at == b.at && a.from == b.from; }

// Those that stand before a cart, or all the others. The runs come in the order in which they are drawn.
std::vector<Portion> portions_of(const std::vector<Run>& runs, const Run* cart, bool before) {
    std::vector<Portion> all;
    bool is_near = false;
    const auto add = [&](const Portion& one) {
        if (is_near == before) all.push_back(one);
    };
    for (const Run& run : runs) {
        if (!before) all.push_back({Portion::kRock, &run});
        for (int part = 0; part < MinesStreet::kParts; part++) add({Portion::kStreets, &run, 0, 1, part, part + 1});
        add({Portion::kStreets, &run, 1, 2});
        add({Portion::kStreets, &run, 2, MinesPlan::kMost});
        is_near = is_near || (cart && is_same(run, *cart));
        add({Portion::kFront, &run, 0, 1});
    }
    for (const Run& run : runs) {
        if (run.side == WallFrame::kNorth && run.begins > 0 && run.ends > 0) add({Portion::kMouths, &run, 0, 1});
    }
    return all;
}

void build(const StoreySite& site, const Portion& portion, std::vector<Corner>& to) {
    const Run& run = *portion.run;
    if (portion.what == Portion::kRock) {
        // Drawn first, it may lie before them all. An eye behind him tells them apart by their depths, so there it is behind the last one.
        const double out = AllAround::is_on() ? MinesPlan::front_of(run.side == WallFrame::kNorth, MinesPlan::kMost) : 0;
        const StoreyMason mason(site, run, to, {});
        return mason.flat(run.from, run.to, 0, mason.top(), out, mason.stone(0, 0));
    }
    const MinesPlan plan = plan_mines(site, run);
    if (portion.what == Portion::kFront) {
        MinesStreet lowest(site, run, plan, 0, to);
        lowest.build_before();
        lowest.build_piers();
        return;
    }
    if (portion.what == Portion::kMouths) return MinesStreet(site, run, plan, 0, to).build_mouths();
    if (portion.from == 0 && portion.first == 0) {  // the ledge of the wall below, on which the lowest one lies: it goes on where that wall has ended, and is no brighter there
        constexpr double kLedge = 0.4;
        const size_t first = to.size();
        StoreyMason(site, run, to, {}).finish();
        darken(to, first, [](const Corner&) { return kLedge; });
    }
    for (int number = portion.from; number < portion.to; number++) {
        if (!site.fine && !plan.is_north && number == MinesPlan::kBuilt - 1) continue;  // Nobody misses it.
        MinesStreet street(site, run, plan, number, to);
        if (number >= MinesPlan::kBuilt) {
            street.show_panes();
            continue;
        }
        for (int part = portion.first; part < portion.last; part++) street.build(static_cast<MinesStreet::Part>(part));
    }
}

// The portion with this number, and whether there is another one
bool build(const StoreySite& site, bool before, int part, std::vector<Corner>& to) {
    const std::vector<Portion> all = portions_of(site.runs, find_street_of_cart(site.runs, site.marks), before);
    const size_t at = static_cast<size_t>(part);
    if (at < all.size()) build(site, all[at], to);
    return at + 1 < all.size();
}

// One of their rooms is a hall with walls of the castle, older than the town, into which they have broken. Over that there is only rock.
bool is_older(int walls) { return walls != kMinesWalls; }

// Around a corner the end of a street is closer to the wall behind it than to its own one. It belongs to that all the same, or the rock behind it would lie over it.
UpperStorey::Stand stand(const StoreySite& site) {
    UpperStorey::Stand own{site.runs, {}, {}};
    if (is_older(site.kind)) return own;
    for (const bool before : {false, true}) {
        for (const Portion& portion : portions_of(site.runs, find_street_of_cart(site.runs, site.marks), before)) (before ? own.of_before : own.of_part).push_back(static_cast<size_t>(portion.run - site.runs.data()));
    }
    return own;
}

bool raise(const StoreySite& site, int part, std::vector<Corner>& to) { return is_older(site.kind) ? raise_raw_rock(site, part, to) : build(site, false, part, to); }
bool before(const StoreySite& site, int part, std::vector<Corner>& to) { return !is_older(site.kind) && build(site, true, part, to); }

// --- The light of the lava -------------------------------------------------------------------------------------------

// It rises out of a pit, whose edge keeps it from the floor around it and from the foot of the walls. What is high up has it from below, less the further away it is.
std::vector<Lamp> shine_of_lava(const StoreySite& site) {
    constexpr double kFar = 330, kBefore = 40, kBelow = 30, kLeast = 48;  // how far it gets, where such a lamp is, and how much of a street has to be behind it
    std::vector<Lamp> lights;
    if (site.is_dark || is_older(site.kind)) return lights;
    const double left = static_cast<double>(site.lava.left), right = static_cast<double>(site.lava.right), top = static_cast<double>(site.lava.top);
    for (const Run& run : site.runs) {
        const double from = std::max(run.from, left - kLeast), to = std::min(run.to, right + kLeast), away = top - run.at;
        if (right <= left || run.side != WallFrame::kNorth || to - from < kLeast || away <= 0 || away >= kFar) continue;
        Lamp lamp;
        lamp.x = static_cast<float>((from + to) / 2);
        lamp.y = static_cast<float>(run.at + kBefore);
        lamp.z = static_cast<float>(site.walls.base() + site.walls.high() - kBelow);
        lamp.reach = 150;
        lamp.colour = Colour{2.1f, 0.62f, 0.18f} * static_cast<float>(1 - away / kFar);
        lights.push_back(lamp);
    }
    return lights;
}

// --- The cart --------------------------------------------------------------------------------------------------------

constexpr double kSize = 0.8;                           // of the game's own carts: up there everything is made for dwarfs
constexpr double kMiddle = 8, kDeep = -7.0;             // of a cart in its own drawing, and out of the wall: its near wheels stand on the near rail
constexpr double kLantern = 11, kBefore = 6.6;          // of the middle of its lantern, over the rails and before the middle of the cart

// Its tub with a load of the blue crystals that grow at the foot of the walls there (dim_crystals.h). Red ones would look like a fire in it, or like hearts.
void build_tub(std::vector<Corner>& to) {
    constexpr double kDrawnDeep = -7.4, kLight = 0.80;  // the middle of its wheels in that drawing, and how light it is up there
    ShapeFaces faces;
    MineCart cart;
    cart.load = 1;
    add_mine_cart(ThingShape::kCartAcross, SolidPlace{}, cart, false, faces);  // far away means the far level
    const size_t first = to.size();
    for (Corner corner : faces.seen) {
        corner.x = static_cast<float>((static_cast<double>(corner.x) - kMiddle) * kSize);
        corner.y = static_cast<float>((static_cast<double>(corner.y) - kDrawnDeep) * kSize - kBefore);
        corner.z = static_cast<float>(static_cast<double>(corner.z) * kSize - kLantern);
        to.push_back(corner);
    }
    darken(to, first, [](const Corner&) { return kLight; });
}

// The miner who pushes it, as the game has drawn him, on the side that he comes from. On the other one the place that this card shows is empty.
void add_miner(bool to_west, std::vector<Corner>& to) {
    constexpr double kAside = 11.6, kBehind = 4.3, kLight = 0.62;  // from the middle of the cart to his, from its lantern back to his feet, and how light he is
    constexpr double kWide = StoreyWalker::kWide * kSize, kTall = StoreyWalker::kTall * kSize;
    const Vector foot{to_west ? kAside : -kAside, -kBehind, -kLantern}, right{kWide / 2, 0, 0};
    // He faces the eye, as all figures do.
    const Vector up = AllAround::is_on() ? Vector{0, 0, kTall} : Vector{0, -TiltedCamera::kCosine * kTall, TiltedCamera::kSine * kTall};
    const Modeller::Picture picture = StoreyWalker::picture(to_west);
    const uint32_t colour = body_colour(0, 0.55, 255 * kLight, Matter::kCloth);
    for (int i = 0; i < 4; i++) {
        const bool is_right = i % 2, is_low = i / 2;
        const Vector at = foot + right * (is_right ? 1 : -1) + up * (is_low ? 0 : 1);
        to.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), colour, static_cast<float>(is_right ? picture.right : picture.left), static_cast<float>(is_low ? picture.bottom : picture.top)});
    }
}

// It hangs from an arm before the middle of the cart, so it is the same in both directions, and nothing hides it. It is one of those before the houses, and a little larger.
// One looks down on it, so its hood is small. Its light ends over the edge of the street.
void add_lantern(bool fine, std::vector<Corner>& to) {
    constexpr double kHalf = 1.9, kLow = -2.6, kHigh = 2.6;  // its glass
    ModelSpace space{};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, 1};
    space.light = 1;
    StreetTimber timber(space, fine, to);
    const Modeller::Paint iron = painted(Box::kSoot, Matter::kIron, 1, 1);
    timber.beam({-0.4, 0.4, kHigh + 2.4, kHigh + 3.2, -4.6, 0.6}, iron);
    timber.beam({-kHalf - 0.4, kHalf + 0.4, kLow - 0.9, kLow, -kHalf, kHalf + 0.4}, iron);
    timber.post({-kHalf, kHalf, kLow, kHigh, -kHalf, kHalf}, painted(Box::kHotGlow, Matter::kFire, 1, 1));
    const OwnLight around(false);  // Its lamp shows this place (Look::put_patches).
    const auto show = [&](StreetTimber side) {
        const auto shine = [&](double half, double low, double high, double out, Box::Colour colour, double above, double below) {
            around.shine(to, {side.place({-half, out, high}), side.place({half, out, high}), side.place({-half, out, low}), side.place({half, out, low})}, colour, {above, above, below, below});
        };
        shine(kHalf, kLow, kHigh, kHalf + 0.05, Box::kTopaz, 0.25, 0.70);
        shine(0.8, kLow + 0.4, kLow + 3.4, kHalf + 0.1, Box::kWarmCream, 0.35, 0.90);
        for (const double left : {-kHalf, kHalf - 0.35}) side.sheet(left, left + 0.35, kLow, kHigh, kHalf + 0.15, iron);
    };
    show(timber);
    if (AllAround::is_on()) {  // One sees its other sides then, and what carries its arm.
        for (const Vector& right : {Vector{0, -1, 0}, Vector{-1, 0, 0}, Vector{0, 1, 0}}) show(timber.turned({}, right));
        timber.post({-0.4, 0.4, kLow - 4, kHigh + 3.2, -5.2, -4.4}, iron);
        around.glow(to, {0, 0, 0.5}, {0, 8, 0}, {0, 0, 11}, Box::kTopaz, 0.42);
    }
    timber.model().tapered({-kHalf - 0.4, -kHalf - 0.4, kHalf + 0.4, kHalf + 0.4, kHigh}, {-0.7, -0.7, 0.7, 0.7, kHigh + 1.7}, 0.2, iron);
    timber.sheet(-0.15, 0.15, kHigh + 1.5, kHigh + 2.6, 0.7, iron);
    around.glow(to, {0, 0.4, 0.5}, {10, 0, 0}, {0, 0, 11}, Box::kTopaz, 0.42);
}

void build_cart(bool fine, std::vector<Corner>& to) {
    build_tub(to);
    add_miner(false, to);
    add_miner(true, to);
    add_lantern(fine, to);
}

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_broken_rock;
    hall.raise = raise;
    hall.stands = stand;
    hall.before = before;
    hall.edges = break_edges;
    hall.at_feet = add_dim_crystals;
    hall.traces = mark_the_mines;
    hall.lights = shine_of_lava;
    hall.stands_free = true;
    hall.springs = MinesStreet::kSpring;
    hall.back = {0.006f, 0.005f, 0.004f};
    hall.greets = false;
    hall.moment.goes = roll_cart;
    hall.moment.body = build_cart;
    hall.moment.apart = 2400;
    hall.moment.more = 2100;
    hall.moment.in_light = true;
    hall.moment.in_dark = true;
    hall.moment.is_for_the_dark = true;
    hall.moment.behind = true;
    hall.moment.walkers[0] = "sMineCart_Dwarf_Right";
    hall.moment.walkers[1] = "sMineCart_Dwarf_Left";
    return hall;
}

}  // namespace

const Hall& hall_of_the_mines() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

const Run* find_street_of_cart(const std::vector<Run>& runs, const std::vector<UpperStorey::Mark>& marks) {
    if (std::any_of(marks.begin(), marks.end(), [](const UpperStorey::Mark& mark) { return mark.what == UpperStorey::Mark::kFall; })) return nullptr;
    const Run* longest = nullptr;
    for (const Run& run : runs) {
        if (run.side != WallFrame::kNorth || run.begins <= 0 || run.ends <= 0) continue;
        if (!longest || run.to - run.from > longest->to - longest->from) longest = &run;
    }
    return longest;
}

bool roll_cart(const UpperStorey& storey, int times, int age, Lamp& lamp) {
    constexpr double kPace = 28 / 60.0, kHidden = 14;  // pixels in a step, and how far behind the rock of a corner it begins and ends
    const Run* const run = find_street_of_cart(storey.runs, storey.marks);
    if (!run || is_older(storey.kind)) return false;
    const double from = run->from - kHidden, to = run->to + kHidden, way = age * kPace;
    if (way > to - from) return false;
    lamp.x = static_cast<float>(times % 2 ? to - way : from + way);
    lamp.y = static_cast<float>(run->at + kDeep + kBefore);
    lamp.z = static_cast<float>(storey.crown + MinesStreet::kRailTop + kLantern);
    lamp.reach = 74;
    lamp.colour = {1.5f, 1.12f, 0.66f};
    lamp.halo = 0;
    return true;
}

}  // namespace beyond
