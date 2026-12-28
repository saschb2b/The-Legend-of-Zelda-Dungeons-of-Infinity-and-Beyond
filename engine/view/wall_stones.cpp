#include "view/wall_stones.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "view/chance.h"
#include "view/wall_styles.h"

namespace beyond {

namespace {

constexpr int kStone = WallStones::kStone, kStones = WallStones::kStones, kSide = WallStones::kSide, kMargin = WallStones::kMargin;
constexpr int kKinds = WallStones::kKinds, kEdge = 5, kCourse = 7;  // how high the edge of a side is, and a row of stones below it

struct Style {
    enum Shape : uint8_t { kTile, kBlocks, kPlates, kBoulders, kRock } shape = kTile;  // the first is the game's own, the last has not been cut
    uint32_t top = 0, side = 0;  // colours
    float tones = 0;        // how much brighter or darker a stone is
    float bevel = 0;        // and its edges
    float chipped = 0;      // so many corners are broken off
    uint32_t growth = 0;    // what lies or grows on it,
    float grown = 0;        // and how much of it does
    enum Extra : uint8_t { kNothing, kClamps, kTufts, kInlay } extra = kNothing;
    uint32_t rows[3] = {};  // of the stones around a lower floor, from it on. 0: like the sides
    float lit = 1;          // so much lighter than their colour are tops: where walls have more light than the floor (Mood::walls), or less than 1, as dark as the one stone of the wall
};
constexpr Style kStyles[kKinds] = {
    {Style::kBlocks, 0xad9c6b, 0x988038, 0.09f, 0.20f, 0.12f, 0, 0, Style::kNothing},           // the castle
    {Style::kBlocks, 0x6a609c, 0x62549c, 0.12f, 0.20f, 0.25f, 0x4c6a58, 0.10f, Style::kNothing, {}, 0.72f},
    {Style::kBlocks, 0x787888, 0x66687c, 0.10f, 0.20f, 0.14f, 0, 0, Style::kClamps, {}, 1.05f},
    {Style::kBoulders, 0x909090, 0x7c7a74, 0.13f, 0.20f, 0.30f, 0xb4b0a0, 0.16f, Style::kNothing, {0x808080, 0xa0a0a0, 0xd0d0d0}},
    {Style::kBlocks, 0x706890, 0x584c90, 0.11f, 0.20f, 0.18f, 0x4c8a58, 0.20f, Style::kNothing},
    {Style::kBlocks, 0x7c6350, 0x6a5040, 0.10f, 0.18f, 0.18f, 0x5c6a40, 0.08f, Style::kNothing},           // the village
    {Style::kBlocks, 0xa58c6b, 0x94565c, 0.10f, 0.18f, 0.26f, 0xd0b070, 0.27f, Style::kNothing, {}, 1.5f},
    {Style::kBlocks, 0x80a870, 0x55904c, 0.13f, 0.22f, 0.40f, 0x4c7a40, 0.23f, Style::kTufts},
    {Style::kPlates, 0x6f79db, 0x5460d8, 0.08f, 0.20f, 0.06f, 0, 0, Style::kNothing},
    {Style::kRock, 0x54402f, 0x4e3a2c, 0.20f, 1.30f, 0.45f, 0x3e2e26, 0.12f, Style::kNothing, {0x7a6048, 0x9a7c60, 0xc8a080}},             // the mines
    {Style::kBoulders, 0x66656a, 0x5c5a5e, 0.14f, 0.24f, 0.30f, 0x38303c, 0.10f, Style::kNothing, {0x686768, 0x868586, 0xb8b6b8}, 1.6f},
    {Style::kPlates, 0x636163, 0x5c5a5e, 0.07f, 0.22f, 0.03f, 0, 0, Style::kInlay, {}, 1.7f},    // the fortress
};

uint32_t shaded(uint32_t colour, double by) {
    uint32_t result = 0;
    for (int i = 0; i < 3; i++) {
        result = result << 8 | static_cast<uint32_t>(std::clamp((colour >> (16 - 8 * i) & 0xff) * by, 0.0, 255.0) + 0.5);
    }
    return result;
}

uint32_t colour_of(const Style& style) { return shaded(style.top, static_cast<double>(style.lit)); }  // of a top
// Rock that lies close to lava is burnt: of what it had, red is left. In the light of every other fire that keeps it from being pale.
uint32_t burnt(uint32_t colour) {
    constexpr double kLeft[] = {0.64, 0.70, 1.0};  // blue, green and red
    uint32_t left = 0;
    for (int i = 0; i < 3; i++) left |= static_cast<uint32_t>((colour >> (8 * i) & 255) * kLeft[i]) << (8 * i);
    return left;
}

// A piece of it: how high every pixel lies, from 0 to 1, how much brighter it is than others, and its colour. What lies past an edge is
// taken from the other side.
class Relievo {
public:
    Relievo(int width, int height, uint32_t colour)
        : width_(width), height_(height), heights_(static_cast<size_t>(width * height), 1.0f), tones_(heights_.size()), colours_(heights_.size(), colour) {}

