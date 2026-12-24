#include "view/made_pictures.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <vector>

#include "view/chance.h"
#include "view/fine_structures.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

constexpr int kSide = kPatternSide, kSquare = kSide / 2;  // of a picture, and of the fine structures of 32 pixels of the game
constexpr double kQuarterTurn = 1.5707963267948966;

int around(int at, int period) { return (at % period + period) % period; }
uint8_t byte_of(double value) { return static_cast<uint8_t>(std::clamp(value, 0.0, 1.0) * 255 + 0.5); }

// One point in every cell. This finds how far away the nearest one is, and the second nearest.
class Points {
public:
    Points(int cells, int which) : cells_(cells), places_(static_cast<size_t>(cells * cells)) {
        for (int y = 0; y < cells; y++) {
            for (int x = 0; x < cells; x++) {
                places_[static_cast<size_t>(y * cells + x)] = {0.15 + 0.7 * chance(x, y, which), 0.15 + 0.7 * chance(x, y, which + 1)};
            }
        }
    }
    struct Near {
        double first = 9, second = 9;
    };
    Near near(double x, double y) const {
        const int column = static_cast<int>(x), row = static_cast<int>(y);
        Near found;
        for (int down = -1; down <= 1; down++) {
            for (int right = -1; right <= 1; right++) {
                const Place& place = places_[static_cast<size_t>(around(row + down, cells_) * cells_ + around(column + right, cells_))];
                const double far = std::hypot(column + right + place.x - x, row + down + place.y - y);
                if (far < found.first) {
                    found.second = found.first;
                    found.first = far;
                } else {
                    found.second = std::min(found.second, far);
                }
            }
        }
        return found;
    }

private:
    struct Place {
        double x, y;
    };
    const int cells_;
    std::vector<Place> places_;
};

Pixels empty_picture(int width) { return {width, kSide, std::vector<uint8_t>(static_cast<size_t>(4 * width * kSide))}; }

Pixels all_of(void (*make)(Pixels&, int), int parts) {
    Pixels picture;
    for (int part = 0; part < parts; part++) make(picture, part);
    return picture;
}

// The fine structure that skins have, too (fine_structures.h), so that what is built of plain bodies looks as if the same hand had made it. What
// of it is turned to the upper left is light. The pattern has its first row below, like the bodies that show it, and it makes them neither
// lighter nor darker on the whole.
void add_matter(Pixels& picture, int channel, const FineStructures& structures, FineStructures::Kind kind, double steep, double tone) {
    constexpr double kMost = 0.36;
    const auto at = [&](int x, int y) -> const FineStructures::Texel& { return *structures.at(kind, around(x, kSquare), around(y, kSquare)); };
    std::vector<double> light;
    light.reserve(static_cast<size_t>(kSquare * kSquare));
    for (int y = 0; y < kSquare; y++) {
        for (int x = 0; x < kSquare; x++) {
            const double rise = at(x + 1, y).high - at(x - 1, y).high + at(x, y - 1).high - at(x, y + 1).high;
            light.push_back(kMost * std::tanh((rise * steep + (at(x, y).tone - 1) * tone) / kMost));
        }
    }
    const double middle = 0.5 - std::accumulate(light.begin(), light.end(), 0.0) / static_cast<double>(light.size());
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            picture.rgba[static_cast<size_t>((y * picture.width + x) * 4 + channel)] = byte_of(middle + light[static_cast<size_t>(y % kSquare * kSquare + x % kSquare)]);
        }
    }
}

