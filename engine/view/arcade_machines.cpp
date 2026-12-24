#include "view/arcade_machines.h"

#include <algorithm>
#include <initializer_list>

#include "view/arcade_joinery.h"
#include "view/arcade_scenes.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Joinery::Paint;
using Picture = Joinery::Picture;
constexpr Matter::Kind kGlaze = Matter::kGlaze, kFire = Matter::kFire, kClay = Matter::kClay, kSteel = Matter::kSteel, kGold = Matter::kGold, kGlass = Matter::kGlass;

int scene_of(const Joinery& make) { return make.scene() < 0 ? ArcadeScenes::kNone : make.scene() & 15; }
int look_of(const Joinery& make) { return make.scene() < 0 ? 0 : make.scene() >> 4; }

// The colour of one pixel of the flat picture
Paint pixel(double column, double row, Matter::Kind matter = kGlaze, double light = 1, double foot = 0.75) { return {column, row, matter, light, foot, 0}; }
Paint running(const Picture& picture) { return {picture.left, picture.top, kFire, 1, 0.75, kRuns}; }
Paint brass() { return painted(PaintBox::kGold, kGold); }
Paint steel(double light = 1) { return painted(PaintBox::kPaleIron, kSteel, light); }
Paint black() { return painted(PaintBox::kSoot, kGlaze, 0.5); }

// Everything that stands upright here is held by two boards. They are cut out along the same line.
struct Case {
    Side fine, rough;
    double left, right, thick, back;

    const Side& line(const Joinery& make) const { return make.fine() ? fine : rough; }
    double inner_left() const { return left + thick; }
    double inner_right() const { return right - thick; }
    double wide() const { return right - left - 2 * thick; }  // between them
    void begin(Joinery& make, const Paint& paint) const {
        for (const double at : {left, right - thick}) make.board(line(make), at, at + thick, back, paint);
        make.foot((left + right) / 2, back / 2, (right - left) / 2 + 1.2, 1 - back / 2);
        make.back(left, right, back, line(make).front().y);
    }
    void end(Joinery& make, const Paint& paint) const {
        for (const double at : {left, right - thick}) make.edge(line(make), at, at + thick, back, paint);
    }
};

// The lid of a machine in its colour, and below that a lip of grey metal, whose front edge is there. Their round ends lie within the posts.
void add_lid(Joinery& make, const Case& around, const Dot& lip, double high, const Paint& lid) {
    const double left = around.inner_left() - 0.4, right = around.inner_right() + 0.4;
    make.room().block({left, lip.x - 2, lip.y - 0.4}, {right, lip.x, lip.y + 0.7}, 0.45, steel(0.75));
    make.room().block({left, around.back, lip.y + 0.6}, {right, lip.x - 0.7, lip.y + 0.6 + high}, 1.1, lid);
}

// A glass sign with a light in it, which leans back so far that one can read it from above
Modeller add_sign(Joinery& make, const Case& around, const Dot& top, const Dot& foot, const Picture& picture, const Paint& frame) {
    const double high = Joinery::length(top, foot), wide = around.wide();
    Modeller sign = make.on(around.inner_left(), top, foot);
    sign.block({0, 0, -1.6}, {wide, high, 0.4}, 0.5, frame);
    Joinery::show(sign, picture, {0.8, 0.8, wide - 0.8, high - 0.8}, 0.42, 0.7, pixel(picture.left, picture.top, kFire));
    return sign;
}

// A thick screen deep in a black frame. It shows this part of the picture, or a game (arcade_scenes.h).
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

// The author's paint below the buttons: this part of the picture, or the finer one
void add_strip(Joinery& make, const Case& around, const Dot& top, const Dot& foot, const Picture& part, int look) {
    const Picture picture = make.scene() < 0 ? part : ArcadeScenes::strip(look);
    Modeller front = make.on(around.inner_left(), top, foot);
    Joinery::show(front, picture, {0, 0, around.wide(), Joinery::length(top, foot)}, 0.05, 0, pixel(picture.left, picture.top, kGlaze, 1.15));
}

// --- The author's own: dark posts, a lid in one of five colours, and an ornament over the screen and below the buttons --------------

