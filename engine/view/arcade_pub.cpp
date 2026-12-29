#include "view/arcade_pub.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

#include "view/arcade_case.h"
#include "view/arcade_scenes.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using namespace arcade_case;
constexpr double kPi = 3.14159265358979323846;
constexpr Matter::Kind kOak = Matter::kVarnish, kLeather = Matter::kClay;

// The table: from the first of its picture's columns to the last, and from the wall to its front. Its top is as high as that.
constexpr double kWest = 0.4, kEast = 22.6, kMiddle = 11.5, kBack = -24, kFront = -8.4, kTop = 12;

// --- Few faces for what is small --------------------------------------------------------------------------------------

// The front and both sides of a box whose top is covered
void add_sides(Modeller& to, double left, double right, double back, double front, double low, double high, const Paint& paint) {
    add_face(to, {left, back, high}, {left, front, high}, {left, back, low}, {left, front, low}, paint);
    add_face(to, {right, front, high}, {right, back, high}, {right, front, low}, {right, back, low}, paint);
    add_face(to, {left, front, high}, {right, front, high}, {left, front, low}, {right, front, low}, paint);
}

// Turned on a lathe: how wide it is at such a height, from above to below
void add_turned(Modeller& to, double x, double y, double flat, const std::vector<Dot>& line, int columns, const Paint& paint) {
    const size_t last = line.size() - 1;
    to.surface(columns, static_cast<int>(last), paint, [&](double across, double below) {
        const Dot& at = line[static_cast<size_t>(std::lround(below * static_cast<double>(last)))];
        const double angle = -2 * kPi * across - kPi / 2;
        return Vector{x + std::cos(angle) * at.x, y + std::sin(angle) * at.x * flat, at.y};
    });
}

void add_post(Modeller& to, const Vector& top, const Vector& foot, double thick, const Paint& paint) {
    to.surface(5, 1, paint, [&](double across, double below) {
        const double angle = -2 * kPi * across - kPi / 2;
        const Vector& at = below < 0.5 ? top : foot;
        return Vector{at.x + std::cos(angle) * thick, at.y + std::sin(angle) * thick, at.z};
    });
}

// --- The table -------------------------------------------------------------------------------------------------------

void add_table(Joinery& make) {
    const Paint oak = pixel(2, 35, kOak, 0.86, 0.7), pale = pixel(3, 37, kOak, 0.82, 0.9), dark = pixel(2, 35, kOak, 0.32, 1);
    Modeller& room = make.room();
    add_sides(room, kWest + 1, kEast - 1, kBack, kFront - 0.6, 0, 1.3, dark);
    if (make.fine()) {
        room.block({kWest + 0.4, kBack, 1.1}, {kEast - 0.4, kFront, 9.1}, 0.45, oak);
        add_sides(room, kWest + 0.36, kEast - 0.36, kBack, kFront + 0.04, 4.85, 5.2, dark);  // between its two planks
    } else {
        add_sides(room, kWest + 0.4, kEast - 0.4, kBack, kFront, 1.1, 9.1, oak);
    }
    add_sides(room, kWest + 0.9, kEast - 0.9, kBack, kFront - 0.5, 9, 9.9, dark);
    room.block({kWest, kBack, 9.7}, {kEast, kFront + 0.5, kTop}, 0.6, pale);
    make.foot(kMiddle, (kBack + kFront) / 2, (kEast - kWest) / 2 + 0.6, (kFront - kBack) / 2 + 0.8);
    make.back(kWest, kEast, kBack, kTop);
    if (!make.fine()) return;
    Modeller front = make.on(0, {kFront, kTop}, {kFront, 0});
    for (const double y : {4.8, 9.0}) {
        for (const double x : {kWest + 1.6, kEast - 1.6}) Joinery::dome(front, x, y, -0.05, 0.42, 0.3, brass(), 5);
    }
}

// A roll of leather lies around three sides of it. It is sewn into cushions, and every seam draws it in. `along` goes from the north-west corner over
// the front to the north-east one.
struct Roll {
    static constexpr double kOut = 1.35, kUp = 1.45, kZ = kTop + 0.35, kLine = 1.7, kNorth = -22, kSouth = kFront - 0.7, kBend = 1.3;
    static constexpr double kSide = kSouth - kBend - kNorth, kArc = kBend * kPi / 2, kAhead = kEast - kWest - 2 * (kLine - kWest) - 2 * kBend;
    static constexpr double kLong = 2 * kSide + 2 * kArc + kAhead;
    static constexpr int kCushions = 9;