// Stone as a mason leaves it: broad dents, places where it has flaked off, the marks of a chisel, holes and a few cracks. 4 pixels for each one of
// the game. Red and green say how it falls to the right and to the next row, blue how light it is, and alpha how far its edges have chipped.
class WorkedStone {
public:
    WorkedStone() : high_(kAll), tone_(kAll) {
        const NoiseField broad(16, 16, 401), flakes(20, 20, 402), rough(50, 50, 403), marks(14, 26, 404), grit(128, 128, 405), patches(9, 9, 406);
        for (int y = 0; y < kSide; y++) {
            for (int x = 0; x < kSide; x++) {
                const auto noise = [&](const NoiseField& field, int cells) { return field.at(x * cells / 256.0, y * cells / 256.0); };
                const double flaked = smooth(0.545, 0.605, 0.70 * noise(flakes, 20) + 0.30 * noise(rough, 50));
                const double stroke = std::sin((x * kLines + y * kLean) * 4 * kQuarterTurn / kSide), cut = smooth(0.42, 0.70, marks.at(x * 14 / 256.0, y * 26 / 256.0)) * (1 - flaked);
                high_[at(x, y)] = 1.1 * noise(broad, 16) - 0.55 * flaked + 0.10 * stroke * cut + 0.24 * noise(rough, 50) + 0.13 * noise(grit, 128);
                tone_[at(x, y)] = 0.20 * (noise(patches, 9) - 0.5) + 0.20 * (noise(grit, 128) - 0.5) + 0.05 * flaked - 0.05 * cut * stroke;
            }
        }
        for (int hole = 0; hole < 330; hole++) add_hole(hole);
        for (int crack = 0; crack < 11; crack++) add_crack(crack);
    }
    void paint_into(Pixels& picture, int left) const;

private:
    static constexpr size_t kAll = static_cast<size_t>(kSide * kSide);
    static constexpr int kLines = 46, kLean = 17;  // of the chisel on all of it, and so many of them on the way down
    static size_t at(int x, int y) { return static_cast<size_t>(around(y, kSide) * kSide + around(x, kSide)); }
    static double smooth(double from, double to, double value) {
        const double part = std::clamp((value - from) / (to - from), 0.0, 1.0);
        return part * part * (3 - 2 * part);
    }
    void dig(double x, double y, double size, double deep, double dark) {
        const int far = static_cast<int>(size) + 1;
        for (int down = -far; down <= far; down++) {
            for (int right = -far; right <= far; right++) {
                const double off = std::hypot(static_cast<int>(x) + right + 0.5 - x, static_cast<int>(y) + down + 0.5 - y) / size;
                if (off >= 1) continue;
                const size_t here = at(static_cast<int>(x) + right, static_cast<int>(y) + down);
                high_[here] = std::min(high_[here], high_[here] - deep * (1 - off * off));
                tone_[here] = std::min(tone_[here], -dark * (1 - off * off * off));
            }
        }
    }
    void add_hole(int hole) {
        const double size = 1.0 + 2.6 * std::pow(chance(hole, 1, 411), 3);
        dig(chance(hole, 2, 411) * kSide, chance(hole, 3, 411) * kSide, size, 0.16 * size, 0.14 + 0.05 * size);
    }
    // It runs zigzag, and gets thinner on its way.
    void add_crack(int crack) {
        double x = chance(crack, 1, 412) * kSide + kSide, y = chance(crack, 2, 412) * kSide + kSide;
        const double way = chance(crack, 3, 412) * 4 * kQuarterTurn;
        const int steps = 30 + static_cast<int>(46 * chance(crack, 4, 412));
        for (int step = 0; step < steps; step++) {
            const double turn = way + (chance(crack, step / 6, 413) - 0.5) * 2.0 + (chance(crack, step, 414) - 0.5) * 0.7;
            x += std::cos(turn);
            y += std::sin(turn);
            const double left = 1 - step / static_cast<double>(steps);
            dig(x, y, 0.8 + 0.9 * left, 0.30 * (0.4 + 0.6 * left), 0.42 * (0.5 + 0.5 * left));
        }
    }

    std::vector<double> high_, tone_;
};

// Paints over what is there. What goes past an edge comes in at the other side. The first column of the pattern is `left`.
void paint(Pixels& picture, int left, int x, int y, double red, double green, double blue, double alpha) {
    uint8_t* const pixel = &picture.rgba[static_cast<size_t>((around(y, kSide) * picture.width + left + around(x, kSide)) * 4)];
    pixel[0] = byte_of(red);
    pixel[1] = byte_of(green);
    pixel[2] = byte_of(blue);
    pixel[3] = byte_of(alpha);
}

// Calls `draw(x, y, along, aside)` for all pixels up to so many beside a line that begins here, with the way along it from 0 to 1 and that away
// from it in pixels.
template <typename Draw>
void each_beside(double from_x, double from_y, double way_x, double way_y, double length, double beside, Draw&& draw) {
    const int x = static_cast<int>(from_x), y = static_cast<int>(from_y);
    const double end_x = way_x * length, end_y = way_y * length;
    const int left = static_cast<int>(std::floor(std::min(end_x, 0.0) - beside)), right_end = static_cast<int>(std::ceil(std::max(end_x, 0.0) + beside));
    const int top = static_cast<int>(std::floor(std::min(end_y, 0.0) - beside)), bottom = static_cast<int>(std::ceil(std::max(end_y, 0.0) + beside));
    for (int down = top; down <= bottom; down++) {
        for (int right = left; right <= right_end; right++) {
            const double along = (right * way_x + down * way_y) / length;
            if (along >= 0 && along <= 1) draw(x + right, y + down, along, right * -way_y + down * way_x);
        }
    }
}

