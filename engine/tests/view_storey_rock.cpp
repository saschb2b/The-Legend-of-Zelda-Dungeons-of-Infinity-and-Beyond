// The upper storey of Moldorm's tower (view/storey_rock.h): rows of broken blocks, each larger than the one below and by half a rock beside it, and thin veins in the
// low shelves, of which one never sees a dot. In the north they leave room for the cleft.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/camera.h"
#include "view/cells.h"
#include "view/fangs.h"
#include "view/fires.h"
#include "view/ground_styles.h"
#include "view/hall.h"
#include "view/matter.h"
#include "view/openings.h"
#include "view/paint_box.h"
#include "view/veins.h"
#include "view/wall_mass.h"
#include "view/wood_grain.h"
#include "view_test_glints.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

void check_the_rows(const StoreySite& site, const Run& run) {
    const std::vector<FangRow> rows = lay_fangs(site, run);
    check(rows.size() >= 6 && rows.front().low == 0, "rocks up to where nobody looks any more");
    if (rows.size() < 2) return;
    for (size_t number = 0; number < rows.size(); number++) {
        const FangRow& row = rows[number];
        check(!row.fangs.empty() && std::fabs(row.fangs.front().from - run.from) < 0.01 && std::fabs(row.fangs.back().to - run.to) < 0.01, "every row goes from one end of the wall to the other");
        if (number) check(row.low == rows[number - 1].high && row.high - row.low >= rows[number - 1].high - rows[number - 1].low, "each is at least as high as the one below");
        for (size_t i = 0; i < row.fangs.size(); i++) {
            const Fang& fang = row.fangs[i];
            check(fang.missing || (fang.out > 1 && fang.out <= FangRow::kMostOut), "no tip comes further in than the foot of the wall below");
            check(fang.missing || (fang.foot < fang.top - 6 && (number || fang.foot > 0)), "each hangs down, the first ones not as far as the ledge");
            if (i) check(std::fabs(fang.from - row.fangs[i - 1].to) < 0.01 && !(fang.missing && row.fangs[i - 1].missing), "side by side, and never are two missing beside each other");
        }
        // No garland: not all are alike.
        const auto [low, high] = std::minmax_element(row.fangs.begin(), row.fangs.end(), [](const Fang& a, const Fang& b) { return a.foot < b.foot; });
        if (row.fangs.size() > 4) check(high->foot - low->foot > 0.045 * (row.high - row.low), "their feet are uneven " + std::to_string(number) + " by " + std::to_string(high->foot - low->foot));
        if (!number || number > 3) continue;
        // Over the joint of two rocks hangs another one, but the cleft goes through all of them.
        const std::vector<Fang>& below = rows[number - 1].fangs;
        const std::optional<Cleft> cleft = cleft_in(site, run);
        int over = 0, joints = 0;
        for (size_t i = 1; i < below.size(); i++) {
            if (cleft && std::fabs(below[i].from - cleft->at) < 16) continue;
            double near = 1e9;
            for (size_t k = 1; k < row.fangs.size(); k++) near = std::min(near, std::fabs(row.fangs[k].from - below[i].from));
            joints++, over += near > 2;
        }
        check(over * 4 >= joints * 3, "by half a rock beside the row below");
    }
}

void check_the_doors(const Walls& walls) {
    const StoreySite site(walls, {{WallFrame::kNorth, 128, 34, Mark::kOpening}}, 0);
    for (const Run& run : site.runs) {
        const std::vector<FangRow> rows = lay_fangs(site, run);
        const bool gone = std::any_of(rows.front().fangs.begin(), rows.front().fangs.end(), [](const Fang& fang) { return fang.missing && fang.from < 136 && fang.to > 120; });
        check(gone == (run.side == WallFrame::kNorth), "nothing hangs before the head of a door");
    }
}