    struct Knot {
        Dot at, out;
        double thick;
    };
    static Knot at(double along) {
        const double west = kLine, east = kWest + kEast - kLine;
        const double each = kLong / kCushions, part = along / each - std::floor(along / each), seam = std::min(part, 1 - part) * each;
        const double thick = 0.80 + 0.20 * std::sqrt(std::min(seam / 0.55, 1.0));
        const auto bend = [&](double x, double angle) { return Knot{{x + std::cos(angle) * kBend, kSouth - kBend + std::sin(angle) * kBend}, {std::cos(angle), std::sin(angle)}, thick}; };
        if (along < kSide) return {{west, kNorth + along}, {-1, 0}, thick};
        along -= kSide;
        if (along < kArc) return bend(west + kBend, kPi - along / kBend);
        along -= kArc;
        if (along < kAhead) return {{west + kBend + along, kSouth}, {0, 1}, thick};
        along -= kAhead;
        if (along < kArc) return bend(east - kBend, kPi / 2 - along / kBend);
        return {{east, kSouth - kBend - (along - kArc)}, {1, 0}, thick};
    }
    // Around it, from below its outer side over its top to the inner one
    static Vector over(const Knot& knot, double turn, double more = 0) {
        const double angle = (turn * 220 - 45) * kPi / 180, out = std::cos(angle) * (kOut * knot.thick + more), up = std::sin(angle) * (kUp * knot.thick + more);
        return {knot.at.x + knot.out.x * out, knot.at.y + knot.out.y * out, kZ + up};
    }
};

void add_roll(Joinery& make) {
    const Paint leather = pixel(1, 20, kLeather, 1, 0.8), below = pixel(2, 20, kLeather, 1, 0.8);
    Modeller& room = make.room();
    std::vector<double> stops;  // where its rows of faces begin
    const double each = Roll::kLong / Roll::kCushions;
    if (make.fine()) {
        for (int i = 0; i < Roll::kCushions; i++) {
            for (const double part : {0.0, 0.12, 0.88}) stops.push_back((i + part) * each);
        }
        for (int i = 0; i <= 3; i++) {
            const double turned = Roll::kArc * i / 3;
            stops.push_back(Roll::kSide + turned);
            stops.push_back(Roll::kLong - Roll::kSide - turned);
        }
    } else {
        for (const double bend : {0.0, Roll::kArc}) stops.push_back(Roll::kSide + bend), stops.push_back(Roll::kLong - Roll::kSide - bend);
        stops.push_back(0);
    }
    stops.push_back(Roll::kLong);
    std::sort(stops.begin(), stops.end());
    stops.erase(std::unique(stops.begin(), stops.end(), [](double a, double b) { return b - a < 0.2; }), stops.end());
    const int rows = static_cast<int>(stops.size()) - 1;
    // The lower band has the darker skin.
    constexpr double kBand = 0.26;
    for (const bool is_band : {true, false}) {
        const int columns = is_band ? 1 : make.fine() ? 3 : 2;
        room.surface(rows, columns, is_band ? below : leather, [&](double across, double under) {
            const Roll::Knot knot = Roll::at(stops[static_cast<size_t>(std::lround(across * rows))]);
            return Roll::over(knot, is_band ? kBand * (1 - under) : kBand + (1 - kBand) * (1 - under));
        });
    }
    if (!make.fine()) return;
    for (int i = 1; i < Roll::kCushions; i++) {
        room.surface(1, 3, pixel(2, 20, kLeather, 0.6), [&](double across, double under) {
            return Roll::over(Roll::at(i * each + (across - 0.5) * 0.26), 0.05 + 0.85 * (1 - under), 0.07);
        });
    }
    // Nails hold it to the edge of the table.
    Modeller front = make.on(0, {kFront + 0.5, kTop}, {kFront + 0.5, 0});
    for (int i = 0; i < 9; i++) Joinery::dome(front, kMiddle + (i - 4) * 2.35, 1.25, -0.05, 0.34, 0.24, brass(), 4);
}

// --- What stands in it -----------------------------------------------------------------------------------------------

