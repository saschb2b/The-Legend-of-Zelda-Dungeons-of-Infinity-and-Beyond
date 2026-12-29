// The upper storey of the prison (view/storey_prison.h): a passage behind bars, the grey light in one of its openings, and the lantern that goes along it.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/storey_prison.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Mark = UpperStorey::Mark;
using Run = UpperStorey::Run;

const Run& wall_of(const StoreySite& site, WallFrame::Side side) {
    return *std::find_if(site.runs.begin(), site.runs.end(), [side](const Run& run) { return run.side == side; });
}
int days_in(const std::vector<PrisonBay>& bays) {
    return static_cast<int>(std::count_if(bays.begin(), bays.end(), [](const PrisonBay& bay) { return bay.day; }));
}

void check_the_openings(const BuiltHall& built) {
    const StoreySite site(*built.relief.walls, {}, 2);
    for (const Run& run : site.runs) {
        const std::vector<PrisonBay> bays = lay_prison_bays(site, run);
        check(bays.size() >= 4, "a hall has openings on all three sides");
        for (size_t i = 0; i < bays.size(); i++) {
            check(bays[i].half > 5 && bays[i].half <= 11.5 && bays[i].to - bays[i].from >= 2 * bays[i].half + 10, "a pier and some wall are beside each of them");
            check(!i || bays[i].from == bays[i - 1].to, "one stands beside the next");
        }
        check(bays.front().from - run.from < 36, "and none is missing in a corner");
    }
    // Right over what the drawing has in the wall below
    const StoreySite gratings(*built.relief.walls, {{WallFrame::kNorth, 88, 34, Mark::kOpening}, {WallFrame::kNorth, 168, 34, Mark::kOpening}, {WallFrame::kNorth, 128, 34, Mark::kPillar}}, 2);
    const std::vector<PrisonBay> bays = lay_prison_bays(gratings, wall_of(gratings, WallFrame::kNorth));
    const auto over = [&](double at) { return std::any_of(bays.begin(), bays.end(), [at](const PrisonBay& bay) { return bay.half > 0 && std::fabs(bay.middle - at) < 1; }); };
    const auto pier = [&](double at) { return std::any_of(bays.begin(), bays.end(), [at](const PrisonBay& bay) { return bay.from == at || bay.to == at; }); };
    check(over(88) && over(168) && pier(128), "an opening is over a grating, and a pier over a pilaster");
}

// What shines in an opening lies there once: of two faces in one place the darker one could hide the day.
void check_the_shaft(const BuiltHall& built) {
    for (const bool fine : {true, false}) {
        StoreySite site(*built.relief.walls, {}, 2);
        site.fine = fine;
        std::vector<Corner> made;
        for (int part = 0; hall_of_the_prison().raise(site, part, made); part++) {}
        double open = 0, bright = 0;
        for (const Run& run : site.runs) {
            for (const PrisonBay& bay : lay_prison_bays(site, run)) open += bay.day ? 2 * bay.half * 14 : 0;
        }
        for (size_t i = 0; i + 3 < made.size(); i += 4) {
            if ((made[i].colour >> 24 & 31) != Matter::kFire) continue;
            const auto side = [&](size_t to) { return Dot{static_cast<double>(made[i + to].y - made[i].y), static_cast<double>(made[i + to].z - made[i].z)}; };
            const Dot one = side(1), other = side(2);
            bright += std::fabs(one.x * other.y - one.y * other.x);
        }
        check(open > 0 && std::fabs(bright - open) < 0.02 * open, "the day fills its opening once, and nothing lies over it");
    }
}

// From the far end of a recess a tall window still shows the stone high over the pier (prison 3:21, seed 14).
void check_above_the_pier() {
    Room room = make_hall(2, false);
    add_wall(room, 2, {9, 8, InnerWall::kNorth});
    const BuiltHall hall(room);
    StoreySite site(*hall.relief.walls, {}, 2);
    const double crown = site.walls.base() + site.walls.high();
    for (const bool fine : {false, true}) {
        site.fine = fine;
        for (size_t i = 0; i < site.runs.size(); i++) {
            std::vector<Corner> made;
            hall_of_the_prison().before(site, static_cast<int>(i), made);
            const Run& run = site.runs[i];
            const bool high = std::any_of(made.begin(), made.end(), [&](const Corner& corner) { return corner.z > crown + 120 && corner.z < UpperStorey::kHigh - 1; });
            check(high == (run.is_across() || run.between), "stone goes on above the pier and the recesses, but the outer sides stay dark");
        }
    }
}