void add_video_game(Joinery& make) {
    const Case around = {{{-7.6, 41}, {-6.4, 40.6}, {-4.8, 35.4}, {-4.8, 33.6}, {-6.4, 30.4}, {-5.8, 26}, {-3, 21}, {-0.2, 19}, {1, 17.8}, {1.1, 15.4}, {0.4, 13}, {-1.4, 11}, {-1.4, 6}, {-1, 0}},
                         {{-6.8, 41}, {-4.8, 34}, {-6.2, 28}, {1, 18.2}, {0.4, 13}, {-1.4, 11}, {-1, 0}}, 1, 23, 2.1, -12.8};
    const Paint own = pixel(15, 26, kGlaze, 1, 0.55), dark = pixel(10, 37, kGlaze, 1, 0.6), darker = pixel(10, 34, kGlaze, 1, 0.7);
    around.begin(make, pixel(2, 12, kGlaze, 1, 0.6));
    Modeller& room = make.room();
    const double left = around.inner_left(), right = around.inner_right(), wide = around.wide();

    // The lower front
    Modeller below = make.panel(left, right, {-2, 13.6}, {-2, 0}, darker);
    Joinery::bar(below, {0.9, 2.4, wide - 0.9, 12.4}, 0, 0.4, dark);

    // The board with the buttons, and below it the paint
    const Dot upper{-4.6, 19.6}, lower{0, 17.5};
    room.block({left, -4, 13.4}, {right, -0.2, 17.6}, 0.6, own);
    Modeller board = make.panel(left, right, upper, lower, own);
    add_strip(make, around, {-0.3, 17.2}, {0.5, 13.7}, {4, 29, 20, 32}, look_of(make));
    Joinery::bar(board, {0, Joinery::length(upper, lower) - 0.7, wide, Joinery::length(upper, lower) + 0.4}, -0.6, 0.3, pixel(11, 28));

    add_screen(make, around, {-7.7, 31.4}, {-4.6, 19.4}, {6, 13, 18, 21}, 1.7, 0.7, 0.8);
    room.block({left, around.back, 32}, {right, -8, 39}, 0.4, darker);
    room.block({left, around.back, 30.6}, {right, -6.2, 33}, 0.4, black());
    add_sign(make, around, {-7.5, 38}, {-5.4, 33}, make.scene() < 0 ? Picture{4, 7, 20, 11} : ArcadeScenes::sign(look_of(make)), black());
    add_lid(make, around, {-6.5, 38}, 2.6, pixel(10, 3, kGlaze, 1.1));

    if (make.fine()) {
        const double deep = Joinery::length(upper, lower);
        struct Button {
            double x, y;
            Paint paint;
        };
        for (const Button& button : {Button{10.6, 1.35, pixel(13, 24, kFire, 0.85)}, Button{15, 1.35, pixel(17, 24, kFire, 0.85)}, Button{10.6, 3.35, pixel(13, 27, kFire, 0.85)}, Button{15, 3.35, pixel(17, 27, kFire, 0.85)}}) {
            Joinery::bar(board, {button.x - 1.6, button.y - 0.85, button.x + 1.6, button.y + 0.85}, 0, 0.35, black());
            Joinery::dome(board, button.x, button.y, 0.3, 0.8, 0.7, button.paint, 7);
        }
        Joinery::bar(board, {1.7, 0.5, 6.3, deep - 1.2}, 0, 0.35, black());
        Joinery::dome(board, 4, deep / 2 - 0.3, 0.35, 1.2, 1.4, steel(), 7);
        Joinery::puff(board, {4.2, deep / 2 - 0.5, 3.4}, {1.4, 1.4, 1.4}, painted(PaintBox::kDarkIron, kGlass));
    } else {
        Joinery::show(board, {5, 24, 19, 28}, {1, 0.6, wide - 1, 4.4}, 0.1, 0, own);
    }
    around.end(make, pixel(2, 3, kGlaze, 1, 0.7));
}

// --- A field that leans, between rails of steel, and behind it the board with the score ------------------------------