struct Lamps {
    double first, apart;  // where they are on the board, and in the drawing
    int count;
    double light;
    PaintBox::Colour glow;
    double strong;
};
constexpr Lamps kOfCards{7, 4, 3, 0.92, PaintBox::kScarlet, 0.42}, kOfMoth{8, 6, 2, 0.60, PaintBox::kEmber, 0.28};

// A button is a lamp in a black ring.
void add_button(Modeller& board, double x, double y, double column, const Lamps& lamps) {
    constexpr double kPlate = 0.3;
    Joinery::dome(board, x, y, kPlate, 1.6, 0.8, black(), 7);
    Joinery::dome(board, x, y, kPlate + 0.3, 0.98, 0.8, pixel(column, 21, kFire, lamps.light), 7);
    if (!board.is_fine()) return;
    board.gleam({x - 0.2, y - 0.28, kPlate + 0.95}, {0.5, 0, 0}, {0, 0.4, 0}, painted(PaintBox::kLinen, Matter::kShade, 0.7));
    board.gleam({x, y, kPlate + 1}, {3.2, 0, 0}, {0, 2.6, 0}, painted(lamps.glow, Matter::kShade, lamps.strong));
}

// The frame of the screen goes down to the glass on all four sides, and has some of its light.
void add_frame(Modeller& screen, double wide, double high, double aside, double above) {
    constexpr double kDeep = 1.2;
    const Paint edge = painted(PaintBox::kDarkIron, kGlaze, 0.62, 1);
    const Dot outer[] = {{0, 0}, {wide, 0}, {wide, high}, {0, high}}, inner[] = {{aside, above}, {wide - aside, above}, {wide - aside, high - above}, {aside, high - above}};
    for (int i = 0; i < 4; i++) {
        const Dot &a = outer[i], &b = outer[(i + 1) % 4], &c = inner[i], &d = inner[(i + 1) % 4];
        screen.surface(1, 1, edge, [&](double across, double below) {
            const Dot &from = below < 0.5 ? a : c, &to = below < 0.5 ? b : d;
            return Vector{across < 0.5 ? from.x : to.x, across < 0.5 ? from.y : to.y, below < 0.5 ? kDeep : 0.12};
        });
    }
}

// By day one sees a window in the glass.
void add_window(Modeller& screen, double x, double y, double z) {
    const Paint pane = painted(PaintBox::kPaleGlass, Matter::kShade, 0.11);
    for (int i = 0; i < 4; i++) {
        const Vector middle{x + (i % 2) * 1.75 - (i / 2) * 0.35, y + (i / 2) * 1.5 - (i % 2) * 0.12, z};
        screen.gleam(middle, {0.78, -0.05, 0}, {-0.16, 0.66, 0}, pane, 0);
    }
}