    int width() const { return width_; }
    int height() const { return height_; }
    float& high(int x, int y) { return heights_[at(x, y)]; }
    float& tone(int x, int y) { return tones_[at(x, y)]; }
    uint32_t& colour(int x, int y) { return colours_[at(x, y)]; }
    // Its picture under light from the upper left
    uint32_t seen(int x, int y, double bevel) const {
        constexpr double kDeep = 0.42;
        const auto high = [&](int right, int down) { return static_cast<double>(heights_[at(x + right, y + down)]); };
        const double slope = std::clamp((high(1, 0) + high(0, 1) - high(-1, 0) - high(0, -1)) / 2, -1.0, 1.0);
        return shaded(colours_[at(x, y)], (1 + static_cast<double>(tones_[at(x, y)]) + bevel * slope) * (1 - kDeep * (1 - high(0, 0))));
    }

private:
    size_t at(int x, int y) const {
        const int column = (x % width_ + width_) % width_, row = (y % height_ + height_) % height_;
        return static_cast<size_t>(row * width_ + column);
    }

    int width_, height_;
    std::vector<float> heights_, tones_;
    std::vector<uint32_t> colours_;
};

// Numbers from 0 to 1 that change slowly from pixel to pixel and fit at the edges of a piece.
class Soft {
public:
    explicit Soft(int number) {
        for (size_t i = 0; i < kAll; i++) numbers_[i] = static_cast<float>(chance(static_cast<int>(i), 0, number));
    }
    double at(int x, int y) const { return 0.6 * read<8>(x & kLast, y & kLast, 0) + 0.4 * read<4>(x & kLast, y & kLast, kSide / 8 * kSide / 8); }

private:
    static constexpr int kLast = kSide - 1;
    static constexpr size_t kAll = kSide / 8 * kSide / 8 + kSide / 4 * kSide / 4;
    template <int kStep>
    double read(int x, int y, int first) const {
        constexpr int kCells = kSide / kStep;
        const int column = x / kStep, row = y / kStep;
        const double right = static_cast<double>(x % kStep) / kStep, down = static_cast<double>(y % kStep) / kStep;
        const auto number = [&](int across, int below) {
            return static_cast<double>(numbers_[static_cast<size_t>(first + (row + below) % kCells * kCells + (column + across) % kCells)]);
        };
        return (number(0, 0) * (1 - right) + number(1, 0) * right) * (1 - down) + (number(0, 1) * (1 - right) + number(1, 1) * right) * down;
    }

    float numbers_[kAll];
};

class Mason {
public:
    Mason(const Style& style, int number) : style_(style), number_(number), rough_(number * 64 + 60), growth_(number * 64 + 61),
          tops_(kSide, kSide, colour_of(style)), sides_(kSide, WallStones::kDeep, style.side), ledge_(kSide, kTile, colour_of(style)) {}
    Pixels work();

private:
    double roll(int x, int y, int which) const { return chance(x, y, which + number_ * 64); }
    struct Block {
        int left, top, wide;
    };
    Block block(int number, int row) const;
    void lay_stone(int number, int row);
    void break_corners(int number, int row);
    void add_extra(int number, int row);
    void lay_rock(Relievo& on, int from, int tall, int pieces, int which);
    void lay_sides();
    void lay_ledge();
    void break_edge();
    void grow(Relievo& on, int from, double more);

