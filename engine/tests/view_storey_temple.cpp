// The upper storey of the temple (view/storey_temple.h), the lake behind its glass (view/lake_panes.h) and the large one that lives there (view/lake_life.h): glass is only
// where an arch is, and whoever swims past comes slowly, crosses the whole room and never stops in it.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/lake_life.h"
#include "view/lake_panes.h"
#include "view/storey_temple.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Mark = UpperStorey::Mark;
using Run = UpperStorey::Run;

void check_the_floors() {
    Room room = make_hall(8, false);
    for (int row = 10; row < 20; row++) {
        for (int column = 10; column < 20; column++) room.at(Map::kFloor, column, row) = 0;
    }
    BuiltHall hall(room);
    // A picture on the last upper map must stay even above a hole.
    room.at(Map::kHighest, 12, 12) = sheet_tile(6, 52);
    Rectangle light[2];
    trim_floors(hall.relief, room.tiles(), light);
    const auto covers = [&](float x, float y) {
        for (const Relief::Part& part : hall.relief.parts) {
            if (part.pass != Relief::kUpper || part.layer != Relief::kLevel) continue;
            for (uint32_t at = part.first; at < part.first + part.count; at++) {
                const Corner* const quad = &hall.relief.corners[4 * at];
                if (std::min(quad[0].x, quad[2].x) < x && std::max(quad[0].x, quad[2].x) > x &&
                    std::min(quad[0].y, quad[2].y) < y && std::max(quad[0].y, quad[2].y) > y) return true;
            }
        }
        return false;
    };
    check(light[0].left == light[0].right && light[1].left < 5 * kTile && light[1].right > 27 * kTile, "light beyond the floor, none at the bottom of the shaft");
    check(covers(100, 100) && !covers(124, 124) && covers(68, 68), "the picture over the hole and the floor beside it stay");

    // The village has cliffs instead of walls around its lower roads. When the last picture goes, so does its face.
    hall.relief.meadow = true;
    hall.relief.below.reset();
    room.at(Map::kHighest, 12, 12) = 0;
    trim_floors(hall.relief, room.tiles(), light);
    check(!covers(100, 100) && covers(68, 68), "only the blank upper floor disappears over a road");

    const Room tall = make_hall(8, true);
    BuiltHall high(tall);
    Rectangle other[2];
    trim_floors(high.relief, tall.tiles(), other);
    check(high.relief.tall && other[0].bottom > other[0].top && other[1].bottom == other[1].top, "a tall hall lights only its lower floor");
}

void check_the_panes(const StoreySite& site) {
    const std::vector<LakePane> panes = find_lake_panes(site);
    check(!panes.empty(), "there is glass over its walls");
    bool is_wide = true, is_inside = true;
    for (const LakePane& pane : panes) {
        const double wide = pane.to - pane.from;
        is_wide = is_wide && wide > 20 && wide < 45;
        is_inside = is_inside && pane.from >= pane.run.from && pane.to <= pane.run.to;
    }
    check(is_wide, "each as wide as the opening of an arch");
    check(is_inside, "and none goes past the end of its wall");

    std::vector<Corner> corners;
    LakePanes::build(site, corners);
    check(corners.size() % 4 == 0 && corners.size() >= panes.size() * 4, "it is made of quads");
    const double crown = site.walls.base() + site.walls.high();
    int before = 0, high = 0;
    for (const Corner& corner : corners) {
        const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), z = static_cast<double>(corner.z);
        before += std::none_of(site.runs.begin(), site.runs.end(), [&](const Run& run) {
            const double out = run.side == WallFrame::kNorth ? y - run.at : run.side == WallFrame::kWest ? x - run.at : run.at - x;
            return std::fabs(out - TempleArch::kGlass) < 0.01;
        });
        high += z < crown + TempleArch::kSill - 0.01 || z > crown + TempleArch::kSprings + TempleArch::kRise + 0.01;
    }
    check(before == 0, "all of it stands behind the arches");
    check(high == 0, "between the sill and the top of these");
}