void add_cabinet(Joinery& make) {
    const Case around = {{{-22.9, 39.3}, {-21.2, 38.9}, {-18.2, 35.9}, {-17.3, 34}, {-17.3, 32.2}, {-18.5, 29.8}, {-15, 20.4}, {-11.8, 17.8}, {-10.6, 16.3}, {-10.5, 14.4}, {-11, kTop}},
                         {{-22, 39.2}, {-17.6, 34.4}, {-18.3, 29}, {-15.2, 20.6}, {-10.6, 16}, {-11, kTop}}, 3, 20, 1.5, kBack};
    const Paint own = pixel(10, 24, kGlaze, 1, 0.8), darker = pixel(4, 22, kGlaze, 1, 0.7), post = painted(PaintBox::kDarkIron, kGlaze, 0.55);
    const bool is_moth = scene_of(make) == ArcadeScenes::kMoth;
    const Lamps& lamps = is_moth ? kOfMoth : kOfCards;
    Modeller& room = make.room();
    const double left = around.inner_left(), right = around.inner_right(), wide = around.wide();
    around.boards(make, post);
    make.back(around.left, around.right, around.back, 38, kTop - 0.2);
    make.vents(kMiddle, around.back, 33);

    // Its foot, with the author's paint
    make.panel(left, right, {-11.3, 13.6}, {-11.3, kTop}, black());
    add_strip(make, around, {-11.6, 15.6}, {-11.2, 13.3}, {5, 26, 18, 28}, look_of(make));

    // The board: a plate of enamel in a dark rim, on that the buttons, and before it a round lip
    const Dot upper{-15.7, 19.4}, lower{-11.5, 15.7};
    const double deep = Joinery::length(upper, lower), plate = deep - 0.7;
    Modeller board = make.panel(left, right, upper, lower, darker);
    const int pieces = make.fine() ? 3 : 1;
    board.surface(pieces, pieces, own, [&](double across, double below) {
        const auto place = [&](double part, double from, double till) {  // its outer pieces are its worn edges
            return !make.fine() || part < 0.01 || part > 0.99 ? from + (till - from) * part : part < 0.5 ? from + 0.4 : till - 0.4;
        };
        const bool is_edge = make.fine() && (std::min(across, below) < 0.01 || std::max(across, below) > 0.99);
        return Vector{place(across, 0.6, wide - 0.6), place(below, 0.5, plate), is_edge ? 0 : 0.3};
    });
    board.surface(1, make.fine() ? 3 : 1, pixel(10, 25), [&](double across, double below) {
        const double angle = kPi / 2 + (make.fine() ? 0.5 : 0.8) - below * (make.fine() ? 2.1 : 1.8);
        return Vector{across * wide, deep - 0.2 + std::cos(angle) * 0.62, std::sin(angle) * 0.62};
    });
    for (int i = 0; i < lamps.count; i++) {
        const double column = lamps.first + i * lamps.apart;
        add_button(board, column + 0.5 - left, 2.2, column, lamps);
    }
    if (make.fine()) {
        const auto plate_at = [&](double x, double y, double half, double high, double z, const Paint& paint) { Joinery::glass(board, {x - half, y - high, x + half, y + high}, z, 0, paint); };
        for (const double x : {1.35, wide - 1.35}) {
            for (const double y : {1.25, plate - 0.75}) plate_at(x, y, 0.22, 0.22, 0.36, steel());
        }
        // Between its two buttons, or below the three, one puts the money.
        const double x = wide / 2, y = is_moth ? 2.3 : 4;
        plate_at(x, y, 1.1, 0.5, 0.36, steel(0.9));
        plate_at(x, y, 0.6, 0.13, 0.42, black());
    }

    const Dot over{-20, 29.6}, under{-16.2, 19.7};
    const double high = Joinery::length(over, under), aside = 1.1, above = 0.9;
    add_face(room, {left, under.x, under.y + 0.1}, {right, under.x, under.y + 0.1}, {left, upper.x + 0.1, upper.y}, {right, upper.x + 0.1, upper.y}, black());
    Modeller screen = add_screen(make, around, over, under, {6, 9, 17, 18}, 1, above, 0.75);
    if (make.fine()) {
        add_frame(screen, wide, high, aside, above);
        add_window(screen, 3.4, 2.9, 0.62);
    }

    add_face(room, {left, -17.9, 32.5}, {right, -17.9, 32.5}, {left, over.x, over.y - 0.2}, {right, over.x, over.y - 0.2}, black());
    add_sign(make, around, {-19.2, 35.7}, {-17.8, 32.4}, make.scene() < 0 ? Picture{5, 5, 18, 7} : is_moth ? ArcadeScenes::sign(look_of(make)) : ArcadeScenes::strip(look_of(make)), black());
    // The lid lies on an edge of steel, and the warm air gets out through it.
    add_face(room, {left, -18.6, 36.5}, {right, -18.6, 36.5}, {left, -18.2, 35.4}, {right, -18.2, 35.4}, steel(0.75));
    room.block({left - 0.4, kBack, 36.2}, {right + 0.4, -18.9, 38.5}, 0.75, pixel(10, 2, kGlaze, 1.05));
    if (make.fine()) {
        for (int i = 0; i < 3; i++) {
            const double y = kBack + 1.1 + i * 1.05;
            add_face(room, {left + 2.6, y, 38.54}, {right - 2.6, y, 38.54}, {left + 2.6, y + 0.45, 38.54}, {right - 2.6, y + 0.45, 38.54}, darker);
        }
    }
    around.end(make, post);
}

// --- And before it ---------------------------------------------------------------------------------------------------

