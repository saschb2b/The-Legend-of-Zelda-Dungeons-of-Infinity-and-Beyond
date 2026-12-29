#include "view/arcade_furniture.h"

#include <cmath>
#include <string_view>
#include <vector>

#include "view/all_around.h"
#include "view/arcade_joinery.h"
#include "view/arcade_prizes.h"
#include "view/arcade_scenes.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Joinery::Paint;
using Picture = Joinery::Picture;
constexpr Matter::Kind kGlaze = Matter::kGlaze, kFire = Matter::kFire, kSteel = Matter::kSteel, kGold = Matter::kGold, kWood = Matter::kVarnish, kLeather = Matter::kGlaze;

Paint pixel(double column, double row, Matter::Kind matter = kGlaze, double light = 1, double foot = 0.75) { return {column, row, matter, light, foot, 0}; }
Paint running(const Picture& picture) { return {picture.left, picture.top, kFire, 1, 0.75, kRuns}; }
Paint brass() { return painted(PaintBox::kGold, kGold); }
Paint steel(double light = 1) { return painted(PaintBox::kPaleIron, kSteel, light); }
Paint black() { return painted(PaintBox::kSoot, kGlaze, 0.5); }

// --- A screen as high as the hall between two towers with horns ------------------------------------------------------

// The letters of its sign are glass tubes, in a field of 4 to 6.
std::vector<Side> letter_of(char letter) {
    switch (letter) {
        case 'C': return {{{4, 0}, {0.8, 0}, {0, 0.8}, {0, 5.2}, {0.8, 6}, {4, 6}}};
        case 'U': return {{{0, 0}, {0, 5.2}, {0.8, 6}, {3.2, 6}, {4, 5.2}, {4, 0}}};
        case 'O': return {{{2, 0}, {3.2, 0}, {4, 0.8}, {4, 5.2}, {3.2, 6}, {0.8, 6}, {0, 5.2}, {0, 0.8}, {0.8, 0}, {2, 0}}};
        case 'H': return {{{0, 0}, {0, 6}}, {{0, 3}, {4, 3}}, {{4, 0}, {4, 6}}};
        case 'P': return {{{0, 6}, {0, 0}, {3.2, 0}, {4, 0.8}, {4, 2.6}, {3.2, 3.4}, {0, 3.4}}};
        default: return {};
    }
}

void add_horn(Modeller& to, double x, double y, double size, double column, double row) {
    to.turned(x, y, {{size, 0}, {size, 1}, {size - 0.8, 1.1}, {size * 0.3, 0.2}}, black());
    Joinery::dome(to, x, y, 0.3, size * 0.42, 0.9, pixel(column, row, kGold));
}

// Behind it stands a small box that makes haze (Staging::let_haze_out), with a handle and a mouth that looks out into the hall. Nobody sees it from above.
void add_haze_box(Modeller& to, double x, double y) {
    constexpr double kHalf = 6, kDeep = 3.4, kHigh = 6.4, kMouth = 1.4, kLong = 1.6;
    // What stands on something has no face below.
    const auto stand = [&](const Vector& low, const Vector& high, const Paint& paint) {
        const double wide = high.x - low.x, deep = high.y - low.y, tall = high.z - low.z;
        const auto face = [&](const Vector& corner, const Vector& right, const Vector& down) {
            to.surface(1, 1, paint, [&](double across, double below) { return corner + right * across + down * below; });
        };
        face({low.x, low.y, high.z}, {wide, 0, 0}, {0, deep, 0});
        face({low.x, high.y, high.z}, {wide, 0, 0}, {0, 0, -tall});
        face({high.x, low.y, high.z}, {-wide, 0, 0}, {0, 0, -tall});
        face({high.x, high.y, high.z}, {0, -deep, 0}, {0, 0, -tall});
        face({low.x, low.y, high.z}, {0, deep, 0}, {0, 0, -tall});
    };
    stand({x - kHalf, y - kDeep, 0}, {x + kHalf, y + kDeep, kHigh}, black());
    stand({x - 3.2, y - 0.7, kHigh}, {x + 3.2, y + 0.7, kHigh + 1.2}, brass());
    const Vector mouth{x, y - kDeep, 4.2};
    to.shell(1, 8, brass(), [&](double along, double below) {
        const double turn = 2 * 3.14159265 * below;
        return mouth + Vector{kMouth * std::sin(turn), -kLong * along, kMouth * std::cos(turn)};
    });
    to.surface(1, 1, black(), [&](double across, double below) { return mouth + Vector{0.85 - 1.7 * across, 0.4 - kLong, 0.85 - 1.7 * below}; });
}

