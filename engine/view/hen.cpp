#include "view/hen.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "data/game.h"
#include "draw/drawing.h"
#include "view/chance.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/prop_builder.h"
#include "view/props.h"
#include "view/read.h"
#include "view/rooms.h"
#include "view/things.h"
#include "script/instance.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
constexpr double kPi = 3.14159265358979323846;

double of(int number, int which, double from, double till) { return from + (till - from) * chance(number, which, 911); }

// The straw has been trodden round. Its outside bulges, and she has pressed the hollow in it.
constexpr double kDeep = 0.8;  // from north to south beside its width
Vector on_nest(double angle, double along, double out = 0) {
    struct Dot3 {
        double radius, z;
    };
    constexpr Dot3 kProfile[] = {{7.1, 0}, {8.0, 1.6}, {7.5, 3.3}, {6.2, 4.0}, {4.9, 3.1}, {4.1, 1.5}};
    constexpr int kLast = 5;
    const double at = std::clamp(along, 0.0, 1.0) * kLast;
    const int before = std::min(static_cast<int>(at), kLast - 1);
    const Dot3 &a = kProfile[before], &b = kProfile[before + 1];
    const double part = at - before, wave = 0.34 * std::sin(5 * angle + 0.7) + 0.22 * std::sin(9 * angle);
    const double across = b.radius - a.radius, up = b.z - a.z, size = std::hypot(across, up);
    const double radius = a.radius + across * part + (0.3 + 0.5 * along) * wave + out * up / size, z = a.z + up * part + along * wave - out * across / size;
    return {radius * std::cos(angle), radius * std::sin(angle) * kDeep, z};
}

Paint straw(PaintBox::Colour colour, double light, double foot = 0.6) { return painted(colour, Matter::kCloth, light, foot); }

// Half of it, from one angle to another, as the hands of a clock go from the east: bundles of straw beside each other. She has turned around in them, so they are slanted.
struct Half {
    double from, till;
    int bundles, rows;
    bool is_before;  // her
    Vector at(double bundle, double up, double out = 0) const {
        constexpr double kSlant = 0.85;
        return on_nest(from + (till - from) * bundle / bundles + kSlant * (up - 0.5), up, out);
    }
};
Half half_of(const Modeller& to, bool is_before) { return {is_before ? 0 : kPi, is_before ? kPi : 2 * kPi, to.is_fine() ? 20 : 9, to.is_fine() ? 4 : 3, is_before}; }

void add_bundles(Modeller& to, const Half& half, int seed) {
    const Paint tones[] = {straw(PaintBox::kGold, 1), straw(PaintBox::kDullGold, 0.98), straw(PaintBox::kFlesh, 0.96), straw(PaintBox::kDullGold, 0.82), straw(PaintBox::kGold, 1.12)};
    for (int i = 0; i < half.bundles; i++) {
        // From the north to the south: before her from both ends to the middle, and behind her from there to both ends
        const int next = half.is_before ? i : half.bundles - 1 - i, bundle = next % 2 ? half.bundles - 1 - next / 2 : next / 2;
        const int tone = (2 * bundle + (chance(bundle, seed, 911) < 0.5)) % 5;  // never the same twice
        to.shell(1, half.rows, tones[tone], [&](double across, double up) { return half.at(bundle + across, up); });
    }
}

// The ends of straws that stick out of it, from so many rows up its outline
void add_ends(Modeller& to, const Half& half, int count, int seed) {
    const double wide = to.is_fine() ? 0.6 : 0.95;
    for (int i = 0; i < count; i++) {
        const int bundle = static_cast<int>((i + of(i, seed, 0.2, 0.8)) * half.bundles / count), row = half.is_before ? 1 + (i * 2 + 1) % (half.rows - 1) : half.rows / 2;
        const double up = static_cast<double>(row) / half.rows, rises = half.is_before ? of(i, seed + 4, -0.3, 0.3) : of(i, seed + 4, 0.2, 0.55);
        const Vector foot = half.at(bundle, up), out = unit(half.at(bundle, up, 1) - foot), along = unit(half.at(bundle + 0.1, up) - half.at(bundle - 0.1, up));
        const Vector way = unit(along * (i % 3 == 1 ? -1 : 1) + out * of(i, seed + 3, 0.4, 0.7) + Vector{0, 0, rises});
        const Vector side = unit(cross({0, 0, 1}, way)) * (wide / 2);  // It lies flat, so nobody sees it from below.
        const double far = of(i, seed + 2, 2.6, 4.4);
        to.surface(to.is_fine() ? 2 : 1, 1, straw(i % 2 ? PaintBox::kGold : PaintBox::kFlesh, 1.08, 0.85), [&](double there, double across) {
            return foot + out * (wide * 0.5) + way * (far * there) + Vector{0, 0, -0.5 * there * there} + side * ((2 * across - 1) * (1 - 0.45 * there));
        });
    }
}

}  // namespace

// --- The nest --------------------------------------------------------------------------------------------------------