void add_pinball(Joinery& make) {
    const Case table = {{{-27, 23.2}, {-4.4, 16.8}, {-2, 16}, {-1.1, 14.6}, {-1.2, 8.4}}, {{-27, 23.2}, {-2, 16}, {-1.2, 8.4}}, 1, 23, 1.7, -27.6};
    const Case head = {{{-29.6, 42.4}, {-28.2, 41.8}, {-25.4, 25.6}, {-26.4, 22.4}}, {{-28.6, 42.4}, {-25.6, 24}}, 0.8, 23.2, 1.8, -32};
    const Paint wood = pixel(14, 17, kGlaze, 1, 0.6), dark = pixel(18, 22), post = pixel(2, 12, kGlaze, 1, 0.6);
    Modeller& room = make.room();
    for (const double y : {-25.6, -3.0}) {
        if (y < -20 && make.fine()) continue;  // the field hides them
        for (const double x : {2.6, 21.4}) room.turned(x, y, {{1.3, 0}, {0.8, 1.2}, {1.1, 9.4}}, steel());
    }
    for (const double at : {table.left, table.right - table.thick}) make.board(table.line(make), at, at + table.thick, table.back, wood);
    make.foot(12, -14.6, 12, 15);
    make.back(head.left, head.right, head.back, 42);

    // The front, with the button that starts it
    Modeller front = make.panel(table.inner_left(), table.inner_right(), {-1.4, 14.8}, {-1.4, 8.4}, wood);
    if (make.fine()) {
        Joinery::bar(front, {6.4, 1.4, 12.2, 5.8}, 0, 0.5, painted(PaintBox::kDarkIron, kSteel, 0.9));
        for (const double x : {8.0, 10.6}) Joinery::glass(front, {x - 0.6, 2.4, x + 0.6, 4.2}, 0.6, 0, painted(PaintBox::kRed, kFire, 0.9));
    }
    Joinery::dome(front, 2.6, 2.6, 0, 1.1, 0.7, pixel(4, 48, kFire));

    // The field shows what happens there, and what is on it stands out.
    const Dot far{-26.8, 21.8}, near{-3.2, 15.4};
    const double wide = table.wide(), deep = Joinery::length(far, near);
    Modeller field = make.panel(table.inner_left(), table.inner_right(), far, near, dark);
    Joinery::show(field, {4, 21, 20, 45}, {0, 0, wide, deep}, 0.05, 0, pixel(12, 40, kFire));
    if (make.fine()) {
        const auto x = [&](double column) { return (column - 4) / 16 * wide; };
        const auto y = [&](double row) { return (row - 21) / 24 * deep; };
        struct Bumper {
            double column, row, ring_column, ring_row;
        };
        for (const Bumper& bumper : std::initializer_list<Bumper>{{8.5, 26.5, 6, 26}, {14, 27.5, 12, 28}, {11.5, 31.5, 9, 31}}) {
            Joinery::dome(field, x(bumper.column), y(bumper.row), 0.1, 2.5, 0.8, pixel(bumper.ring_column, bumper.ring_row, kFire));
            Joinery::dome(field, x(bumper.column), y(bumper.row), 0.8, 1.6, 1.2, pixel(bumper.column, bumper.row, kFire));
        }
        for (const double side : {-1.0, 1.0}) {
            const double middle = 11.5;
            Joinery::tube(field, {{x(middle + side * 5.4), y(37)}, {x(middle + side * 4.2), y(39.6)}}, 0.3, 0.45, pixel(6, 39, kFire));
            Joinery::tube(field, {{x(middle + side * 4.4), y(42)}, {x(middle + side * 1.6), y(43.6)}}, 0.6, 0.6, pixel(8, 43, kFire));
        }
        Joinery::tube(field, {{x(18.6), y(39)}, {x(18.6), y(44.6)}}, 0.4, 0.45, steel());
    }
    for (const double at : {table.left, table.right - table.thick}) make.edge(table.line(make), at, at + table.thick, table.back, steel());
    room.block({table.left - 0.3, -3.8, 14.6}, {table.right + 0.3, -0.9, 16.8}, 0.79, steel(0.95));

    // The board with the score
    for (const double at : {head.left, head.right - head.thick}) make.board(head.line(make), at, at + head.thick, head.back, post);
    make.panel(head.inner_left(), head.inner_right(), {-26.8, 27.6}, {-26.2, 21.8}, wood);
    add_sign(make, head, {-28.4, 39.8}, {-26.6, 26.6}, {4, 4, 20, 15}, black());
    add_lid(make, head, {-27.6, 39.6}, 1.8, pixel(10, 2));
    for (const double at : {head.left, head.right - head.thick}) make.edge(head.line(make), at, at + head.thick, head.back, pixel(2, 3));
}

// --- A race: a broad screen under a sign with lamps, and before it a wheel -------------------------------------------

void add_racer(Joinery& make) {
    const Case around = {{{-14.8, 47}, {-13, 46.2}, {-10.4, 40.4}, {-11, 38}, {-12.6, 35}, {-11.4, 28}, {-7, 19.6}, {-2.2, 16.6}, {-0.8, 15}, {-1, 12.4}, {-2.4, 10.4}, {-2.6, 5}, {-1.8, 0}},
                         {{-13.6, 47}, {-10.4, 39}, {-12.2, 32}, {-7, 19.6}, {-0.8, 15.4}, {-2.4, 11}, {-1.8, 0}}, 0.6, 31.4, 2.2, -19};
    const Paint wood = pixel(10, 41, kGlaze, 1, 0.6), dark = pixel(10, 39, kGlaze, 1, 0.7);
    around.begin(make, pixel(1, 12, kGlaze, 1, 0.6));
    Modeller& room = make.room();
    const double left = around.inner_left(), right = around.inner_right(), wide = around.wide();
    Modeller below = make.panel(left, right, {-3.2, 12}, {-3.2, 0}, dark);
    if (make.fine()) Joinery::bar(below, {1.4, 1.6, wide - 1.4, 10.2}, 0, 0.5, wood);

    const Dot upper{-8, 18.2}, lower{-1.8, 15};
    make.panel(left, right, {-15, 43}, {-13.4, 36}, black());
    room.block({left, -6, 11.6}, {right, -1.4, 15}, 0.9, wood);
    Modeller board = make.panel(left, right, upper, lower, wood);
    add_screen(make, around, {-13.6, 37}, {-8, 18}, {4, 10.6, 28, 29}, 1.2, 0.8, 1.2);

    const Dot top{-13.8, 44.2}, foot{-11, 38.8};
    Modeller sign = add_sign(make, around, top, foot, {4, 4, 28, 5}, black());
    add_lid(make, around, {-12.9, 44.2}, 1.9, pixel(10, 2));
    const double high = Joinery::length(top, foot);
    for (int i = 0; i < 7; i++) {
        const double x = (4 + i * 4 - 2.2) / 27.6 * wide;
        if (make.fine()) Joinery::dome(sign, x, high / 2, 0.9, 1.35, 1, pixel(4 + i * 4, 6, kFire));
        else Joinery::glass(sign, {x - 1, high / 2 - 1.2, x + 1, high / 2 + 1.2}, 0.6, 0, pixel(4 + i * 4, 6, kFire));
    }

    // The wheel leans to the one who drives. It is bound in leather.
    const double middle = wide / 2;
    Joinery::dome(board, 2.6, 3.2, 0, 1.2, 0.7, pixel(4, 33, kFire));
    Joinery::dome(board, wide - 2.6, 3.2, 0, 1.2, 0.7, pixel(26, 33, kFire));
    Modeller wheel = make.room().leaning({left + middle, -3.6, 17.6}, 0.95);
    const Paint leather = pixel(12, 32, Matter::kVarnish);
    for (const Dot& end : {Dot{-3.8, 1}, Dot{3.8, 1}, Dot{0, 4}}) Joinery::tube(wheel, {{0, 0}, end}, 0.5, 0.6, steel(0.9));
    wheel.cord(oval({0, 0}, 4.1, 4.1, make.fine() ? 14 : 8), 0.9, 0.75, leather);
    Joinery::dome(wheel, 0, 0, 0.8, 1.3, 0.8, brass());
    around.end(make, pixel(1, 3));
}

