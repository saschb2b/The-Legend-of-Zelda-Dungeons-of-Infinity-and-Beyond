// The front of a house (houses.h): walls of timber and plaster, of rubble, of cut blocks or of reed, with a door, windows and what people
// put there.
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "view/chance.h"
#include "view/houses.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846, kHigh = House::kWall;
constexpr double kIn = 2.4;                      // so far below the eaves the wall stands back
constexpr double kDoorWide = 16, kDoorHigh = 20.6, kInside = 13;

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.7); }
// The same with its grain from below to above
Paint grown_up(Paint paint) {
    if (paint.matter == Matter::kWood) paint.flags |= kGrownUp;
    return paint;
}

class FrontMaker {
public:
    FrontMaker(Modeller& to, const House& house, std::vector<Corner>& shades)
        : to_(to), house_(house), shades_(shades), wide_(house.wide()), line_(house.deep() - kIn), wall_(to.upright({0, line_, 0})) {}
    void make();

private:
    double roll(int across, int which) const { return chance(house_.seed + across * 7, across, which); }
    bool in_door(double x) const { return house_.door >= 0 && x > house_.door - 1 && x < house_.door + kDoorWide + 1; }
    bool in_window(double x, double high, double around) const;
    // A block that lies in the wall and stands out of it. All of these count from its foot upwards.
    void put(double left, double low, double right, double high, double out, const Paint& paint, double round = 0.4) {
        wall_.block({left, -high, -0.6}, {right, -low, out}, round, high - low > right - left ? grown_up(paint) : paint);
    }
    void add_stone(double left, double low, double right, double high, double out, const Paint& paint);
    void add_beam(double x0, double z0, double x1, double z1, double thick, double out, const Paint& paint);
    void add_shell(const Paint& paint);
    void add_stone_foot();
    void add_timber();
    void add_courses(double low, double high, double long_by, double tall, bool rubble);
    void add_reed();
    void add_door();
    void add_window(double x);
    void add_flowers(double x, double low, double half);
    void add_barred(double x);
    void add_round(double x);
    void add_jar(double x);
    void add_lantern(double x, double out);
    void add_washing();
    void add_cloth(double middle, double high, double half, double length, const Paint& paint, bool is_shirt);
    void add_eaves_shade();

    Modeller& to_;
    const House& house_;
    std::vector<Corner>& shades_;
    const double wide_, line_;
    Modeller wall_;
};

bool FrontMaker::in_window(double x, double high, double around) const {
    if (high < 8 || high > 22) return false;
    return std::any_of(house_.windows.begin(), house_.windows.end(), [&](int at) { return std::fabs(x - at) < around; });
}

// Worn round, with nothing behind its face.
void FrontMaker::add_stone(double left, double low, double right, double high, double out, const Paint& paint) {
    const double edge_x = std::min(0.9 / (right - left), 0.4), edge_z = std::min(0.8 / (high - low), 0.4);
    const auto part = [](int at, double edge) { return at == 0 ? 0 : at == 1 ? edge : at == 2 ? 1 - edge : 1; };
    const int pieces = to_.is_fine() ? 3 : 1;
    wall_.surface(pieces, pieces, paint, [&](double across, double below) {
        const int column = static_cast<int>(across * 3 + 0.5), row = static_cast<int>(below * 3 + 0.5);
        const bool inner = (column == 1 || column == 2) && (row == 1 || row == 2);
        const double x = left + (right - left) * part(column, edge_x), z = high - (high - low) * part(row, edge_z);
        return Vector{x, -z, pieces == 1 || inner ? out : 0};
    });
}

// One that need not be upright
void FrontMaker::add_beam(double x0, double z0, double x1, double z1, double thick, double out, const Paint& paint) {
    const double far = std::max(std::hypot(x1 - x0, z1 - z0), 0.1), aside_x = (z1 - z0) / far * thick, aside_z = -(x1 - x0) / far * thick;
    Outline outline = {{x0 - aside_x, -(z0 - aside_z)}, {x1 - aside_x, -(z1 - aside_z)}, {x1 + aside_x, -(z1 + aside_z)}, {x0 + aside_x, -(z0 + aside_z)}};
    // Around as the hands of a clock go
    const double turn = (outline[1].x - outline[0].x) * (outline[2].y - outline[1].y) - (outline[1].y - outline[0].y) * (outline[2].x - outline[1].x);
    if (turn < 0) std::swap(outline[1], outline[3]);
    wall_.plate(outline, {(x0 + x1) / 2, -(z0 + z1) / 2}, -0.5, out, 0.35, std::fabs(z1 - z0) > std::fabs(x1 - x0) ? grown_up(paint) : paint);
}

