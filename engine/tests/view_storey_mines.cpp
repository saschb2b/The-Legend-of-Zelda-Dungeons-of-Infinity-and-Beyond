// The town over the rooms of the mines (view/storey_mines.h): what stands along its streets, how much of it shines, and the cart. view_upper_storey.cpp asks what
// every floor has to keep.
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/ground.h"
#include "view/hall.h"
#include "view/matter.h"
#include "view/mines_plan.h"
#include "view/mines_rock.h"
#include "view/mines_street.h"
#include "view/solids.h"
#include "view/storey_mines.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Bay = MinesPlan::Bay;
using Lot = MinesPlan::Lot;
using Mark = UpperStorey::Mark;

constexpr int kRooms = 60;

StoreySite make_site(const BuiltHall& hall, uint32_t dice, bool has_posts = true) {
    std::vector<Mark> marks;
    if (has_posts) marks = {{WallFrame::kNorth, 96, 34, Mark::kPillar}, {WallFrame::kNorth, 160, 34, Mark::kPillar}, {WallFrame::kWest, 100, 30, Mark::kPillar}};
    StoreySite site(*hall.relief.walls, marks, kMinesWalls);
    site.dice = dice;
    return site;
}

const UpperStorey::Run& run_of(const StoreySite& site, WallFrame::Side side) {
    return *std::find_if(site.runs.begin(), site.runs.end(), [&](const UpperStorey::Run& run) { return run.side == side; });
}

int count_lit(const MinesPlan::Street& street) {
    int lit = 0;
    for (const Lot& lot : street.lots) lit += static_cast<int>(std::count_if(lot.bays.begin(), lot.bays.end(), [](const Bay& bay) { return bay.is_lit; }));
    return lit;
}

double widest_rock(const MinesPlan::Street& street) {
    double most = 0;
    for (const Lot& lot : street.lots) most = lot.what == Lot::kRock ? std::max(most, lot.wide()) : most;
    return most;
}

void check_a_street(const MinesPlan& plan, const MinesPlan::Street& street) {
    int houses = 0, wrong = 0, eyes = 0, loose = 0;
    double last = -1e9;
    for (size_t i = 0; i < street.lots.size(); i++) {
        const Lot& lot = street.lots[i];
        houses += lot.what == Lot::kHouse;
        wrong += lot.wide() <= 0 || (i > 0 && std::fabs(lot.left - street.lots[i - 1].right) > 0.01) || lot.bays.empty() == (lot.what == Lot::kHouse);
        for (const Bay& bay : lot.bays) {
            wrong += bay.left < lot.left || bay.right > lot.right || (bay.is_lit && bay.what != Bay::kWindow);
            if (!bay.is_lit) continue;
            eyes += bay.middle() - last < MinesPlan::kEyes;
            last = bay.middle();
        }
    }
    for (const double prop : street.props) {
        loose += std::none_of(street.lots.begin(), street.lots.end(), [&](const Lot& lot) { return lot.what == Lot::kRock && prop > lot.left && prop < lot.right; });
    }
    check(wrong == 0, "one thing stands beside the other, without a gap");
    check(loose == 0, "a prop stands before rock and before none of the houses");
    check(eyes == 0, "no two panes look like eyes");
    check(plan.is_north || houses <= 1, "the sides are calm");
}

// What one sees of a street in the dark: how many panes shine, where its lantern hangs, and what that shows
struct Sight {
    int panes = 0;
    double lantern = 0;
    int shows = 0;
    bool is_like(const Sight& other) const { return panes == other.panes && std::fabs(lantern - other.lantern) < 14 && shows == other.shows; }
};