// --- Narrow and tall. Behind its glass small balls fall between pins -------------------------------------------------

void add_ball_rain(Joinery& make) {
    const Case around = {{{-9.6, 45}, {-8.4, 44.4}, {-6.4, 39.6}, {-6.8, 37.8}, {-8.6, 34.4}, {-4, 13.4}, {-1.6, 11.4}, {-0.8, 10}, {-1.4, 8}, {-2, 5}, {-1.6, 0}},
                         {{-8.8, 45}, {-6.4, 39}, {-8.4, 34}, {-4, 13.4}, {-1, 10.4}, {-1.6, 0}}, 0.4, 15.6, 1.5, -14};
    const Paint dark = pixel(3, 39);
    around.begin(make, pixel(1, 12, kGlaze, 1, 0.6));
    Modeller& room = make.room();
    const double left = around.inner_left(), right = around.inner_right(), wide = around.wide();
    Modeller below = make.panel(left, right, {-2.6, 9.4}, {-2.6, 0}, dark);
    Joinery::bar(below, {3.6, 1.8, wide - 3.6, 5.6}, 0, 0.6, brass());

    const Dot over{-9.8, 37.8}, under{-4.8, 12.2};
    make.panel(left, right, {-5.4, 13}, {-4.4, 9}, black());
    const double high = Joinery::length(over, under);
    Modeller field = make.panel(left, right, over, under, black());
    Joinery::show(field, {3, 9, 13, 33}, {0.5, 0.6, wide - 0.5, high - 0.4}, 0.1, 0, pixel(8, 20, kFire));
    if (make.fine()) {
        for (const Dot& pin : {Dot{4, 12}, Dot{8, 12}, Dot{12, 12}, Dot{6, 18}, Dot{10, 18}, Dot{4, 24}, Dot{8, 24}, Dot{12, 24}, Dot{6, 30}, Dot{10, 30}}) {
            const double x = 0.5 + (pin.x + 0.5 - 3) / 10 * (wide - 1), y = 0.6 + (pin.y + 0.5 - 9) / 24 * (high - 1);
            Joinery::dome(field, x, y, 0.1, 0.6, 0.9, brass(), 4);
        }
    }

    // The cup for what one wins
    room.block({left, -5, 8.6}, {right, -1.6, 11.2}, 0.7, pixel(3, 35, Matter::kVarnish));
    for (int i = 0; i < 5; i++) {
        if (make.fine()) Joinery::dome(room, left + 1.5 + i * (wide - 3) / 4, -3.3, 11.1, 1.05, 1.1, steel(), 7);
    }

    const Dot top{-9.2, 42.4}, foot{-7, 37.8};
    Modeller sign = add_sign(make, around, top, foot, {2, 4, 14, 5}, black());
    add_lid(make, around, {-8.3, 42.4}, 1.7, pixel(7, 2));
    for (int i = 0; i < 3; i++) {
        const double x = wide / 2 + (i - 1) * 3.7;
        if (make.fine()) Joinery::dome(sign, x, Joinery::length(top, foot) / 2, 0.8, 1.4, 1, pixel(4 + i * 4, 6, kFire));
        else Joinery::glass(sign, {x - 1, 1.3, x + 1, 3.7}, 0.6, 0, pixel(4 + i * 4, 6, kFire));
    }
    around.end(make, pixel(1, 3));
}