// The body of the wall, with the dark behind the door
void FrontMaker::add_shell(const Paint& paint) {
    const double back = line_ - 12;
    if (house_.door < 0) {
        to_.block({kIn, back, 0}, {wide_ - kIn, line_, kHigh}, 0.2, paint);
        return;
    }
    const double left = house_.door, right = left + kDoorWide;
    // The light ends after a few boards of its floor.
    to_.surface(1, 1, painted(Box::kHollow, Matter::kWood, 0.6, 1), [&](double across, double below) { return Vector{left + kDoorWide * across, line_ - kInside, kDoorHigh * (1 - below)}; });
    constexpr int kBoards = 6;
    for (int i = 0; i < kBoards; i++) {
        const double from = line_ - kInside + (kInside + 1.6) * i / kBoards, deep = (kInside + 1.6) / kBoards, light = 0.05 + 0.5 * i * i / ((kBoards - 1.0) * (kBoards - 1.0));
        to_.surface(1, 1, painted(Box::kBrown, Matter::kWood, light, 1), [&](double across, double below) { return Vector{left + kDoorWide * across, from + deep * below, 0.3}; });
    }
    to_.block({kIn, back, 0}, {left, line_, kHigh}, 0.2, paint);
    to_.block({right, back, 0}, {wide_ - kIn, line_, kHigh}, 0.2, paint);
    to_.block({left - 1, back, kDoorHigh}, {right + 1, line_, kHigh}, 0.2, paint);
}

// Field stones below the timber, so that it stays dry
void FrontMaker::add_stone_foot() {
    double x = kIn - 0.8;
    for (int i = 0; x < wide_ - kIn; i++) {
        const double right = std::min(x + 4.5 + 4 * roll(i, 201), wide_ - kIn + 0.8), high = 4.6 + 1.4 * roll(i, 202);
        const bool last = wide_ - kIn - right < 2;
        double to = last ? wide_ - kIn + 0.8 : right;
        if (!in_door(x + 0.5) && in_door(to)) to = house_.door - 0.4;
        if (!in_door((x + to) / 2) && to - x > 1.4) {
            add_stone(x + 0.15, 0, to - 0.15, high, 1.3 + 0.5 * roll(i, 203), painted(roll(i, 204) < 0.5 ? Box::kCream : Box::kTan, Matter::kStone, 0.58 + 0.16 * roll(i, 205), 0.8));
        }
        x = in_door(to + 0.5) ? house_.door + kDoorWide + 0.4 : to;
    }
}

void FrontMaker::add_timber() {
    const Paint dark = wood(Box::kDark), light = wood(Box::kDark, 1.12);
    const auto over = [&](double left, double right, double low, double high, double out) {
        // A beam from west to east, but not through the door
        if (house_.door < 0 || low > kDoorHigh - 1) return put(left, low, right, high, out, light);
        put(left, low, house_.door - 3, high, out, light);
        put(house_.door + kDoorWide + 3, low, right, high, out, light);
    };
    over(kIn - 0.5, wide_ - kIn + 0.5, 5, 7, 0.9);
    std::vector<double> posts = {kIn + 1, wide_ - kIn - 1};
    for (const int at : house_.windows) {
        posts.push_back(at - 6);
        posts.push_back(at + 6);
    }
    for (const double x : posts) put(x - 1.05, 6.6, x + 1.05, 23.4, 0.7, dark);
    over(kIn - 0.5, wide_ - kIn + 0.5, 22.6, 24.8, 1.0);
    // Between them braces keep the wall from leaning.
    if (house_.door >= 0) {
        posts.push_back(house_.door - 2);
        posts.push_back(house_.door + kDoorWide + 2);
    }
    std::sort(posts.begin(), posts.end());
    for (size_t i = 0; i + 1 < posts.size(); i++) {
        const double left = posts[i] + 1, right = posts[i + 1] - 1, middle = (left + right) / 2;
        if (right - left < 3 || in_door(middle) || in_window(middle, 15, 3)) continue;
        const bool rises = middle < wide_ / 2;
        if (right - left > 9) {
            put(middle - 0.9, 6.8, middle + 0.9, 23, 0.6, dark);
            add_beam(left, rises ? 7 : 22.6, middle - 0.8, rises ? 22.6 : 7, 0.8, 0.55, dark);
            add_beam(middle + 0.8, rises ? 7 : 22.6, right, rises ? 22.6 : 7, 0.8, 0.55, dark);
        } else {
            add_beam(left, rises ? 7 : 22.6, right, rises ? 22.6 : 7, 0.8, 0.55, dark);
        }
    }
}