void check_the_streets() {
    const BuiltHall hall(make_hall(0, false));
    int dark = 0, kinds[4] = {};
    std::vector<Sight> sights;
    for (uint32_t room = 0; room < kRooms; room++) {
        const StoreySite site = make_site(hall, room * 7919 + 13, room % 2);
        const MinesPlan north = plan_mines(site, run_of(site, WallFrame::kNorth)), west = plan_mines(site, run_of(site, WallFrame::kWest)), east = plan_mines(site, run_of(site, WallFrame::kEast)),
                        again = plan_mines(site, run_of(site, WallFrame::kNorth));
        for (const MinesPlan* const plan : {&north, &west, &east}) {
            check(plan->streets.size() == static_cast<size_t>(MinesPlan::kMost), "all streets are there");
            for (const MinesPlan::Street& street : plan->streets) check_a_street(*plan, street);
        }
        const MinesPlan::Street& first = north.streets[0];
        Sight sight{count_lit(first)};
        dark += sight.panes < 1;
        int lanterns = 0;
        for (const Lot& lot : first.lots) {
            lanterns += lot.has_lantern;
            if (!lot.has_lantern) continue;
            const auto door = std::find_if(lot.bays.begin(), lot.bays.end(), [](const Bay& bay) { return bay.what == Bay::kDoor; });
            sight.lantern = lot.what == Lot::kRock ? lot.lantern : door == lot.bays.end() ? 0 : door->middle();
            sight.shows = lot.what == Lot::kRock ? 1 + lot.holds : 0;
            kinds[sight.shows]++;
            constexpr double kHalf = 6.5, kFromProp = 4;
            check(lot.holds == Lot::kNothing || (lot.thing - kHalf > lot.left && lot.thing + kHalf < lot.right && std::fabs(lot.thing - lot.lantern) > kHalf + kFromProp), "what it shows stands in the rock beside it");
            check(lot.what == Lot::kRock ? std::find(first.props.begin(), first.props.end(), lot.lantern) != first.props.end() : door != lot.bays.end(), "a lantern hangs beside a door, or on a prop");
        }
        check(lanterns == 1, "on a short street there is one");
        check(sight.panes <= std::lround(3 * std::max((north.stops - north.begins) / 160, 1.0)), "it is late, and most panes are dark");
        check(widest_rock(first) > 20, "somewhere there is a great rock without a house");
        int aside = 0;
        for (const MinesPlan* const plan : {&west, &east}) {
            for (const MinesPlan::Street& street : plan->streets) {
                aside += count_lit(street);
                check(street.number == 0 || count_lit(street) == 0, "at a side no pane shines where only that would be seen");
            }
        }
        check(aside <= 1, "nobody looks at him from both sides");
        check(again.streets[0].lots.size() == first.lots.size() && again.streets[0].lots[0].right == first.lots[0].right, "a room always has the same street");
        check(north.has_rails() && !west.has_rails(), "rails lie only in the north");
        sights.push_back(sight);
    }
    int alike = 0;
    for (size_t i = 0; i < sights.size(); i++) {
        for (size_t other = 0; other < i; other++) alike += sights[i].is_like(sights[other]);
    }
    const int pairs = kRooms * (kRooms - 1) / 2;
    check(dark == 0, "in every room somebody is awake");
    check(*std::min_element(std::begin(kinds), std::end(kinds)) > kRooms / 10, "doors, rock, a cask and logs all have their share of the lanterns");
    check(alike < pairs / 40, "one tells the towns apart: " + std::to_string(alike) + " of " + std::to_string(pairs) + " pairs are alike");
}

// A door of the town right over a way through the wall would look like one more way.
void check_the_ways() {
    constexpr double kFrom = 60, kEach = 24, kClear = 8;
    const BuiltHall hall(make_hall(0, false));
    int over = 0, houses = 0;
    for (uint32_t room = 0; room < kRooms; room++) {
        StoreySite site = make_site(hall, room * 7919 + 13, room % 2);
        const double way = kFrom + kEach * (room % 6), aside = run_of(site, WallFrame::kWest).from + kFrom;
        site.marks.push_back({WallFrame::kNorth, way, 34, Mark::kOpening});
        site.marks.push_back({WallFrame::kWest, aside, run_of(site, WallFrame::kWest).at, Mark::kOpening});
        for (const auto& [side, at] : {std::pair{WallFrame::kNorth, way}, std::pair{WallFrame::kWest, -aside}}) {
            const MinesPlan plan = plan_mines(site, run_of(site, side));
            for (const Lot& lot : plan.streets[0].lots) {
                houses += lot.what == Lot::kHouse;
                over += lot.what == Lot::kHouse && at > lot.left - kClear && at < lot.right + kClear;
            }
        }
    }
    check(over == 0 && houses > kRooms, "no house stands over a way that leads out of the room");
}