void add_dance_stage(Joinery& make) {
    Modeller& room = make.room();
    const Paint wood = pixel(3, 24, kGlaze, 1, 0.6), neon = pixel(12, 30, kFire);
    const Side tower = make.fine() ? Side{{-12.6, 46.6}, {-11.2, 45.8}, {-3.6, 5}, {-3.2, 0}} : Side{{-11.6, 46.6}, {-3.4, 0}};
    constexpr double kBack = -25, kThick = 13.4;
    for (const double at : {0.4, 80 - 0.4 - kThick}) {
        make.board(tower, at, at + kThick, kBack, wood);
        make.edge(tower, at, at + kThick, kBack, wood);
        const bool west = at < 40;
        const Dot upper{-11.1, 45.2}, lower{-3.5, 5};
        Modeller front = make.on(at, upper, lower);
        const double middle = kThick / 2 + (west ? -0.7 : 0.7), high = Joinery::length(upper, lower);
        if (make.fine()) {
            for (const double y : {8.6, 21.6}) add_horn(front, middle, y, y < 10 ? 4.6 : 5.3, 7, 16);
            // How loud it is
            for (int i = 0; i < 4; i++) Joinery::bar(front, {middle - 4.4, 30 + i * 1.9, middle + 4.4, 31.5 + i * 1.9}, 0, 0.6, pixel(west ? 6 : 72, 45 + i, kFire));
        } else {
            Joinery::show(front, {west ? 2.0 : 67.0, 10, west ? 12.0 : 78.0, 50}, {0.8, 1, kThick - 0.8, high - 2}, 0.05, 0, wood);
        }
        // A tube of glass along the inner edge, in holders of brass
        const double x = west ? kThick - 0.8 : 0.8;
        Joinery::tube(front, {{x, 1}, {x, high - 0.4}}, 0.6, 0.6, neon);
        if (make.fine()) {
            for (const double y : {1.0, high / 2, high - 0.8}) Joinery::bar(front, {x - 0.9, y - 0.5, x + 0.9, y + 0.5}, 0, 1.5, brass());
        }
        Joinery::bar(front, {0.2, high - 0.6, kThick - 0.2, high + 1.4}, 0, 0.7, brass());
    }
    make.foot(40, -13, 40.6, 13);
    make.back(0.4, 79.6, kBack, 46);
    make.vents(40, kBack, 30);
    if (AllAround::is_on()) add_haze_box(room, 58, kBack - 6.6);

    // Between them the screen, and its front below it with one more tube
    constexpr double kLeft = 13.8, kRight = 66.2, kWide = kRight - kLeft;
    make.panel(kLeft - 0.4, kRight + 0.4, {-25, 46}, {-20, 41}, black());
    Modeller below = make.panel(kLeft, kRight, {-5.4, 12}, {-4.4, 0}, wood);
    if (make.fine()) Joinery::bar(below, {2, 3.6, kWide - 2, 9.6}, 0, 0.5, pixel(20, 46, kGlaze));
    Joinery::bar(below, {0, 10.2, kWide, 12}, 0, 0.6, brass());
    room.block({kLeft, -9.6, 10.6}, {kRight, -4.6, 13}, 0.8, wood);
    room.rod({{{kLeft + 0.4, -4.9, 13.2}, 0.6}, {{kRight - 0.4, -4.9, 13.2}, 0.6}}, neon);
    const Dot over{-19.4, 43}, under{-9, 13};
    const double tall = Joinery::length(over, under);
    Modeller screen = make.panel(kLeft, kRight, over, under, black());
    for (const bool east : {false, true}) {
        screen.surface(1, 1, wood, [&](double across, double top) {
            const bool is_inner = (across > 0.5) != east;
            return Vector{east ? kWide - (is_inner ? 2.4 : 0) : is_inner ? 2.4 : 0, top * tall, is_inner ? 0.1 : 2.2};
        });
    }
    const Picture picture = make.scene() < 0 ? Picture{18, 13, 62, 41} : ArcadeScenes::picture(ArcadeScenes::kDance);
    Joinery::show(screen, picture, {2.4, 1.6, kWide - 2.4, tall - 1}, 0.2, 1.8, running(picture));

    // The sign: letters of tubes before painted wood, and lamps that light up one after the other
    const Dot top{-25.4, 54}, foot{-19.6, 42};
    const double high = Joinery::length(top, foot);
    room.block({kLeft + 0.6, -28, 42}, {kRight - 0.6, -24.4, 53.4}, 0.7, wood);
    Modeller sign = make.on(kLeft, top, foot);
    constexpr double kSign = kWide;
    sign.block({0, 0, -2}, {kSign, high, 0.4}, 0.7, brass());
    Joinery::bar(sign, {1.7, 1.7, kSign - 1.7, high - 1.7}, 0.2, 0.8, pixel(16, 5));
    constexpr std::string_view kName = "CUCCO HOP";
    constexpr double kLetter = 0.92, kHigh = 1.12, kStep = 5.3;
    if (make.fine()) {
        for (size_t i = 0; i < kName.size(); i++) {
            for (Side line : letter_of(kName[i])) {
                for (Dot& dot : line) dot = {3.2 + static_cast<double>(i) * kStep + dot.x * kLetter, 3.1 + dot.y * kHigh};
                Joinery::tube(sign, line, 0.9, 0.55, pixel(19, 3, kFire));
            }
        }
        for (int i = 0; i < 13; i++) {
            const double x = 1 + i * (kSign - 2) / 12;
            Joinery::dome(sign, x, 0.9, 0.4, 0.7, 0.8, pixel(16 + i * 4, 0, kFire), 7);
            Joinery::dome(sign, x, high - 0.9, 0.4, 0.7, 0.8, pixel(16 + i * 4, 10, kFire), 7);
        }
    } else {
        Joinery::show(sign, ArcadeScenes::front(ArcadeScenes::kTitle, {15, 1.2, 65, 9.8}), {1.7, 1.7, kSign - 1.7, high - 1.7}, 0.85, 0, pixel(19, 3, kFire));
    }
}