    const Style& style_;
    const int number_;
    const Soft rough_, growth_;
    Relievo tops_, sides_, ledge_;
};

// --- Tops ------------------------------------------------------------------------------------------------------------

// Rows of four whole stones and rows of three with a half one at both ends. So all of them end together.
Mason::Block Mason::block(int number, int row) const {
    const int top = row * kStone;
    if (row % 2 == 0) return {number * kStone, top, number < kStones ? kStone : 0};
    if (number == 0) return {0, top, kStone / 2};
    return {number * kStone - kStone / 2, top, number < kStones ? kStone : kStone / 2};
}

void Mason::lay_stone(int number, int row) {
    constexpr int kHalf = kStone / 2 - 1;
    const Block block = this->block(number, row);
    // Now and then two smaller ones take the place of one.
    const double kind = style_.shape == Style::kPlates || block.wide < kStone ? 1 : roll(number, row, 1);
    const bool is_split = kind < 0.22, is_cut = kind >= 0.22 && kind < 0.36;
    for (int y = 0; y < kStone; y++) {
        for (int x = 0; x < block.wide; x++) {
            const int part = (is_split && x > kHalf) || (is_cut && y > kHalf), at_x = block.left + x, at_y = block.top + y;
            tops_.tone(at_x, at_y) = static_cast<float>((roll(number, row, 2 + part) - 0.5) * 2 * style_.tones + (roll(at_x, at_y, 4) - 0.5) * 0.05);
            float& high = tops_.high(at_x, at_y);
            if (x == block.wide - 1 || y == kStone - 1 || (is_split && x == kHalf) || (is_cut && y == kHalf)) high = 0;
            if (style_.shape != Style::kBoulders) continue;
            // Round towards all sides, and uneven
            const int from = is_split && x > kHalf ? kHalf + 1 : 0, wide = is_split ? kHalf + 1 : block.wide;
            const double across = (x - from - (wide - 2) / 2.0) / ((wide - 1) / 2.0), down = (y - (kStone - 2) / 2.0) / ((kStone - 1) / 2.0);
            const double far = std::pow(std::pow(std::fabs(across), 4) + std::pow(std::fabs(down), 4), 0.25) + (rough_.at(at_x, at_y) - 0.5) * 0.5;
            high = static_cast<float>(std::clamp((1.08 - far) / 0.30, 0.0, 1.0));
        }
    }
}

void Mason::break_corners(int number, int row) {
    const Block block = this->block(number, row);
    for (int i = 0; i < 4 && block.wide > 0; i++) {
        if (roll(number * 4 + i, row, 20) >= style_.chipped) continue;
        const int size = 3 + static_cast<int>(roll(number * 4 + i, row, 21) * 4);
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                if (x + y + (roll(block.left + x, block.top + y, 22) - 0.5) * 1.6 >= size - 1) continue;
                float& high = tops_.high(block.left + (i % 2 ? block.wide - 2 - x : x), block.top + (i / 2 ? kStone - 2 - y : y));
                high = std::min(high, 0.45f);
            }
        }
    }
    if (block.wide < kStone || roll(number, row, 23) >= style_.chipped * 0.6) return;
    // A crack from one edge into the stone
    double x = block.left + 2 + roll(number, row, 24) * 11, y = block.top, way = 1.57 + (roll(number, row, 25) - 0.5);
    for (int i = 0; i < 11; i++) {
        tops_.high(static_cast<int>(x), static_cast<int>(y)) = 0.35f;
        way += (roll(number + i, row, 26) - 0.5) * 1.6;
        x += std::cos(way);
        y += std::max(std::sin(way), 0.2);
    }
}

