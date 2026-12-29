// ArcadeScenes: what happens in each of the games
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string_view>

#include "view/arcade_scenes.h"

namespace beyond {

namespace {

using Pieces = std::vector<ArcadeScenes::Piece>;
using Actor = ArcadeScenes::Actor;
constexpr double kPi = 3.14159265358979, kWide = ArcadeScenes::kWide, kTall = ArcadeScenes::kTall;

// How far a round of this length has gone, 0 to 1
double part_of(double time, double length) { return time / length - std::floor(time / length); }
// Goes to and fro between 0 and 1
double sway(double time, double length) { return 1 - std::fabs(2 * part_of(time, length) - 1); }

struct Board {
    Pieces& to;
    void box(double left, double top, double right, double bottom, int colour) const {
        to.push_back({ArcadeScenes::kBox, false, colour, (left + right) / 2, (top + bottom) / 2, right - left, bottom - top, 0});
    }
    // Something round, in rows of about two pixels
    void oval(double x, double y, double wide, double high, int colour) const {
        const int rows = std::max(static_cast<int>(high), 2);
        for (int row = 0; row < rows; row++) {
            const double middle = (2.0 * row + 1) / rows - 1, half = std::round(wide * std::sqrt(1 - middle * middle));
            box(x - half, y + high * (2.0 * row / rows - 1), x + half, y + high * (2.0 * (row + 1) / rows - 1), colour);
        }
    }
    void show(Actor who, double x, double y, double picture = 0, bool mirrored = false, double size = 1, int colour = 0xFFFFFF) const {
        to.push_back({who, mirrored, colour, x, y, size, size, picture});
    }
    void lives(int count) const {
        for (int i = 0; i < count; i++) show(ArcadeScenes::kHeart, 7 + i * 9, 7);
    }
    // With its middle there, and a shade below it
    void write(std::string_view words, double x, double y, int colour) const {
        constexpr double kLetter = 8;
        for (const bool is_shade : {true, false}) {
            for (size_t i = 0; i < words.size(); i++) {
                const double left = x - static_cast<double>(words.size()) * kLetter / 2 + static_cast<double>(i) * kLetter;
                to.push_back({ArcadeScenes::kLetter, false, is_shade ? 0x180818 : colour, left + kLetter / 2 + is_shade, y + is_shade, 1, 1, static_cast<double>(words[i] - ' ')});
            }
        }
    }
};

int mix_of(int one, int other, double part) {
    int colour = 0;
    for (const int shift : {0, 8, 16}) {
        const int from = one >> shift & 255, till = other >> shift & 255;
        colour |= static_cast<int>(std::lround(from + (till - from) * part)) << shift;
    }
    return colour;
}

// What a game shows when nobody has paid for a while: its name, who is in it, and what it costs.
struct Title {
    const char* name;
    int light, dark, letters;
    Actor left, right;  // beside its price,
    double size = 1;    // so large that there is air between them and the words
};
constexpr Title kTitles[] = {
    {"HEARTBURN", 0xB82848, 0x701030, 0xFFE8A8, ArcadeScenes::kHeart, ArcadeScenes::kPoe, 0.78}, {"BUSH HOUR", 0x7048B8, 0x402070, 0xFFF0C0, ArcadeScenes::kCucco, ArcadeScenes::kBush, 0.78},
    {"OCTO-GONE", 0x2868A8, 0x143868, 0xFFB850, ArcadeScenes::kOctorok, ArcadeScenes::kOctorok, 0.78}, {"FAIRY FAR", 0xC86820, 0x803010, 0xFFF4A8, ArcadeScenes::kFairy, ArcadeScenes::kKeese, 0.78},
    {"PITFALL", 0x388030, 0x184018, 0xFFE860, ArcadeScenes::kJumper, ArcadeScenes::kScorpion, 0.78}, {"ZERBERK", 0x1C40B0, 0x0C1C58, 0x80F4FF, ArcadeScenes::kShooter, ArcadeScenes::kRobot},
    {"POKER", 0xA02050, 0x581030, 0xFFFFFF, ArcadeScenes::kCard, ArcadeScenes::kCardBack, 0.33}, {"MOTHULA", 0x7060E0, 0x30287C, 0xFFC848, ArcadeScenes::kRupee, ArcadeScenes::kRupee},
};
static_assert(std::size(kTitles) == ArcadeScenes::kNamed);

void show_title(const Title& title, double time, const Board& on) {
    on.box(0, 0, kWide, kTall, title.dark);
    // Bands of light behind the name come and go
    for (int i = 0; i < 4; i++) on.box(0, 8 + i * 8, kWide, 13 + i * 8, mix_of(title.dark, title.light, 0.45 + 0.55 * sway(time + i * 20, 90)));
    on.write(title.name, kWide / 2, 23, title.letters);
    constexpr double kAside = 7.4;
    const double hop = std::fabs(std::sin(time / 9)) * 3;
    on.show(title.left, kAside, 50 - hop, time / 9, false, title.size);
    on.show(title.right, kWide - kAside, 47 + hop, time / 9, true, title.size);
    if (part_of(time, 60) < 0.7) on.write("1 RUPEE", kWide / 2, 51, 0xFFFFFF);
}

// The first four are what the author's small screens show, twelve by eight pixels of each, with his colours (sArcadeScreen0 to 3).

// A maze of cells on a light ground, orange above and yellow below. The way through all of them comes back to its beginning, and on it Link eats
// hearts. A Poe is always behind him.
void play_maze(double time, const Board& on) {
    constexpr int kAcross = 6, kCells = 24;
    constexpr double kCell = kWide / kAcross, kPace = 0.5, kRound = kCells * kCell / kPace;
    constexpr uint8_t kWay[kCells] = {0, 1, 2, 3, 4, 5, 11, 10, 9, 15, 16, 17, 23, 22, 21, 20, 14, 8, 7, 13, 19, 18, 12, 6};
    constexpr double kHalf = 1.5;  // of a wall
    constexpr int kGround[] = {0xB47C40, 0xB4A450, 0xB2B084, 0xB0A840}, kWalls = 0x6C2C44;
    for (int row = 0; row < 4; row++) on.box(0, row * kCell, kWide, (row + 1) * kCell, kGround[row]);
    const auto wall = [&](double left, double top, double right, double bottom) { on.box(left, top, right, bottom, kWalls); };
    wall(0, 0, kWide, kHalf);
    for (int row = 0; row < 4; row++) {
        for (const double x : {0.0, kWide - kHalf}) wall(x, row * kCell, x + kHalf, (row + 1) * kCell);
    }
    wall(0, kTall - kHalf, kWide, kTall);
    int turn[kCells] = {};  // when he comes to each
    for (int i = 0; i < kCells; i++) turn[kWay[i]] = i;
    const auto is_open = [&](int a, int b) { return std::abs(turn[a] - turn[b]) == 1 || std::abs(turn[a] - turn[b]) == kCells - 1; };
    for (int cell = 0; cell < kCells; cell++) {
        const double right = (cell % kAcross + 1) * kCell, below = (cell / kAcross + 1) * kCell;
        if (right < kWide && !is_open(cell, cell + 1)) wall(right - kHalf, below - kCell - kHalf, right + kHalf, below + kHalf);
        if (below < kTall && !is_open(cell, cell + kAcross)) wall(right - kCell - kHalf, below - kHalf, right + kHalf, below + kHalf);
    }
    const auto middle = [&](int number) { return Dot{(kWay[number % kCells] % kAcross + 0.5) * kCell, (kWay[number % kCells] / kAcross + 0.5) * kCell}; };
    const double way = part_of(time, kRound) * kCells;
    for (int i = static_cast<int>(way) + 1; i < kCells; i++) on.show(ArcadeScenes::kHeart, middle(i).x, middle(i).y);
    const auto walk = [&](double at, auto&& show) {
        at = part_of(at, kCells) * kCells;
        const int number = static_cast<int>(at);
        const Dot from = middle(number), till = middle(number + 1);
        show(from.x + (till.x - from.x) * (at - number), from.y + (till.y - from.y) * (at - number), till.x - from.x, till.y - from.y);
    };
    walk(way - 1.7, [&](double x, double y, double across, double) { on.show(ArcadeScenes::kPoe, x, y, time / 12, across < 0, 0.85); });
    walk(way, [&](double x, double y, double across, double down) {
        on.show(down < 0 ? ArcadeScenes::kLinkAhead : ArcadeScenes::kLinkAside, x, y - 1 - std::fabs(std::sin(time / 6)), 0, across < 0, 0.75);
    });
}

// A cucco runs over a meadow in the evening, red above and mint green below, jumps over bushes and gets the rupees that hang above them.
void play_run(double time, const Board& on) {
    constexpr double kPace = 1.1, kApart = 86, kCucco = 24, kFoot = 44, kReach = 27;
    constexpr int kSky[] = {0x8A342A, 0xB43C34, 0xE45A48, 0xFF9450};
    for (int i = 0; i < 4; i++) on.box(0, i * 10, kWide, i == 3 ? 42 : (i + 1) * 10, kSky[i]);
    const double way = time * kPace;
    for (int i = 0; i < 5; i++) {
        const double x = i * 27 - part_of(way * 0.25, 27) * 27;
        on.box(x - 9, 33, x + 11, 42, 0x903860);
        on.box(x - 4, 28, x + 5, 33, 0x903860);
    }
    on.box(0, 42, kWide, kTall, 0x28A890);
    on.box(0, 42, kWide, 44, 0x88FFC8);
    for (int i = 0; i < 8; i++) {
        const double x = i * 16 - part_of(way, 32) * 32;
        on.box(x, i % 2 ? 50 : 57, x + 7, i % 2 ? 51.5 : 58.5, 0x50D8B0);
    }
    double high = 0;
    for (int i = -1; i < 2; i++) {
        const double x = kCucco + 60 + i * kApart - part_of(way, kApart) * kApart, near = std::fabs(x - kCucco) / kReach;
        if (near < 1) high = 24 * std::cos(near * kPi / 2);
        on.show(ArcadeScenes::kBush, x, kFoot - 2);
        for (int coin = -1; coin <= 1; coin++) {
            if (x + coin * 13 > kCucco + 2) on.show(ArcadeScenes::kRupee, x + coin * 13, coin == 0 ? 13 : 18, time / 8);
        }
    }
    on.show(ArcadeScenes::kCucco, kCucco, kFoot - 5 - high, high > 0 ? time / 3 : time / 7);
    on.lives(3);
}

// Two rows of Octoroks come nearer step by step over the evening sky, Link shoots one after the other, and at the end he jumps for joy.
void play_swarm(double time, const Board& on) {
    constexpr int kColumns = 5, kShots = 2 * kColumns;
    constexpr double kTurn = 58, kRound = kTurn * (kShots + 1.5), kFlight = 18;
    constexpr uint8_t kOrder[kShots] = {2, 3, 1, 4, 0, 1, 0, 2, 4, 3};
    const double now = part_of(time, kRound) * kRound;
    on.box(0, 0, kWide, 18, 0x5C3C46);
    on.box(0, 18, kWide, 36, 0x6A4848);
    on.box(0, 36, kWide, 52, 0x80584C);
    for (int i = 0; i < 12; i++) on.box(i * 37 % 95, i * 23 % 48, i * 37 % 95 + 1, i * 23 % 48 + 1, i % 3 ? 0x90787A : 0xF1EFCE);
    on.box(0, 52, kWide, kTall, 0x54A890);
    on.box(0, 52, kWide, 54, 0x84EFE3);
    for (int i = 0; i < 7; i++) on.box(i * 16 - 5, 57, i * 16 + 5, 59, 0x3C8C7C);
    const double step = std::floor(now / 20), aside = std::fabs(std::fmod(step, 8) - 4) * 2 - 4, down = std::min(std::floor(now / 160), 3.0) * 2;
    const auto column = [&](int number) { return 16.0 + number * 16; };
    const auto hit = [](int shot) { return (shot + 0.6) * kTurn + kFlight; };
    for (int i = 0; i < kShots; i++) {
        const int row = i < kColumns ? 1 : 0;
        const double x = column(kOrder[i]) + aside, y = 9 + down + row * 15, gone = now - hit(i);
        if (gone < 0) on.show(ArcadeScenes::kOctorok, x, y, step);
        else if (gone < 14) on.show(ArcadeScenes::kHeart, x, y - gone * 0.3);
    }
    const int shot = std::clamp(static_cast<int>(now / kTurn), 0, kShots - 1);
    const double from = shot == 0 ? 48 : column(kOrder[shot - 1]), goes = std::min((now - shot * kTurn) / (0.5 * kTurn), 1.0);
    const double x = from + (column(kOrder[shot]) - from) * goes * goes * (3 - 2 * goes);
    const double flies = (now - (shot + 0.6) * kTurn) / kFlight;
    if (flies > 0 && flies < 1 && now < kShots * kTurn) on.show(ArcadeScenes::kArrow, x, 42 - flies * (shot < kColumns ? 16 : 30), 0);
    const double joy = now > kShots * kTurn + kFlight ? 5 * std::fabs(std::sin(now / 5)) : 0;
    on.show(ArcadeScenes::kLinkAhead, x, 50 - joy);
}

// A fairy flies through a cave with narrow places, and Keese come towards her. In the middle of the way it is lighter.
void play_tunnel(double time, const Board& on) {
    constexpr double kPace = 0.8, kColumn = 6, kFairy = 26;
    const double way = time * kPace;
    const auto middle = [](double at) { return 30 + 7 * std::sin(at * 0.031) + 3 * std::sin(at * 0.083); };
    const auto open = [](double at) { return 18 + 3 * std::sin(at * 0.047 + 1); };
    on.box(0, 0, kWide, kTall, 0x7C563C);
    const double first = std::floor(way / kColumn);
    for (int i = 0; i <= static_cast<int>(kWide / kColumn); i++) {
        const double at = (first + i) * kColumn, x = at - way, top = std::round(middle(at) - open(at)), foot = std::round(middle(at) + open(at));
        const bool odd = std::fmod(first + i, 2) > 0;
        on.box(x, std::round(middle(at) - 9), x + kColumn, std::round(middle(at) + 10), 0x9A7450);
        on.box(x, 0, x + kColumn, top, odd ? 0xF07C30 : 0xE46C24);
        on.box(x, top - 2, x + kColumn, top, 0xECB044);
        on.box(x, foot, x + kColumn, kTall, odd ? 0xEED243 : 0xE4C232);
        on.box(x, foot, x + kColumn, foot + 2, 0xF1EF8E);
    }
    for (int i = 0; i < 3; i++) {
        const double at = std::floor(way / 40 + i) * 40 + 20;
        if (at - way > kFairy + 4 && at - way < kWide + 6) on.show(ArcadeScenes::kRupee, at - way, middle(at), time / 8);
    }
    constexpr double kRound = 170;
    const double x = kWide + 10 - part_of(time * 1.3, kRound) * kRound;
    on.show(ArcadeScenes::kKeese, x, middle(way + x) + 8 * std::sin(time * 0.06), time / 6);
    on.show(ArcadeScenes::kFairy, kFairy, middle(way + kFairy) + 3 * std::sin(time * 0.09), time / 5);
}

// The game of that machine: somebody runs through a forest, and jumps over a scorpion for a bar of gold. Its colours are those of the author's
// small screen, which are clearer than the picture of the game itself.
void play_jungle(double time, const Board& on) {
    constexpr double kRound = 260, kFoot = 51, kSting = 52, kReach = 20, kEdge = 47;
    constexpr int kLeaves = 0x2EB040, kDark = 0x188432, kTrunk = 0x3A3830, kHim = 0x808080;  // dark before the light leaves
    on.box(0, 0, kWide, kTall, kLeaves);
    for (int i = 0; i < 9; i++) on.box(i * 11 - 2, 24 + i * 5 % 9, i * 11 + 4, 26 + i * 5 % 9, 0x48C85A);
    for (const double x : {13.0, 34.0, 61.0, 84.0}) {
        on.box(x - 2.5, 8, x + 2.5, kEdge, kTrunk);
        on.box(x - 6, 15, x - 2, 18, kTrunk);
        on.box(x + 2, 18, x + 7, 21, kTrunk);
    }
    // The crowns hang down in rags.
    on.box(0, 0, kWide, 12, kDark);
    for (int i = 0; i < 16; i++) on.box(i * 6, 12, i * 6 + 6, 13 + i * 7 % 5 * 1.5, kDark);
    on.box(0, kEdge, kWide, 56, 0xABA000);
    on.box(0, kEdge, kWide, kEdge + 1.5, 0xD8CC30);
    on.box(0, 56, kWide, kTall, 0xA3620A);
    for (int i = 0; i < 6; i++) on.box(i * 17 + 3, 58 + i % 2 * 3, i * 17 + 11, 59 + i % 2 * 3, 0x7C4606);
    const double x = part_of(time, kRound) * (kWide + 28) - 14, scorpion = kSting + 6 * std::sin(time * 0.05), near = std::fabs(x - kSting) / kReach;
    if (x < 82) on.show(ArcadeScenes::kGold, 86, kFoot - 7, time / 10);
    on.show(ArcadeScenes::kScorpion, scorpion, kFoot - 4, time / 10, std::cos(time * 0.05) > 0);
    if (near < 1) on.show(ArcadeScenes::kJumper, x, kFoot - 10 - 17 * std::cos(near * kPi / 2), 0, false, 1, kHim);
    else on.show(ArcadeScenes::kRunner, x, kFoot - 10, time / 5, false, 1, kHim);
}

// And that of the other: robots come through a door, and one after the other is hit.
void play_robots(double time, const Board& on) {
    constexpr double kTurn = 110, kHit = 70;
    constexpr int kWall = 0x5078FF;
    on.box(0, 0, kWide, kTall, 0x101040);
    for (const double y : {0.0, kTall - 3}) on.box(0, y, kWide, y + 3, kWall);
    for (const double y : {0.0, 42.0}) {
        on.box(0, y, 3, y + 22, kWall);
        on.box(kWide - 3, y, kWide, y + 22, kWall);
    }
    on.box(30, 40, 33, kTall, kWall);
    on.box(60, 0, 63, 20, kWall);
    const double now = part_of(time, kTurn) * kTurn, row = 24 + 6 * std::sin(std::floor(time / kTurn) * 2.4), before = 24 + 6 * std::sin((std::floor(time / kTurn) - 1) * 2.4);
    const double y = before + (row - before) * std::min(now / 40, 1.0);
    on.show(ArcadeScenes::kShooter, 17, y, now > 48 && now < 66 ? 2 : 0, false, 1.2);
    if (now > 52 && now < kHit) {
        const double at = 24 + (now - 52) * 2.4;
        on.box(at, y - 2, at + 9, y - 0.6, 0x60FF60);
    }
    if (now < kHit) on.show(ArcadeScenes::kRobot, kWide + 6 - now * 0.42, row, time / 9, false, 1.3);
    else if (now < kHit + 24) on.show(ArcadeScenes::kBroken, kWide + 6 - kHit * 0.42, row, (now - kHit) / 6, false, 1.1);
    on.show(ArcadeScenes::kRobot, 78 + 5 * sway(time, 260), 54, time / 9, false, 1.3);
    on.show(ArcadeScenes::kRobot, 45 + 6 * sway(time + 90, 300), 11, time / 9, false, 1.3);
}

// Five cards on green cloth. They are turned over one after the other, and it is never the same hand twice in a row.
void play_cards(double time, const Board& on) {
    constexpr double kRound = 420;
    const double now = part_of(time, kRound) * kRound;
    const int hand = static_cast<int>(std::fmod(std::floor(time / kRound), 13));
    on.box(0, 0, kWide, kTall, 0x187858);
    on.box(0, 0, kWide, 9, 0x902050);
    for (int i = 0; i < 9; i++) on.box(6 + i * 10, 3.5, 9 + i * 10, 6, std::fmod(std::floor(time / 14) + i, 3) < 1 ? 0xFFE890 : 0xA06838);
    for (int i = 0; i < 5; i++) {
        const double turned = std::clamp((now - 40 - i * 26) / 14, 0.0, 1.0) - std::clamp((now - kRound + 30) / 14, 0.0, 1.0), wide = std::fabs(2 * turned - 1);
        const int card = (hand * 17 + i * 11) % 52;
        on.to.push_back({turned > 0.5 ? ArcadeScenes::kCard : ArcadeScenes::kCardBack, false, 0xFFFFFF, 12.0 + i * 18, 34, std::max(wide, 0.1) * 0.5, 0.62, static_cast<double>(card)});
    }
    if (now > 210 && now < 380 && std::fmod(std::floor(now / 24), 2) < 1) {
        for (int i = 0; i < 5; i++) on.show(ArcadeScenes::kHeart, 12 + i * 18, 56);
    }
}

// The moth of the machine that takes money flies before a lamp. Now and then its three reels turn, and stop one after the other until she is on all.
void play_moth(double time, const Board& on) {
    constexpr double kRound = 900, kReels = 540, kStops = kReels + 100, kApart = 45, kPace = 2.6, kSize = 1.6;
    constexpr int kSky = 0x066AB5, kDusk[] = {0x702A12, 0x983C12, 0xC46218}, kPaper = 0xFFE8B0, kGold = 0xFFC848, kSymbols = 6;
    const double now = part_of(time, kRound) * kRound;
    on.box(0, 0, kWide, kTall, kSky);
    if (now < kReels) {
        const double breath = 1.5 * std::sin(time / 37);
        for (int i = 0; i < 3; i++) on.oval(kWide / 2, kTall / 2, 53 - i * 13 + breath, 33 - i * 8 + breath / 2, kDusk[i]);
        const double x = kWide / 2 + 3 * std::sin(time / 53), y = kTall / 2 + 1 + 2 * std::sin(time / 29), beat = 0.80 + 0.20 * std::cos(time / 7);
        const auto show = [&](Actor who, bool mirrored, double aside, double wide) { on.to.push_back({who, mirrored, 0xFFFFFF, x + aside * kSize, y, wide * kSize, kSize, kSymbols - 1}); };
        for (const double side : {-1.0, 1.0}) show(ArcadeScenes::kWing, side > 0, side * (6 + 9 * beat), beat);
        show(ArcadeScenes::kMothBody, false, 0, 1);
        return;
    }
    constexpr double kTop = 11, kFoot = 53, kHigh = 27, kMiddle = (kTop + kFoot) / 2;
    const bool wins = now > kStops + 2 * kApart + 10 && std::fmod(std::floor(now / 12), 2) < 1;
    on.box(0, kTop - 2, kWide, kFoot + 2, 0x4C1C10);
    for (int reel = 0; reel < 3; reel++) {
        const double x = kWide / 2 + (reel - 1) * 30.5, left = std::max(kStops + reel * kApart - now, 0.0) * kPace / kHigh, part = left - std::floor(left);
        on.box(x - 13.5, kTop, x + 13.5, kFoot, wins ? 0xFFFFE0 : kPaper);
        for (int i = -1; i <= 1; i++) {
            const int symbol = (kSymbols - 1 + (static_cast<int>(left) + i + kSymbols) * (1 + 4 * (reel == 1))) % kSymbols;
            on.show(ArcadeScenes::kSymbol, x, kMiddle + (part - i) * kHigh, symbol, false, 0.56);
        }
    }
    // What looks out of the windows above and below is hidden, and lamps run around them.
    for (const double y : {0.0, kFoot}) {
        on.box(0, y, kWide, y + kTop, kDusk[0]);
        for (int i = 0; i < 9; i++) on.box(6 + i * 10, y + 4, 10 + i * 10, y + 7, wins || std::fmod(std::floor(time / 14) + i, 3) < 1 ? kGold : 0xA84818);
    }
}

// Four races in mine carts, each through a country of its own. The hero sits in the one in front, seen from behind, and before him a dwarf.
struct Track {
    int sky, dawn, sun, hills, ground, stripe;
    double sun_at;
    Actor beside;  // who stands along the rails, and in which colour
    int colour;
    bool blooms;
};
constexpr Track kTracks[] = {
    {0x281450, 0xE86088, 0xFFD8B0, 0x803058, 0x603818, 0x744820, 68, ArcadeScenes::kBush, 0xF0A060, false},
    {0x3080D8, 0xB0ECF0, 0xFFF4B0, 0x207048, 0x2C8C38, 0x3CA848, 26, ArcadeScenes::kBush, 0xFFFFFF, true},
    {0x142C78, 0xFFA850, 0xFFE8B0, 0x384880, 0x1858A8, 0x2874C8, 64, ArcadeScenes::kOctorok, 0xFFFFFF, false},
    {0x100C38, 0x6040B8, 0xD0D8FF, 0x402C80, 0x2C1E58, 0x3A286C, 30, ArcadeScenes::kPoe, 0xD0B0FF, false},
};
void play_race(const Track& track, double own, double time, const Board& on) {
    constexpr double kHorizon = 24, kNear = kTall - kHorizon, kPace = 9;
    // How large something is at a depth, which is 1 at the lower edge, how low it is, and where the rails are there
    const auto row = [](double depth) { return kHorizon + kNear / depth; };
    const double bend = 20 * std::sin(time / 190 + own) + 9 * std::sin(time / 83);
    const auto middle = [&](double size) { return kWide / 2 + bend * (1 - size) * (1 - size); };
    on.box(0, 0, kWide, 9, track.sky);
    on.box(0, 9, kWide, 17, mix_of(track.sky, track.dawn, 0.4));
    on.box(0, 17, kWide, kHorizon, track.dawn);
    on.box(track.sun_at - 6, 8, track.sun_at + 6, 18, track.sun);
    on.box(track.sun_at - 4, 6, track.sun_at + 4, 20, track.sun);
    for (int i = 0; i < 6; i++) {
        const double x = part_of(i * 21.0 - bend * 0.8 + 400, 126) * 126 - 15, high = 4 + 3 * ((i * 5) % 3);
        on.box(x - 11, kHorizon - high * 0.55, x + 11, kHorizon, track.hills);
        on.box(x - 6, kHorizon - high, x + 6, kHorizon, track.hills);
    }
    on.box(0, kHorizon, kWide, kTall, track.ground);
    const double gone = part_of(time, 2 * kPace) * 2;
    for (int i = 0; i < 12; i += 2) {
        const double far = 1 + 0.6 * (i + 1 - gone), near = std::max(1 + 0.6 * (i - gone), 1.0);
        if (far > 1) on.box(0, row(far), kWide, row(near), track.stripe);
    }
    for (int i = 11; i >= 0; i--) {
        const double depth = 1 + 0.3 * (i + 1 - part_of(time, kPace / 2)), size = 1 / depth, y = row(depth);
        on.box(middle(size) - 17 * size, y - 3.4 * size * size, middle(size) + 17 * size, y, 0x54341C);
    }
    constexpr double kPiece = 2.5;
    for (double y = kHorizon + 1.5; y < kTall; y += kPiece) {
        const double size = (std::min(y + kPiece / 2, kTall) - kHorizon) / kNear, wide = std::max(1.3 * size, 0.5);
        for (const double side : {-1.0, 1.0}) on.box(middle(size) + side * 12 * size - wide, y, middle(size) + side * 12 * size + wide, std::min(y + kPiece, kTall), 0xC8C8DC);
    }
    for (int i = 3; i >= 0; i--) {
        const int number = i + static_cast<int>(std::floor(time / (2 * kPace)));
        const double depth = 1 + 1.2 * (i + 1 - part_of(time, 2 * kPace)), size = 1 / depth, side = number % 2 ? 1 : -1;
        const double picture = track.beside == ArcadeScenes::kBush ? (track.blooms && number % 3 == 0) : track.beside == ArcadeScenes::kPoe ? 1 : time / 14;
        on.to.push_back({track.beside, side > 0, track.colour, middle(size) + side * 36 * size, row(depth) - 10 * size, 1.5 * size, 1.5 * size, picture});
    }
    const double shake = part_of(time, kPace) < 0.25 ? 0.7 : 0, depth = 2.2 + 0.6 * std::sin(time / 140 + 2 * own), size = 1 / depth;
    on.show(ArcadeScenes::kDwarf, middle(size), row(depth) - 28 * size + shake, time / 16, false, 1.7 * size);
    on.show(ArcadeScenes::kCart, middle(size), row(depth) - 13 * size + shake, time / 4, false, 1.7 * size);
    on.show(ArcadeScenes::kLinkAhead, kWide / 2, 42 - shake, 0, false, 0.9);
    on.show(ArcadeScenes::kCart, kWide / 2, 54 - shake, time / 4, false, 1.1);
}

// In the tables, seen from above by four: cuccos around a pond of light, and an egg that none of them lets through.
void play_eggs(double time, const Board& on) {
    constexpr double kFlight = 46, kMost = 13;
    constexpr int kTurns = 8;
    enum Side { kNorth, kEast, kSouth, kWest };
    constexpr Side kNext[kTurns] = {kNorth, kEast, kWest, kSouth, kNorth, kWest, kEast, kSouth};
    constexpr int kColours[] = {0xB8FF70, 0xFF90E0, 0xFFD070, 0x80F0FF};
    const auto side_of = [&](int turn) { return kNext[(turn % kTurns + kTurns) % kTurns]; };
    const auto aside = [](int turn) { return kMost * std::sin(turn * 2.3); };
    const auto place = [](Side side, double off, double out) {
        const double x = kWide / 2, y = kTall / 2;
        switch (side) {
            case kNorth: return Dot{x + off, y - 17 - out};
            case kSouth: return Dot{x + off, y + 17 + out};
            case kEast: return Dot{x + 29 + out, y + off * 0.7};
            default: return Dot{x - 29 - out, y + off * 0.7};
        }
    };
    const auto smooth = [](double part) { return part * part * (3 - 2 * part); };
    const int turn = static_cast<int>(std::floor(time / kFlight));
    const double now = time / kFlight;
    on.box(0, 0, kWide, kTall, 0x10285C);
    const double breath = std::sin(time / 30);
    on.oval(kWide / 2, kTall / 2, 34, 22, 0x183C78);
    on.oval(kWide / 2, kTall / 2, 25, 15, 0x20609C);
    on.oval(kWide / 2, kTall / 2, 16 + breath, 9, 0x40A8D0);
    on.oval(kWide / 2, kTall / 2, 8 + breath, 4, 0xA0F0FF);
    for (const Side side : {kNorth, kWest, kEast, kSouth}) {
        int last = turn, next = turn + 1;  // when the egg was with this one, and when it comes back
        while (side_of(last) != side) last--;
        while (side_of(next) != side) next++;
        const double way = smooth((now - last) / (next - last)), off = aside(last) + (aside(next) - aside(last)) * way, kick = std::max(1 - (now - last) * 5, 0.0);
        const Dot at = place(side, off, 8 - 4 * kick);
        on.to.push_back({ArcadeScenes::kCucco, side == kEast || (side == kNorth && off > 0), kColours[side], at.x, at.y - 1, 0.95, 0.95, time / 9});
    }
    const Dot from = place(side_of(turn), aside(turn), 0), till = place(side_of(turn + 1), aside(turn + 1), 0);
    const double x = from.x + (till.x - from.x) * (now - turn), y = from.y + (till.y - from.y) * (now - turn);
    on.box(x - 1.5, y - 1, x + 2.5, y + 4, 0x0C1C44);
    on.box(x - 1.5, y - 2.5, x + 1.5, y + 2.5, 0xFFF0D0);
    on.box(x - 2.5, y - 1.5, x + 2.5, y + 1.5, 0xFFF0D0);
}

// On the screen of the stage a cucco dances on a round plate of glass. Prints of her feet rise at both sides, and each is at its place above when
// the plate with it lights up on the floor: these are the steps of NovaArcade_Steps in game/scripts/NovaArcadeDance.gml.
constexpr uint8_t kSteps[] = {3, 5, 3, 5, 1, 7, 1, 4, 3, 0, 1, 2, 5, 8, 7, 4, 3, 3, 5, 5, 1, 1, 7, 7, 0, 2, 8, 6, 3, 5, 4, 4};

void play_dance(double time, const Board& on, const ArcadeScenes::Dance* dance) {
    constexpr double kWidth = ArcadeScenes::kStageWide, kHeight = ArcadeScenes::kStageTall, kBeat = ArcadeScenes::kBeat, kAbove = 11, kRises = 0.74, kMiddle = kWidth / 2;
    enum Lane { kLeft, kUp, kDown, kRight, kLanes };
    constexpr double kAt[kLanes] = {10, 25, kWidth - 25, kWidth - 10};
    constexpr int kColours[kLanes] = {0x46F0E4, 0xFFB840, 0x9CF04C, 0xFF6CDC};
    const auto step_of = [](int beat) { return static_cast<int>(kSteps[(beat % 32 + 32) % 32]); };
    const auto is_on = [](int step, int lane) {
        return lane == kLeft ? step % 3 == 0 : lane == kRight ? step % 3 == 2 : lane == kUp ? step / 3 == 0 : step / 3 == 2;
    };
    const int beat = static_cast<int>(std::floor(time / kBeat)), step = step_of(beat), last = step_of(beat - 1);
    const double part = time / kBeat - beat, fresh = 1 - part;

    // Behind her the light goes up and down with the music.
    for (int i = 0; i < 8; i++) on.box(0, i * 11, kWidth, (i + 1) * 11, mix_of(0x2A0C50, 0xC81E90, std::pow(i / 7.0, 1.5)));
    for (int i = 0; i < 9; i++) {
        const double high = 14 + 34 * std::fabs(std::sin(i * 1.7 + beat * 2.1)) * (0.45 + 0.55 * fresh);
        on.box(36 + i * 7, 66 - high, 41 + i * 7, 66, mix_of(0x5C1C80, 0xE048B0, i % 2 ? 0.35 : 0.55));
    }
    for (int lane = 0; lane < kLanes; lane++) on.box(kAt[lane] - 7, 0, kAt[lane] + 7, kHeight, mix_of(0x241048, 0x6C1870, lane % 2 ? 0.45 : 0.3));

    // Two who would like to be as good as she is
    for (const double side : {-1.0, 1.0}) {
        const double hop = (beat % 2 ? side > 0 : side < 0) ? 7 * std::sin(std::min(part * 1.6, 1.0) * kPi) : 0;
        on.show(ArcadeScenes::kOctorok, kMiddle + side * 28, 54 - hop, beat, side < 0, 1.2);
    }

    // The plate: its rim, its glass, and the light in that
    on.box(kMiddle - 24, 70, kMiddle + 24, 83, 0x186878);
    on.box(kMiddle - 30, 72, kMiddle + 30, 81, 0x186878);
    const int glass = mix_of(0x30C8C8, 0xA0FFF8, fresh * 0.7);
    on.box(kMiddle - 22, 66, kMiddle + 22, 79, glass);
    on.box(kMiddle - 28, 68, kMiddle + 28, 77, glass);
    on.box(kMiddle - 31, 70, kMiddle + 31, 75, glass);
    on.box(kMiddle - 19, 69, kMiddle + 19, 76, 0xD8FFFC);

    // Once in the third round she steps the wrong way, then stands still for a beat.
    const bool lost = dance && dance->round == 2 && beat % 32 == 19;
    const bool wrong = dance && dance->round == 2 && beat % 32 == 18;
    const double goes = lost ? 1 : std::min(part * 3, 1.0), air = std::sin(goes * kPi);
    const auto across = [](int plate) { return 11.0 * (plate % 3 - 1); };
    const auto down = [](int plate) { return 3.0 * (plate / 3 - 1); };
    const double x = kMiddle + across(last) + (across(wrong || lost ? 3 : step) - across(last)) * goes;
    const double y = 72 + down(last) + (down(step) - down(last)) * goes;
    const bool stays = step == 4, turns = stays && static_cast<int>(part * 4) % 2, west = step % 3 == 0;
    const double lands = goes >= 1 ? std::max(1 - (part - 0.34) * 6, 0.0) : 0, size = 2.3;
    const double wide = size * (1 - 0.08 * air + 0.12 * lands), high = size * (1 + 0.10 * air - 0.14 * lands);
    on.box(x - 13 + 3 * air, y - 1, x + 13 - 3 * air, y + 2, 0x48B8C0);
    on.to.push_back({ArcadeScenes::kCucco, wrong || west || turns, 0xFFFFFF, x, y - 7.5 * high - 9 * air, wide, high, lost ? 0 : std::floor(time / (stays ? 4 : 6))});

    // A player's two lanes: side to side on the outside, up and down on the inside. A corner needs both.
    if (dance) {
        for (int lane = 0; lane < kLanes; lane++) {
            const bool outer = lane == kLeft || lane == kRight;
            const int pad = lane < 2 ? 1 : 0, colour = dance->colour[pad];
            for (int next = 0; next < 6; next++) {
                const int plate = dance->plate[pad][next], axis = outer ? plate % 3 : plate / 3;
                const int arrow = outer ? (axis == 2 ? kRight : kLeft) : (axis == 2 ? kDown : kUp);
                const double rises = kAbove + (next ? (next - part) * kBeat * kRises : 0);
                if (rises >= kHeight + 8 || (next && axis == 1)) continue;
                const int light = axis == 1 ? mix_of(0x401860, colour, 0.65) : colour;
                if (!next && axis != 1) on.oval(kAt[lane], kAbove, 7, 8, mix_of(0x401860, colour, 0.28 + 0.32 * fresh * dance->pulse));
                on.to.push_back({ArcadeScenes::kPrint, false, light, kAt[lane], rises, 1, 1, static_cast<double>(arrow)});
            }
        }
        return;
    }
    for (int lane = 0; lane < kLanes; lane++) {
        const bool hit = is_on(step, lane) && part < 0.4;
        if (hit) on.oval(kAt[lane], kAbove, 7, 9, mix_of(0x401860, kColours[lane], 0.45)), on.oval(kAt[lane], kAbove, 5, 6, mix_of(0x401860, kColours[lane], 0.75));
        on.to.push_back({ArcadeScenes::kPrint, false, hit ? 0xFFFFFF : 0x9078A8, kAt[lane], kAbove, 1, 1, static_cast<double>(lane)});
        for (int next = beat + 1; next < beat + 6; next++) {
            const double rises = kAbove + (next * kBeat - time) * kRises;
            if (is_on(step_of(next), lane) && rises < kHeight + 8) on.to.push_back({ArcadeScenes::kPrint, false, kColours[lane], kAt[lane], rises, 1, 1, static_cast<double>(lane)});
        }
    }
    if (stays) on.write("CLUCK!", kMiddle, 17 - 3 * air, 0xFFD860);
}
}  // namespace

bool ArcadeScenes::shows_name(Scene scene, double time) {
    constexpr double kRound = 1500, kShown = 0.14;
    return scene < kNamed && part_of(time + static_cast<int>(scene) * 397, kRound) < kShown;
}

// A screen that runs is brighter than its picture (`shining` in body_shaders.h), as the game's own small ones are, which it draws one and a half times.
// In front of that light everybody keeps about the colours that he has in the game, or white and green would become the same.
double ArcadeScenes::shade_of(Scene scene, Actor who) {
    constexpr double kDarkGame = 0.65, kLively = 0.75, kFigures = 0.70, kMothShade = 0.84;
    if (scene == kRobots || scene == kEggs) return kDarkGame;
    if (who == kWing || who == kMothBody) return kMothShade;
    const bool is_light = who == kBox || who == kLetter || who == kPrint;
    return !is_light ? kFigures : scene < kNamed ? 1 : kLively;
}

// What one would see on a white wall before it. Its brightest part is 1, but where hardly anything on the screen shines.
Colour ArcadeScenes::light(int number, double time) {
    constexpr Colour kOf[] = {
        {1.00f, 0.84f, 0.56f}, {1.00f, 0.56f, 0.46f}, {1.00f, 0.62f, 0.46f}, {1.00f, 0.80f, 0.42f}, {0.40f, 1.00f, 0.36f}, {0.24f, 0.32f, 0.80f}, {0.40f, 0.95f, 0.66f}, {1.00f, 0.66f, 0.34f},
        {1.00f, 0.34f, 0.86f},
        {1.00f, 0.54f, 0.52f}, {0.46f, 1.00f, 0.52f}, {0.38f, 0.66f, 1.00f}, {0.62f, 0.42f, 1.00f},
        {0.28f, 0.70f, 1.00f},
        {0.34f, 0.95f, 0.95f}, {1.00f, 0.44f, 0.72f}, {1.00f, 0.60f, 0.34f}, {0.54f, 1.00f, 0.48f}, {0.80f, 0.44f, 1.00f}, {0.40f, 0.62f, 1.00f},
        {0.36f, 0.90f, 1.00f}, {0.40f, 0.60f, 1.00f}, {0.72f, 0.46f, 1.00f},
        {0.66f, 0.78f, 0.88f},
        {0.72f, 1.00f, 0.44f}, {0.42f, 0.96f, 0.94f}, {1.00f, 0.48f, 0.86f}, {1.00f, 0.78f, 0.42f},
    };
    static_assert(std::size(kOf) == kLights);
    if (number < 0 || number >= kLights) return {};
    if (number >= kNamed || !shows_name(static_cast<Scene>(number), time)) return kOf[number];
    const int light = kTitles[number].light, most = std::max({light >> 16 & 255, light >> 8 & 255, light & 255});
    const auto part = [&](int shift) { return static_cast<float>(light >> shift & 255) / static_cast<float>(most); };
    return {part(16), part(8), part(0)};
}

void ArcadeScenes::play(Scene scene, double time, std::vector<Piece>& to, const Dance* dance) {
    const Board on{to};
    if (scene >= 0 && shows_name(scene, time)) return show_title(kTitles[scene], time, on);
    if (scene >= kRace && scene < kEggs) return play_race(kTracks[scene - kRace], scene - kRace, time, on);
    switch (scene) {
        case kMaze: return play_maze(time, on);
        case kRun: return play_run(time, on);
        case kSwarm: return play_swarm(time, on);
        case kTunnel: return play_tunnel(time, on);
        case kJungle: return play_jungle(time, on);
        case kRobots: return play_robots(time, on);
        case kCards: return play_cards(time, on);
        case kMoth: return play_moth(time, on);
        case kDance: return play_dance(time, on, dance);
        case kEggs: return play_eggs(time, on);
        default: return;
    }
}

}  // namespace beyond