void check_the_blossoms(const Walls& walls) {
    for (const WallFrame::Side side : {WallFrame::kNorth, WallFrame::kEast, WallFrame::kWest}) {
        const Run wall{side, 38, 40, 216};
        const StoreySite site(walls, {{side, 96, 36, Mark::kStained}, {side, 160, 36, Mark::kStained}, {side, 103, 36, Mark::kPillar}}, 8);
        const auto arches = lay_temple_bays(site, wall);
        for (const double axis : {96, 160}) {
            const auto one = std::find_if(arches.begin(), arches.end(), [&](const UpperStorey::Bay& bay) { return bay.over == Mark::kStained && (bay.from + bay.to) / 2 == axis; });
            check(one != arches.end(), "the glass stands right above the blossom, even beside a pilaster");
        }
    }
}

void check_the_visits(const Hall& hall) {
    UpperStorey room;
    room.runs = {{WallFrame::kNorth, 72, 64, 224}, {WallFrame::kWest, 64, 72, 252}};
    StoreyMoment moment;
    StoreyMoment::Here here{9, 0};
    const auto wait = [&](int steps) {
        for (int step = 0; step < steps; step++) moment.update(here, &room, hall.moment, 1);
    };
    here.is_shop = true;
    wait(6000);
    here.is_shop = false;
    here.is_lair = true;
    wait(6000);
    check(moment.times() == -1, "neither the shop nor the lair takes the first visit");
    here.is_lair = false;
    here.room++;
    wait(181);
    check(moment.where() == here.room && moment.times() == 0, "the first quiet hall");
    wait(12000);
    check(moment.where() < 0 && moment.times() == 0, "even a long stay has only one crossing");
    here.room++;
    wait(181);
    check(moment.where() == here.room && moment.times() == 1, "it may come back on another visit");
    check(LakeLife::behind(room, 1, 150).side == WallFrame::kNorth && LakeLife::over(room, 1, 530).from_x > LakeLife::over(room, 1, 530).to_x,
          "without an east wall the fish still comes from the east the second time");
    here.is_shop = true;
    wait(1);
    check(moment.where() < 0, "no shadow when a shop opens");
    here.is_shop = false;
    for (int i = 0; i < 20; i++) {
        here.room++;
        wait(6000);
    }
    check(moment.times() == 1, "no third sighting on the floor");
}

void check_the_long_hall() {
    UpperStorey hall;
    hall.runs = {{WallFrame::kNorth, 72, 64, 448}, {WallFrame::kWest, 64, 72, 252}, {WallFrame::kEast, 448, 72, 252}};
    for (int times : {0, 1}) {
        const double way = times == 0 ? 1 : -1;
        bool crosses = true;
        for (int age = 0; age < LakeLife::kLasts; age++) {
            const LakeLife::Behind fish = LakeLife::behind(hall, times, age);
            PassingShade shade;
            LakeLife::shadow(hall, times, age, shade);
            crosses = crosses && fish.side == WallFrame::kNorth && fish.way == way && shade.strength == 1 && shade.across == way &&
                      std::fabs(static_cast<double>(shade.x) - fish.along) < 0.001 && std::fabs(shade.bend - fish.bend) < 0.001f;
        }
        const auto light = [&](double along) {
            return LakeLife::daylight({WallFrame::kNorth, 256 + along * way, static_cast<float>(way), 0}, WallFrame::kNorth, 256);
        };
        check(light(-80) == 1 && light(-65) > 0 && light(-65) < 1 && light(0) == 0 && light(65) == 0 && light(102) == 1, "the glass goes dark a little after the head passes, and clears after the tail");
        check(LakeLife::daylight(LakeLife::behind(hall, times, LakeLife::kLasts / 2), WallFrame::kWest, 256) == 1, "nothing changes on another wall");
        PassingShade middle_shade;
        LakeLife::shadow(hall, times, LakeLife::kLasts / 2, middle_shade);
        check(middle_shade.at(256, 136) > 0.8f, "the shadow crosses the carpet in front of the south wall");
        check(crosses, "in a long hall its shadow keeps pace with it below the north windows in both directions");
        const auto first = LakeLife::behind(hall, times, 0), middle = LakeLife::behind(hall, times, LakeLife::kLasts / 2);
        check(std::fabs(first.along - 256) == 192 + LakeLife::kLong / 2 && middle.along == 256 && LakeLife::kLong >= 3 * 43, "from outside to the middle of the hall, across at least three arches");
        check(LakeLife::behind(hall, times, LakeLife::kLasts).way == 0, "and it is gone");
    }
}