void check_the_veins(const StoreySite& site, const Run& run) {
    const Veins veins = lay_veins(site, run);
    const std::vector<Vein>& all = veins.pieces;
    const auto goes_on = [&](size_t i) { return i > 0 && length(all[i].from.at - all[i - 1].to.at) < 0.01; };
    for (size_t i = 0; i < all.size(); i++) {
        const Vein::End &from = all[i].from, &to = all[i].to;
        check(std::max(from.wide, to.wide) < 1.5, "thin lines");
        if (run.side == WallFrame::kNorth) {
            check(to.at.x > from.at.x && from.at.z > 0 && from.at.z < 11 && from.at.y < 2, "along the ledge, below the first shoulder");
        } else {
            check(from.at.z > 8 && from.at.z < 60 && (from.hot < 0.7 || (from.at.z > 19 && from.at.z < 48)), "only the middle of the break shines brightly");
        }
        const bool ends = i + 1 == all.size() || !goes_on(i + 1);
        bool joins = false;
        if (!goes_on(i) && from.wide >= 0.1) {
            for (size_t j = 0; j < i; j++) joins |= length(from.at - all[j].to.at) < 0.01;
        }
        check((goes_on(i) || joins || from.wide < 0.1) && (!ends || to.wide < 0.1), "each free end runs out thin");
    }
    if (veins.light.empty()) return;
    if (run.side != WallFrame::kNorth) {
        size_t starts = 0;
        for (size_t i = 0; i < all.size(); i++) starts += !goes_on(i);
        check(starts == 2 * veins.light.size(), "a branch leaves every side seam");
        for (const auto& line : veins.light) check(std::fabs(line.to.z - line.from.z) > 30, "the break runs through several beds");
    }
    const Vector there = (veins.light.front().from + veins.light.front().to) * 0.5;
    const auto much = [&](double out, double facing) { return near_veins(veins.light, there + Vector{0, out, 0}, {0, facing, 0}); };
    check(much(0.4, -1) > 0.9 && much(6, -1) < much(0.4, -1) && much(6, 1) < much(6, -1), "it is light close to one, on what looks at it");
    check(much(12, -1) < 0.1 && much(Vein::kReach + 3, -1) == 0, "almost none reaches the far edge of the stone");
}

// Whatever the lots are: from nowhere in the room one sees a dot of one, because two of them would be the eyes of an enemy. And in most rooms one sees some.
void check_what_one_sees(const Walls& walls, bool fine) {
    constexpr double kDot = 3;
    constexpr uint32_t kRooms = 14;
    const double west = walls.x() + kRim * kTile, north = walls.y() + kRim * kTile;
    const double east = std::max(walls.x() + (walls.width() - kRim) * kTile - TiltedCamera::kWidth, west), south = std::max(walls.y() + (walls.height() - kRim) * kTile - TiltedCamera::kHeight, north);
    int dots = 0, without = 0;
    std::string where;
    for (uint32_t dice = 0; dice < kRooms; dice++) {
        StoreySite site(walls, {}, 10);
        site.dice = dice * 40503u;
        site.fine = fine;
        const UpperStorey storey = build_upper_storey(site, *Hall::of(11, false, false));
        size_t seen = 0;
        for (double top = north;; top = std::min(top + 40, south)) {
            for (double left = west;; left = std::min(left + 60, east)) {
                for (const Glint& glint : glints(storey.corners, left, top)) {
                    seen++;
                    if (!glint.is_whole || glint.wide >= kDot) continue;
                    dots++, where += " " + std::to_string(dice) + " at " + std::to_string(static_cast<int>(glint.x)) + "," + std::to_string(static_cast<int>(glint.y));
                }
                if (left >= east) break;
            }
            if (top >= south) break;
        }
        without += seen == 0;
    }
    check(dots == 0, "nowhere is a dot:" + where);
    check(without * 3 <= static_cast<int>(kRooms), "in most rooms one sees some: not in " + std::to_string(without));
}

// Where those of the wall in the north come out of the ledge
std::vector<double> places_of(const StoreySite& site) {
    std::vector<double> places;
    for (const Veins::Stretch& one : lay_veins(site, site.runs.front()).light) {
        places.push_back(one.from.x);
    }
    return places;
}