// In a dark room nothing below the ledge gets any light from there, and of what is built in the light nothing comes down.
void check_what_shines() {
    constexpr double kPlank = 1.5, kWalk = 3;  // Their ends reach a little below it, and so high is what lies at the edge.
    const BuiltHall hall(make_hall(0, false));
    for (const bool is_dark : {false, true}) {
        StoreySite site = make_site(hall, 4711);
        site.is_dark = is_dark;
        const UpperStorey storey = build_upper_storey(site, hall_of_the_mines());
        int lights = 0, below = 0, in_the_dark = 0, panes = 0, aside = 0;
        const UpperStorey::Run &west = run_of(site, WallFrame::kWest), &east = run_of(site, WallFrame::kEast);
        for (size_t i = static_cast<size_t>(storey.mass) * 4; i < static_cast<size_t>(storey.quads) * 4; i++) {
            const Corner& corner = storey.corners[i];
            const uint32_t matter = corner.colour >> 24, kind = matter & 31;
            const bool shines = kind == Matter::kShade && matter & kGleams;
            lights += shines;
            below += (shines || kind == Matter::kFire) && static_cast<double>(corner.z) < storey.crown - kPlank;
            in_the_dark += shines && matter & kLies;
            panes += kind == Matter::kFire && matter & kSteady && matter & kBeats;
            const double x = static_cast<double>(corner.x), into = std::min(x - west.at, east.at - x);
            aside += shines && into < MinesPlan::edge_of(false, 0) && into > MinesPlan::front_of(false, 0) && static_cast<double>(corner.z) < storey.crown + kWalk && static_cast<double>(corner.y) > west.from + 20;
        }
        check(is_dark ? panes == 0 : panes > 0 && panes % 16 == 0, "a window in the light has four panes that keep their brightness, and in the dark none is as bright as that");
        check(!is_dark || aside == 0, "beside a dark room no strip of the walk is lit, or it would look like a door that is ajar");
        check(lights > 100, "panes and lanterns shine, and what is beside them has some of it");
        check(is_dark ? in_the_dark > lights / 2 : in_the_dark == 0, "most of it is there where nothing else shows them, and only in such a room");
        check(below == 0, "nothing below the ledge has any of it");
    }
    // A dark room with lamps of its own has brighter panes than one in which there is only his.
    const auto all_light = [&](bool has_lamp) {
        StoreySite site = make_site(hall, 4711);
        site.is_dark = true;
        if (has_lamp) site.marks.push_back({WallFrame::kNorth, 128, 34, Mark::kLamp});
        const UpperStorey storey = build_upper_storey(site, hall_of_the_mines());
        uint32_t light = 0;
        for (size_t i = 0; i < static_cast<size_t>(storey.quads) * 4; i++) {
            const uint32_t colour = storey.corners[i].colour;
            if ((colour >> 24 & 31) == Matter::kShade && colour >> 24 & kGleams) light += colour >> 16 & 255;
        }
        return light;
    };
    check(all_light(true) > all_light(false) * 3 / 2, "where the room has lamps the town shines brighter");
    StoreySite site = make_site(hall, 4711);
    constexpr int kFine = 4700, kPlain = 3000;  // what the weakest chip carries (docs/VIEW.md)
    const int fine = build_upper_storey(site, hall_of_the_mines()).quads;
    site.fine = false;
    const int plain = build_upper_storey(site, hall_of_the_mines()).quads;
    if (fine >= kFine || plain >= kPlain) std::printf("%d faces, and %d in the lighter qualities\n", fine, plain);
    check(fine < kFine && plain < kPlain, "it has not too many faces, and fewer in the lighter qualities");
}