void check_the_large_one(const StoreySite& site, const Hall& hall) {
    UpperStorey storey = build_upper_storey(site, hall);
    Lamp lamp;
    check(LakeLife::goes(storey, 0, 0, lamp) && LakeLife::goes(storey, 0, LakeLife::kLasts - 1, lamp) && !LakeLife::goes(storey, 0, LakeLife::kLasts, lamp), "it comes and goes");
    check(lamp.sum() == 0, "and has no light");
    for (int times = 0; times < 6; times++) {
        double fastest = 0, jumps = 0;
        int behind = 0, over = 0, both = 0;
        LakeLife::Behind last_behind;
        LakeLife::Over last_over;
        double last_x = 0, last_y = 0;
        for (int age = 0; age < LakeLife::kLasts; age++) {
            const LakeLife::Behind now = LakeLife::behind(storey, times, age);
            const LakeLife::Over above = LakeLife::over(storey, times, age);
            behind += now.way != 0, over += above.part >= 0, both += now.way != 0 && above.part >= 0;
            if (now.way != 0 && last_behind.way != 0) fastest = std::max(fastest, std::fabs(now.along - last_behind.along));
            const double x = above.from_x + (above.to_x - above.from_x) * static_cast<double>(above.part), y = above.from_y + (above.to_y - above.from_y) * static_cast<double>(above.part);
            if (above.part >= 0 && last_over.part >= 0) jumps = std::max(jumps, std::hypot(x - last_x, y - last_y));
            last_behind = now, last_over = above, last_x = x, last_y = y;
        }
        check(behind > 200 && over > 200 && both == 0, "first it swims past the panes, and then over the room");
        check(fastest > 0.5 && fastest < 2.5 && jumps > 0.5 && jumps < 2.5, "slowly, and without a jump");
        const LakeLife::Over begins = LakeLife::over(storey, times, LakeLife::kPasses + LakeLife::kTurns);
        const Run& north = storey.runs.front();
        check(std::min(begins.from_x, begins.to_x) < north.from - 60 && std::max(begins.from_x, begins.to_x) > north.to + 60, "it comes through one wall and leaves through the other");
        check(LakeLife::behind(storey, times, 0).side == LakeLife::behind(storey, times, 100).side, "at one side");
        // Its shadow is where that says: none while it is behind the panes, in the middle of the room half way, and as long as it is itself
        PassingShade none, shade;
        hall.moment.shadow(storey, times, LakeLife::kPasses - 1, none);
        hall.moment.shadow(storey, times, (LakeLife::kPasses + LakeLife::kTurns + LakeLife::kLasts) / 2, shade);
        const double middle = (north.from + north.to) / 2;
        check(none.strength == 0 && shade.strength == 1, "it throws a shadow only while it is over the room");
        check(std::fabs(static_cast<double>(shade.x) - middle) < 3 && std::fabs(static_cast<double>(shade.length) - LakeLife::kLong) < 1, "half way that lies in the middle, and it is as long as what swims behind the panes");
    }
    check(LakeLife::behind(storey, 0, 10).side != LakeLife::behind(storey, 1, 10).side, "and the next time at the other");
}

}  // namespace

int main() {
    const std::vector<Mark> marks{{WallFrame::kNorth, 64, 34, Mark::kPillar}, {WallFrame::kNorth, 128, 34, Mark::kOpening}, {WallFrame::kNorth, 192, 34, Mark::kPillar}, {WallFrame::kWest, 84, 30, Mark::kPillar}};
    const Hall* const hall = Hall::of(9, false, false);
    check(hall && hall->pours && hall->draws_water && hall->moment.goes && hall->moment.shadow, "the temple has it");
    if (!hall) return result();
    check_the_floors();
    check_the_visits(*hall);
    check_the_long_hall();
    check(hall->flash == 0 && !hall->moment.in_dark, "no lightning, and no large fish behind the weed of a dark room");
    for (const bool tall : {false, true}) {
        const BuiltHall built(make_hall(8, tall));
        StoreySite site(*built.relief.walls, marks, 8);
        check_the_panes(site);
        check_the_blossoms(site.walls);
        check_the_large_one(site, *hall);
        const size_t panes = find_lake_panes(site).size();
        check(LakePanes::openings(site).size() == panes, "every arch admits daylight");
        site.is_dark = true;
        check(find_lake_panes(site).size() == panes && LakePanes::openings(site).empty(), "the same arches behind thick weed let no light fall on the floor");
    }
    return result();
}