void add_nest_behind(Modeller& to) {
    // What she sits on is dark, for the straw keeps the light from there.
    to.surface(to.is_fine() ? 10 : 6, 1, straw(PaintBox::kDarkGold, 0.55, 1), [](double across, double below) {
        constexpr double kEnd = 0.93;  // a little up the hollow, so there is no gap below the straw
        const double angle = kPi * (1 - across);
        const Vector north = on_nest(-angle, kEnd), south = on_nest(angle, kEnd);
        return north + (south - north) * below;
    });
    const Half half = half_of(to, false);
    add_bundles(to, half, 21);
    add_ends(to, half, to.is_fine() ? 10 : 5, 33);
}

void add_nest_before(Modeller& to) {
    const Half half = half_of(to, true);
    add_bundles(to, half, 45);
    add_ends(to, half, to.is_fine() ? 15 : 6, 57);
}

void lay_nest(PropBuilder& builder, Props& props, bool fine) {
    constexpr int kVillage = 6, kFarmer = 21;
    constexpr double kX = 56, kY = 54;            // in the picture of his bed
    constexpr double kNorth = 24, kHigh = 9.6;    // From its foot, and how high that lies: over the gap between the pillow and the wool.
    constexpr double kSouth = 2.2, kUp = 1.9;     // there she sits
    Spot spot;
    if (props.home.floor != kVillage || props.home.room != kFarmer || !props.find_spot(props.x + kX, props.y + kY, false, spot)) return;
    const double x = props.x + kX, y = spot.order - kNorth;
    const int row = builder.row_of(spot.order);
    for (const bool before : {false, true}) {
        std::vector<Corner> corners;
        Modeller to(space_on_floor(x, y, kHigh, 0, 0), fine, corners);
        before ? add_nest_before(to) : add_nest_behind(to);
        builder.add_body({Props::kOnUpper, row + before, PropBuilder::kBodyTurn, spot.order + 0.5, 0}, corners);
    }
    props.nest = {true, x, y + kSouth, kHigh + kUp, spot.order - 1};
}

// --- The hen ---------------------------------------------------------------------------------------------------------

void Doze::step(double far, int steps) {
    const bool is_close = far < (is_awake_ ? kGone : kClose);
    breathes_ = (breathes_ + steps) % kBreath;
    winks_ = (winks_ + steps) % kWink;
    waits_ = is_close == is_awake_ ? 0 : waits_ + steps;
    if (waits_ < (is_awake_ ? kToSleep : kToWake)) return;
    is_awake_ = is_close;
    waits_ = 0;
    winks_ = kShut;  // and the first time she looks for long
    breathes_ = 0;
}

Hen::Hen(const Game& game) : object_(find_object(game, "oEnemy_Chicken")), sprite_(find_sprite(game, "sEnemy_Chicken")) {}

void Hen::draw(Drawing& drawing, int sprite, const Doze& doze, double left, double top) {
    constexpr int kWide = 16, kNeck = 10, kFeet = 12;  // rows of the picture where what moves ends, and where her feet begin
    const auto show = [&](int x, int y, int wide, int high, int at_x, int at_y) { drawing.sprite_part_ext(sprite, 0, x, y, wide, high, left + at_x, top + at_y, 1, 1, 0xffffff, 1); };
    const int lower = doze.is_high() ? 0 : 1;
    show(0, kNeck, kWide, kFeet - kNeck, 0, kNeck);
    show(0, 0, kWide, kNeck, 0, lower);
    if (doze.has_eye_open()) return;
    // Her eye is two dark pixels, one over the other. Shut they lie side by side.
    show(11, 5, 1, 1, 10, 5 + lower);
    show(10, 5, 1, 1, 9, 6 + lower);
}

void Hen::sit(Drawing& drawing, const RoomModels& rooms, const Things& things, const Instance* link, int steps, std::vector<Stand>& to) {
    if (object_ < 0 || sprite_ < 0) return;
    constexpr int kNumber = -21;             // The game gives none below 0.
    constexpr double kMiddle = 8, kRows = 12;  // of her picture
    rooms.each([&](const RoomModel& room) {
        const Props::Nest& nest = room.props.nest;
        if (!nest.there) return;
        doze_.step(link ? std::hypot(link->x - nest.x, link->y - nest.y) : 2 * Doze::kGone, steps);
        Stand hen;
        hen.type = &things.type_of(object_);
        hen.object = object_;
        hen.instance = kNumber;
        hen.x = hen.middle = nest.x;
        hen.y = nest.y;
        hen.start = {nest.x, nest.y};
        hen.level = kLevelUpper;
        hen.spot = {nest.y, nest.z, nest.y, nest.order};
        hen.raised = true;
        hen.touch.x = nest.x;
        hen.touch.y = nest.y;
        hen.touch.half = 0;
        hen.left = nest.x - kMiddle;
        hen.top = nest.y - kRows;
        hen.there = rooms.shown_at(nest.x, nest.y).there;
        drawing.graphics.begin_recording();
        draw(drawing, sprite_, doze_, hen.left, hen.top);
        hen.drawing = drawing.graphics.end_recording();
        to.push_back(hen);
    });
}

}  // namespace beyond
