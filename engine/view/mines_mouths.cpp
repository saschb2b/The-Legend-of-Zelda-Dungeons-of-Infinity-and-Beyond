// Where the track of the lowest street goes into the mountain. In a corner of a room the rock comes forward up to the edge (MinesStreet::pier), and through it leads a
// tunnel. Its mouth stands across the corner, so one looks into it from the room: two posts with a beam on them, as all timber of the miners, and the rock that this
// carries. Behind it the light ends after a few steps, and whatever rolls along the street comes out of that dark and goes back into it.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/corner_light.h"
#include "view/matter.h"
#include "view/mines_plan.h"
#include "view/mines_street.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Box = PaintBox;

// The post at the edge of the street and the one before its houses, from the corner of the room along the street and out of its wall
constexpr Vector kNearPost{-0.8, 4.0, 0}, kFarPost{9.4, -12.4, 0};
constexpr double kHalf = 1.7, kBeam = 3.2;  // of a post, and how high the beam is that lies on both

Vector way_between() { return unit(kFarPost - kNearPost); }
Vector way_out() { return {-way_between().y, way_between().x, 0}; }

}  // namespace

// How far a place on this street is before the nearest mouth. In the tunnel behind that it is below 0.
double MinesStreet::before_mouth(const Vector& at) const {
    constexpr double kNone = 1000;
    const Vector out = way_out();
    const auto before = [&](double aside, double down) { return dot(Vector{aside, down, 0} - kNearPost, out); };
    if (!is_north()) return meets_track_ ? before(at.y, meets_track_ < 0 ? at.x - plan_.begins : plan_.stops - at.x) : kNone;
    return plan_.has_rails() ? std::min(before(at.x - plan_.begins, at.y), before(plan_.stops - at.x, at.y)) : kNone;
}

// Neither the light of the room gets far in there nor that of a lantern beside it.
void MinesStreet::darken_inside(size_t first) {
    constexpr double kBegins = 1, kDeep = 6, kSoft = 3, kLeft = 0.05, kNight = 0.9;
    if (number_ > 0 || (is_north() ? !plan_.has_rails() : !meets_track_)) return;
    const auto dark = [&](const Corner& corner) {
        const Vector at = timber_.on_street(corner);
        return eased((kBegins - before_mouth(at)) / kDeep) * eased((kMouth + 1 - at.z) / kSoft);
    };
    for (size_t i = first; i + 3 < to_.size(); i += 4) {
        if (std::all_of(&to_[i], &to_[i] + 4, [&](const Corner& corner) { return dark(corner) > kNight; })) shines_.spare(i, i + 4);
    }
    darken(to_, first, [&](const Corner& corner) { return 1 - (1 - kLeft) * dark(corner); });
}

// Earth, and the track on it. Where the dark begins it lies in short pieces, or that would reach along the whole street.
void MinesStreet::lay_track(double left, double right) {
    constexpr double kPier = MinesPlan::kPier, kInside = 4, kDark = 1, kLight = kPier + 8;
    const size_t first = to_.size();
    const double begins = plan_.begins, stops = plan_.stops;
    const double beds[] = {left, begins + kDark, begins + kPier, begins + kLight, stops - kLight, stops - kPier, stops - kDark, right}, rails[] = {begins - kInside, begins + kPier, stops - kPier, stops + kInside};
    for (size_t i = 0; i + 1 < std::size(beds); i++) earth(beds[i], beds[i + 1]);
    for (size_t i = 0; i + 1 < std::size(rails); i++) track(rails[i], rails[i + 1]);
    darken_inside(first);
}

// What stands there at an angle to the street: from the post at its edge along the beam, to the right as one sees it from the room
StreetTimber MinesStreet::across_mouth(double corner, double way) const {
    const Vector right = way_between();
    return timber_.turned({corner + way * kNearPost.x, kNearPost.y, 0}, {right.x, way * right.y, 0});
}

void MinesStreet::post_at_mouth(double corner, double way, bool is_near) {
    StreetTimber timber = across_mouth(corner, way);
    const double x = is_near ? 0 : way * length(kFarPost - kNearPost);
    timber.post({x - kHalf, x + kHalf, 0, kMouth, -kHalf, kHalf}, StreetTimber::wood(Box::kDark, 0.96, Modeller::kAlongSecond));
    if (is_fine()) timber.post({x - kHalf - 0.35, x + kHalf + 0.35, 0, 2.6, -kHalf, kHalf + 0.35}, painted(Box::kDarkIron, Matter::kIron, 0.8, 1));
}

// A cart goes along behind the far post and before the rest.
void MinesStreet::mouth(double corner, double way) {
    constexpr Vector kNearHead{-2.5, -5, 0}, kFarHead{9.4, -12.0, 0};  // of the rock over it, where it leans on that behind it
    constexpr double kLow = kMouth + kBeam - 0.2, kHigh = kMouth + 17.5, kOver = 1.8;
    const double wide = length(kFarPost - kNearPost), near = -way * (kHalf + kOver), far = way * (wide + kHalf);
    // From above one sees how the light ends in there. An eye level with it would see the rock behind the posts by the lamps of the room. So for that a shade hangs between them
    // which swallows all of it, for stone always keeps some of the light that falls on it. Another one closes the gap between the post at the edge and the rock beside it.
    if (AllAround::is_on()) {
        constexpr double kToRock = 6, kBehindPost = 0.5;
        const size_t dark = to_.size();
        const StreetTimber::Paint shade = painted(Box::kBlack, Matter::kShade);
        across_mouth(corner, way).sheet(std::min(0.0, way * wide), std::max(0.0, way * wide), 0, kMouth, 0.3 - kHalf, shade);
        const double rock = corner - way * kToRock, post = corner + way * (kNearPost.x - kHalf / 2);
        timber_.sheet(std::min(rock, post), std::max(rock, post), 0, kMouth, kNearPost.y - kBehindPost, shade);
        for (size_t i = dark; i < to_.size(); i++) to_[i].colour = body_colour(0, 0, 255, Matter::kShade), to_[i].u = to_[i].v = 0;
    }
    post_at_mouth(corner, way, true);
    across_mouth(corner, way).beam({std::min(near, far), std::max(near, far), kMouth, kMouth + kBeam, -kHalf, kHalf + 0.4}, StreetTimber::wood(Box::kUmber, 0.98, Modeller::kAlongFirst),
                                   way > 0 ? StreetTimber::kLeftEnd : StreetTimber::kRightEnd);
    const size_t first = to_.size();
    Boulders boulders;
    boulders.left = 0, boulders.right = wide, boulders.low = kLow, boulders.high = kHigh;
    boulders.wide = 9.5, boulders.tall = 7.2, boulders.stands = 2.6;
    boulders.bright = 0.92;
    boulders.seed = seed_ + (way > 0 ? 110 : 130);
    boulders.fine = is_fine();
    boulders.cornered = 0.5;
    lay(boulders, [&](double along, double up, double out) {
        const double part = way > 0 ? along / wide : 1 - along / wide, above = (up - kLow) / (kHigh - kLow);
        const Vector foot = kNearPost + (kFarPost - kNearPost) * part, head = kNearHead + (kFarHead - kNearHead) * part, at = foot + (head - foot) * above + way_out() * out;
        return Vector{corner + way * at.x, at.y, up};
    });
    darken_up(first);
}

void MinesStreet::build_mouths() {
    if (number_ > 0 || !plan_.has_rails()) return;
    const size_t first = to_.size();
    mouth(plan_.begins, 1);
    mouth(plan_.stops, -1);
    shines_.lay(to_, first);
}

}  // namespace beyond