void add_stool(Joinery& make) {
    constexpr double kY = -3.2, kFlat = 0.86, kSeat = 5.2, kRing = 3.1;
    const Paint leg = pixel(8, 45, Matter::kIron, 1, 0.8), rim = pixel(7, 36, kSteel), teal = pixel(10, 36, kLeather, 1, 0.85);
    const int columns = make.fine() ? 14 : 8;
    Modeller& room = make.room();
    const auto add_legs = [&](double ahead) {
        for (const double side : {-1.0, 1.0}) add_post(room, {kMiddle + side * 2.4, kY + ahead * 2, 8.4}, {kMiddle + side * 4, kY + ahead * 3.4, 0}, 0.55, leg);
    };
    add_legs(-1);
    if (make.fine()) add_turned(room, kMiddle, kY, kFlat, {{3.3, kRing - 0.25}, {3.35, kRing + 0.3}, {3.95, kRing + 0.3}, {4, kRing - 0.3}}, columns, rim);
    add_legs(1);
    add_turned(room, kMiddle, kY, kFlat, {{kSeat - 0.3, 9.7}, {kSeat, 9.1}, {kSeat - 0.1, 8.3}, {4.1, 7.6}}, columns, rim);
    add_turned(room, kMiddle, kY, kFlat, {{0, 11.1}, {2.4, 11.05}, {kSeat - 0.8, 10.4}, {kSeat - 0.45, 9.5}}, columns, teal);
    if (make.fine()) Joinery::dome(room, kMiddle, kY, 11, 0.55, 0.2, pixel(10, 35, kLeather), 5);
    make.foot(kMiddle, kY, 4.6, 3.9, true);
}

// --- The pool table --------------------------------------------------------------------------------------------------

// Its cloth lies between four cushions, and a rail of wood goes around those.
struct Pool {
    static constexpr double kLeft = 0.6, kRight = 27.4, kFar = -38.6, kNear = -1.8, kRail = 3.9, kHigh = 11, kCloth = 9.6;
    static constexpr double kWestern = kLeft + kRail, kEastern = kRight - kRail, kNorthern = kFar + kRail, kSouthern = kNear - kRail;
};

// All of it that is `out` so far from the cloth and so high: from there to the outside
void add_rails(Modeller& to, const std::vector<Dot>& line, const Paint& paint) {
    const Dot corners[] = {{Pool::kWestern, Pool::kSouthern}, {Pool::kEastern, Pool::kSouthern}, {Pool::kEastern, Pool::kNorthern}, {Pool::kWestern, Pool::kNorthern}};
    const Dot ways[] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    const size_t last = line.size() - 1;
    for (const int side : {2, 3, 1, 0}) {
        Paint wood = paint;
        if (side % 2 && paint.matter == kOak) wood.flags = kGrownUp;  // its grain runs along
        to.surface(1, static_cast<int>(last), wood, [&](double across, double below) {
            const int end = (side + (across > 0.5)) % 4;
            const Dot& at = line[static_cast<size_t>(std::lround(below * static_cast<double>(last)))];
            return Vector{corners[end].x + ways[end].x * at.x, corners[end].y + ways[end].y * at.x, at.y};
        });
    }
}

// It is in the west (-1) or in the east (1), and in the north, in the middle or in the south.
Dot hole_of(double east, double south) {
    return {east < 0 ? Pool::kWestern - (south == 0 ? 0.9 : 0.4) : Pool::kEastern + (south == 0 ? 0.9 : 0.4),
            south == 0 ? (Pool::kNorthern + Pool::kSouthern) / 2 : south < 0 ? Pool::kNorthern - 0.4 : Pool::kSouthern + 0.4};
}

constexpr double kHoleWide = 1.8;

// A dark hole
void add_hole(Modeller& to, double east, double south) {
    constexpr double kWide = kHoleWide;
    const bool fine = to.is_fine();
    const Dot hole = hole_of(east, south);
    const auto add_disc = [&](double y, double wide, double z, const Paint& paint) { add_turned(to, hole.x, y, 1, {{0, Pool::kHigh + z}, {wide, Pool::kHigh + z}}, fine ? 10 : 6, paint); };
    if (fine) add_disc(hole.y, kWide + 0.15, 0.04, pixel(2, 40, kLeather, 0.75));  // its far side is lined with leather
    add_disc(hole.y + (fine ? 0.55 : 0), kWide + (fine ? -0.1 : 0.15), 0.08, painted(PaintBox::kSoot, kClay, 0.35));
}

