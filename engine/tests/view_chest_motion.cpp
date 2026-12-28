// How a chest opens (view/chest_motion.h): the hasp first, then the heavy lid, which comes back a little from its end, and the hasp swings on until it is calm.
// Its pieces fit together in every step (view/chest.h), and what was in it comes out behind the front of the box, past the lid (view/chest_finds.h). No game, no window.
#include "view/chest_motion.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "tests/system_checks.h"
#include "view/all_around.h"
#include "view/camera.h"
#include "view/chest_finds.h"
#include "view/figures.h"
#include "view/glows.h"
#include "view/solid_things.h"
#include "view/turn.h"

#include "tests/model_pack.h"

using namespace beyond;

namespace {

constexpr double kDegree = 3.14159265 / 180, kSecond = 60;
constexpr int kFindGone = 95;  // So many steps after the opening what was in it is no longer to be seen.

std::string in_degrees(double angle) { return std::to_string(std::lround(angle / kDegree)) + " degrees"; }

// The first step in which the lid is at its end
int arrival_of(const ChestKind& kind) {
    const double open = open_of(kind);
    int step = 0;
    while (step < kChestCalm && pose_of(kind, step).lid < open - 1e-9) step++;
    return step;
}

void test_lid(const ChestKind& kind) {
    const std::string who = std::string(kind.sprite) + ": ";
    const double open = open_of(kind);
    check(pose_of(kind, 0).lid == 0 && pose_of(kind, 0).is_calm(), who + "a shut one is shut");
    const ChestPose end = pose_of(kind, kChestCalm), later = pose_of(kind, 1e6);
    check(end.lid == open && end.is_calm() && later.lid == open && later.is_calm(), who + "in the end it is open, and all of it hangs still");
    // What comes out of it is up after 32 steps.
    double most = 0, back = open, jump = 0;
    int there = -1;
    for (int step = 0; step <= kChestCalm; step++) {
        const double lid = pose_of(kind, step).lid;
        if (step) jump = std::max(jump, std::fabs(lid - pose_of(kind, step - 1).lid));
        most = std::max(most, lid);
        if (there < 0 && lid > 0.98 * open) there = step;
        if (there >= 0) back = std::min(back, lid);
    }
    check(there > 0 && there <= 19, who + "it is open after " + std::to_string(there) + " steps");
    check(jump < 22 * kDegree, who + "it goes at most " + in_degrees(jump) + " in one step");
    if (kind.is_present) return check(pose_of(kind, 4).lid > open / 2, who + "its lid of paper is light");
    check(most <= open + 1e-9, who + "it does not go beyond its end");
    check(pose_of(kind, there / 2).lid < 0.25 * open, who + "it is heavy: after half of that time it has gone " + in_degrees(pose_of(kind, there / 2).lid));
    check(open - back > 2 * kDegree && open - back < 9 * kDegree, who + "it comes back by " + in_degrees(open - back));
    check(pose_of(kind, there + 16).lid == open, who + "and then lies there");
}

void test_irons(const ChestKind& kind) {
    const std::string who = std::string(kind.sprite) + ": ";
    const int there = arrival_of(kind);
    if (kind.is_present) {
        bool hangs = false;
        for (int step = 0; step <= kChestCalm; step++) hangs = hangs || !pose_of(kind, step).is_calm();
        return check(!hangs, who + "nothing hangs on it");
    }
    check(pose_of(kind, 2).lid == 0 && pose_of(kind, 2).hasp > 15 * kDegree, who + "the hasp is up before the lid moves");
    double before = 0, inside = 0, seen = 0, late = 0, most_later = 0, jump = 0;
    bool strikes = false, is_early = false;
    for (int step = 0; step <= kChestCalm; step++) {
        const ChestPose pose = pose_of(kind, step);
        if (step) jump = std::max(jump, std::fabs(pose.hasp - pose_of(kind, step - 1).hasp));
        if (step >= there) before = std::max(before, pose.hasp);
        if (step >= there + 12) most_later = std::max(most_later, pose.hasp);
        inside = std::min(inside, pose.hasp);
        if (step >= kFindGone) seen = std::max(seen, std::fabs(pose.hasp));
        if (step >= there + 3.2 * kSecond) late = std::max(late, std::fabs(pose.hasp));
        strikes = strikes || pose.handles[0] < 0 || pose.handles[1] < 0;
        is_early = is_early || (step < there && (pose.handles[0] > 0 || pose.handles[1] > 0));
    }
    check(before > 30 * kDegree && before < 65 * kDegree, who + "when the lid is there it swings by " + in_degrees(before));
    check(inside > -11.1 * kDegree, who + "it does not go through the edge of the lid behind it");
    check(most_later > 15 * kDegree && most_later < 0.85 * before, who + "it comes back, less far: " + in_degrees(most_later));
    check(seen > 8 * kDegree, who + "one still sees it swing when what was in the chest has gone, by " + in_degrees(seen));
    check(late < 3 * kDegree, who + "after a good three seconds it is calm, and moves by " + in_degrees(late));
    check(jump < 18 * kDegree, who + "it goes at most " + in_degrees(jump) + " in one step");
    const ChestPose last = pose_of(kind, kChestCalm - 1);
    check(std::fabs(last.hasp) < 0.2 * kDegree && last.handles[0] == 0 && last.handles[1] == 0, who + "nothing jumps when it is calm");
    double knocked = 0;
    for (int step = there; step < there + 30; step++) knocked = std::max(knocked, pose_of(kind, step).handles[0]);
    check(!strikes && !is_early && knocked > 4 * kDegree && knocked < 15 * kDegree, who + "the handles rattle when the lid is there, by " + in_degrees(knocked));
    // Between two steps it is on its way.
    const double half = pose_of(kind, there - 0.5).lid;
    check(half > pose_of(kind, there - 1).lid && half < pose_of(kind, there).lid, who + "a picture between two steps shows it between them");
}

// Every face belongs to one piece, and they lie one behind the other in every list.
void test_pieces(const ChestKind& kind, bool fine) {
    const std::string who = std::string(kind.sprite) + (fine ? "" : " as a simple shape") + (AllAround::is_on() ? " from all sides: " : ": ");
    const Vector east{1, 0, 0}, south{0, 1, 0};
    for (const double open : {0.0, 0.05, 0.5, 1.0}) for (const ChestPieces::Eye eye : {ChestPieces::kOver, ChestPieces::kInWest, ChestPieces::kInEast}) {
        ShapeFaces faces;
        const ChestPieces pieces = add_chest(kind, open, faces, fine, eye);
        const auto is_whole = [](const ChestPieces::Block (&blocks)[ChestPieces::kPieces], const std::vector<Corner>& list, const ChestPieces::Piece (&order)[ChestPieces::kPieces]) {
            uint32_t next = 0;
            for (const ChestPieces::Piece piece : order) {
                if (blocks[piece].count == 0) continue;
                if (blocks[piece].from != next) return false;
                next += blocks[piece].count;
            }
            return next == list.size() / 4;
        };
        const std::string how = who + "open by " + std::to_string(std::lround(100 * open)) + " of 100" + (eye == ChestPieces::kOver ? ", " : eye == ChestPieces::kInWest ? " from the west, " : " from the east, ");
        const auto& order = ChestPieces::kSeenOrder[eye];
        check(is_whole(pieces.seen, faces.seen, order) && is_whole(pieces.behind, faces.behind, order) && is_whole(pieces.mirrored, faces.mirrored, ChestPieces::kMirroredOrder), how + "each piece is one block");
        if (kind.is_present) continue;
        // The hasp hangs down from its hinge, which goes with the lid.
        ShapeFaces shut;
        const ChestPieces before = add_chest(kind, 0, shut, fine);
        const Vector around = pieces.hinges[ChestPieces::kLid], was = before.hinges[ChestPieces::kHasp], is = pieces.hinges[ChestPieces::kHasp];
        const Vector goes = around + turned(was - around, turn_around(east, open_of(kind) * open));
        check(std::hypot(goes.y - is.y, goes.z - is.z) < 0.13 * kind.deep, how + "the hasp hangs at the edge of the lid");
        const ChestPieces::Block& hasp = pieces.seen[ChestPieces::kHasp];
        check(hasp.count > 0, how + "one sees the hasp");
        double top = -100, low = 100;
        for (size_t i = 4 * hasp.from; i < 4 * (hasp.from + hasp.count); i++) top = std::max<double>(top, faces.seen[i].z), low = std::min<double>(low, faces.seen[i].z);
        check(top < is.z + 1 && low < is.z - 0.15 * kind.high, how + "straight down");
        // What hangs there turns away from the chest around its own pin.
        const auto reaches = [&](ChestPieces::Piece piece, const Turn& turn, const Vector& way) {
            double most = -100;
            for (const bool behind : {false, true}) {
                const ChestPieces::Block& block = (behind ? pieces.behind : pieces.seen)[piece];
                for (size_t i = 4 * block.from; i < 4 * (block.from + block.count); i++) {
                    const Corner& corner = (behind ? faces.behind : faces.seen)[i];
                    const Vector at = pieces.hinges[piece] + turned(Vector{corner.x, corner.y, corner.z} - pieces.hinges[piece], turn);
                    most = std::max(most, at.x * way.x + at.y * way.y + at.z * way.z);
                }
            }
            return most;
        };
        const auto swings = [&](ChestPieces::Piece piece, const Turn& turn, const Vector& way) { return reaches(piece, turn, way) - reaches(piece, {}, way); };
        const double west = swings(ChestPieces::kWestHandle, turn_around(south, 0.4), {-1, 0, 0}), to_east = swings(ChestPieces::kEastHandle, turn_around(south, -0.4), east);
        check(west > 0.4 && std::fabs(west - to_east) < 0.01, how + "a handle swings away from its side, by " + std::to_string(west));
        check(swings(ChestPieces::kHasp, turn_around(east, 0.6), south) > 1, how + "the hasp swings to the front");
    }
}

// The game puts it so many rows behind the foot of a chest that stands at 80.
double place_of_find(int kind) { return kChestTable[kind].wide > 20 ? 62 : 74; }

// So many steps after the game has opened it: the chest, and what rises out of it as the game has it, with so many rows of pixels
std::vector<Stand> in_room(int kind, int since, double tall = 16) {
    std::vector<Stand> stands(2);
    Stand &chest = stands[0], &find = stands[1];
    chest.instance = 1, chest.chest = kind, chest.opened = since, chest.casts = true;
    chest.middle = 100, chest.spot.foot = chest.spot.y = 80;
    find.instance = 2, find.rises = 0.25 * std::min(since, 32), find.rows = tall, find.level = 9;
    find.middle = 100, find.spot.y = find.spot.foot = place_of_find(kind);
    return stands;
}

// Where today's picture shows a row of its picture
double seen_at(const TiltedCamera& camera, const Stand& find, double row) {
    const TiltedCamera::Point foot = camera.project(find.middle, find.spot.y, find.spot.z);
    return foot.y - (find.spot.foot - row) * foot.size;
}

// How high the lid is over the middle of the box when it has turned so far, from its hollow side
double lid_over(const ChestKind& kind, double lid) {
    return kind.high - 0.5 + (lid < 1.4 ? kind.deep / 2.0 * std::tan(lid) : 100);
}

void check_find(bool right, const std::string& what) {
    if (!right) check(false, what);
}

// From today's camera: no row of it is where the game's rules or the chest do not allow it.
void test_find(int kind, double tall) {
    const ChestKind& chest = kChestTable[kind];
    const std::string who = std::string(chest.sprite) + ", " + std::to_string(std::lround(tall)) + " rows: ";
    TiltedCamera camera;
    camera.aim(0);
    const ChestMouth mouth = mouth_of(chest);
    const double rim = camera.project(100, 80 + mouth.front, mouth.high).y;
    double lid_top = 1000;
    for (double back = 0; back <= chest.deep; back += 0.25) {
        const double part = 2 * back / chest.deep - 1, high = chest.is_present ? chest.high : mouth.high + (chest.high - mouth.high) * std::sqrt(std::max(1 - part * part, 0.0));
        lid_top = std::min(lid_top, camera.project(100, 80 - back, high).y);
    }
    double before = 1000, most = 0;
    int between = 0, hidden = 0, behind = 0;
    for (int step = 1; step <= kChestCalm + 5; step++) {
        std::vector<Stand> stands = in_room(kind, step, tall);
        const double game = place_of_find(kind) - stands[1].rises;  // its lowest row as the game has it
        raise_finds(stands, camera);
        const Stand &box = stands[0], &find = stands[1];
        const std::string how = who + "step " + std::to_string(step) + ", ";
        const ChestFind inside = find_in(chest, step);
        const bool is_below = stands.size() == 3;
        const double lowest = seen_at(camera, find, game), top = seen_at(camera, find, game - tall);
        if (step > 1) most = std::max(most, before - lowest);
        check_find(lowest < before + 1e-9, how + "it only rises");
        before = lowest;
        check_find(step < 32 || lowest == seen_at(camera, in_room(kind, step, tall)[1], game), how + "at the top it is where the game has it, in the same step");
        if (inside.is_hidden) {
            hidden++;
            check_find(find.blinks && !find.casts && !is_below, how + "one does not see it while the chest is shut");
            continue;
        }
        check_find(!find.blinks, how + "one sees it");
        check_find(box.find == find.instance, how + "the chest knows what comes out of it");
        if (inside.risen <= 0) check_find(top > lid_top + 0.5, how + "it does not look out over the lid, " + std::to_string(top) + " of " + std::to_string(lid_top));
        if (inside.risen < 1) check_find(std::fabs(seen_at(camera, find, find.ends) - rim) < 0.01, how + "the front of the box hides what is below its edge");
        const bool is_held = find.level == box.level && box.spot.order < find.spot.order && find.spot.order < box.spot.order + 1;
        behind += is_held;
        check_find(is_held == (inside.risen < 1), how + "until it is up it is behind who stands there");
        check_find(is_held || find.level == 9, how + "and then over all, as in the game");
        between += is_below;
        check_find(is_below == inside.is_below, how + "it is between the box and the lid as long as that is over it");
        check_find(box.shows == (is_below ? Stand::kBox : Stand::kWhole), how + "the chest is there");
        if (!is_below) continue;
        const Stand& lid = stands[2];
        check_find(find.level == lid.level && find.spot.order < lid.spot.order && lid.shows == Stand::kLid && box.casts && !lid.casts, how + "the box, the find and the lid");
    }
    check(most < (tall > 20 ? 3.6 : 2.6), who + "it goes at most " + std::to_string(most) + " pixels in one step");
    check(between > (chest.is_present ? 1 : 4) && between < 16, who + "for " + std::to_string(between) + " steps the lid is over it");
    check(behind > between && behind < 24, who + "for " + std::to_string(behind) + " steps it is on its way");
    check(chest.is_present ? hidden < 3 : hidden > 0 && hidden < 8, who + "for " + std::to_string(hidden) + " steps nobody sees into it");
}

// Where an upright picture shows this row of it above its middle, and how far away that is
struct Seen {
    double row, far;
};
Seen seen_on(const Matrix& place, const TiltedCamera& camera, double middle, double row) {
    const Matrix all = place * camera.projection();
    const auto to = [&](int i) { return static_cast<double>(all.at[i]) * middle + static_cast<double>(all.at[4 + i]) * row + static_cast<double>(all.at[12 + i]); };
    const TiltedCamera::Depths depths = TiltedCamera::depths();
    return {to(1) / to(3), static_cast<double>(depths.at[0]) / (to(2) / to(3) / 2 + 0.5 + static_cast<double>(depths.at[1]))};
}

// So much further away than the find is the light that comes up in the chest, at the same place of the picture, and at least that
double light_behind(const ChestKind& kind, const TiltedCamera& camera, const Stand& chest, const Stand& find) {
    Glow light;
    light.shape = Glow::kRise;
    light.at = {static_cast<float>(chest.middle), static_cast<float>(chest.spot.y - kind.deep / 2.0), static_cast<float>(mouth_of(kind).high)};
    const Form form{};
    Stand body = chest;
    body.form = &form;
    const Matrix of_light = Glows::place_of(camera, light, body, &find, Glows::kOver), of_find = camera.standing(find.spot, find.middle, Figures::before_of(find));
    double least = 100;
    for (const double up : {0.0, 8.0, 16.0}) {
        const Seen seen = seen_on(of_find, camera, find.middle, find.spot.foot - up);
        const bool rises = seen_on(of_light, camera, find.middle, 1).row > seen_on(of_light, camera, find.middle, 0).row;
        double low = static_cast<double>(light.at.y) - 60, high = low + 120;
        for (int i = 0; i < 40; i++) {
            const double half = (low + high) / 2;
            ((seen_on(of_light, camera, find.middle, half).row < seen.row) == rises ? low : high) = half;
        }
        least = std::min(least, seen_on(of_light, camera, find.middle, low).far - seen.far);
    }
    return least;
}

// So far from where they meet the floor the rays behind what comes out of it end, in pixels of the picture
double rays_end(const TiltedCamera& camera, const Stand& chest, const Stand& find) {
    Glow rays;
    rays.shape = Glow::kRays, rays.wide = 80, rays.over = 9;
    rays.at = {static_cast<float>(find.middle), static_cast<float>(find.spot.foot), 0};
    const double row = find.spot.foot + static_cast<double>(Glows::floor_under(camera, rays, find.spot, chest.spot.z) * rays.wide - rays.over);
    const Matrix all = camera.standing(find.spot, find.middle) * camera.projection();
    const auto to = [&](int i) { return static_cast<double>(all.at[i]) * find.middle + static_cast<double>(all.at[4 + i]) * row + static_cast<double>(all.at[12 + i]); };
    return std::fabs((1 + to(1) / to(3)) / 2 * camera.height() - camera.project(find.middle, find.spot.y, chest.spot.z).y);
}

// An eye that goes around sees it where it stands.
void test_find_around(int kind, double tall, double turn, double down) {
    const ChestKind& chest = kChestTable[kind];
    const std::string who = std::string(chest.sprite) + ", " + std::to_string(std::lround(tall)) + " rows, from " + std::to_string(std::lround(turn)) + " degrees and " + std::to_string(std::lround(down)) + " down: ";
    TiltedCamera camera;
    TiltedCamera::Follow eye;
    eye.x = 100, eye.y = 80, eye.turn = turn, eye.down = down;
    camera.take(eye);
    const ChestMouth mouth = mouth_of(chest);
    const double row = 1 / std::max(camera.sine(), 0.3), angle = turn * kDegree;
    double before = -100;
    for (int step = 1; step < kChestCalm; step++) {
        std::vector<Stand> stands = in_room(kind, step, tall);
        const double lowest = place_of_find(kind) - stands[1].rises;
        raise_finds(stands, camera);
        const Stand &box = stands[0], &find = stands[1];
        const std::string how = who + "step " + std::to_string(step) + ", ";
        const ChestFind inside = find_in(chest, step);
        const double foot = find.spot.z + (find.spot.foot - lowest) * row, top = foot + tall * row, lid = pose_of(chest, step).lid;
        check_find(stands.size() == 2 && box.shows == Stand::kWhole && find.level == 9 && find.blinks == inside.is_hidden, how + "depths do the rest");
        check_find(std::fabs(box.spot.y - find.spot.y - chest.deep / 2.0) < 0.01, how + "it stands in the middle of the chest");
        const double behind = light_behind(chest, camera, box, find);
        check_find(behind > 0.1 && behind < 1, how + "the light in there is right behind it, by " + std::to_string(behind));
        check_find(rays_end(camera, box, find) < 0.1, how + "its rays end where the floor is, not " + std::to_string(rays_end(camera, box, find)) + " beside that");
        check_find(top < lid_over(chest, lid), how + "it is below the lid, not at " + std::to_string(top) + " of " + std::to_string(lid_over(chest, lid)));
        if (inside.risen <= 0 && lid < 0.4 && !chest.is_present) {  // so are its corners, which are further back and further forward there
            const double end = std::min(8.0, find.room.below) * std::fabs(std::sin(angle)) + Stand::Room::kNearer * std::fabs(std::cos(angle)), round = std::sqrt(std::max(1 - end * end * 4 / (chest.deep * chest.deep), 0.0));
            check_find(top < mouth.high + (chest.high - mouth.high) * round, how + "and its corners, too");
        }
        check_find(foot > before - 1e-9 && (step < 32 || std::fabs(foot - mouth.high - 1) < 0.01), how + "it rises to just over the rim");
        before = foot;
        // What is lower than the rim is in the box: neither end of it looks out.
        const double at_rim = find.spot.z + (find.spot.foot - find.ends) * row, below = find.room.below;
        const double across = below * std::fabs(std::cos(angle)) + Stand::Room::kNearer * std::fabs(std::sin(angle)), along = below * std::fabs(std::sin(angle)) + Stand::Room::kNearer * std::fabs(std::cos(angle));
        check_find(std::fabs(at_rim - mouth.high) < 0.01 && across < chest.wide / 2.0 && along < chest.deep / 2.0, how + "nothing looks out of the box");
        check_find(across > chest.wide / 2.0 - 0.5 || along > chest.deep / 2.0 - 0.5, how + "no more is missing than has to be");
        // Above that it is in the lid, until that has gone by.
        check_find(inside.risen > 0 || find.room.above == below, how + "nor out of the lid");
        check_find(inside.risen < 0.5 || find.room.above >= 8, how + "and then all of it is there");
    }
}

// How far away for its depth a point of the chest in his hands is that has this place from its foot, and where the picture shows it (Standing::room_of)
Seen seen_of(const ChestKind& kind, const Stand& chest, const TiltedCamera& camera, const Vector& from) {
    const Vector up = SolidThings::leaning(camera) * (chest.spot.foot - chest.top) + SolidThings::in_hands(chest, -kind.deep / 2.0, camera), foot{0, chest.spot.y, chest.spot.z};
    const Vector corner = foot + up + Vector{chest.left, 0, 0}, at = foot + up + from + Vector{chest.middle, 0, 0};
    Matrix view = camera.ground();
    const auto far = [&](const Vector& one) { return one.x * static_cast<double>(view.at[2]) + one.y * static_cast<double>(view.at[6]) + one.z * static_cast<double>(view.at[10]) + static_cast<double>(view.at[14]); };
    const double by = SolidThings::nearer_in_hands(chest, -kind.deep / 2.0, kind.high, camera);
    view.at[15] = static_cast<float>(1 + by / (far(corner) - by));
    const Matrix all = view * camera.projection();
    const auto to = [&](int i) { return static_cast<double>(all.at[i]) * at.x + static_cast<double>(all.at[4 + i]) * at.y + static_cast<double>(all.at[8 + i]) * at.z + static_cast<double>(all.at[12 + i]); };
    const TiltedCamera::Depths depths = TiltedCamera::depths();
    return {to(1) / to(3), static_cast<double>(depths.at[0]) / (to(2) / to(3) / 2 + 0.5 + static_cast<double>(depths.at[1]))};
}

// So much nearer than that point is what comes out of it, at the same place of the picture
double before_point(const TiltedCamera& camera, const Stand& find, const Seen& point) {
    const Matrix place = camera.standing(find.spot, find.middle, Figures::before_of(find));
    const bool rises = seen_on(place, camera, find.middle, 1).row > seen_on(place, camera, find.middle, 0).row;
    double low = find.spot.foot - 80, high = find.spot.foot + 80;
    for (int i = 0; i < 40; i++) {
        const double half = (low + high) / 2;
        ((seen_on(place, camera, find.middle, half).row < point.row) == rises ? low : high) = half;
    }
    return point.far - seen_on(place, camera, find.middle, low).far;
}

// He holds up a chest that he has bought. For such an eye it is over his head and no longer where it stood, and what comes out of it comes out there.
void test_held(int kind) {
    constexpr double kUp = 19;  // rows over his foot
    const ChestKind& chest = kChestTable[kind];
    const std::string who = std::string(chest.sprite) + " in his hands: ";
    for (const double turn : {0.0, 90.0, 180.0, 215.0}) {
        TiltedCamera camera;
        TiltedCamera::Follow eye;
        eye.x = 100, eye.y = 80, eye.turn = turn, eye.down = 14;
        camera.take(eye);
        const double leans = std::hypot(SolidThings::leaning(camera).x, SolidThings::leaning(camera).y) * kUp;  // as all that is drawn
        for (const int step : {14, 22, 40}) {
            std::vector<Stand> floor = in_room(kind, step), held = in_room(kind, step);
            Stand &box = held[0], &find = held[1];
            box.borne = true, box.in_hands = 1, box.top = box.spot.foot - kUp, box.y = box.spot.foot - kUp, box.left = box.middle - chest.wide / 2.0;
            find.spot.y = find.spot.foot = box.y - 6;
            raise_finds(floor, camera), raise_finds(held, camera);
            const double higher = find.spot.z - floor[1].spot.z, beside = std::hypot(find.spot.aside, find.spot.y - box.spot.y);
            check(box.find == find.instance && higher > 0.9 * kUp && higher < 1.5 * kUp, who + "what comes out of it is " + std::to_string(higher) + " higher than on the floor");
            check(beside < chest.deep / 2.0 + leans + 0.01, who + "and over him, only " + std::to_string(beside) + " beside that");
            // Seen from the front it is before the lid and behind the front of the box, as it is on the floor. For its depth both are over his cap.
            if (turn > 0 || step < 22) continue;
            const double high = mouth_of(chest).high;
            for (const double over : {2.0, 5.0, 8.0}) {
                const double before = before_point(camera, find, seen_of(chest, box, camera, {0, -static_cast<double>(chest.deep), high + over}));
                check(before > 2, who + "it is before the open lid, by " + std::to_string(before));
            }
            const double front = before_point(camera, find, seen_of(chest, box, camera, {0, 0, high - 1}));
            check(front < -2, who + "and behind the front, by " + std::to_string(-front));
        }
    }
}

void test_others() {
    // Another chest, or one that is open since long, has nothing to do with it.
    TiltedCamera camera;
    camera.aim(0);
    for (int kind = 0; kind < kChestKinds; kind++) {
        std::vector<Stand> far = in_room(kind, 3), open = in_room(kind, 3);
        far[1].middle += 16, open[0].opened = kChestCalm;
        raise_finds(far, camera), raise_finds(open, camera);
        const std::string who = std::string(kChestTable[kind].sprite) + ": ";
        check(far.size() == 2 && far[1].spot.foot == far[1].spot.y && open.size() == 2 && open[1].level == 9 && open[1].spot.y == place_of_find(kind), who + "what floats somewhere else stays there");
    }
}

}  // namespace

int main() {
    open_models();
    constexpr double kTalls[] = {7, 16, 25};  // a heart, nearly all, and a sword
    for (const ChestKind& kind : kChestTable) {
        const int number = static_cast<int>(&kind - kChestTable);
        test_lid(kind);
        test_irons(kind);
        for (const bool fine : {true, false}) test_pieces(kind, fine);
        for (const double tall : kTalls) test_find(number, tall);
        AllAround::set(true);
        for (const bool fine : {true, false}) test_pieces(kind, fine);
        for (const double tall : kTalls) for (const double turn : {0.0, 40.0, -90.0, 180.0}) for (const double down : {14.0, 50.0}) test_find_around(number, tall, turn, down);
        if (kind.wide < 20) test_held(number);
        AllAround::set(false);
    }
    test_others();
    return result();
}