void check_the_day(const BuiltHall& built) {
    StoreySite site(*built.relief.walls, {{WallFrame::kWest, 128, 30, Mark::kLamp}}, 2);
    const Run west = wall_of(site, WallFrame::kWest);
    const std::vector<PrisonBay> bays = lay_prison_bays(site, west);
    check(days_in(bays) == 1, "the day comes in through one of them, in the west");
    for (const PrisonBay& bay : bays) check(!bay.day || std::fabs(bay.middle - 128) > bay.half + 12, "and never beside a flame");
    for (uint32_t dice = 0; dice < 24; dice++) {
        site.dice = dice * 7919;
        for (const PrisonBay& bay : lay_prison_bays(site, west)) check(!bay.day || (bay.middle > west.from + 30 && bay.middle < std::max(west.from + 100, west.to - 110)), "but where one sees it, whatever the dice say");
    }
    for (const WallFrame::Side side : {WallFrame::kNorth, WallFrame::kEast}) check(days_in(lay_prison_bays(site, wall_of(site, side))) == 0, "nowhere else");
    StoreySite full(*built.relief.walls, {}, 2);
    for (double at = west.from; at < west.to; at += 12) full.marks.push_back({WallFrame::kWest, at, west.at, Mark::kLamp});
    check(days_in(lay_prison_bays(full, west)) == 0 && days_in(lay_prison_bays(full, wall_of(full, WallFrame::kEast))) == 1, "where the west has no place for it, it comes from the east");
    Run& longer = *std::find_if(site.runs.begin(), site.runs.end(), [](const Run& run) { return run.side == WallFrame::kWest; });
    longer.to += 256;
    check(days_in(lay_prison_bays(site, longer)) == 2, "a long room has two");
    site.is_dark = true;
    check(days_in(lay_prison_bays(site, longer)) == 0, "and one that is kept dark has none");

    const StoreySite lit(*built.relief.walls, {}, 2);
    const UpperStorey storey = build_upper_storey(lit, hall_of_the_prison());
    const auto outside = std::count_if(storey.openings.begin(), storey.openings.end(), [](const UpperStorey::Opening& opening) { return opening.outside; });
    check(storey.openings.size() > 12 && outside == 1, "whoever lays the light on the floor knows all of them");
    for (const UpperStorey::Opening& opening : storey.openings) check(opening.foot > storey.crown && opening.high > 10 && opening.half > 5, "and how high they are");
}

void check_the_round(const BuiltHall& built) {
    const StoreySite site(*built.relief.walls, {}, 2);
    const UpperStorey storey = build_upper_storey(site, hall_of_the_prison());
    const Run north = wall_of(site, WallFrame::kNorth);
    // So many steps he needs, and whether he keeps his distance and his pace all the way
    const auto walk = [&](int times, double& first, double& last) {
        Lamp lamp, before;
        int age = 0;
        bool even = true, near = true, soft = true;
        for (; make_a_round(storey, times, age, lamp); age++) {
            const double x = static_cast<double>(lamp.x), y = static_cast<double>(lamp.y), z = static_cast<double>(lamp.z);
            if (!age) first = x;
            even &= !age || std::fabs(x - static_cast<double>(before.x)) < 0.5;
            near &= y < north.at - 30 && z > storey.crown + 30 && x > north.from + 10 && x < north.to - 10;
            soft &= std::fabs(lamp.sum() - before.sum()) < 0.2f;
            last = x;
            before = lamp;
        }
        check(even && near, "he goes his way behind the wall without a hurry");
        check(soft && before.sum() < 0.2f, "his light comes and goes softly");
        return age;
    };
    double first = 0, last = 0;
    const int begun = walk(0, first, last);
    check(first > north.from + 60 && last > north.to - 40, "the first time he is already on his way");
    const int back = walk(1, first, last);
    check(first > north.to - 40 && last < north.from + 40 && back > begun, "and then he comes back");
    check(back > 600 && back < 1500, "it takes him about a quarter of a minute");
    const Hall* const hall = Hall::of(3, false, false);
    check(hall == &hall_of_the_prison() && hall->moment.behind && !hall->moment.enters && !hall->moment.in_dark && hall->moment.apart >= 3600, "it is rare, never in the dark, and stays behind the wall");
}

}  // namespace

int main() {
    const BuiltHall built(make_hall(2, false));
    check_the_openings(built);
    check_the_day(built);
    check_above_the_pier();
    check_the_shaft(built);
    check_the_round(built);
    return result();
}