// And around it a plate of steel up to the edge of the table
void add_plate(Modeller& to, double east, double south, double bright = 1.1) {
    constexpr double kWide = kHoleWide, kPlate = Pool::kHigh + 0.3, kEdge = 0.35;
    const bool fine = to.is_fine();
    const Dot hole = hole_of(east, south);
    // As if it were in the north-west: the plate's outer corners, and as many places around the hole
    const double aside = std::fabs((east < 0 ? Pool::kLeft : Pool::kRight) - hole.x) + 0.15, ahead = std::fabs((south < 0 ? Pool::kFar : Pool::kNear) - hole.y) + 0.15;
    const double along = south == 0 ? 3.3 : 2.4;
    const std::vector<Dot> outer = south == 0 ? std::vector<Dot>{{0, -along}, {-aside, -along}, {-aside, 0}, {-aside, along}, {0, along}} :
        std::vector<Dot>{{along, 0}, {along, -ahead}, {0, -ahead}, {-aside, -ahead}, {-aside, 0}, {-aside, along}, {0, along}};
    const int pieces = static_cast<int>(outer.size()) - 1;
    const double first = south == 0 ? -kPi / 2 : 0;
    const bool turned = (east < 0) == (south <= 0);  // the other way round
    to.surface(pieces, fine ? 2 : 1, pixel(1, 1, kSteel, bright), [&](double across, double below) {
        const size_t i = static_cast<size_t>(std::lround((turned ? across : 1 - across) * pieces));
        const double angle = first - static_cast<double>(i) * kPi / 4;
        Dot at = outer[i];
        double z = kPlate;
        if (below < 0.01) at = {std::cos(angle) * kWide, std::sin(angle) * kWide};
        else if (below < 0.99) at = {at.x - std::copysign(std::min(kEdge, std::fabs(at.x)), at.x), at.y - std::copysign(std::min(kEdge, std::fabs(at.y)), at.y)};
        else if (fine) z -= kEdge;
        return Vector{hole.x + (east < 0 ? at.x : -at.x), hole.y + (south <= 0 ? at.y : -at.y), z};
    });
}

// The rack for the balls: three strips of dark wood that meet in blunt corners
void add_rack(Modeller& to, double z) {
    constexpr double kHigh = 1.5, kEdge = 0.3;
    // Its corners from the south-west one over the east, outside and inside
    constexpr Dot kOuter[] = {{7.7, -23.3}, {20.3, -23.3}, {14, -33.2}}, kInner[] = {{11.2, -25.2}, {16.8, -25.2}, {14, -29.7}};
    const auto blunt = [](const Dot (&corners)[3], int place, double much) {  // each has two places, one to each side
        const Dot &own = corners[place / 2 % 3], &next = corners[(place / 2 + (place % 2 ? 1 : 2)) % 3];
        const double part = much / Joinery::length(own, next);
        return Dot{own.x + (next.x - own.x) * part, own.y + (next.y - own.y) * part};
    };
    struct Edge {
        double in, z;
    };
    const std::vector<Edge> line = to.is_fine() ? std::vector<Edge>{{1, 0}, {1, kHigh}, {0.12, kHigh}, {0, kHigh - kEdge}, {0, 0}} : std::vector<Edge>{{1, kHigh}, {0, kHigh}, {0, 0}};
    const size_t last = line.size() - 1;
    // In his picture it consists of dark lines, and the view takes those away from every thing (outlines.h). So it has a paint of ours
    to.surface(6, static_cast<int>(last), painted(PaintBox::kBlack, kOak, 1, 0.9), [&](double across, double below) {
        const int place = static_cast<int>(std::lround(across * 6));
        const Edge& edge = line[static_cast<size_t>(std::lround(below * static_cast<double>(last)))];
        const Dot outer = blunt(kOuter, place, 1.3), inner = blunt(kInner, place, 0.4);
        return Vector{outer.x + (inner.x - outer.x) * edge.in, outer.y + (inner.y - outer.y) * edge.in, z + edge.z};
    });
}