void Mason::add_extra(int number, int row) {
    const auto [left, top, wide] = block(number, row);
    if (wide < kStone) return;
    const auto draw = [&](int x, int y, uint32_t colour, float tone) {
        tops_.colour(x, y) = colour;
        tops_.tone(x, y) = tone;
        tops_.high(x, y) = 1;
    };
    if (style_.extra == Style::kClamps && number < kStones - 1 && roll(number, row, 30) < 0.45) {
        // Iron that holds two stones together
        for (int x = 11; x < 20; x++) {
            const bool is_end = x < 13 || x > 17;
            for (int y = is_end ? 6 : 7; y < (is_end ? 9 : 8); y++) draw(left + x, top + y, 0x4c4c58, y == 6 ? 0.35f : -0.15f);
        }
    }
    if (style_.extra == Style::kInlay) {
        for (int i = 3; i < 12; i++) {
            for (const auto& [x, y] : {std::pair{i, 3}, {i, 11}, {3, i}, {11, i}}) draw(left + x, top + y, 0x716e76, 0.02f);
        }
    }
    if (style_.extra == Style::kTufts && roll(number, row, 33) < 0.35) {
        const int x = left + 3 + static_cast<int>(roll(number, row, 34) * 8), y = top + 5 + static_cast<int>(roll(number, row, 35) * 7);
        constexpr char kTuft[] = "3...3.33.23.2323223222.212111,.,111,";  // seven wide
        constexpr uint32_t kGreens[] = {0x2c5434, 0x4c8a40, 0x90c060};
        for (int at = 0; at < 35; at++) {
            const char mark = kTuft[at];
            const int across = x + at % 7 - 3, down = y + at / 7 - 5;
            if (mark == ',') tops_.tone(across, down) -= 0.25f;
            else if (mark != '.') draw(across, down, kGreens[mark - '1'], 0);
        }
    }
}

// --- Rock ------------------------------------------------------------------------------------------------------------

// Nobody has cut it: faces of many sizes that tilt towards all sides, with joints where they meet. It begins again after so many rows.
void Mason::lay_rock(Relievo& on, int from, int tall, int pieces, int which) {
    struct Face {
        double x, y, across, down, tone;
    };
    std::vector<Face> faces;
    for (int i = 0; i < pieces; i++) {
        faces.push_back({roll(i, 0, which) * kSide, roll(i, 1, which) * tall, (roll(i, 2, which) - 0.5) * 0.075, (roll(i, 3, which) - 0.5) * 0.075, (roll(i, 4, which) - 0.5) * 2 * style_.tones});
    }
    const auto around = [](double way, double all) { return way - all * std::round(way / all); };
    for (int y = from; y < on.height(); y++) {
        for (int x = 0; x < kSide; x++) {
            // Their edges are not straight.
            const double at_x = x + (rough_.at(x, y - from) - 0.5) * 7, at_y = y - from + (rough_.at(x + 23, y - from + 41) - 0.5) * 7;
            double near = HUGE_VAL, next = HUGE_VAL;
            const Face* face = nullptr;
            for (const Face& one : faces) {
                const double across = around(at_x - one.x, kSide), down = around(at_y - one.y, tall) * 1.25, far = std::sqrt(across * across + down * down);
                if (far < near) {
                    next = near;
                    near = far;
                    face = &one;
                } else {
                    next = std::min(next, far);
                }
            }
            const double edge = next - near, tilt = around(x - face->x, kSide) * face->across + around(y - from - face->y, tall) * face->down;
            on.high(x, y) = static_cast<float>(std::clamp(0.80 + tilt, 0.5, 1.0) * std::clamp(0.45 + edge * 0.30, 0.0, 1.0));
            on.tone(x, y) = static_cast<float>(face->tone + (rough_.at(x + 11, y - from + 7) - 0.5) * 0.24 + (roll(x, y, which + 1) - 0.5) * 0.07);
        }
    }
}

// --- Sides -----------------------------------------------------------------------------------------------------------