void check_how_many(const Walls& walls) {
    const auto lines = [&](const std::vector<Mark>& marks, GroundStyle::Kind ground) {
        int count = 0;
        for (uint32_t dice = 0; dice < 12; dice++) {
            StoreySite site(walls, marks, 10);
            site.dice = dice * 40503u;
            site.ground = ground;
            count += static_cast<int>(places_of(site).size());
        }
        return count;
    };
    const Mark torch{WallFrame::kNorth, 90, 34, Mark::kLamp}, aside{WallFrame::kEast, 90, 34, Mark::kLamp};
    const int some = lines({}, GroundStyle::kBasalt), hot = lines({}, GroundStyle::kVeined);
    check(some >= 12 && some <= 24 && hot == some && lines({aside}, GroundStyle::kBasalt) == some, "one or two low seams, also over red ground: " + std::to_string(some) + " and " + std::to_string(hot));
    check(lines({torch}, GroundStyle::kVeined) <= 2 * 12, "and not many beside torches");
}

// A line of light over something says: here. So none is over the middle of the room, a door, a post, a lamp or a crack that the game has drawn there.
void check_that_they_say_nothing(const Walls& walls) {
    const double middle = walls.x() + walls.width() * kTile / 2.0;
    int lines = 0;
    for (uint32_t dice = 0; dice < 40; dice++) {
        StoreySite site(walls, {{WallFrame::kNorth, middle, 34, Mark::kOpening}, {WallFrame::kNorth, middle + 52, 34, Mark::kLamp}}, 10);
        site.cracks.push_back({WallFrame::kNorth, middle - 60, 34, Mark::kNothing});
        site.dice = dice * 40503u;
        for (const Veins::Stretch& one : lay_veins(site, site.runs.front()).light) {
            const double x = one.from.x;
            check(std::fabs(x - middle) >= 26 && std::fabs(x - middle - 52) >= 14 && std::fabs(x - middle + 60) >= 18, "none is over what is below it");
            lines++;
        }
    }
    check(lines > 20, "and there are some all the same " + std::to_string(lines));
    StoreySite full(walls, {}, 10);
    const Run& run = full.runs.front();
    for (double x = run.from; x <= run.to; x += kTile) full.taken.push_back({run.side, x, run.at, Mark::kNothing});
    check(places_of(full).empty(), "when no part of the wall is bare nothing lights it");
}

// Two rocks that lean away from each other by as much, side by side, are one thing with two wings.
void check_that_none_has_wings(const Walls& walls) {
    for (uint32_t dice = 0; dice < 40; dice++) {
        StoreySite site(walls, {}, 10);
        site.dice = dice * 40503u;
        for (const Run& run : site.runs) {
            const std::vector<FangRow> rows = lay_fangs(site, run);
            for (size_t number = 0; number < 3; number++) {
                const double high = rows[number].high - rows[number].low;
                const std::vector<Fang>& fangs = rows[number].fangs;
                for (size_t i = 2; i + 1 < fangs.size(); i++) {
                    const Fang &a = fangs[i - 1], &b = fangs[i];
                    const bool alike = !a.missing && !b.missing && std::fabs((a.to - a.from) - (b.to - b.from)) < 2 && std::fabs(a.top - b.top) < 0.05 * high;
                    check(!alike || a.slant * b.slant >= 0 || std::fabs(a.slant) < 0.04 * high || std::fabs(a.slant + b.slant) > 0.1 * high, "no two rocks mirror each other");
                }
            }
        }
    }
}