// Rows of stones, each half a stone further than the one below it
void FrontMaker::add_courses(double low, double high, double long_by, double tall, bool rubble) {
    const int rows = static_cast<int>(std::lround((high - low) / tall));
    for (int row = 0; row < rows; row++) {
        const double from = low + (high - low) * row / rows, to = low + (high - low) * (row + 1) / rows;
        double x = kIn - 0.3;
        for (int i = 0; x < wide_ - kIn - 0.5; i++) {
            const int own = row * 40 + i;
            double right = x + long_by * (0.75 + 0.5 * roll(own, 206)) * (i == 0 && row % 2 ? 0.5 : 1);
            if (wide_ - kIn - right < long_by * 0.4) right = wide_ - kIn + 0.3;
            if (!in_door(x + 0.5) && in_door(right)) right = house_.door - 0.6;
            const double middle = (x + right) / 2;
            const PaintBox::Colour colour = rubble ? (roll(own, 207) < 0.35 ? Box::kRed : Box::kDarkRed) : roll(own, 207) < 0.3 ? Box::kLightStone : Box::kStone;
            const double light = rubble ? 0.78 + 0.3 * roll(own, 208) : 0.66 + 0.2 * roll(own, 208);
            if (!in_door(middle) && right - x > 0.8) add_stone(x + 0.12, from + 0.12, right - 0.12, to - 0.12, 0.5 + 0.6 * roll(own, 209), painted(colour, Matter::kStone, light, 0.85));
            x = in_door(right + 0.7) && !in_door(x) ? house_.door + kDoorWide + 0.6 : right;
        }
    }
}

// Woven reed between golden posts
void FrontMaker::add_reed() {
    const int columns = to_.is_fine() ? static_cast<int>(wide_ / 4) : 4;
    for (int row = 0; row < 5; row++) {
        const double low = 4 + row * 3.8;
        for (int i = 0; i < columns; i++) {
            const double left = kIn + i * (wide_ - 2 * kIn) / columns, right = kIn + (i + 1) * (wide_ - 2 * kIn) / columns;
            if (in_door((left + right) / 2)) continue;
            const bool before = (row + i) % 2;
            add_stone(left - 0.2, low, right + 0.2, low + 3.6, before ? 1.1 : 0.3, painted(before ? Box::kGold : Box::kDullGold, Matter::kWood, before ? 0.86 : 0.72, 0.85));
        }
    }
    const Paint gold = painted(Box::kDullGold, Matter::kGold), iron = painted(Box::kIron, Matter::kIron);
    for (const double x : {kIn + 1.4, wide_ - kIn - 1.4}) {
        to_.turned(x, line_ + 0.4, {{2.6, 0}, {2.8, 2}, {1.9, 3.4}, {1.7, 12}, {2.0, 20}, {2.8, 23}, {2.8, 25}}, iron);
        to_.turned(x, line_ + 0.4, {{2.9, 2.4}, {2.9, 3.8}}, gold);
        to_.turned(x, line_ + 0.4, {{2.4, 19}, {2.6, 20.4}, {2.2, 21.2}}, gold);
    }
    if (house_.door < 0) return;
    put(kIn, 0, house_.door - 2, 3.6, 1.4, iron);
    put(house_.door + kDoorWide + 2, 0, wide_ - kIn, 3.6, 1.4, iron);
}