// --- A machine for cards. A stool stands before it -------------------------------------------------------------------

void add_card_game(Joinery& make) {
    const Case around = {{{-23.4, 38.6}, {-22, 38}, {-20, 32.8}, {-21.4, 30}, {-20.8, 25}, {-18.2, 20}, {-15.6, 18.2}, {-15.4, 15}, {-16.6, 12.6}, {-16.4, 0}},
                         {{-22.6, 38.6}, {-20, 32.6}, {-21.2, 28}, {-15.5, 18}, {-16.6, 12.6}, {-16.4, 0}}, 3.4, 20.6, 1.6, -27.4};
    const Paint own = pixel(10, 24, kGlaze, 1, 0.55), dark = pixel(5, 26, kGlaze, 1, 0.6), rose = pixel(1, 22, Matter::kCloth), post = painted(PaintBox::kDarkIron, kGlaze, 0.8);
    constexpr int kLook = 3;  // the paint of the green one
    Modeller& room = make.room();
    const double left = around.inner_left(), right = around.inner_right(), wide = around.wide();
    for (const double at : {around.left, around.right - around.thick}) make.board(around.line(make), at, at + around.thick, around.back, post);
    make.foot(11.5, -21.6, 9.6, 6.8);
    make.back(around.left, around.right, around.back, 38);
    make.panel(left, right, {-17, 14}, {-17, 0}, dark);

    const Dot upper{-19.8, 19.8}, lower{-15.8, 18};
    room.block({left, -19, 13.6}, {right, -16, 18}, 0.6, own);
    Modeller board = make.panel(left, right, upper, lower, own);
    const double middle = Joinery::length(upper, lower) / 2;
    for (int i = 0; i < 3; i++) {
        const double x = wide / 2 + (i - 1) * 4;
        if (make.fine()) Joinery::bar(board, {x - 1.5, middle - 1.4, x + 1.5, middle + 0.8}, 0, 0.4, black());
        Joinery::dome(board, x, middle - 0.3, 0.4, 1, 0.7, pixel(7 + i * 4, 21, kFire), 7);
    }
    add_strip(make, around, {-16.1, 17.6}, {-15.4, 14.6}, {5, 26, 18, 28}, kLook);
    Joinery::bar(board, {0, 2 * middle - 0.7, wide, 2 * middle + 0.4}, -0.5, 0.3, pixel(12, 25));
    add_screen(make, around, {-23.1, 32}, {-19.8, 19.6}, {6, 9, 17, 18}, 1, 0.7, 0.7);
    room.block({left, around.back, 32}, {right, -23.6, 36}, 0.4, dark);
    room.block({left, around.back, 31}, {right, -21.8, 32.8}, 0.4, black());
    add_sign(make, around, {-23, 35.8}, {-21.4, 32.6}, make.scene() < 0 ? Picture{5, 5, 18, 7} : ArcadeScenes::strip(kLook), black());
    add_lid(make, around, {-22, 35.8}, 2.2, pixel(10, 2, kGlaze, 1.1));
    around.end(make, post);

    // Soft leather for the arms goes all around it.
    for (const double x : {1.0, 20.6}) room.block({x, -27, 14.4}, {x + 2.4, -14.6, 16.8}, 0.9, rose);
    room.block({1, -15.8, 14.2}, {23, -13.2, 16.8}, 0.9, rose);

    // The stool with its two arms
    constexpr double kX = 11.5, kY = -6;
    room.turned(kX, kY, {{4, 0}, {3.6, 1}, {1.3, 1.8}, {1.3, 6.8}}, steel(0.8), 0.86);
    room.block({kX - 7, kY - 1.2, 7.4}, {kX + 7, kY + 1.2, 8.8}, 0.5, steel(0.8));
    for (const double x : {kX - 8.4, kX + 8.4}) room.block({x - 2.4, kY - 3.4, 8}, {x + 2.4, kY + 3.4, 10.4}, 0.79, pixel(4, 36, Matter::kVarnish));
    room.turned(kX, kY, {{4.6, 6.6}, {5.4, 7.4}, {5.4, 8.6}, {5, 9}}, steel(), 0.86);
    room.turned(kX, kY, {{4.9, 8.6}, {4.8, 9.6}, {3.4, 10.5}, {1.6, 10.8}, {0, 10.6}}, pixel(11, 36), 0.86);
}

// --- Behind the glass hangs a claw -----------------------------------------------------------------------------------

// The prizes lie in balls as in the author's picture: white, with a blue band. More of his heap is behind them.
constexpr Vector kPrizes[kMostPrizes] = {{11.4, -6.3, 19.9}, {15, -6.4, 19.9}, {18.6, -6.3, 19.9}, {16.8, -7.3, 22.7}, {13.2, -7.3, 22.7}};