// The edge of the slabs above, and below it rows of stones. All of them end together, too, but for boulders: one that is cut off there goes on at
// the other end.
void Mason::lay_sides() {
    if (style_.shape == Style::kRock) {
        lay_rock(sides_, 0, 4 * kCourse, 11, 70);
        for (int x = 0; x < kSide; x++) {
            // Here and there worn bright where it ends above, and in the shade below that
            const double worn = std::clamp((rough_.at(x + 5, 3) - 0.40) * 1.2, 0.0, 0.20), deep = 1 + 2.4 * rough_.at(x + 31, 17);
            for (int y = 0; y < WallStones::kDeep; y++) sides_.tone(x, y) += static_cast<float>(y < deep ? worn : -0.10);
        }
        break_edge();
        return;
    }
    for (int y = 0; y < WallStones::kDeep; y++) {
        const int course = y < kEdge ? 0 : 1 + (y - kEdge) / kCourse, line = y < kEdge ? y : (y - kEdge) % kCourse, last = y < kEdge ? kEdge - 1 : kCourse - 1;
        const bool is_boulder = style_.shape == Style::kBoulders && course > 0;
        const int wide = is_boulder ? kStone / 2 : kStone, moved = course % 2 * wide / 2;
        for (int x = 0; x < kSide; x++) {
            const int stone = is_boulder ? (x + moved) % kSide / wide : (x + moved) / wide;
            const double rough = (rough_.at(x, y) - 0.5) * (style_.shape == Style::kBoulders ? 0.20 : 0.06);
            float& high = sides_.high(x, y);
            high = line == last || (x + moved) % wide == wide - 1 || x == kSide - 1 ? 0.0f : 1.0f;
            if (is_boulder) {
                const double across = ((x + moved) % wide - 3.5) / 4, down = (line - 3.0) / 3.5, size = 0.92 + 0.22 * roll(stone, course, 49);
                high = static_cast<float>(std::clamp((size - std::pow(std::pow(std::fabs(across), 3) + std::pow(std::fabs(down), 3), 1 / 3.0) + 2.5 * rough) / 0.45, 0.0, 1.0));
            }
            sides_.tone(x, y) = static_cast<float>((roll(stone, course, 43) - 0.5) * 2.6 * style_.tones + (roll(x, y, 44) - 0.5) * 0.05 + rough -
                                                   (course == 0 ? 0.0 : 0.16));
        }
    }
    break_edge();
}

// Pieces are missing along the edge.
void Mason::break_edge() {
    for (int piece = 0; piece < kStones * 2; piece++) {
        if (roll(piece, 0, 45) >= style_.chipped * 1.6) continue;
        const int from = piece * 8 + static_cast<int>(roll(piece, 0, 46) * 4), wide = 3 + static_cast<int>(roll(piece, 0, 47) * 4);
        for (int x = 0; x < wide; x++) {
            const int deep = 1 + static_cast<int>(roll(from + x, 0, 48) * 1.6) + (x > 0 && x < wide - 1);
            for (int y = 0; y < deep; y++) sides_.high(from + x, y) = 0.35f;
        }
    }
}

// A row of slabs around a lower floor.
void Mason::lay_ledge() {
    if (style_.shape == Style::kRock) return lay_rock(ledge_, 0, kSide, 26, 80);
    for (int y = 0; y < kTile; y++) {
        for (int x = 0; x < kSide; x++) {
            ledge_.high(x, y) = x % kStone == kStone - 1 || y == kTile - 1 ? 0.0f : 1.0f;
            ledge_.tone(x, y) = static_cast<float>((roll(x / kStone, 0, 55) - 0.5) * 2 * style_.tones + (roll(x, y, 56) - 0.5) * 0.05 - 0.12);
        }
    }
}

// Sand, moss or dust, which has its own light and dark side. It ends where another piece may begin: at the sides of this one and at every
// row of stones.
void Mason::grow(Relievo& on, int from, double more) {
    if (style_.grown <= 0) return;
    const double least = 1 - style_.grown - more;
    const auto much = [&](int x, int y) {
        const int aside = std::min(x, kSide - 1 - x), row = (y % kStone + kStone) % kStone, below = std::min(row, kStone - 1 - row);
        return growth_.at(x + kSide, y + kSide + from) * 1.25 - std::max(3 - aside, 0) * 0.12 - (below < 1 ? 0.10 : 0);
    };
    for (int y = 0; y < on.height(); y++) {
        for (int x = 0; x < kSide; x++) {
            // It holds best in joints.
            const double here = much(x, y) + (1 - static_cast<double>(on.high(x, y))) * 0.12;
            if (here < least) continue;
            on.colour(x, y) = style_.growth;
            on.tone(x, y) = static_cast<float>((roll(x, y + from, 57) - 0.5) * 0.16 + (much(x - 1, y - 1) < least ? 0.14 : 0) - (much(x + 1, y + 1) < least ? 0.24 : 0));
            on.high(x, y) = 1;
        }
    }
}

