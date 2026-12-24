#include "view/made_pictures.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "view/chance.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

constexpr int kSide = kPatternSide;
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

// Writes how a surface with these heights catches light from the upper left into one channel of the left half.
template <typename Height>
void add_structure(Pixels& picture, int channel, double strength, Height&& height) {
    std::vector<double> heights(static_cast<size_t>(kSide * kSide));
    const auto at = [&](int x, int y) -> double& { return heights[static_cast<size_t>(around(y, kSide) * kSide + around(x, kSide))]; };
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) at(x, y) = height(x, y);
    }
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            const double here = at(x, y), next = at(x + 1, y + 1), last = at(x - 1, y - 1);
            picture.rgba[static_cast<size_t>((y * picture.width + x) * 4 + channel)] =
                byte_of(0.5 - (next - last) * 0.5 * strength + (here - (next + last) / 2) * 0.10);
        }
    }
}

void add_stone(Pixels& picture) {
    const NoiseField broad(32, 32, 41), middle(64, 64, 42), fine(128, 128, 43), sizes(16, 16, 45);
    const Points pits(16, 44);
    add_structure(picture, 0, 0.42, [&](int x, int y) {
        const double high = broad.at(x / 8.0, y / 8.0) * 0.9 + middle.at(x / 4.0, y / 4.0) * 0.7 + fine.at(x / 2.0, y / 2.0) * 0.45;
        const double far = pits.near(x / 16.0, y / 16.0).first, size = 0.10 + 0.16 * sizes.at(x / 16.0, y / 16.0);
        return far < size ? high - (1 - far / size) * 1.3 : high;
    });
}

void add_wood(Pixels& picture) {
    const NoiseField bends(4, 8, 51), lines(4, 128, 52), broad(2, 40, 53), fibres(16, 256, 54);
    add_structure(picture, 1, 0.36, [&](int x, int y) {
        const double bent = y + 5 * bends.at(x / 64.0, y / 32.0);
        return lines.at(x / 64.0, bent / 2.0) + broad.at(x / 128.0, bent / 6.4) * 1.1 + fibres.at(x / 16.0, y) * 0.35;
    });
}

void add_earth(Pixels& picture) {
    const Points lumps(20, 61), grains(40, 63);
    const NoiseField much(8, 8, 65), fine(128, 128, 64);
    add_structure(picture, 2, 0.40, [&](int x, int y) {
        const double lump = 1 - lumps.near(x / 12.8, y / 12.8).first, grain = 1 - grains.near(x / 6.4, y / 6.4).first;
        return lump * 1.5 * (0.4 + much.at(x / 32.0, y / 32.0)) + grain * 0.6 + fine.at(x / 2.0, y / 2.0) * 0.3;
    });
}

// Two stitches are as wide as a pixel of the game. Some threads are thicker than others, and all of it lies in soft waves.
void add_cloth(Pixels& picture) {
    const NoiseField waves(16, 16, 71), threads(8, 128, 72), others(128, 8, 73);
    add_structure(picture, 3, 0.42, [&](int x, int y) {
        const double stitch = (x / 2 + y / 2) & 1 ? 0.7 : 0;
        return stitch + threads.at(x / 32.0, y / 2.0) * 0.6 + others.at(x / 2.0, y / 32.0) * 0.6 + waves.at(x / 16.0, y / 16.0) * 2.2;
    });
}

// Paints over what is there. What goes past an edge comes in at the other side. The first column of the pattern is `left`.
void paint(Pixels& picture, int left, int x, int y, double red, double green, double blue, double alpha) {
    uint8_t* const pixel = &picture.rgba[static_cast<size_t>((around(y, kSide) * picture.width + left + around(x, kSide)) * 4)];
    pixel[0] = byte_of(red);
    pixel[1] = byte_of(green);
    pixel[2] = byte_of(blue);
    pixel[3] = byte_of(alpha);
}

// Calls `draw(x, y, along, aside)` for all pixels beside a line that begins here, with the way along it from 0 to 1 and that away from it
// in pixels.
template <typename Draw>
void each_beside(double from_x, double from_y, double way_x, double way_y, double length, int more, Draw&& draw) {
    const int far = static_cast<int>(length) + more, x = static_cast<int>(from_x), y = static_cast<int>(from_y);
    for (int down = -far; down <= far; down++) {
        for (int right = -far; right <= far; right++) {
            const double along = (right * way_x + down * way_y) / length;
            if (along >= 0 && along <= 1) draw(x + right, y + down, along, right * -way_y + down * way_x);
        }
    }
}