// Lava lights the town from below, but only where it is not too far away, and never in a dark room.
void check_the_lava() {
    const BuiltHall hall(make_hall(0, false));
    StoreySite site = make_site(hall, 4711);
    const Hall& mines = hall_of_the_mines();
    const UpperStorey::Run& north = run_of(site, WallFrame::kNorth);
    const double crown = site.walls.base() + site.walls.high();
    check(mines.lights(site).empty(), "without lava nothing lights the town from below");
    const auto lava_at = [&](double far) {
        const float left = static_cast<float>(north.from) + 60, top = static_cast<float>(north.at + far);
        return Rectangle{left, top, left + 70, top + 60};
    };
    site.lava = lava_at(170);
    const std::vector<Lamp> near = mines.lights(site);
    check(near.size() == 1, "lava lights the street that it lies before");
    for (const Lamp& lamp : near) {
        check(static_cast<double>(lamp.z) < crown && static_cast<double>(lamp.y) > north.at, "its light comes from below and from the room");
        check(static_cast<double>(lamp.x) > north.from && static_cast<double>(lamp.x) < north.to, "and from where the lava is");
        check(lamp.colour.red > 2 * lamp.colour.green && lamp.colour.green > lamp.colour.blue, "it is red");
    }
    site.lava = lava_at(250);
    const std::vector<Lamp> far = mines.lights(site);
    check(far.size() == 1 && !near.empty() && far.front().colour.red < near.front().colour.red, "from further away it is weaker");
    site.lava = lava_at(600);
    check(mines.lights(site).empty(), "and from very far there is none");
    site.lava = lava_at(170);
    site.is_dark = true;
    check(mines.lights(site).empty(), "a dark room has no light of the lava");
}

// The ends of its ties stand out beyond both rails, or it looks like boards.
void check_the_track() {
    constexpr double kOut = 2, kTie = 0.95;  // beyond a rail, and how high the ties are
    const BuiltHall hall(make_hall(0, false));
    const StoreySite site = make_site(hall, 99);
    const UpperStorey storey = build_upper_storey(site, hall_of_the_mines());
    const UpperStorey::Run& north = run_of(site, WallFrame::kNorth);
    int behind = 0, before = 0;
    for (size_t i = 0; i < static_cast<size_t>(storey.moving) * 4; i++) {
        const Corner& corner = storey.corners[i];
        const double y = static_cast<double>(corner.y) - north.at, z = static_cast<double>(corner.z) - storey.crown;
        if ((corner.colour >> 24 & 31) != Matter::kWood || std::fabs(z - kTie) > 0.01) continue;
        behind += y < MinesStreet::kRails[0] - kOut, before += y > MinesStreet::kRails[1] + kOut && y < MinesPlan::edge_of(true, 0) - 3;
    }
    const int ties = static_cast<int>((north.to - north.from) / 8) - 2;
    check(behind >= 2 * ties && before >= 2 * ties, "every tie reaches beyond both rails");
}

// At both ends it goes into the dark, through timber that a cart fits under.
void check_the_mouths() {
    constexpr double kInside = 4, kNear = 9;
    const BuiltHall hall(make_hall(0, false));
    for (const bool is_dark : {false, true}) {
        StoreySite site = make_site(hall, 99);
        site.is_dark = is_dark;
        const UpperStorey storey = build_upper_storey(site, hall_of_the_mines());
        const UpperStorey::Run& north = run_of(site, WallFrame::kNorth);
        for (const bool is_left : {true, false}) {
            int inside = 0, lit = 0, timber = 0;
            for (size_t i = static_cast<size_t>(storey.mass) * 4; i < static_cast<size_t>(storey.quads) * 4; i++) {
                const Corner& corner = storey.corners[i];
                const double x = static_cast<double>(corner.x), into = is_left ? x - north.from : north.to - x, y = static_cast<double>(corner.y) - north.at, z = static_cast<double>(corner.z) - storey.crown;
                const uint32_t kind = corner.colour >> 24 & 31, light = corner.colour >> 16 & 255;
                if (z < -0.5 || z > MinesPlan::kFront) continue;
                if (into > -kNear && into < -kInside && y < -kInside && y > MinesPlan::front_of(true, 0) && z < MinesStreet::kMouth - 3) inside++, lit += kind == Matter::kShade || light > 24;
                timber += kind == Matter::kWood && std::fabs(z - MinesStreet::kMouth) < 0.01 && into > -4 && into < 13;
            }
            check(inside > 8 && lit == 0, "in a tunnel at the end of the track it is dark");
            check(timber >= 8, "its mouth has two posts and a beam on them");
        }
    }
}