// Nobody has built it, so it is not in the middle of its wall, and it says nothing of what is there.
void check_the_cleft(const Walls& walls) {
    int left = 0, right = 0;
    for (uint32_t dice = 0; dice < 40; dice++) {
        StoreySite site(walls, {{WallFrame::kNorth, 128, 34, Mark::kOpening}, {WallFrame::kNorth, 66, 34, Mark::kLamp}}, 10);
        site.dice = dice * 40503u;
        const Run& run = site.runs.front();
        const std::optional<Cleft> cleft = find_cleft(site);
        if (!cleft) return check(false, "there is one");
        const double part = (cleft->at - run.from) / (run.to - run.from);
        left += part < 0.5, right += part > 0.5;
        check(cleft->across == run.at && part > 0.19 && part < 0.81 && std::fabs(part - 0.5) > 0.09, "it is in the wall in the north, and not in its middle");
        check(std::fabs(cleft->at - 128) > 30 && std::fabs(cleft->at - 66) > 18, "nor beside a door or a lamp");
        const auto [low, high] = cleft->edges(Cleft::kFoot);
        const auto [west, east] = cleft->edges(40);
        check(high - low > 0.9 && high - low < 3.1 && east - west > 14 && east - west < 18, "it is narrow on the ledge and wide above that");
        // It goes on without a step, no rock is before it, and it ends where it is dark.
        const std::vector<FangRow> rows = lay_fangs(site, run);
        bool is_open = true;
        double step = 0;
        for (double up = Cleft::kFoot; up < Cleft::kTop; up += 0.5) {
            const auto [from, to] = cleft->edges(up);
            const auto [next_from, next_to] = cleft->edges(up + 0.5);
            step = std::max({step, std::fabs(next_from - from), std::fabs(next_to - to)});
            if (up > 44) is_open = is_open && to - from > 14 && to - from < 28;
        }
        check(is_open && step < 0.8, "it is as wide as further up, and nothing of its edges jumps: " + std::to_string(step));
        for (const FangRow& row : rows) {
            if (row.low >= Cleft::kTop) break;
            const auto [from, to] = cleft->edges(row.high);
            for (const Fang& fang : row.fangs) is_open = is_open && (fang.missing || fang.from >= to - 0.1 || fang.to <= from + 0.1);
        }
        check(is_open, "the rows leave it open");
        check(Cleft::light(40) == 1 && Cleft::light(90) < 0.6 && Cleft::light(Cleft::kTop) == 0, "and further up its light gets less until it is as black as the rest");
        for (const Veins::Stretch& one : lay_veins(site, run).light) {
            const auto [from, to] = cleft->edges(std::min(one.from.z, Cleft::kTop));
            check(one.from.z >= Cleft::kTop || one.from.x < from - 3 || one.from.x > to + 3, "and none of the veins is in it");
        }
        // The light comes in right there, and in a dark room nothing does.
        const Hall& hall = *Hall::of(11, false, false);
        const std::vector<UpperStorey::Opening> lit = hall.opens(site);
        check(lit.size() == 1 && lit[0].at == cleft->at && lit[0].across == cleft->across && std::fabs(lit[0].foot - site.walls.base() - site.walls.high() - Cleft::kFoot) < 0.01 && lit[0].outside, "its light falls through it");
        check(opening_of(hall.windows) && opening_of(hall.windows)->by_storey && std::fabs(lit[0].foot + lit[0].high - site.walls.base() - site.walls.high() - Cleft::top_of_light()) < 0.01, "and has its size");
        const auto snow = [&] {
            int count = 0;
            for (const Corner& corner : build_upper_storey(site, hall).corners) count += static_cast<int>(corner.colour >> 24 & 31) == Matter::kSand;
            return count;
        };
        check(snow() > 60, "snow has blown in");
        site.is_dark = true;
        check(hall.opens(site).empty() && snow() == 0, "in a dark room it is as black as the rock");
        check(find_cleft(site)->at == cleft->at, "and in the same place");
    }
    check(left > 5 && right > 5, "it is on either side");
}