void FrontMaker::add_door() {
    if (house_.door < 0) return;
    const double left = house_.door, right = left + kDoorWide, middle = left + kDoorWide / 2;
    const bool golden = house_.front == House::Front::kWoven, cut = house_.front == House::Front::kBlocks;
    const Paint post = golden ? painted(Box::kIron, Matter::kIron) : cut ? painted(Box::kStone, Matter::kStone, 0.9) : wood(Box::kBrown, 0.92);
    const Paint head = golden ? painted(Box::kGold, Matter::kGold) : cut ? painted(Box::kLightStone, Matter::kStone, 0.86) : wood(Box::kBrown);
    for (const double x : {left - 1.4, right + 1.4}) {
        put(x - 1.9, 0, x + 1.9, 2.8, 2.4, painted(cut ? Box::kStone : golden ? Box::kDarkIron : Box::kCream, Matter::kStone, 0.66), 0.6);
        put(x - 1.45, 2.4, x + 1.45, kDoorHigh + 0.4, 1.7, post, 0.6);
    }
    // Its head is bent a little, and has a stone or a carved flower in its middle.
    Outline arch;
    const int steps = to_.is_fine() ? 8 : 4;
    const auto rise = [&](double part) { return 1.9 * std::sin(kPi * part); };
    for (int i = 0; i <= steps; i++) arch.push_back({left - 3.4 + (kDoorWide + 6.8) * i / steps, -(kDoorHigh + 2.6 + rise(static_cast<double>(i) / steps))});
    for (int i = steps; i >= 0; i--) arch.push_back({left - 3.4 + (kDoorWide + 6.8) * i / steps, -(kDoorHigh - 0.6 + rise(static_cast<double>(i) / steps) * 0.6)});
    wall_.plate(arch, {middle, -(kDoorHigh + 1.9)}, -0.4, 2.3, 0.5, head);
    wall_.ball({middle, -(kDoorHigh + 2.6), 2.2}, {1.5, 1.5, 0.8}, golden ? painted(Box::kRed, Matter::kGlass) : head);
    to_.block({left - 0.4, line_ - 1.5, 0}, {right + 0.4, line_ + 1.8, 0.9}, 0.4, cut || golden ? post : wood(Box::kBark));
}

// Small panes in lead, a frame, a sill, and shutters in the colour of the roof
void FrontMaker::add_window(double x) {
    const double low = 10, high = 21, half = 4.5;
    const Paint frame = wood(Box::kBrown), lead = painted(Box::kSoot, Matter::kIron, 0.9);
    put(x - half, low, x + half, high, 0.1, painted(Box::kGold, Matter::kFire), 0.05);
    const double thin = to_.is_fine() ? 0.16 : 0.26;  // few pixels show the lighter qualities
    for (const double at : {-1.5, 1.5}) put(x + at - thin, low, x + at + thin, high, 0.4, lead, 0.1);
    for (const double at : {low + 3.6, low + 7.3}) put(x - half, at - thin, x + half, at + thin, 0.4, lead, 0.1);
    put(x - half - 0.9, high - 0.5, x + half + 0.9, high + 1.1, 1.3, frame);
    for (const double at : {-half - 0.3, half + 0.3}) put(x + at - 0.6, low - 0.4, x + at + 0.6, high, 1, frame);
    put(x - half - 1.4, low - 1.3, x + half + 1.4, low + 0.2, 2.1, frame, 0.5);
    if (roll(static_cast<int>(x), 222) < 0.7) add_flowers(x, low - 0.6, half + 1.2);
    const PaintBox::Colour colour = house_.cover == House::Cover::kRed ? Box::kRed : house_.cover == House::Cover::kGreen ? Box::kGreen : house_.cover == House::Cover::kBlue ? Box::kSlate : Box::kOlive;
    for (const double side : {-1.0, 1.0}) {
        const double middle = x + side * (half + 2.9);
        put(middle - 1.9, low - 0.6, middle + 1.9, high + 0.6, 1.1, wood(colour, 0.9), 0.5);
        if (!to_.is_fine()) continue;
        for (const double at : {low + 1.6, high - 2.4}) put(middle - 1.7, at, middle + 1.7, at + 1.1, 1.5, wood(colour, 0.72), 0.2);
        put(middle - 0.12, low, middle + 0.12, high, 1.16, wood(Box::kHollow), 0.05);
    }
}