void check_the_cart() {
    const BuiltHall hall(make_hall(0, false));
    const StoreySite site = make_site(hall, 99);
    const UpperStorey storey = build_upper_storey(site, hall_of_the_mines());
    const UpperStorey::Run* const run = find_street_of_cart(storey.runs, storey.marks);
    check(run && run->side == WallFrame::kNorth, "a cart rolls along the wall in the north");
    if (!run) return;
    for (const int times : {0, 1}) {
        Lamp lamp, last;
        int age = 0;
        double first = 0;
        bool is_even = true;
        for (; roll_cart(storey, times, age, lamp); age++) {
            if (age == 0) first = static_cast<double>(lamp.x);
            else is_even = is_even && std::fabs(static_cast<double>(lamp.x - last.x)) < 0.6 && lamp.y == last.y && lamp.z == last.z;
            last = lamp;
        }
        const double end = static_cast<double>(last.x);
        check(is_even && age > 5 * 60 && age < 20 * 60, "it takes its time");
        check(std::min(first, end) < run->from - 8 && std::max(first, end) > run->to + 8, "it comes from behind the rock of one corner and goes behind that of the other");
        check((first < end) == (times == 0), "the next one comes from the other side");
    }
    // It fits between the fronts of the houses and the beam at the edge, over which its lantern hangs, and below the next street.
    constexpr double kBeam = 3, kBeamHigh = 1.6;
    Lamp lamp;
    roll_cart(storey, 0, 100, lamp);
    double back = 1e9, out = -1e9, low = 1e9, high = -1e9, wide = 0;
    int in_beam = 0;
    for (size_t i = static_cast<size_t>(storey.quads) * 4; i < static_cast<size_t>(storey.moving) * 4; i++) {
        const Corner& corner = storey.corners[i];
        if ((corner.colour >> 24 & 31) == Matter::kShade || corner.v < Modeller::kPlain / 2) continue;  // the light around its lantern, and the card with the miner
        const double y = static_cast<double>(corner.y + lamp.y) - run->at, z = static_cast<double>(corner.z + lamp.z) - storey.crown;
        back = std::min(back, y), out = std::max(out, y), low = std::min(low, z), high = std::max(high, z), wide = std::max(wide, std::fabs(static_cast<double>(corner.x)));
        in_beam += y > MinesPlan::edge_of(true, 0) - kBeam && z < kBeamHigh;
    }
    check(storey.moving > storey.quads && back > MinesPlan::front_of(true, 0) + MinesHouse::kProud && out < MinesPlan::edge_of(true, 0) + 0.5 && in_beam == 0, "it has room on its street");
    check(low > MinesStreet::kRailTop - 0.6 && low < MinesStreet::kRailTop + 0.6 && high < MinesStreet::kMouth - 1, "it stands on its rails and passes below the timber of a tunnel");
    check(wide < 8, "and it is small");
    // Whoever pushes it is beside it, on the track, on that side or on the other one.
    int cards = 0, feet = 0;
    for (size_t i = static_cast<size_t>(storey.quads) * 4; i < static_cast<size_t>(storey.moving) * 4; i += 4) {
        if (storey.corners[i].v > Modeller::kPlain / 2) continue;
        const Corner &left = storey.corners[i + 2], &right = storey.corners[i + 3];
        const double foot = static_cast<double>(left.y + lamp.y) - run->at, up = static_cast<double>(left.z + lamp.z) - storey.crown, middle = static_cast<double>(left.x + right.x) / 2;
        cards++;
        feet += foot > MinesStreet::kRails[0] && foot < MinesStreet::kRails[1] && up >= 0 && up <= MinesStreet::kRailTop + 0.01 && std::fabs(middle) > wide && std::fabs(middle) < 2 * wide;
    }
    check(cards == 2 && feet == 2, "the miner walks between the rails, right behind it");
    const BuiltHall corner(make_corner_hall(true));
    const StoreySite cut(*corner.relief.walls, {}, kMinesWalls);
    const UpperStorey::Run* const there = find_street_of_cart(cut.runs, {});
    check(!there || (there->begins > 0 && there->ends > 0), "none rolls around a corner");
}