// --- Tables with a game under the glass of their top -----------------------------------------------------------------

struct Table {
    double column, row, wide, deep, y, high;  // the middle of its top in the picture, half its size, where it stands
    double glass_wide, glass_deep;            // half the size of what one sees through
};

void add_table(Joinery& make, const Table& table) {
    Modeller& room = make.room();
    const Paint wood = pixel(table.column, table.row + table.deep - 2, kWood, 1, 0.6), rim = pixel(table.column, table.row - table.deep + 0.6, kWood);
    const double wide = table.wide, high = table.high, flat = table.deep / table.wide;
    room.turned(table.column, table.y, {{wide * 0.4, 0}, {wide * 0.4, 0.8}, {wide * 0.3, 1.8}, {wide * 0.13, 3}, {wide * 0.12, high - 6}, {wide * 0.2, high - 4}}, steel(0.8), 0.8);
    room.turned(table.column, table.y, {{wide * 0.8, high - 4.4}, {wide * 0.96, high - 3.4}, {wide, high - 2}, {wide, high - 1}, {wide * 0.96, high - 0.2}, {wide * 0.9, high}}, rim, flat);
    Modeller top = make.lying(table.y - table.row, high);
    const Dot middle{table.column, table.row};
    const int dots = make.fine() ? 28 : 16;
    top.plate(oval(middle, wide * 0.92, table.deep * 0.92, dots), middle, -0.2, 0, 0.1, wood);
    top.plate(oval(middle, table.glass_wide + 1.2, table.glass_deep + 1.2, dots), middle, 0, 0.5, 0.4, brass());
    const Picture glass{table.column - table.glass_wide, table.row - table.glass_deep, table.column + table.glass_wide, table.row + table.glass_deep};
    const Picture picture = make.scene() < 0 ? glass : ArcadeScenes::picture(ArcadeScenes::kEggs);
    top.show(picture, glass);
    top.plate(oval(middle, table.glass_wide, table.glass_deep, dots), middle, 0.4, 0.6, 0.1, running(picture), 0.8);
    make.foot(table.column, table.y, wide * 0.9, table.deep * 0.9, true);
    make.shade(table.column - wide * 0.8, table.column + wide * 0.8, table.y - table.deep * 0.6, high - 0.4);
}