void build_pool_table(Joinery make) {
    const Paint wood = pixel(1, 9, kOak, 1.05, 0.8), dark = pixel(5, 40, kOak, 1, 0.8), leg = pixel(2, 40, kOak, 1, 0.7);
    const Paint cloth = pixel(14, 24, Matter::kCloth), shaded = pixel(8, 8, Matter::kCloth, 0.95);
    constexpr double kCloth = Pool::kCloth, kUnder = 0.6;  // so far it reaches below the cushions
    Modeller& room = make.room();
    const bool fine = make.fine();
    for (const double y : {Pool::kFar + 3, Pool::kNear - 2.6}) {
        for (const double x : {3.0, 25.0}) {
            if (fine) add_turned(room, x, y, 1, {{1.75, 5}, {1.2, 3.9}, {1.5, 2.6}, {1.05, 0}}, 8, leg);
            else add_post(room, {x, y, 5}, {x, y, 0}, 1.5, leg);
        }
    }
    add_sides(room, Pool::kLeft + 0.6, Pool::kRight - 0.6, Pool::kFar + 0.6, Pool::kNear - 0.6, 4.4, 8.6, dark);

    const auto lay_cloth = [&](const Picture& where, double z, const Paint& paint) {
        add_face(room, {where.left, where.top, z}, {where.right, where.top, z}, {where.left, where.bottom, z}, {where.right, where.bottom, z}, paint);
    };
    lay_cloth({Pool::kWestern - kUnder, Pool::kNorthern - kUnder, Pool::kEastern + kUnder, Pool::kSouthern + kUnder}, kCloth, cloth);
    lay_cloth({Pool::kWestern, Pool::kNorthern, Pool::kEastern, Pool::kNorthern + 1.5}, kCloth + 0.02, shaded);  // as in his picture
    lay_cloth({Pool::kWestern, Pool::kNorthern + 1.5, Pool::kWestern + 0.8, Pool::kSouthern}, kCloth + 0.02, shaded);

    // What the author has put on it: a rack, a ball, and a cue
    const Modeller on = make.lying(0, kCloth);
    const auto lay = [&](const std::vector<Dot>& line, double half, const Paint& paint) { Modeller there = on; Joinery::tube(there, line, 0.05, half, paint); };
    add_rack(room, kCloth);
    lay({{21.6, -30.6}, {21.6, -29.8}}, 0.34, pixel(21, 11, kClay));
    lay({{21.6, -29.8}, {21.6, -20.4}}, 0.38, pixel(21, 14, kOak, 1.05));
    lay({{21.6, -20.4}, {21.6, -18.6}}, 0.44, pixel(21, 22, kOak));
    lay({{21.6, -18.6}, {21.6, -10.4}}, 0.5, pixel(21, 27, kGlaze, 1.1));
    Joinery::puff(room, {10, -14.2, kCloth + 1.05}, {1.1, 1.1, 1.1}, pixel(9, 27, kGlaze, 1.1));

    add_rails(room, fine ? std::vector<Dot>{{0.35, kCloth}, {0, 10.35}, {0.4, 10.9}, {1.5, 10.95}} : std::vector<Dot>{{0, kCloth}, {0.3, 10.9}, {1.5, 10.95}}, pixel(14, 24, Matter::kCloth, 1.12));
    add_rails(room, fine ? std::vector<Dot>{{1.5, 10.95}, {1.7, Pool::kHigh}, {3.4, Pool::kHigh}, {Pool::kRail, 10.5}, {Pool::kRail, 8.2}} :
                           std::vector<Dot>{{1.5, Pool::kHigh}, {3.7, Pool::kHigh}, {Pool::kRail, 8.2}}, wood);
    for (const double south : {-1.0, 0.0, 1.0}) {
        for (const double east : {-1.0, 1.0}) add_hole(room, east, south), add_plate(room, east, south);
    }
    make.foot(14, -20.2, 14.9, 19.9);
}