// Water comes out of a mouth in the rock that is as broad as its fall, and nothing of the first street lies in it.
void check_the_spring() {
    constexpr double kMiddle = 128, kWide = 48, kAbove = 53;  // The game has its upper end at the edge of the room, so far behind the wall.
    const BuiltHall hall(make_hall(0, false));
    for (uint32_t room = 0; room < kRooms; room++) {
        StoreySite site = make_site(hall, room * 7919 + 13, room % 2);
        site.marks.push_back({WallFrame::kNorth, kMiddle, site.runs.front().at - kAbove, Mark::kFall, kWide});
        const MinesPlan plan = plan_mines(site, run_of(site, WallFrame::kNorth));
        int springs = 0;
        for (const MinesPlan::Street& street : plan.streets) {
            check_a_street(plan, street);
            for (const Lot& lot : street.lots) {
                const bool is_there = lot.right > kMiddle - kWide / 2 && lot.left < kMiddle + kWide / 2;
                springs += lot.what == Lot::kSpring;
                if (street.number == 0) check(is_there == (lot.what == Lot::kSpring), "nothing else is where the water comes out");
            }
        }
        check(springs == 1 && !plan.has_rails() && !find_street_of_cart(site.runs, site.marks), "it comes out once, and no cart goes through it");
        if (room > 3) continue;
        for (const bool fine : {true, false}) {
            site.fine = fine;
            const StoreyChecks checks("with a fall", site, hall_of_the_mines());
            checks.all();
            int banks = 0, in_the_way = 0;
            for (size_t i = static_cast<size_t>(checks.storey().mass) * 4; i < static_cast<size_t>(checks.storey().quads) * 4; i++) {
                const Corner& corner = checks.storey().corners[i];
                const double aside = std::fabs(static_cast<double>(corner.x) - kMiddle) - kWide / 2, y = static_cast<double>(corner.y) - site.runs.front().at, z = static_cast<double>(corner.z) - checks.storey().crown;
                const bool is_before = y > MinesPlan::front_of(true, 0) + 3 && y < MinesPlan::edge_of(true, 0) + 1 && z > 0.5 && z < 4;
                banks += is_before && aside > -0.1 && aside < MinesPlan::kBank;
                in_the_way += is_before && aside < -0.1;
            }
            check(banks >= 4 && in_the_way == 0, "it runs to the edge between two beams, and nothing stands in it");
        }
    }
}

// What has come down from it. The ground keeps that off ways, doors and holes (view_ground_age.cpp).
void check_the_floor() {
    const BuiltHall hall(make_hall(0, false));
    int rubble = 0, coal = 0, off = 0, far = 0, changed = 0;
    size_t most = 0;
    const auto traces_of = [](const StoreySite& site) {
        std::vector<GroundTrace> all;
        hall_of_the_mines().traces(site, all);
        return all;
    };
    const auto tile_at = [](const Walls& walls, float x, float y) { return walls.tile(static_cast<int>(std::floor((static_cast<double>(x) - walls.x()) / kTile)), static_cast<int>(std::floor((static_cast<double>(y) - walls.y()) / kTile))); };
    for (uint32_t dice = 1; dice <= kRooms; dice++) {
        const StoreySite site = make_site(hall, dice);
        const std::vector<GroundTrace> all = traces_of(site), again = traces_of(site);
        most = std::max(most, all.size());
        changed += all.size() != again.size() || !std::equal(all.begin(), all.end(), again.begin(), [](const GroundTrace& a, const GroundTrace& b) { return a.x == b.x && a.y == b.y && a.much == b.much; });
        for (const GroundTrace& trace : all) {
            rubble += trace.kind == GroundTrace::kRubble;
            coal += trace.kind == GroundTrace::kSoot;
            off += tile_at(site.walls, trace.x, trace.y).kind != Walls::kOpen;
            const auto is_wall = [&](float across, float down) { return tile_at(site.walls, trace.x + across, trace.y + down).kind == Walls::kHigh; };
            far += !is_wall(0, -16) && !is_wall(-16, 0) && !is_wall(16, 0);
        }
    }
    check(rubble > kRooms / 2 && coal > kRooms, "rock and coal have come down in most of the rooms");
    check(off == 0 && far == 0, "all of it lies on the floor right before a wall");
    check(changed == 0, "a room always has the same");
    check(most <= 20, "and there is not much of it: " + std::to_string(most));
    int before = 0;
    for (uint32_t dice = 1; dice <= kRooms; dice++) {
        StoreySite site = make_site(hall, dice);
        const double place = 128;
        site.taken.push_back({WallFrame::kNorth, place, run_of(site, WallFrame::kNorth).at, Mark::kNothing, 0});
        const std::vector<GroundTrace> all = traces_of(site);
        before += static_cast<int>(std::count_if(all.begin(), all.end(), [&](const GroundTrace& trace) { return trace.y < 60 && std::fabs(static_cast<double>(trace.x) - place) < static_cast<double>(trace.radius); }));
    }
    check(before == 0, "nothing lies before what hangs or stands at a wall, or before what nobody has found there");
    StoreySite older(*hall.relief.walls, {}, 0);
    older.dice = 5;
    const std::vector<GroundTrace> all = traces_of(older);
    check(!all.empty() && std::none_of(all.begin(), all.end(), [](const GroundTrace& trace) { return trace.kind == GroundTrace::kSoot; }), "in the older hall there is rock where they have broken in, and no coal");
}