void add_ball(Modeller& to, const Vector& at) {
    constexpr double kRadius = 1.75;
    const auto white = painted(PaintBox::kLinen, kFire, 0.85, 0.6), blue = painted(PaintBox::kPaleGlass, kFire, 0.62, 0.9);
    Joinery::puff(to, at, {kRadius, kRadius, kRadius}, white);
    Joinery::dome(to, at.x, at.y, at.z - 0.3, kRadius + 0.08, kRadius + 0.3, blue);
    Joinery::dome(to, at.x, at.y, at.z + 0.9, kRadius - 0.3, kRadius - 0.75, white);
}

void add_claw_machine(Joinery& make) {
    const Case around = {{{-9, 42}, {-7.6, 41.4}, {-5.2, 35.4}, {-5.4, 33.8}, {-6.6, 31.6}, {-4.6, 20}, {-1.4, 18}, {-0.4, 16.6}, {-0.6, 14.6}, {-1.8, 12.6}, {-1.8, 6}, {-1.2, 0}},
                         {{-8.2, 42}, {-5.2, 35}, {-6.4, 31}, {-4.6, 20}, {-0.5, 17}, {-1.8, 12.6}, {-1.2, 0}}, 1, 23, 1.9, -14};
    const Paint wood = pixel(3, 33, kClay, 0.5, 0.7), light = pixel(1, 20, kClay), dark = pixel(4, 38, kClay, 0.8);
    around.begin(make, wood);
    Modeller& room = make.room();
    const double left = around.inner_left(), right = around.inner_right(), wide = around.wide();
    Modeller below = make.panel(left, right, {-2.4, 13.6}, {-2.4, 0}, wood);
    // Where a prize comes out. Somebody has left one there.
    Joinery::bar(below, {10.6, 3, 17.4, 11.4}, 0, 0.6, dark);
    if (make.fine()) {
        Joinery::glass(below, {11.6, 4, 16.4, 10.6}, 0.65, 0, black());
        Joinery::puff(below, {14, 8.9, 0.8}, {1.9, 1.7, 1}, pixel(18, 36, kGlass));
    } else {
        Joinery::glass(below, {12, 7, 16, 10.6}, 0.65, 0, pixel(18, 36));
    }

    const Dot upper{-6, 18.6}, lower{-0.8, 16.2};
    make.panel(left, right, {-8.4, 20.4}, {-7, 16}, black());
    room.block({left, -5, 13}, {right, -0.6, 16.3}, 0.8, wood);

    // The light in there falls on everything, and on the inner sides of the boards. The claw is where the picture has it, which begins below the
    // sign that hangs over it. It comes down behind the prizes that lie at the glass, and there are as many of these as are left.
    constexpr double kDeep = 2.6, kBelow = 4.3;
    const Dot over{-10.6, 34.6}, under{-7.4, 18.2};
    const double high = Joinery::length(over, under);
    Modeller window = make.panel(left, right, over, under, black());
    Joinery::show(window, ArcadeScenes::front(ArcadeScenes::kClaw, {3, 14, 21, 27}), {0.3, kBelow, wide - 0.3, high}, 0.1, 0, pixel(10, 21, kFire));
    if (make.fine()) {
        for (const bool east : {false, true}) {
            const double x = east ? wide - 0.05 : 0.05;
            window.surface(1, 1, pixel(4, 15, kFire, 0.8), [&](double across, double top) { return Vector{x, top * high, (across > 0.5) == east ? kDeep : 0}; });
            const double beside = east ? wide - 0.7 : 0.7;
            Joinery::tube(window, {{beside, 1}, {beside, high - 0.4}}, 1, 0.4, painted(PaintBox::kPaleGlass, kFire));
        }
    }
    room.block({left, -8, 16.6}, {right, -5.4, 18.3}, 0.3, painted(PaintBox::kSoot, kFire));
    Modeller board = make.panel(left, right, upper, lower, wood);
    for (int i = make.scene() < 0 ? kMostPrizes : std::min(make.scene(), kMostPrizes); i-- > 0;) add_ball(room, kPrizes[i]);

    room.block({left, around.back, 34.6}, {right, -9.6, 40.6}, 0.4, dark);
    add_sign(make, around, {-8.6, 40.6}, {-6, 35.2}, ArcadeScenes::front(ArcadeScenes::kClaw, {2, 7, 22, 13}), dark);
    room.block({left, around.back, 40.2}, {right, -8.2, 41.8}, 0.79, light);
    const double middle = Joinery::length(upper, lower) / 2;
    if (make.fine()) {
        // A stick with a red ball and a red button, and the slot for the rupees
        Joinery::bar(board, {2.6, 0.7, 11.4, 2 * middle - 0.6}, 0, 0.5, pixel(9, 33));
        Joinery::dome(board, 5.2, middle, 0.5, 1.2, 1.4, steel(), 7);
        Joinery::puff(board, {5.4, middle - 0.2, 3.4}, {1.6, 1.6, 1.6}, painted(PaintBox::kGarnet, kGlaze));
        Joinery::dome(board, 9.2, middle, 0.5, 1.1, 0.8, painted(PaintBox::kGarnet, kFire, 0.9));
        Joinery::bar(board, {13.4, 0.8, 16.4, 2 * middle - 0.7}, 0, 0.4, black());
        Joinery::glass(board, {14.3, 1.5, 15.5, 2 * middle - 1.4}, 0.45, 0, pixel(17, 30, kFire));
    } else {
        Joinery::show(board, {3, 29, 21, 34}, {0.4, 0.4, wide - 0.4, 2 * middle - 0.4}, 0.1, 0, light);
    }
    around.end(make, light);
}