void add_round_table(Joinery& make) {
    add_table(make, {22, 14.5, 21, 13.6, -13.8, 16.4, 12.6, 7.8});
    Modeller top = make.lying(-13.8 - 14.5, 16.4);
    // One button for each who plays
    for (const Dot& at : {Dot{22, 3.4}, Dot{5, 14}, Dot{39, 14}, Dot{22, 25.4}}) {
        if (make.fine()) top.turned(at.x, at.y, {{1.5, 0}, {1.5, 0.5}, {1.1, 0.6}, {0, 0.6}}, brass());
        Joinery::dome(top, at.x, at.y, 0.4, 1, 0.7, pixel(at.x < 20 ? 4 : at.x > 30 ? 39 : 21, at.y < 10 ? 3 : at.y > 20 ? 25 : 13, kFire), 6);
    }
}
void add_small_table(Joinery& make) { add_table(make, {13, 8.4, 12, 8.4, -8.6, 14.4, 5.4, 3.6}); }

// --- To sit on -------------------------------------------------------------------------------------------------------

void add_stool(Joinery& make) {
    Modeller& room = make.room();
    room.turned(6, -4.4, {{3.6, 0}, {3.6, 0.6}, {2.8, 1.2}, {0.8, 1.8}, {0.8, 6.8}}, steel(), 0.86);
    room.turned(6, -4.4, {{4.4, 6.4}, {5, 6.8}, {5, 7.6}, {4.7, 7.8}}, brass(), 0.86);
    room.turned(6, -4.4, {{5, 7.6}, {5.5, 8.6}, {5.2, 9.8}, {3.6, 10.6}, {1.6, 10.8}, {0, 10.6}}, pixel(6, 3, kLeather), 0.86);
    make.foot(6, -4.4, 5, 4.4, true);
    make.shade(2, 10, -7, 9.6);
}

// Leather with nails of brass. One sees it from behind.
void add_racer_seat(Joinery& make) {
    Modeller& room = make.room();
    const Paint leather = pixel(3, 8, kLeather, 1, 0.6), light = pixel(8, 1, kLeather), dark = pixel(5, 8, kLeather);
    room.turned(10, -8, {{5, 0}, {5, 0.8}, {3.6, 1.6}, {1.5, 2.2}, {1.5, 7}}, steel(0.9), 0.86);
    room.block({2, -14.6, 6.4}, {18, -3, 10.4}, 1.8, leather, 0.8);
    for (const double x : {1.0, 16.4}) room.block({x, -13.4, 9}, {x + 2.6, -4, 13.6}, 1.1, light);
    // Its back leans to the one who drives. It is stuffed in three rolls.
    Modeller back = make.room().leaning({1, -4.8, 23.4}, 0.16);
    back.block({0, 0, -2.4}, {18, 17, 0.6}, 2.2, leather);
    if (make.fine()) {
        for (int i = 0; i < 3; i++) {
            back.surface(4, 1, dark, [&](double across, double below) {
                const double a = across * 2 - 1;
                return Vector{3.2 + i * 4 + across * 3.6, 2.6 + below * 9.4, 0.6 + 1.1 * (1 - a * a)};
            });
        }
        for (int i = 0; i < 6; i++) Joinery::dome(back, 2.4 + i * 2.64, 14.4, 0.6, 0.5, 0.45, brass(), 5);
    }
    back.rod({{{1.6, 0.6, -0.8}, 1}, {{16.4, 0.6, -0.8}, 1}}, light);
    make.foot(10, -7.6, 9, 6.6, true);
    make.shade(2, 18, -7, 22);
}