constexpr int kTurfParts = 4, kPebbleParts = 4;

void add_turf(Pixels& picture, int part) {
    constexpr int kBlades = 3000, kEach = kBlades / kTurfParts;
    for (int y = 0; y < kSide && part == 0; y++) {
        for (int x = 0; x < kSide; x++) paint(picture, kSide, x, y, 0.5, 0.5, 0.35, 0.5);
    }
    for (int i = part * kEach; i < (part + 1) * kEach; i++) {
        const auto own = [&](int which) { return chance(i, which, 100 + which); };
        // They lie in all directions, most of them towards the viewer.
        const double turn = (own(3) + own(4) - 1) * 2.6 + kQuarterTurn, across = std::cos(turn), down = std::sin(turn);
        const double length = 13 + 12 * own(5), wide = 1.7 + 1.3 * own(6), bend = (own(7) - 0.5) * 9, over = i / static_cast<double>(kBlades);
        each_beside(own(1) * kSide, own(2) * kSide, across, down, length, wide + std::fabs(bend), [&](int x, int y, double along, double beside) {
            const double aside = (beside - bend * along * along) / (wide * (1 - along * along * 0.85));
            if (std::fabs(aside) > 1) return;
            const double lean = (along - 0.35) * 0.5;
            paint(picture, kSide, x, y, 0.5 + (across * lean - down * aside * 0.75) * 0.5, 0.5 + (down * lean + across * aside * 0.75) * 0.5,
                  (0.30 + 0.50 * along + 0.20 * over) * (1 - 0.25 * aside * aside), own(8));
        });
    }
}

void WorkedStone::paint_into(Pixels& picture, int left) const {
    constexpr double kSteep = kWorkedSteep * 0.5;  // a pixel of the game is 4 of these, and the ones beside it are 2 apart
    const NoiseField large(21, 21, 407), small(51, 51, 408);
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            const double chipped = 0.64 * large.at(x * 21 / 256.0, y * 21 / 256.0) + 0.36 * small.at(x * 51 / 256.0, y * 51 / 256.0);
            paint(picture, left, x, y, 0.5 + (high_[at(x - 1, y)] - high_[at(x + 1, y)]) / kSteep * 0.5, 0.5 + (high_[at(x, y - 1)] - high_[at(x, y + 1)]) / kSteep * 0.5,
                  0.5 + tone_[at(x, y)], (chipped - 0.34) / 0.42);
        }
    }
}

// Round stones, small ones first. Each darkens what lies around it.
void add_pebbles(Pixels& picture, int part) {
    constexpr int kLeft = 2 * kSide, kStones = 620, kEach = kStones / kPebbleParts;
    for (int y = 0; y < kSide && part == 0; y++) {
        for (int x = 0; x < kSide; x++) paint(picture, kLeft, x, y, 0.5, 0.5, 0.12, 0.3);
    }
    for (int i = part * kEach; i < (part + 1) * kEach; i++) {
        const auto own = [&](int which) { return chance(i, which, 130 + which); };
        const double over = i / static_cast<double>(kStones), size = 4.5 + 13 * over * over + 7 * own(3) * over;
        const double x = own(1) * kSide, y = own(2) * kSide, turn = own(4) * kQuarterTurn * 2, flat = 0.62 + 0.36 * own(5);
        const double across = std::cos(turn), down = std::sin(turn);
        const int far = static_cast<int>(size) + 5;
        for (int j = -far; j <= far; j++) {
            for (int k = -far; k <= far; k++) {
                const double along = (k * across + j * down) / size, aside = (j * across - k * down) / (size * flat);
                const double out = std::sqrt(along * along + aside * aside), beyond = (out - 1) * size;
                if (beyond > 3.5) continue;
                const int at_x = static_cast<int>(x) + k, at_y = static_cast<int>(y) + j;
                if (out > 1) {
                    uint8_t* const pixel = &picture.rgba[static_cast<size_t>((around(at_y, kSide) * picture.width + kLeft + around(at_x, kSide)) * 4)];
                    pixel[2] = static_cast<uint8_t>(pixel[2] * (0.45 + 0.55 * beyond / 3.5));
                    continue;
                }
                const double steep = std::pow(out, 2.4), to_x = (along * across - aside * down) / std::max(out, 0.01), to_y = (along * down + aside * across) / std::max(out, 0.01);
                paint(picture, kLeft, at_x, at_y, 0.5 + to_x * steep * 0.5, 0.5 + to_y * steep * 0.5, (0.72 + 0.28 * over) * (1 - 0.42 * steep), own(6));
            }
        }
    }
}

}  // namespace