// A box with whatever its owner likes to see there. In no two of them the same grows.
void FrontMaker::add_flowers(double x, double low, double half) {
    const int seed = static_cast<int>(x);
    const double y = line_ + 3.4;
    constexpr PaintBox::Colour kBlossoms[] = {Box::kPink, Box::kGold, Box::kPaleStone, Box::kRed, Box::kRose};
    const PaintBox::Colour blossom = kBlossoms[static_cast<int>(roll(seed, 213) * 5)];
    to_.block({x - half, line_ + 0.6, low - 3.4}, {x + half, y + 2, low}, 0.5, wood(Box::kBark, 0.95));
    const int count = to_.is_fine() ? 9 : 4;
    for (int i = 0; i < count; i++) {
        const double at = x - half + 0.9 + (2 * half - 1.8) * i / (count - 1), high = 1.4 + 1.6 * roll(seed + i, 214), out = y + 1.4 * roll(seed + i, 215) - 0.4;
        to_.ball({at, out, low + high * 0.4}, {1.5, 1.2, 0.8 + high * 0.6}, painted(roll(seed + i, 216) < 0.4 ? Box::kGreen : Box::kDarkGreen, Matter::kCloth, 0.62 + 0.3 * roll(seed + i, 217), 0.7));
    }
    if (!to_.is_fine()) return;
    for (int i = 0; i < 11; i++) {
        const double at = x - half + 0.6 + (2 * half - 1.2) * roll(seed + i, 218), high = 0.2 + 2.4 * roll(seed + i, 219), size = 0.5 + 0.3 * roll(seed + i, 220);
        to_.ball({at, y + 1.6 + 0.5 * roll(seed + i, 221), low + high}, {size, size, size}, painted(i % 4 ? blossom : Box::kCream, Matter::kCloth, 1.05, 1));
    }
}

// An opening between blocks, with bars and a light behind them
void FrontMaker::add_barred(double x) {
    const double low = 9.4, high = 20.6, half = 5;
    const Paint pale = painted(Box::kLightStone, Matter::kStone, 0.84), iron = painted(Box::kSoot, Matter::kIron);
    put(x - half, low, x + half, high, 0.15, painted(Box::kDullGold, Matter::kFire, 1), 0.05);
    for (const double at : {-2.4, 0.0, 2.4}) put(x + at - 0.45, low, x + at + 0.45, high, 0.8, iron, 0.3);
    put(x - half - 1.8, high - 0.3, x + half + 1.8, high + 2.2, 1.7, pale, 0.7);
    for (const double at : {-half - 0.8, half + 0.8}) put(x + at - 0.9, low, x + at + 0.9, high, 1.3, pale, 0.5);
    put(x - half - 2, low - 1.9, x + half + 2, low + 0.1, 2.2, pale, 0.7);
}

// The round ones of the jeweller, with a ring of iron and one of gold
void FrontMaker::add_round(double x) {
    const double z = -13.4;
    wall_.plate(oval({x, z}, 6.6, 7.4, 20), {x, z}, -0.4, 1, 0.5, painted(Box::kIron, Matter::kIron));
    wall_.plate(oval({x, z}, 4.6, 5.2, 18), {x, z}, 0, 1.3, 0.1, painted(Box::kGold, Matter::kFire));
    wall_.cord(oval({x, z}, 5, 5.7, 20), 1.2, 0.7, painted(Box::kGold, Matter::kGold));
    for (const double turn : {0.0, 1.0, 2.0}) {
        const double across = std::cos(turn * kPi / 3) * 4.6, up = std::sin(turn * kPi / 3) * 5.2;
        wall_.rod({{{x - across, z - up, 1.5}, 0.35}, {{x + across, z + up, 1.5}, 0.35}}, painted(Box::kDarkIron, Matter::kIron));
    }
    wall_.ball({x, z, 1.6}, {1.2, 1.3, 0.8}, painted(Box::kRed, Matter::kGlass));
}