// --- What one can win ------------------------------------------------------------------------------------------------

// Three boards, each before the one above it, and a row of lamps over them
void add_prizes(Joinery& make) {
    Modeller& room = make.room();
    const Paint wood = pixel(1, 20, kWood, 1, 0.6), board = pixel(50, 15, kWood), dark = pixel(50, 5, kWood, 1, 0.8);
    const Side side = make.fine() ? Side{{-14, 46.6}, {-12.8, 45.8}, {-10.4, 34}, {-6.2, 19}, {-2, 4}, {-2, 0}} : Side{{-13.2, 46.6}, {-2, 4}, {-2, 0}};
    constexpr double kBack = -18, kLeft = 0.4, kRight = 103.6, kThick = 2;
    for (const double at : {kLeft, kRight - kThick}) make.board(side, at, at + kThick, kBack, wood);
    make.foot(52, -9, 52.6, 9);
    make.back(kLeft, kRight, kBack, 46);
    constexpr double kFrom = kLeft + kThick, kTo = kRight - kThick;
    make.panel(kFrom, kTo, {-2.4, 3}, {-2.4, 0}, dark);
    struct Shelf {
        double y, z, back;   // its front edge, its top, and where the wall behind it begins
        double top, bottom;  // of its picture
    };
    int number = 0;
    for (const Shelf& shelf : {Shelf{-2, 3.6, -8, 32, 41}, Shelf{-6.2, 17.4, -11.6, 18, 28}, Shelf{-10.2, 31.4, -15, 4, 15}}) {
        const double wide = kTo - kFrom;
        Modeller wall = make.panel(kFrom, kTo, {shelf.back - 1.6, shelf.z + 13}, {shelf.back + 1, shelf.z}, dark);
        room.block({kFrom - 0.4, shelf.back + 0.4, shelf.z - 1.4}, {kTo + 0.4, shelf.y, shelf.z}, 0.5, board);
        if (make.fine()) {
            for (int i = 0; i < 10; i++) add_prize(prize_at(number, i), room, {7.8 + i * 9.8, (shelf.back + shelf.y) / 2 + 0.6, shelf.z});
        } else {
            Joinery::show(wall, {3, shelf.top, 101, shelf.bottom}, {0, 3.2, wide, 13.2}, 1.6, 0, dark);
        }
        number++;
    }
    const Dot top{-15.4, 47}, foot{-12.8, 42.6};
    room.block({kFrom, kBack, 42}, {kTo, -14.4, 46.4}, 0.6, wood);
    Modeller sign = make.on(kFrom, top, foot);
    sign.block({0, 0, -1.4}, {kTo - kFrom, Joinery::length(top, foot), 0.4}, 0.5, pixel(50, 2, kWood));
    for (int i = 0; i < 17; i++) {
        const double x = (3.5 + i * 6 - kFrom);
        if (make.fine()) Joinery::dome(sign, x, 2.6, 0.4, 1.1, 1, pixel(4 + i * 6, 1, kFire), 7);
        else Joinery::glass(sign, {x - 0.8, 1.8, x + 0.8, 3.4}, 0.5, 0, pixel(4 + i * 6, 1, kFire));
    }
    for (const double at : {kLeft, kRight - kThick}) make.edge(side, at, at + kThick, kBack, board);
}