// The middle of a wall need not be the middle of the room. Keep both clear even when a recess cuts the north wall short.
void check_a_short_wall(const Walls& walls) {
    const double middle = walls.x() + walls.width() * kTile / 2.0;
    StoreySite site(walls, {}, 10);
    site.runs = {{WallFrame::kNorth, 34, middle - 104, middle + 56}};
    for (uint32_t dice = 0; dice < 40; dice++) {
        site.dice = dice * 40503u;
        const auto cleft = find_cleft(site);
        check(cleft && std::fabs(cleft->at - middle) >= 24, "no light on the axis of the room even on a shorter wall");
    }
    site.cracks.push_back({WallFrame::kNorth, middle - 56, 34, Mark::kNothing});
    site.marks.push_back({WallFrame::kNorth, middle + 24, 34, Mark::kPillar});
    check(!find_cleft(site), "leave the wall whole when the only gaps would light a crack or a post");
}

void check_the_light(const StoreySite& site) {
    const UpperStorey storey = build_upper_storey(site, *Hall::of(11, false, false));
    int lit = 0, low = 0;
    for (size_t i = static_cast<size_t>(storey.mass) * 4; i < storey.corners.size(); i++) {
        const Corner& corner = storey.corners[i];
        const bool vein = static_cast<int>(corner.colour >> 24 & 31) == Matter::kFire;
        lit += WoodGrain::is_told(corner);
        low += (vein || WoodGrain::is_told(corner)) && static_cast<double>(corner.z) < storey.crown - 0.01;
    }
    check(lit > 200, "the rock beside them has their light");
    check(low == 0, "and nothing below the ledge");
    check(storey.quads - storey.mass < (site.fine ? 3600 : 1900), "it is made of a few faces");
}

// Where the floor ends further in one looks on the rock that the room is broken out of.
void check_what_is_around(const Walls& walls) {
    StoreySite site(walls, {}, 10);
    const auto lay = [&](bool fine) {
        site.fine = fine;
        std::vector<Corner> around;
        for (int part = 0; Hall::of(11, false, false)->surround(site, part, around); part++) {}
        double least = 1e9, most = -1e9;
        bool shaded = false, bare = false;
        for (const Corner& corner : around) {
            if (static_cast<int>(corner.colour >> 24 & 31) == Matter::kShade) shaded = true;
            else if (shaded) bare = true;
            least = std::min(least, static_cast<double>(corner.z));
            most = std::max(most, static_cast<double>(corner.z));
        }
        check(shaded && !bare, "shade lies over every edge, even where it crosses into another band");
        check(most - least > 13 && most - least < 18 && most == WallMass(walls).top(), "the shelves descend from the wall into the dark");
        return around.size();
    };
    const size_t high = lay(true), low = lay(false);
    check(high > low && low > 160, "the broad steps remain when their narrow rims are left out");
}

// One source over the rug. It lies in the glass and keeps clear of the middle of the room and the cleft.
void check_stall(const Walls& walls) {
    StoreySite site(walls, {}, 10);
    const double middle = walls.x() + walls.width() * kTile / 2.0;
    RoomFire stall{RoomFire::kStall, walls.base() < 0, middle, walls.y() + walls.height() * kTile / 2.0, walls.base(), 0};
    const Hall& hall = *Hall::of(11, false, false);
    hall.hang(site, stall);
    const Lamp lamp = stall.lamp();
    check(site.marks.size() == 1 && site.marks.front().what == Mark::kStall && std::fabs(lamp.x - middle) >= kBesideAxis, "the lamp hangs to one side of the seller");
    const auto cleft = find_cleft(site);
    check(!cleft || std::fabs(cleft->at - lamp.x) >= 20, "a lamp is never in the shaft");
    const UpperStorey rock = build_upper_storey(site, hall);
    int near = 0;
    for (const Corner& corner : rock.corners) {
        if ((corner.colour >> 24 & 31) != Matter::kFire) continue;
        near += std::hypot(corner.x - lamp.x, corner.y - lamp.y) < 3 && std::fabs(corner.z - lamp.z) < 4;
    }
    check(near > 8, "the light comes from inside the glass");
    if (site.marks.empty()) return;
    TiltedCamera camera;
    camera.aim(1);
    camera.look_at(middle - TiltedCamera::kWidth / 2, walls.y() + kRim * kTile);
    const double rim = camera.project(lamp.x, site.marks.front().across, walls.base() + walls.high()).y;
    check(camera.project(lamp.x, lamp.y, lamp.z - 5).y < rim - 2, "the foot of the lantern clears the north wall in the picture");
}