// Bottles of clay hang there to dry.
void FrontMaker::add_jar(double x) {
    const double y = line_ + 2.2, low = 6.5 + 1.2 * roll(static_cast<int>(x), 210);
    to_.rod({{{x, y, low + 9}, 0.22}, {{x, line_, low + 13}, 0.22}}, wood(Box::kStraw));
    to_.turned(x, y, {{0.9, low}, {1.9, low + 1.6}, {2.1, low + 4}, {1.5, low + 6.4}, {0.8, low + 7.4}, {0.8, low + 8.6}, {1.2, low + 9.2}, {0.6, low + 9.3}},
               painted(roll(static_cast<int>(x), 211) < 0.5 ? Box::kCopper : Box::kTan, Matter::kClay, 0.85));
}

void FrontMaker::add_lantern(double x, double out) {
    const Paint iron = painted(Box::kSoot, Matter::kIron, 1.2);
    const double y = line_ + out, low = 11.6;
    to_.rod({{{x, line_, 21}, 0.4}, {{x, y - 0.6, 20.8}, 0.4}, {{x, y, 19.4}, 0.35}}, iron);
    to_.turned(x, y, {{1.0, low - 0.4}, {1.7, low}, {1.7, low + 0.6}}, iron);
    to_.turned(x, y, {{1.25, low + 0.6}, {1.45, low + 2.2}, {1.25, low + 4.6}}, painted(Box::kGold, Matter::kFire));
    if (to_.is_fine()) {
        for (const double turn : {0.25, 0.75}) {
            const double dx = std::cos(kPi * turn) * 1.5, dy = std::sin(kPi * turn) * 1.5;
            to_.rod({{{x + dx, y + dy, low + 0.4}, 0.2}, {{x + dx, y + dy, low + 4.8}, 0.2}}, iron);
        }
    }
    to_.turned(x, y, {{1.9, low + 4.6}, {1.7, low + 5.2}, {0.7, low + 6.6}, {0.3, low + 7.8}}, iron);
}

// It hangs out to dry below the eaves, where the wall has room for that between its windows and the door.
void FrontMaker::add_washing() {
    constexpr double kLeast = 11, kMost = 42, kFrom = 17.6;
    std::vector<std::pair<double, double>> taken{{wide_ - kIn - 3, wide_}};
    for (const int x : house_.windows) taken.push_back({x - 10.5, x + 10.5});
    for (const int x : house_.jars) taken.push_back({x - 4.0, x + 4.0});
    if (house_.door >= 0) taken.push_back({house_.door - 8.0, house_.door + kDoorWide + 8});
    std::sort(taken.begin(), taken.end());
    double from = kIn + 3, best = 0, begin = 0;
    for (const auto& [left, right] : taken) {
        if (left - from > best) best = left - from, begin = from;
        from = std::max(from, right);
    }
    if (best < kLeast) return;
    const double wide = std::min(best - 1, kMost), left = begin + (best - wide) / 2, sags = wide / 20;
    const auto height = [&](double part) { return kFrom - sags * 4 * part * (1 - part); };
    std::vector<Modeller::Knot> cord;
    for (int i = 0; i <= 8; i++) cord.push_back({{left + wide * i / 8, line_ + (i % 8 ? 2.8 : 0.4), height(i / 8.0)}, 0.2});
    to_.rod(cord, wood(Box::kStraw));
    constexpr PaintBox::Colour kColours[] = {Box::kCream, Box::kSlate, Box::kPaleStone, Box::kDarkRed, Box::kCream};
    const int count = std::max(static_cast<int>(wide / 8), 2);
    for (int i = 0; i < count; i++) {
        const double part = (i + 0.5) / count;
        add_cloth(left + wide * part, height(part) + 0.15, std::min(2.2 + 0.9 * roll(i, 241), wide / count * 0.42), 5.5 + 3 * roll(i, 242), painted(kColours[(i + static_cast<int>(roll(0, 243) * 5)) % 5], Matter::kCloth, 0.92, 1), i % 3 == 0);
    }
}