// The ice, the lights and the painted band on the front have a drawing of their own (ice_drawing).
void add_ice_table(Joinery& make) {
    Modeller& room = make.room();
    const Paint blue = painted(PaintBox::kNight, kGlaze), ivory = painted(PaintBox::kCream, kGlaze, 1.4);
    make.foot(36, -20, 33, 18);
    // Flat boards meet edge to edge. The openings in the end rails run through to the ice.
    const auto face = [&](Vector at, Vector across, Vector down, const Paint& paint) {
        room.surface(1, 1, paint, [&](double u, double v) { return at + across * u + down * v; });
    };
    const auto sides = [&](double x, double y, double w, double h, double z, double high, const Paint& paint, bool north = true, bool south = true) {
        const Vector below{0, 0, z - high};
        if (north) face({x + w, y, high}, {-w, 0, 0}, below, paint);
        face({x, y, high}, {0, h, 0}, below, paint);
        face({x + w, y + h, high}, {0, -h, 0}, below, paint);
        if (south) face({x, y + h, high}, {w, 0, 0}, below, paint);
    };
    for (double x : {7.0, 55.0}) sides(x, -35, 10, 30, 0, 3, black());
    for (double y : {-35.0, 0.0}) face({0, y, 3}, {72, 0, 0}, {0, -5, 0}, blue);
    for (double x : {0.0, 17.0, 65.0}) face({x, -5, 3}, {x == 17 ? 38.0 : 7.0, 0, 0}, {0, -30, 0}, blue);
    sides(0, -40, 72, 40, 3, 13.6, blue);
    face({6, -35.5, 13.6}, {60, 0, 0}, {0, 31, 0}, painted(PaintBox::kSky, kGlaze));
    for (double x : {0.0, 66.0}) {
        face({x, -24.6, 13.6}, {6, 0, 0}, {0, 9.2, 0}, blue);
        for (double y : {-35.5, -15.4}) {
            sides(x, y, 6, 10.9, 13.6, 16, ivory, y > -20, y < -20);
            face({x, y, 16}, {6, 0, 0}, {0, 10.9, 0}, ivory);
        }
    }
    for (double y : {-40.0, -4.5}) {
        sides(0, y, 72, 4.5, 13.6, 16, blue, y < -20, y > -20);
        face({y < -20 ? 6.0 : 66.0, y < -20 ? -35.5 : -4.5, 16}, {y < -20 ? 60.0 : -60.0, 0, 0}, {0, 0, -2.4}, blue);
        face({5.5, y, 16}, {61, 0, 0}, {0, 4.5, 0}, ivory);
        for (double x : {0.0, 66.5}) {
            sides(x, y, 5.5, 4.5, 16, 16.5, brass());
            face({x, y, 16.5}, {5.5, 0, 0}, {0, 4.5, 0}, brass());
        }
    }
}

}  // namespace

bool is_arcade_furniture(ThingShape shape) {
    switch (shape) {
        case ThingShape::kDanceStage:
        case ThingShape::kIceTable:
        case ThingShape::kRoundTable:
        case ThingShape::kSmallTable:
        case ThingShape::kStool:
        case ThingShape::kRacerSeat:
        case ThingShape::kPrizes: return true;
        default: return false;
    }
}

void add_arcade_furniture(ThingShape shape, const SolidPlace& place, bool fine, ShapeFaces& to) {
    ShapeFaces rough;
    const auto build = [&](Joinery make) {
        switch (shape) {
            case ThingShape::kDanceStage: add_dance_stage(make); break;
            case ThingShape::kIceTable: add_ice_table(make); break;
            case ThingShape::kRoundTable: add_round_table(make); break;
            case ThingShape::kSmallTable: add_small_table(make); break;
            case ThingShape::kStool: add_stool(make); break;
            case ThingShape::kRacerSeat: add_racer_seat(make); break;
            case ThingShape::kPrizes: add_prizes(make); break;
            default: break;
        }
    };
    build(Joinery(place, false, rough));
    build(Joinery(place, fine, to));
    finish_joinery(rough, to);
}

}  // namespace beyond