// --- Cans of pop -----------------------------------------------------------------------------------------------------

void add_pop_machine(Joinery& make) {
    // Its head is white, and all below that is red.
    const Case around = {{{-8, 39.4}, {-6.4, 38.6}, {-2.2, 28.4}, {-1.4, 26.6}}, {{-7, 39.4}, {-1.5, 26.6}}, 0.8, 23.2, 1.5, -14};
    const Side lower = make.fine() ? Side{{-1.2, 26.8}, {-1.2, 4}, {-1.6, 2.4}, {-1.6, 0}} : Side{{-1.4, 26.8}, {-1.4, 0}};
    const Paint red = pixel(15, 22, kGlaze, 1, 0.6), pale = pixel(5, 3), rim = pixel(5, 6), dark = pixel(21, 36, kGlaze, 1, 0.7);
    around.begin(make, pale);
    for (const double at : {around.left, around.right - around.thick}) make.board(lower, at, at + around.thick, around.back, red);
    Modeller& room = make.room();
    const double left = around.inner_left(), right = around.inner_right(), wide = around.wide();
    const Dot top{-1.9, 27.6}, foot{-1.9, 0};
    const double high = Joinery::length(top, foot);
    make.panel(left, right, {-3.6, 29}, {-2.8, 25}, black());
    Modeller front = make.panel(left, right, top, foot, red);
    Joinery::bar(front, {0, high - 2.6, wide, high}, 0, 0.5, dark);

    // Cans behind a window, buttons with a light, and the cup where they fall
    const double window = 12.6;
    Joinery::bar(front, {0.4, 0.8, window + 1, 18.6}, 0, 0.5, dark);
    Joinery::show(front, ArcadeScenes::front(ArcadeScenes::kCans, {3, 16, 14, 29}), {1.2, 1.6, window + 0.2, 17.8}, 0.55, make.fine() ? 0.5 : 0, pixel(8, 20, kFire));
    Joinery::bar(front, {window + 2, 0.8, wide - 0.4, 18.6}, 0, 0.5, dark);
    if (make.fine()) {
        for (int i = 0; i < 6; i++) Joinery::bar(front, {window + 2.8, 1.8 + i * 2.8, wide - 1.2, 3.6 + i * 2.8}, 0.5, 1, pixel(19, 17 + (i % 5) * 2, kFire));
        Joinery::bar(front, {1.4, 20, window + 0.2, 24}, 0, 0.7, pale);
        Joinery::glass(front, {2.2, 20.7, window - 0.6, 23.4}, 0.75, 0, black());
        Joinery::bar(front, {window + 3, 20, wide - 1.4, 23.6}, 0, 0.7, steel(0.8));
    } else {
        Joinery::show(front, {17, 16, 22, 31}, {window + 2.4, 1.6, wide - 0.8, 17.8}, 0.6, 0, pixel(19, 20, kFire));
    }
    room.block({left, around.back, 27}, {right, -7, 38.8}, 0.8, pale);
    add_sign(make, around, {-7.6, 39}, {-2.4, 27.8}, ArcadeScenes::front(ArcadeScenes::kCans, {1.6, 7, 22.4, 14}), rim);
    for (const double at : {around.left, around.right - around.thick}) make.edge(lower, at, at + around.thick, around.back, red);
    around.end(make, rim);
}

// --- A television on a low table, with a game that nobody has put away -----------------------------------------------