// view_upper_storey.cpp asks it of walls of the castle, and over those there is only rock.
void check_other_rooms() {
    const BuiltHall whole(make_hall(0, false)), in_north(make_corner_hall(true)), in_south(make_corner_hall(false)), tall(make_hall(0, true));
    size_t faces = 0;
    for (const BuiltHall* const hall : {&whole, &in_north, &in_south, &tall}) {
        for (const int kind : {kMinesWalls, 0}) {
            StoreySite site(*hall->relief.walls, {}, kind);
            site.dice = 77;
            const std::string what = kind ? "the town" : "the older hall";
            const StoreyChecks checks(what, site, hall_of_the_mines());
            checks.all();
            int lights = 0;
            for (size_t i = 0; i < static_cast<size_t>(checks.storey().quads) * 4; i++) {
                const uint32_t matter = checks.storey().corners[i].colour >> 24;
                lights += (matter & 31) == Matter::kShade && matter & kGleams;
            }
            Lamp lamp;
            check((lights > 0) == (kind != 0), what + ": somebody lives there, or nobody does");
            check(kind || !roll_cart(checks.storey(), 0, 0, lamp), "no cart rolls over the older hall");
            if (hall == &whole) faces = std::max(faces, static_cast<size_t>(checks.storey().mass));
        }
    }
    check(faces > 100 && faces < 3000, "the rock around a room has not too many faces");
}

// An eye behind the player tells by their depths what hides what. So the rock behind the streets lies behind all of them, light and shade are told apart from what they lie on, and
// between the posts of a tunnel there is the dark.
void check_from_behind() {
    constexpr double kTall = 100, kNear = 12, kSame = 0.01;
    const BuiltHall hall(make_hall(0, false));
    AllAround::set(true);
    for (const bool fine : {true, false}) {
        StoreySite site = make_site(hall, 99);
        site.fine = fine;
        const UpperStorey storey = build_upper_storey(site, hall_of_the_mines());
        const UpperStorey::Run& north = run_of(site, WallFrame::kNorth);
        int soft = 0, mixed = 0, rock = 0, before = 0, dark = 0;
        for (int quad = storey.mass; quad < storey.quads; quad++) {
            const Corner* const face = &storey.corners[static_cast<size_t>(quad) * 4];
            const auto [low, high] = std::minmax({face[0].z, face[1].z, face[2].z, face[3].z});
            const double tall = static_cast<double>(high - low), into = std::min(std::fabs(static_cast<double>(face[0].x) - north.from), std::fabs(static_cast<double>(face[0].x) - north.to));
            const bool is_told = std::any_of(storey.soft.begin(), storey.soft.end(), [&](const UpperStorey::Range& range) { return quad >= range.first && quad < range.last; });
            soft += is_soft(face[0]), mixed += is_soft(face[0]) != is_told;
            if (tall > kTall && face[0].y == face[1].y && static_cast<double>(face[0].y) < north.at) rock++, before += static_cast<double>(face[0].y) - north.at > MinesPlan::front_of(true, MinesPlan::kMost - 1) - kSame;
            dark += std::fabs(tall - MinesStreet::kMouth) < kSame && into < kNear && (face[0].colour >> 16 & 255) == 255 && face[0].colour >> 24 == Matter::kShade;
        }
        check(rock >= 1 && before == 0, "seen from behind him the rock is behind all streets");
        check(soft > 0 && mixed == 0, "all light on them comes after what it lies on");
        check(dark == 4, "in both tunnels it is dark, and between their posts and the rock");
    }
    AllAround::set(false);
}

}  // namespace

int main() {
    check_the_streets();
    check_the_ways();
    check_what_shines();
    check_the_lava();
    check_the_track();
    check_the_mouths();
    check_the_cart();
    check_the_spring();
    check_the_floor();
    check_other_rooms();
    check_from_behind();
    return result();
}