void add_turf(Pixels& picture) {
    constexpr int kBlades = 3000;
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) paint(picture, kSide, x, y, 0.5, 0.5, 0.35, 0.5);
    }
    for (int i = 0; i < kBlades; i++) {
        const auto own = [&](int which) { return chance(i, which, 100 + which); };
        // They lie in all directions, most of them towards the viewer.
        const double turn = (own(3) + own(4) - 1) * 2.6 + kQuarterTurn, across = std::cos(turn), down = std::sin(turn);
        const double length = 13 + 12 * own(5), wide = 1.7 + 1.3 * own(6), bend = (own(7) - 0.5) * 9, over = i / static_cast<double>(kBlades);
        each_beside(own(1) * kSide, own(2) * kSide, across, down, length, 7, [&](int x, int y, double along, double beside) {
            const double aside = (beside - bend * along * along) / (wide * (1 - along * along * 0.85));
            if (std::fabs(aside) > 1) return;
            const double lean = (along - 0.35) * 0.5;
            paint(picture, kSide, x, y, 0.5 + (across * lean - down * aside * 0.75) * 0.5, 0.5 + (down * lean + across * aside * 0.75) * 0.5,
                  (0.30 + 0.50 * along + 0.20 * over) * (1 - 0.25 * aside * aside), own(8));
        });
    }
}

// Round stones, small ones first. Each darkens what lies around it.
void add_pebbles(Pixels& picture) {
    constexpr int kLeft = 2 * kSide, kStones = 620;
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) paint(picture, kLeft, x, y, 0.5, 0.5, 0.12, 0.3);
    }
    for (int i = 0; i < kStones; i++) {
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

Pixels make_noise() {
    Pixels picture = empty_picture(kSide);
    const SoftNoise soft[2] = {SoftNoise(11), SoftNoise(18)};
    const NoiseField bend_x(16, 16, 91), bend_y(16, 16, 92);
    const Points points(8, 31);
    uint8_t* pixel = picture.rgba.data();
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++, pixel += 4) {
            for (int i = 0; i < 2; i++) pixel[i] = byte_of(soft[i].at(x, y));
            const Points::Near near = points.near(x / 32.0 + 0.35 * bend_x.at(x / 16.0, y / 16.0), y / 32.0 + 0.35 * bend_y.at(x / 16.0, y / 16.0));
            pixel[2] = byte_of(1 - (near.second - near.first) * 1.6);
            pixel[3] = byte_of(chance(x, y, 77));
        }
    }
    return picture;
}

Pixels make_grain() {
    Pixels picture = empty_picture(4 * kSide);
    add_stone(picture);
    add_wood(picture);
    add_earth(picture);
    add_cloth(picture);
    add_turf(picture);
    add_pebbles(picture);
    return picture;
}

Pixels make_leaves() {
    constexpr int kCells = 16, kCell = kSide / kCells;
    Pixels picture = empty_picture(kSide);
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) paint(picture, 0, x, y, 0.5, 0, 0.16, 0.5);
    }
    // The upper ones cover the lower ones. They go around once more, so that the last ones cover the first.
    for (int turn = kCells * 2 - 1; turn >= 0; turn--) {
        for (int i = 0; i < kCells; i++) {
            const int column = (i * 7 + turn * 3) % kCells, row = turn % kCells;  // not one after another
            const auto own = [&](int which) { return chance(column, row, 110 + which); };
            const double x = (column + 0.5 * (row & 1) + 0.5 + (own(1) - 0.5) * 0.75) * kCell, y = (row + (own(2) - 0.5) * 0.60) * kCell;
            const double lean = (own(3) - 0.5) * 0.9, size = 0.85 + 0.35 * own(4), length = kCell * 2.05 * size, wide = kCell * 0.70 * size;
            each_beside(x, y, std::sin(lean), std::cos(lean), length, 2, [&](int at_x, int at_y, double along, double beside) {
                // Broad above its middle, pointed at its end
                const double shape = along < 0.45 ? 0.55 + 0.45 * std::sin(along / 0.45 * kQuarterTurn) : 1 - std::pow((along - 0.45) / 0.55, 1.6);
                const double aside = -beside / (wide * shape + 0.01);
                if (std::fabs(aside) > 1) return;
                // Dark below the leaves that hang over it
                paint(picture, 0, at_x, at_y, 0.5 + aside * 0.5, along, 0.22 + 0.78 * std::clamp((along - 0.30) / 0.45, 0.0, 1.0), own(5));
            });
        }
    }
    return picture;
}

}  // namespace beyond