// The pulse of the mountain. How bright a vein is at a row of the room, so many steps after he has come there, or after the worm has died
float light_at(int steps, int boss_gone, double row, float calm = 1) { return Hall::of(11, false, false)->glow.beats({steps, calm, boss_gone}).at(row); }

void check_the_pulse() {
    constexpr int kPeriod = 420;
    float least = 9, most = 0, jump = 0;
    int bright = 0, north = 0, south = 0;
    for (int step = 0; step < kPeriod; step++) {
        const float now = light_at(step, -1, 0), next = light_at(step + 1, -1, 0);
        least = std::min(least, now), most = std::max(most, now), jump = std::max(jump, std::fabs(next - now)), bright += now > 0.21f;
        if (now > light_at(north, -1, 0)) north = step;
        if (light_at(step, -1, 200) > light_at(south, -1, 200)) south = step;
    }
    check(std::fabs(least - 0.2f) < 0.001f && std::fabs(most - 1) < 0.001f && jump < 0.04f, "at rest a fifth of the light is there, all of it in the middle of a beat, and it comes and goes softly");
    check(bright > 110 && bright < 155, "two and a half seconds in one place");
    const auto wave = Hall::of(11, false, false)->glow.beats({north + 48, 1, -1});
    check(wave.at(25, 0) > 0.99f && wave.at(0, 0) < 0.7f && wave.at(50, 0) < 0.3f, "a crest moves east along one seam");
    check(std::abs((south - north + kPeriod) % kPeriod - 160) < 4, "it runs to the south");
    check(std::fabs(light_at(180, -1, 0) - 0.2f) < 0.001f && std::fabs(light_at(150, -1, 0) - 0.2f) < 0.001f && light_at(235, -1, 0) > 0.95f, "the first one begins three seconds after he has come");
    check(std::fabs(light_at(235, -1, 0, 0) - 0.2f) < 0.001f, "while somebody fights it stands still at rest");
    // The last beat, also in the south of the largest room
    for (const double row : {0.0, 60.0, 200.0, 420.0}) {
        float once = 0, last = 0.2f, step_most = 0;
        for (int gone = 0; gone < 3000; gone++) {
            const float now = light_at(777, gone, row);
            once = std::max(once, now), step_most = std::max(step_most, std::fabs(now - last)), last = now;
        }
        check(once < 0.6f && (row > 100 || once > 0.45f) && step_most < 0.02f && last == 0, "when the worm is dead it beats once more, faintly, and then no longer");
    }
}

}  // namespace

int main() {
    check_the_pulse();
    const BuiltHall corner(make_corner_hall(false));
    check_what_is_around(*corner.relief.walls);
    const BuiltHall recess(make_recess_hall());
    for (const BuiltHall* const built : {&corner, &recess}) check_what_one_sees(*built->relief.walls, true);
    const BuiltHall hall(make_hall(0, false)), tall(make_hall(0, true));
    for (const BuiltHall* const built : {&hall, &tall}) {
        for (const uint32_t dice : {0u, 7u, 40961u, 12345u}) {
            for (const bool fine : {true, false}) {
                StoreySite site(*built->relief.walls, {}, 0);
                site.dice = dice;
                site.fine = fine;
                for (const Run& run : site.runs) check_the_rows(site, run), check_the_veins(site, run);
                check_the_light(site);
            }
        }
        check_stall(*built->relief.walls);
        check_the_doors(*built->relief.walls);
        check_how_many(*built->relief.walls);
        check_that_they_say_nothing(*built->relief.walls);
        check_that_none_has_wings(*built->relief.walls);
        for (const bool fine : {true, false}) check_what_one_sees(*built->relief.walls, fine);
        check_the_cleft(*built->relief.walls);
        check_a_short_wall(*built->relief.walls);
    }
    return result();
}