void add_television(Joinery& make) {
    constexpr double kLeft = 2.4, kRight = 29.6, kBack = -17.6, kFront = -7, kTop = 7.4;
    const Paint wood = pixel(6, 17, Matter::kVarnish, 1, 0.65), inner = pixel(8, 21, Matter::kVarnish, 0.8, 0.5);
    Modeller& room = make.room();
    room.block({kLeft + 0.6, kBack, 0}, {kRight - 0.6, kFront - 0.8, 1.2}, 0.2, inner);
    room.block({kLeft + 0.6, kFront - 1.4, 0}, {kRight - 0.6, kFront, 1.3}, 0.4, wood);
    for (const double x : {kLeft + 0.6, 15.1, kRight - 2.4}) room.block({x, kBack, 0.6}, {x + 1.8, kFront - 0.1, 6.4}, 0.4, wood);
    room.block({kLeft, kBack, 5.9}, {kRight, kFront + 0.5, kTop}, 0.6, wood);
    make.foot((kLeft + kRight) / 2, (kBack + kFront) / 2, (kRight - kLeft) / 2, (kFront - kBack) / 2);

    // It leans back a little between its two sides, and its glass bulges
    const Case around = {{{-13.6, 20.2}, {-12.6, 19.8}, {-9, 9.4}, {-8.8, kTop}}, {{-13, 20.2}, {-8.8, kTop}}, 8.4, 24.2, 1.3, -16.8};
    const Paint shell = pixel(12, 5, kGlaze, 1, 0.65), shade = pixel(12, 6, kGlaze, 1, 0.7);
    for (const double at : {around.left, around.right - around.thick}) make.board(around.line(make), at, at + around.thick, around.back, shell);
    make.back(around.left, around.right, around.back, 20);
    const double left = around.inner_left(), right = around.inner_right(), wide = around.wide();
    const Dot over{-12.9, 19.4}, under{-9.3, 8.6};
    Modeller screen = add_screen(make, around, over, under, {10, 7, 22, 15}, 0.7, 0.6, 1.1);
    Joinery::bar(screen, {0, Joinery::length(over, under) - 1, wide, Joinery::length(over, under) + 0.4}, 0, 0.6, shade);
    Joinery::dome(screen, wide - 2.4, Joinery::length(over, under) - 0.3, 0.6, 0.5, 0.4, painted(PaintBox::kRed, kFire));
    room.block({left, around.back, 18}, {right, -12.8, 19.9}, 0.5, shell);
    if (make.fine()) {
        for (int i = 0; i < 3; i++) room.block({left + 2, around.back + 0.7 + i * 1.1, 19.6}, {right - 2, around.back + 1.2 + i * 1.1, 20.1}, 0.2, shade);  // it gets warm
    }
    around.end(make, shell);

    // Its games in a pile, and what one plays them with, at the end of its cord
    const Paint games[] = {pixel(25, 27, Matter::kCloth), pixel(25, 26, Matter::kCloth), pixel(24, 22, Matter::kCloth, 1, 1)};
    for (int i = 0; i < 3; i++) room.block({21.4 + 0.4 * (i % 2), -6.9, i * 1.4}, {28.4 + 0.4 * (i % 2), -2.6 - 0.2 * i, (i + 1) * 1.4}, 0.3, games[i]);
    Modeller label = make.lying(-6.6, 4.25);
    Joinery::show(label, {22, 21, 28, 24}, {21.9, 0.2, 27.9, 3.2}, 0, 0, games[2]);
    room.rod({{{11.6, -8.4, 2.4}, 0.35}, {{11.8, -6.5, 1.2}, 0.35}, {{13.4, -4.8, 0.5}, 0.35}, {{14.2, -3.2, 0.5}, 0.35}, {{12.9, -2.2, 0.5}, 0.35}, {{11, -3, 0.8}, 0.35}}, black());
    room.block({6.8, -6.2, 0}, {11.4, -0.8, 1.3}, 0.4, pixel(8, 26));
    Modeller pad = make.lying(-6.2, 1.32);
    Joinery::dome(pad, 9.1, 3.8, 0, 0.8, 0.4, painted(PaintBox::kRed, kGlass));
    Joinery::bar(pad, {8.3, 0.8, 9.9, 2.2}, 0, 0.3, black());
}

}  // namespace

bool is_arcade_machine(ThingShape shape) {
    switch (shape) {
        case ThingShape::kCabinet:
        case ThingShape::kPokerCabinet:
        case ThingShape::kPinball:
        case ThingShape::kRacer:
        case ThingShape::kBallRain:
        case ThingShape::kClawMachine:
        case ThingShape::kPopMachine:
        case ThingShape::kTelevision: return true;
        default: return false;
    }
}

bool has_glass(ThingShape shape) { return shape == ThingShape::kCabinet || shape == ThingShape::kPokerCabinet; }

void add_arcade_machine(ThingShape shape, const SolidPlace& place, bool fine, ShapeFaces& to) {
    ShapeFaces rough;
    const auto build = [&](Joinery make) {
        switch (shape) {
            case ThingShape::kCabinet: add_video_game(make); break;
            case ThingShape::kPokerCabinet: add_card_game(make); break;
            case ThingShape::kPinball: add_pinball(make); break;
            case ThingShape::kRacer: add_racer(make); break;
            case ThingShape::kBallRain: add_ball_rain(make); break;
            case ThingShape::kClawMachine: add_claw_machine(make); break;
            case ThingShape::kPopMachine: add_pop_machine(make); break;
            case ThingShape::kTelevision: add_television(make); break;
            default: break;
        }
    };
    build(Joinery(place, false, rough));
    build(Joinery(place, fine, to));
    finish_joinery(rough, to);
}

}  // namespace beyond