void make_noise(Pixels& picture, int part) {
    constexpr int kRows = kSide / kNoiseParts;
    if (part == 0) picture = empty_picture(kSide);
    const SoftNoise soft[2] = {SoftNoise(11), SoftNoise(18)};
    const NoiseField bend_x(16, 16, 91), bend_y(16, 16, 92);
    const Points points(8, 31);
    uint8_t* pixel = picture.rgba.data() + part * kRows * kSide * 4;
    for (int y = part * kRows; y < (part + 1) * kRows; y++) {
        for (int x = 0; x < kSide; x++, pixel += 4) {
            for (int i = 0; i < 2; i++) pixel[i] = byte_of(soft[i].at(x, y));
            const Points::Near near = points.near(x / 32.0 + 0.35 * bend_x.at(x / 16.0, y / 16.0), y / 32.0 + 0.35 * bend_y.at(x / 16.0, y / 16.0));
            pixel[2] = byte_of(1 - (near.second - near.first) * 1.6);
            pixel[3] = byte_of(chance(x, y, 77));
        }
    }
}

void make_grain(Pixels& picture, int part) {
    constexpr struct {
        FineStructures::Kind kind;
        double steep, tone;
    } kMatters[] = {{FineStructures::kHewn, 0.018, 0.45}, {FineStructures::kFibres, 0.022, 0.50}, {FineStructures::kBroken, 0.0095, 0.30}, {FineStructures::kWoven, 0.035, 0.60}};
    constexpr int kMatterParts = 4;
    static_assert(kMatterParts + kTurfParts + kPebbleParts + 1 == kGrainParts);
    if (part == 0) picture = empty_picture(4 * kSide);
    if (part < kMatterParts) {
        const auto [kind, steep, tone] = kMatters[part];
        add_matter(picture, part, FineStructures(kSquare, 0, {kind}), kind, steep, tone);
    } else if (part < kMatterParts + kTurfParts) {
        add_turf(picture, part - kMatterParts);
    } else if (part < kGrainParts - 1) {
        add_pebbles(picture, part - kMatterParts - kTurfParts);
    } else {
        WorkedStone().paint_into(picture, 3 * kSide);
    }
}

void make_leaves(Pixels& picture, int part) {
    constexpr int kCells = 16, kCell = kSide / kCells, kTurns = 2 * kCells / kLeavesParts;
    if (part == 0) {
        picture = empty_picture(kSide);
        for (int y = 0; y < kSide; y++) {
            for (int x = 0; x < kSide; x++) paint(picture, 0, x, y, 0.5, 0, 0.16, 0.5);
        }
    }
    // The upper ones cover the lower ones. They go around once more, so that the last ones cover the first.
    const int last = kCells * 2 - 1 - part * kTurns;
    for (int turn = last; turn > last - kTurns; turn--) {
        for (int i = 0; i < kCells; i++) {
            const int column = (i * 7 + turn * 3) % kCells, row = turn % kCells;  // not one after another
            const auto own = [&](int which) { return chance(column, row, 110 + which); };
            const double x = (column + 0.5 * (row & 1) + 0.5 + (own(1) - 0.5) * 0.75) * kCell, y = (row + (own(2) - 0.5) * 0.60) * kCell;
            const double lean = (own(3) - 0.5) * 0.9, size = 0.85 + 0.35 * own(4), length = kCell * 2.05 * size, wide = kCell * 0.70 * size;
            each_beside(x, y, std::sin(lean), std::cos(lean), length, wide + 1, [&](int at_x, int at_y, double along, double beside) {
                // Broad above its middle, pointed at its end
                const double shape = along < 0.45 ? 0.55 + 0.45 * std::sin(along / 0.45 * kQuarterTurn) : 1 - std::pow((along - 0.45) / 0.55, 1.6);
                const double aside = -beside / (wide * shape + 0.01);
                if (std::fabs(aside) > 1) return;
                // Dark below the leaves that hang over it
                paint(picture, 0, at_x, at_y, 0.5 + aside * 0.5, along, 0.22 + 0.78 * std::clamp((along - 0.30) / 0.45, 0.0, 1.0), own(5));
            });
        }
    }
}

Pixels make_noise() { return all_of(make_noise, kNoiseParts); }
Pixels make_grain() { return all_of(make_grain, kGrainParts); }
Pixels make_leaves() { return all_of(make_leaves, kLeavesParts); }

}  // namespace beyond