Pixels Mason::work() {
    const auto each = [&](void (Mason::*job)(int, int)) {
        for (int at = 0; at < (kStones + 1) * kStones; at++) (this->*job)(at % (kStones + 1), at / (kStones + 1));
    };
    if (style_.shape == Style::kRock) {
        lay_rock(tops_, 0, kSide, 26, 60);
    } else {
        each(&Mason::lay_stone);
        each(&Mason::break_corners);
    }
    lay_sides();
    lay_ledge();
    grow(tops_, 0, 0);
    grow(sides_, 7, -0.08);
    each(&Mason::add_extra);

    // The margins go on with what is on the other side, or repeat the first and the last row.
    Pixels picture{WallStones::kWidth, WallStones::kHeight, {}};
    picture.rgba.reserve(static_cast<size_t>(4 * picture.width * picture.height));
    const auto add_row = [&](const Relievo& from, int row) {
        for (int x = -kMargin; x < kSide + kMargin; x++) {
            const uint32_t colour = from.seen(x, row, style_.bevel);
            for (int i = 0; i < 3; i++) picture.rgba.push_back(static_cast<uint8_t>(colour >> (16 - 8 * i)));
            picture.rgba.push_back(255);
        }
    };
    for (int y = -kMargin; y < kSide + kMargin; y++) add_row(tops_, y);
    for (const Relievo* piece : {&sides_, &ledge_}) {
        for (int y = -kMargin; y < piece->height() + kMargin; y++) add_row(*piece, std::clamp(y, 0, piece->height() - 1));
    }
    uint32_t colours[WallStones::kColours] = {colour_of(style_), style_.side};
    for (int i = 0; i < 2; i++) colours[WallStones::kOfEdges + i] = wall_colour(number_ % kKinds, own_tone(number_ % kKinds, kTones - 1 - i));
    for (int i = 0; i < 3; i++) colours[WallStones::kOfRows + i] = style_.rows[i] ? style_.rows[i] : style_.side;
    colours[WallStones::kOfLedges] = colours[WallStones::kOfEdges];
    for (int i = 0; i < 3; i++) colours[WallStones::kOfBurnt + i] = burnt(colours[WallStones::kOfRows + i]);
    for (int which = 0; which < WallStones::kColours; which++) {
        const WallStones::Spot at = WallStones::colour(static_cast<WallStones::Colour>(which));
        for (int i = 0; i < 3; i++) {
            picture.rgba[static_cast<size_t>(((at.y + kMargin) * picture.width + at.x + kMargin) * 4 + i)] = static_cast<uint8_t>(colours[which] >> (16 - 8 * i));
        }
    }
    return picture;
}

}  // namespace

// In every piece of a top its rows begin with another one, because all of them end together. Those of rock do not.
WallStones::Spot WallStones::top(int kind, int column, int row) {
    const bool is_rock = kind >= 0 && kind < kKinds && kStyles[kind].shape == Style::kRock;
    const int moved = is_rock ? 0 : static_cast<int>(chance(column / kTiles, row / kTiles, 3) * kStones) * 2;
    return {column % kTiles * kTile, (row + moved) % kTiles * kTile};
}

uint32_t WallStones::colour_of_tops(int kind) { return kStyles[kind].top; }

double WallStones::higher(double lower) {
    constexpr int kTogether = 4 * kCourse;  // of these any two have their joints in the same place
    static_assert(kEdge + kTogether + kTile <= kDeep, "what is as high as a tile must not reach over the edge again");
    return lower > kDeep ? std::ceil((lower - kDeep) / kTogether) * kTogether : 0;
}

Pixels paint_wall_stones(int kind, int number) {
    if (kind < 0 || kind >= kKinds || kStyles[kind].shape == Style::kTile) return {};
    return Mason(kStyles[kind], number * kKinds + kind).work();
}

}  // namespace beyond