// Six of them. Beside a hole each end is cut off so that what rolls there gets in.
void add_cushions(Modeller& to, const Paint& paint) {
    constexpr double kCorner = 2.6, kSide = 1.95, kAtCorner = 0.8, kAtSide = 0.45;  // so far from both they end (NovaPoolBalls.gml), and so much nearer at their back
    const std::vector<Dot> line{{0.35, Pool::kCloth}, {0, 10.3}, {0.12, 10.7}, {0.4, 10.92}, {1.5, 10.97}};  // how far out, and how high
    const int last = static_cast<int>(line.size()) - 1;
    const double middle = (Pool::kNorthern + Pool::kSouthern) / 2;
    struct Cushion {
        Dot from, to, out;  // between them it goes with the cloth on its left
        double first, second;  // how both ends are cut
    };
    const Cushion all[] = {
        {{Pool::kEastern - kCorner, Pool::kNorthern}, {Pool::kWestern + kCorner, Pool::kNorthern}, {0, -1}, kAtCorner, kAtCorner},
        {{Pool::kWestern, Pool::kNorthern + kCorner}, {Pool::kWestern, middle - kSide}, {-1, 0}, kAtCorner, kAtSide},
        {{Pool::kEastern, middle - kSide}, {Pool::kEastern, Pool::kNorthern + kCorner}, {1, 0}, kAtSide, kAtCorner},
        {{Pool::kWestern, middle + kSide}, {Pool::kWestern, Pool::kSouthern - kCorner}, {-1, 0}, kAtSide, kAtCorner},
        {{Pool::kEastern, Pool::kSouthern - kCorner}, {Pool::kEastern, middle + kSide}, {1, 0}, kAtCorner, kAtSide},
        {{Pool::kWestern + kCorner, Pool::kSouthern}, {Pool::kEastern - kCorner, Pool::kSouthern}, {0, 1}, kAtCorner, kAtCorner},
    };
    for (const Cushion& one : all) {
        const double far = Joinery::length(one.from, one.to);
        const Dot way{(one.to.x - one.from.x) / far, (one.to.y - one.from.y) / far};
        const auto at = [&](const Dot& place, bool is_end, double z) {
            const Dot& end = is_end ? one.to : one.from;
            const double more = place.x * (is_end ? one.second : -one.first);
            return Vector{end.x + one.out.x * place.x + way.x * more, end.y + one.out.y * place.x + way.y * more, z};
        };
        const auto on_line = [&](double part) { return line[static_cast<size_t>(std::lround(part * last))]; };
        to.surface(1, last, paint, [&](double across, double below) {
            const Dot place = on_line(below);
            return at(place, across > 0.5, place.y);
        });
        // Their ends go from its nose to its back. What is below the nose nobody sees.
        for (const bool is_end : {false, true}) {
            to.surface(last - 1, 1, paint, [&](double across, double below) {
                const Dot place = line[static_cast<size_t>(1 + std::lround((is_end ? 1 - across : across) * (last - 1)))];
                return at(place, is_end, below < 0.5 ? place.y : Pool::kCloth);
            });
        }
    }
}

void build_played_table(Joinery make) {
    // The tops of its wood and of its steel are painted over (pool_drawing.cpp). What one sees of them here is their sides.
    const Paint wood = pixel(1, 9, kOak, 0.7, 0.4), dark = pixel(5, 40, kOak, 1, 0.8), leg = pixel(2, 40, kOak, 1, 0.7), cloth = pixel(14, 24, Matter::kCloth, 1.12);
    Modeller& room = make.room();
    // Its cloth comes before all of this. So nothing may be here that this would hide: neither the legs at its back, which only throw their shadows, nor the cloth itself.
    for (const double x : {3.0, 25.0}) add_turned(room, x, Pool::kNear - 2.6, 1, {{1.75, 5}, {1.2, 3.9}, {1.5, 2.6}, {1.05, 0}}, 8, leg);
    add_face(room, {Pool::kWestern, Pool::kSouthern, 8.6}, {Pool::kEastern, Pool::kSouthern, 8.6}, {Pool::kWestern, Pool::kNorthern, 8.6}, {Pool::kEastern, Pool::kNorthern, 8.6}, dark);
    add_sides(room, Pool::kLeft + 0.6, Pool::kRight - 0.6, Pool::kFar + 0.6, Pool::kNear - 0.6, 4.4, 8.6, dark);
    add_cushions(room, cloth);
    add_rails(room, {{1.5, 10.9}, {1.62, 11}, {3.35, 11}, {3.62, 10.9}, {3.82, 10.64}, {Pool::kRail, 10.25}, {Pool::kRail, 8.2}}, wood);
    for (const double south : {-1.0, 0.0, 1.0}) {
        for (const double east : {-1.0, 1.0}) add_plate(room, east, south, 0.7);
    }
    make.foot(14, -20.2, 14.9, 19.9);
}

}  // namespace

void add_pool_table(const SolidPlace& place, bool fine, ShapeFaces& to) {
    ShapeFaces rough;
    build_pool_table(Joinery(place, false, rough));
    build_pool_table(Joinery(place, fine, to));
    finish_joinery(rough, to);
}

void add_played_table(const SolidPlace& place, ShapeFaces& to) {
    ShapeFaces rough;
    build_played_table(Joinery(place, false, rough));
    build_played_table(Joinery(place, true, to));
    finish_joinery(rough, to);
}

void add_card_game(Joinery& make) {
    add_table(make);
    add_cabinet(make);
    add_roll(make);
    add_stool(make);
}

}  // namespace beyond
