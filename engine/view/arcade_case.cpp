#include "view/arcade_case.h"

#include "view/arcade_scenes.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond::arcade_case {

int scene_of(const Joinery& make) { return make.scene() < 0 ? ArcadeScenes::kNone : make.scene() & 15; }
int look_of(const Joinery& make) { return make.scene() < 0 ? 0 : make.scene() >> 4; }

Paint running(const Picture& picture) { return {picture.left, picture.top, kFire, 1, 0.75, kRuns}; }
Paint brass() { return painted(PaintBox::kGold, kGold); }
Paint steel(double light) { return painted(PaintBox::kPaleIron, kSteel, light); }
Paint black() { return painted(PaintBox::kSoot, kGlaze, 0.5); }

void Case::boards(Joinery& make, const Paint& paint) const {
    for (const double at : {left, right - thick}) make.board(line(make), at, at + thick, back, paint);
}

void Case::begin(Joinery& make, const Paint& paint) const {
    boards(make, paint);
    make.foot((left + right) / 2, back / 2, (right - left) / 2 + 1.2, 1 - back / 2);
    make.back(left, right, back, line(make).front().y);
    make.vents((left + right) / 2, back, line(make).front().y - 5);
}

void Case::end(Joinery& make, const Paint& paint) const {
    for (const double at : {left, right - thick}) make.edge(line(make), at, at + thick, back, paint);
}

void add_lid(Joinery& make, const Case& around, const Dot& lip, double high, const Paint& lid) {
    const double left = around.inner_left() - 0.4, right = around.inner_right() + 0.4;
    make.room().block({left, lip.x - 2, lip.y - 0.4}, {right, lip.x, lip.y + 0.7}, 0.45, steel(0.75));
    make.room().block({left, around.back, lip.y + 0.6}, {right, lip.x - 0.7, lip.y + 0.6 + high}, 1.1, lid);
}

Modeller add_sign(Joinery& make, const Case& around, const Dot& top, const Dot& foot, const Picture& picture, const Paint& frame) {
    const double high = Joinery::length(top, foot), wide = around.wide();
    Modeller sign = make.on(around.inner_left(), top, foot);
    sign.block({0, 0, -1.6}, {wide, high, 0.4}, 0.5, frame);
    Joinery::show(sign, picture, {0.8, 0.8, wide - 0.8, high - 0.8}, 0.42, 0.7, pixel(picture.left, picture.top, kFire));
    return sign;
}

Modeller add_screen(Joinery& make, const Case& around, const Dot& over, const Dot& under, const Picture& part, double aside, double above, double bulge) {
    const Picture picture = make.scene() < 0 ? part : ArcadeScenes::picture(static_cast<ArcadeScenes::Scene>(scene_of(make)));
    const double wide = around.wide(), high = Joinery::length(over, under);
    Modeller screen = make.panel(around.inner_left(), around.inner_right(), over, under, black());
    if (make.fine() && aside > 1) {
        for (const bool east : {false, true}) {
            screen.surface(1, 1, black(), [&](double across, double below) {
                const bool is_inner = (across > 0.5) != east;
                return Vector{east ? wide - (is_inner ? aside : 0) : is_inner ? aside : 0, below * high, is_inner ? 0.1 : 1.3};
            });
        }
    }
    Joinery::show(screen, picture, {aside, above, wide - aside, high - above}, 0.2, bulge, make.scene() < 0 ? pixel(picture.left, picture.top, kFire) : running(picture));
    return screen;
}

void add_face(Modeller& to, const Vector& a, const Vector& b, const Vector& c, const Vector& d, const Paint& paint) {
    to.surface(1, 1, paint, [&](double across, double below) { return below < 0.5 ? across < 0.5 ? a : b : across < 0.5 ? c : d; });
}

void add_strip(Joinery& make, const Case& around, const Dot& top, const Dot& foot, const Picture& part, int look) {
    const Picture picture = make.scene() < 0 ? part : ArcadeScenes::strip(look);
    Modeller front = make.on(around.inner_left(), top, foot);
    Joinery::show(front, picture, {0, 0, around.wide(), Joinery::length(top, foot)}, 0.05, 0, pixel(picture.left, picture.top, kGlaze, 1.15));
}

}  // namespace beyond::arcade_case
