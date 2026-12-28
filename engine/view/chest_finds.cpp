#include "view/chest_finds.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/all_around.h"
#include "view/chest_motion.h"
#include "view/solid_things.h"

namespace beyond {

namespace {

struct Rise {
    double leaves, there;  // From this step on it rises, and then it is where the game has it.
};
constexpr Rise kSmall{9, 24}, kLarge{12, 30}, kParcel{2, 12};
const Rise& rise_of(const ChestKind& kind) { return kind.is_present ? kParcel : kind.wide > kChestTable[0].wide ? kLarge : kSmall; }

// How high the shut lid is there, from its front edge, 0, to its back one, 1. It is round, or flat if it is of paper.
double lid_at(const ChestKind& kind, const ChestMouth& mouth, double part) {
    return mouth.high + (kind.high - mouth.high) * (kind.is_present ? 1 : std::sqrt(std::max(1 - (2 * part - 1) * (2 * part - 1), 0.0)));
}

// The uppermost place of the picture that a shut chest covers
double crown_of(const ChestKind& kind, const ChestMouth& mouth, const Stand& chest, const TiltedCamera& camera) {
    constexpr int kParts = 12;
    double crown = std::numeric_limits<double>::infinity();
    for (int i = 0; i <= kParts; i++) {
        const double part = static_cast<double>(i) / kParts;
        crown = std::min(crown, camera.project(chest.middle, chest.spot.y - kind.deep * part, chest.spot.z + lid_at(kind, mouth, part)).y);
    }
    return crown;
}

// So many rows of its picture lower than the game has it, a find is seen in the box, and `ends` is the row where the front of that begins.
double depth_in(const ChestKind& kind, const Stand& chest, const Stand& find, const TiltedCamera& camera, double& ends) {
    constexpr double kUnder = 0.8;  // below the edge of the lid
    const ChestMouth mouth = mouth_of(kind);
    const TiltedCamera::Point foot = camera.project(find.middle, find.spot.y, find.spot.z);
    const auto row_at = [&](double place) { return find.spot.foot - (foot.y - place) / foot.size; };
    const double lowest = find.spot.foot - find.rises, on_floor = row_at(camera.project(chest.middle, chest.spot.y - kind.deep / 2.0, chest.spot.z + mouth.floor).y);
    ends = row_at(camera.project(chest.middle, chest.spot.y + mouth.front, chest.spot.z + mouth.high).y);
    return std::max({on_floor - lowest, row_at(crown_of(kind, mouth, chest, camera)) + kUnder + find.rows - lowest, 0.0});
}

// So far from its place on the floor is a chest that he holds over his head.
Vector raised_with(const ChestKind& kind, const Stand& chest, const TiltedCamera& camera) {
    const double rows = chest.spot.foot - chest.top - (chest.form ? chest.form->rows() : 0);
    return SolidThings::leaning(camera) * std::max(rows, 0.0) + SolidThings::in_hands(chest, -kind.deep / 2.0, camera);
}

// That chest is drawn over his cap: every point of it is nearer by the same part of its way to the eye (Standing::room_of). What is in there goes with it, or the lid would hide it.
double nearer_with(const ChestKind& kind, const Stand& chest, const Vector& up, const Stand& find, const TiltedCamera& camera) {
    const TiltedCamera::Point corner = camera.project(chest.left + chest.spot.aside + up.x, chest.spot.y + up.y, chest.spot.z + up.z);
    const TiltedCamera::Point there = camera.project(find.middle + find.spot.aside, find.spot.y, find.spot.z);
    return SolidThings::nearer_in_hands(chest, -kind.deep / 2.0, kind.high, camera) * corner.size / there.size;
}

// For an eye that goes around: its place there, and how much of it the box and the lid can hold.
void stand_in(const ChestKind& kind, const Stand& chest, double risen, const TiltedCamera& camera, Stand& find) {
    constexpr double kUnder = 0.6, kWall = 0.4, kWide = 8;  // to each side, at most
    const ChestMouth mouth = mouth_of(kind);
    const TiltedCamera::Way ahead = camera.ahead();
    const double east = std::fabs(static_cast<double>(ahead.x)), south = std::fabs(static_cast<double>(ahead.y));  // It lies across this way, and is nearer along it.
    find.room.below = std::min((kind.wide / 2.0 - kWall - Stand::Room::kNearer * east) / std::max(south, 1e-3), (kind.deep / 2.0 - kWall - Stand::Room::kNearer * south) / std::max(east, 1e-3));
    const double row = camera.upright() / std::max(camera.sine(), 0.3);  // so high is one of its picture (figure_shaders.h)
    const double end = (std::min(kWide, find.room.below) * east + Stand::Room::kNearer * south) / kind.deep;  // Its corners are there under the round lid.
    const double from = std::min(mouth.floor, lid_at(kind, mouth, 0.5 + end) - kUnder - find.rows * row), high = from + (mouth.high + 1 - from) * risen;
    const Vector up = chest.borne ? raised_with(kind, chest, camera) : Vector{};
    find.spot.aside = chest.spot.aside + up.x;
    find.spot.y = chest.spot.y + up.y - kind.deep / 2.0;
    find.spot.foot -= find.rises;  // its lowest row
    find.spot.z = chest.spot.z + up.z + high;
    if (chest.borne) find.nearer = nearer_with(kind, chest, up, find, camera);
    find.ends = find.spot.foot - (mouth.high - high) / row;
    find.room.above = find.room.below + std::max(kWide - find.room.below, 0.0) * std::min(2 * risen, 1.0);  // It is as wide as it is drawn when the lid has gone by.
}

}  // namespace

ChestFind find_in(const ChestKind& kind, double since) {
    constexpr double kSlit = 0.08;   // Until the lid has turned so far, what is tall in there would only look out over it.
    constexpr double kGoneBy = 1.1;  // From there on one sees the lid from inside, and all of the find is before it.
    const Rise& rise = rise_of(kind);
    const double part = std::clamp((since - rise.leaves) / (rise.there - rise.leaves), 0.0, 1.0), lid = pose_of(kind, since).lid;
    return {part * part * (3 - 2 * part), lid < kSlit, lid >= kSlit && lid < kGoneBy};
}

void raise_finds(std::vector<Stand>& stands, const TiltedCamera& camera) {
    constexpr double kAside = 4, kBack = 30, kNext = 0.1;
    for (size_t find = 0; find < stands.size(); find++) {
        if (stands[find].rises < 0) continue;
        const auto found = std::find_if(stands.begin(), stands.end(), [&](const Stand& one) {
            const double back = (one.borne ? one.y : one.spot.foot) - stands[find].spot.foot;
            return one.chest >= 0 && one.opened > 0 && std::fabs(one.middle - stands[find].middle) < kAside && back > -kAside && back < kBack;
        });
        if (found == stands.end()) continue;
        const size_t chest = static_cast<size_t>(found - stands.begin());
        const ChestKind& kind = kChestTable[found->chest];
        const ChestFind inside = find_in(kind, found->opened);
        Stand& item = stands[find];
        found->find = item.instance;
        if (inside.is_hidden) {
            item.blinks = true;
            item.casts = false;
        }
        if (AllAround::is_on()) {
            stand_in(kind, *found, inside.risen, camera, item);
            continue;
        }
        double ends = 0;
        const double lower = depth_in(kind, *found, item, camera, ends) * (1 - inside.risen);
        item.spot.foot -= lower;
        if (inside.is_hidden || inside.risen >= 1) continue;
        item.ends = ends - lower;
        item.level = found->level;
        item.spot.order = found->spot.order + kNext;
        if (!inside.is_below) continue;
        Stand lid = *found;
        stands[chest].shows = Stand::kBox;
        lid.shows = Stand::kLid;
        lid.spot.order += 2 * kNext;
        lid.casts = false;
        stands.push_back(lid);
    }
}

}  // namespace beyond