// It falls in soft folds, which get wider further down.
void FrontMaker::add_cloth(double middle, double high, double half, double length, const Paint& paint, bool is_shirt) {
    const double own = middle * 1.7;
    const int fine = to_.is_fine() ? 6 : 2;
    to_.surface(fine, fine, paint, [&](double across, double below) {
        const double side = across * 2 - 1;
        return Vector{middle + side * half * (1 + 0.05 * below), line_ + 2.9 + (0.25 + 0.45 * below) * std::sin(side * 3.4 + own), high - length * below - 0.25 * std::sin(across * kPi) * (1 - below)};
    });
    if (is_shirt) {
        for (const double side : {-1.0, 1.0}) {
            to_.surface(2, 2, paint, [&](double across, double below) {
                const double out = side < 0 ? 1 - across : across;
                return Vector{middle + side * (half * 0.85 + 1.9 * out + 0.8 * below), line_ + 2.9 + 0.2 * std::sin(out * 4), high - 0.2 - 1.3 * out - (2.0 + 0.7 * out) * below};
            });
        }
    }
    if (!to_.is_fine()) return;
    for (const double side : {-0.7, 0.7}) to_.block({middle + side * half - 0.25, line_ + 2.9, high - 0.9}, {middle + side * half + 0.25, line_ + 3.5, high + 0.7}, 0.1, wood(Box::kTan));
}

// The roof keeps the light from the upper part of the wall.
void FrontMaker::add_eaves_shade() {
    const float left = static_cast<float>(house_.x + kIn - 1), right = static_cast<float>(house_.x + wide_ - kIn + 1), y = static_cast<float>(house_.y + line_ + 2.4);
    const float high = static_cast<float>(house_.z + kHigh - 1), low = static_cast<float>(house_.z + kHigh - 11);
    const uint32_t dark = body_colour(0, 0, 255 * 0.42, Matter::kShade), none = body_colour(0, 1, 255 * 0.42, Matter::kShade);
    shades_.push_back({left, y, high, dark, 0, 0});
    shades_.push_back({right, y, high, dark, 0, 0});
    shades_.push_back({left, y, low, none, 0, 0});
    shades_.push_back({right, y, low, none, 0, 0});
}

void FrontMaker::make() {
    const bool fine = to_.is_fine();
    switch (house_.front) {
        case House::Front::kPlaster:
            add_shell(painted(Box::kCream, Matter::kPlaster, 1, 1));
            add_stone_foot();
            add_timber();
            break;
        case House::Front::kRubble:
            add_shell(painted(Box::kDarkRed, Matter::kStone, 0.6, 1));
            add_courses(0, kHigh - 1.6, fine ? 6.4 : 12, fine ? 3.1 : 5, true);
            break;
        case House::Front::kBlocks:
            add_shell(painted(Box::kDarkStone, Matter::kStone, 0.6, 1));
            add_courses(0, kHigh - 1, 11, 5.1, false);
            break;
        case House::Front::kWoven:
            add_shell(painted(Box::kDarkGold, Matter::kWood, 0.8, 1));
            add_reed();
            break;
    }
    add_eaves_shade();
    for (const int x : house_.windows) {
        if (house_.front == House::Front::kBlocks) add_barred(x);
        else if (house_.front == House::Front::kWoven) add_round(x);
        else add_window(x);
    }
    for (const int x : house_.jars) add_jar(x);
    if (house_.front == House::Front::kRubble) put(kIn - 0.5, 22.6, wide_ - kIn + 0.5, 25, 1.2, wood(Box::kDark));
    add_door();
    if (house_.door >= 0) {
        const bool west = roll(0, 212) < 0.5;
        add_lantern(west ? house_.door - 4.8 : house_.door + kDoorWide + 4.8, 3.4);
    }
    if (house_.front == House::Front::kPlaster && roll(1, 240) < 0.75) add_washing();
}

}  // namespace

void add_front(Modeller& to, const House& house, std::vector<Corner>& shades) { FrontMaker(to, house, shades).make(); }

}  // namespace beyond
