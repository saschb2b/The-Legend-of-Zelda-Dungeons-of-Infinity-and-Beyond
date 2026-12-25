#include "view/bed_pictures.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

#include "view/chance.h"
#include "view/made_pictures.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

constexpr int kSide = kPatternSide;
constexpr double kWholeTurn = 6.283185307179586;
// So many bytes of light fall where nothing throws it together: half of what fits in one on the bed, and a quarter in the net.
constexpr uint8_t kFlat = 128, kEven = 64;

size_t at(int x, int y) { return static_cast<size_t>((y & (kSide - 1)) * kSide + (x & (kSide - 1))); }
uint8_t byte_of(double value) { return static_cast<uint8_t>(std::clamp(value, 0.0, 1.0) * 255 + 0.5); }

// Waves that fit into the picture so many times across and down, and that go on by so many of their own lengths while the loop turns once. They have been
// chosen so that no line of light stands out when the picture lies beside itself.
struct Wave {
    int across, down;
    double begins;
    int turns;
};
constexpr Wave kWaves[] = {{-2, 6, 3.26, 1}, {6, 1, 6.08, 1}, {2, 8, 1.53, 1}, {-5, 2, 2.98, 1}, {7, 4, 6.18, 1}, {6, 2, 2.57, 1}, {-5, 6, 3.13, 1}, {-5, 4, 4.88, 1}, {-1, 7, 4.86, 1},
                           {10, 11, 1.76, 2}, {-17, 1, 1.96, 2}, {1, 16, 4.24, 2}, {-3, 16, 1.08, 2}, {15, 9, 6.05, 2}, {-7, 15, 4.03, 2}, {-15, 2, 2.24, 2}, {-1, 15, 1.83, 2}};
constexpr int kMany = static_cast<int>(std::size(kWaves));
constexpr double kLongBend = 0.516, kShortBend = 0.201;  // so many pixels aside each of them sends a ray at its steepest place

}  // namespace

// Every step is a row of sand, a stone, or a row of the finished picture.
class BedPictures::Bed {
public:
    Bed() : high_(kAll), stone_(kAll), tone_(kAll) {}
    float step(Pixels& picture) {
        const int step = step_++;
        if (step < kSide) return lay_sand(step), kSand;
        if (step < kSide + kStones) return lay(step - kSide), kStone;
        paint(picture, step - kSide - kStones);
        return kRow;
    }
    bool is_done() const { return step_ == 2 * kSide + kStones; }

private:
    static constexpr size_t kAll = static_cast<size_t>(kSide * kSide);
    static constexpr int kStones = 210, kSeed = 480;
    static constexpr float kSand = 15, kStone = 42, kRow = 30;  // thousandths of a millisecond

    // Ripples across the current, which come and go
    void lay_sand(int y) {
        for (int x = 0; x < kSide; x++) {
            const auto noise = [&](const NoiseField& field, int across, int down) { return field.at(x * across / 256.0, y * down / 256.0); };
            const double ripple = std::sin(kWholeTurn * (y * 13 / 256.0 + 3.8 * noise(bent_, 5, 4) + 1.7 * noise(bent_more_, 11, 9)));
            high_[at(x, y)] = static_cast<float>(0.75 * ripple * std::clamp(noise(where_, 4, 4) * 2.2 - 0.6, 0.0, 1.0) + 1.2 * noise(broad_, 7, 7) + 0.5 * noise(grit_, 90, 90));
        }
    }

    // Small ones first. Most of them lie together, and none is round.
    void lay(int number) {
        const auto own = [&](int which) { return chance(number, which, kSeed); };
        const double size = 2.6 + 9.4 * std::pow((number + 0.5) / kStones, 2.6), turn = own(1) * kWholeTurn, flat = 0.62 + 0.30 * own(2), steep = 0.42 + 0.20 * own(3);
        double x = 0, y = 0;
        for (int i = 0; i < 30; i++) {
            x = own(20 + 3 * i) * kSide;
            y = own(21 + 3 * i) * kSide;
            if (crowds_.at(x * 3 / 256, y * 3 / 256) > 0.5 || own(22 + 3 * i) < 0.22) break;
        }
        const double base = high_[at(static_cast<int>(x), static_cast<int>(y))], light = own(4);
        const int far = static_cast<int>(size * 1.3) + 1, middle_x = static_cast<int>(x), middle_y = static_cast<int>(y);
        for (int down = middle_y - far; down <= middle_y + far; down++) {
            for (int right = middle_x - far; right <= middle_x + far; right++) {
                const double along = (right - x) * std::cos(turn) + (down - y) * std::sin(turn), aside = ((down - y) * std::cos(turn) - (right - x) * std::sin(turn)) / flat;
                const double way = std::atan2(aside, along);
                double edge = 1;
                for (int i = 2; i < 6; i++) edge += (0.04 + 0.18 * own(5 + i)) / i * std::cos(i * way + own(10 + i) * kWholeTurn);
                const double out = std::hypot(along, aside) / (size * edge);
                if (out >= 1) continue;
                const size_t here = at(right, down);
                const double part_x = (right & (kSide - 1)) / 256.0, part_y = (down & (kSide - 1)) / 256.0;
                const double dented = 0.34 * (dents_.at(part_x * 24, part_y * 24) - 0.5) + 0.12 * (rough_.at(part_x * 64, part_y * 64) - 0.5);
                const double tall = size * steep * std::pow(1 - std::pow(out, 2.3), 0.75) * (1 + dented), high = high_[here];
                if (base * 0.4 + tall <= high * 0.4 + 0.2) continue;
                high_[here] = static_cast<float>(std::max(high, base * 0.6 + tall));
                stone_[here] = static_cast<float>(std::clamp((1 - out) * size / 1.3, 0.0, 1.0));
                tone_[here] = static_cast<float>(light);
            }
        }
    }

    // 1 where it is flat. What is higher towards the sun keeps that away, and what is higher all around some of the sky.
    double light_on(int x, int y) const {
        constexpr double kRight = -0.446, kDown = -0.257, kUp = 0.857, kAside = 0.515;
        const double high = high_[at(x, y)], right = (high_[at(x + 1, y)] - high_[at(x - 1, y)]) / 2, down = (high_[at(x, y + 1)] - high_[at(x, y - 1)]) / 2;
        const double light = std::max((kUp - right * kRight - down * kDown) / std::sqrt(1 + right * right + down * down), 0.0) / kUp;
        double shade = 0, around = high;
        for (int step = 1; step < 26; step += 2) {
            const double there = high_[at(x + static_cast<int>(std::lround(step * kRight / kAside)), y + static_cast<int>(std::lround(step * kDown / kAside)))];
            shade = std::max(shade, std::min((there - high - step * kUp / kAside) * 1.2, 1.0));
        }
        for (const int far : {2, 4, 7}) around += (high_[at(x + far, y)] + high_[at(x - far, y)] + high_[at(x, y + far)] + high_[at(x, y - far)]) / 4;
        return light * (1 - 0.55 * shade) * (1 - std::clamp((around / 4 - high) * 0.16, 0.0, 0.5));
    }

    void paint(Pixels& picture, int y) const {
        uint8_t* pixel = &picture.rgba[static_cast<size_t>(y * picture.width * 4)];
        for (int x = 0; x < kSide; x++, pixel += 4) {
            const size_t here = at(x, y);
            pixel[0] = byte_of(light_on(x, y) * 0.5);
            pixel[1] = byte_of(stone_[here]);
            pixel[2] = byte_of(tone_[here]);
            pixel[3] = byte_of(high_[here] / 8);
        }
    }

    const NoiseField bent_{5, 4, 451}, bent_more_{11, 9, 452}, where_{4, 4, 453}, broad_{7, 7, 454}, grit_{90, 90, 455};
    const NoiseField crowds_{3, 3, 456}, dents_{24, 24, 457}, rough_{64, 64, 458};
    std::vector<float> high_, stone_, tone_;
    int step_ = 0;
};

// Rays of light that fall from straight above on waves, which send each of them aside. Where many come together the bed is bright. Every step is some rows of
// them, or a finished picture.
class BedPictures::Net {
public:
    Net() : sine_(kSteps), light_(kPeriod * kPeriod) {
        for (int i = 0; i < kSteps; i++) sine_[static_cast<size_t>(i)] = static_cast<float>(std::sin(kWholeTurn * i / kSteps));
    }
    float step(Pixels& picture) {
        if (row_ < kRays) {
            for (int i = 0; i < kAtOnce; i++) send(row_++);
            return kSending;
        }
        // The first one comes once more at the end.
        if (number_ < kPictures) paint(picture, number_ / 3, number_ % 3);
        if (number_ % 3 == 0 && number_ > 0) paint(picture, number_ / 3 - 1, 3);
        std::fill(light_.begin(), light_.end(), 0.0f);
        number_++;
        row_ = 0;
        return kPainting;
    }
    bool is_done() const { return number_ > kPictures; }

private:
    static constexpr float kSending = 85, kPainting = 35;  // thousandths of a millisecond
    static constexpr int kNet = kSide / 2, kPeriod = kNet - 1;  // the last row is the first one again, so that a shader may read between them
    // So many rays go through the waves across and down, and so many of these rows at once. No four of them that follow each other stand in line, or one would
    // see their rows where they part.
    static constexpr int kRays = 256, kAtOnce = 16, kStaggered = 4, kOff[kStaggered] = {0, 2, 1, 3};
    static constexpr int kSteps = kRays * kStaggered;  // of a whole wave
    static constexpr float kApart = static_cast<float>(kPeriod) / kRays;

    void send(int y) {
        struct {
            int from, across;
            float right, down;
        } waves[kMany];
        for (int i = 0; i < kMany; i++) {
            const Wave& wave = kWaves[i];
            const double bend = (wave.turns == 1 ? kLongBend : kShortBend) / std::hypot(wave.across, wave.down), gone = wave.turns * number_ / static_cast<double>(kPictures);
            waves[i] = {static_cast<int>(std::lround((wave.begins / kWholeTurn - gone) * kSteps)) + wave.down * y * kStaggered, wave.across, static_cast<float>(bend * wave.across), static_cast<float>(bend * wave.down)};
        }
        for (int x = 0; x < kRays; x++) {
            const int from_x = x * kStaggered + kOff[y % kStaggered], off_y = kOff[x % kStaggered];
            float to_x = static_cast<float>(from_x) * (kApart / kStaggered) + kPeriod, to_y = static_cast<float>(y * kStaggered + off_y) * (kApart / kStaggered) + kPeriod;
            for (int i = 0; i < kMany; i++) {
                const float aside = sine_[static_cast<size_t>((waves[i].from + waves[i].across * from_x + kWaves[i].down * off_y) & (kSteps - 1))];
                to_x += aside * waves[i].right;
                to_y += aside * waves[i].down;
            }
            const int column = static_cast<int>(to_x), row = static_cast<int>(to_y);
            const float part_x = to_x - static_cast<float>(column), part_y = to_y - static_cast<float>(row);
            float* const above = &light_[static_cast<size_t>(row % kPeriod * kPeriod)];
            float* const below = &light_[static_cast<size_t>((row + 1) % kPeriod * kPeriod)];
            const size_t left = static_cast<size_t>(column % kPeriod), right = static_cast<size_t>((column + 1) % kPeriod);
            above[left] += (1 - part_x) * (1 - part_y);
            above[right] += part_x * (1 - part_y);
            below[left] += (1 - part_x) * part_y;
            below[right] += part_x * part_y;
        }
    }

    void paint(Pixels& picture, int place, int channel) const {
        const int left = (place / 4 + 1) * kSide + place % 2 * kNet, top = place % 4 / 2 * kNet;
        for (int y = 0; y < kNet; y++) {
            uint8_t* to = &picture.rgba[static_cast<size_t>(((top + y) * picture.width + left) * 4 + channel)];
            for (int x = 0; x < kNet; x++, to += 4) {
                *to = static_cast<uint8_t>(std::min(light_[static_cast<size_t>(y % kPeriod * kPeriod + x % kPeriod)] * (kApart * kApart * kEven) + 0.5f, 255.0f));
            }
        }
    }

    std::vector<float> sine_, light_;
    int number_ = 0, row_ = 0;
};

BedPictures::BedPictures() : picture_{kParts * kSide, kSide, std::vector<uint8_t>(static_cast<size_t>(kParts * kSide * kSide) * 4)} {}
BedPictures::~BedPictures() = default;

float BedPictures::step() {
    if (!net_) {
        if (!bed_) bed_ = std::make_unique<Bed>();
        const float took = bed_->step(picture_);
        if (bed_->is_done()) bed_.reset(), net_ = std::make_unique<Net>();
        return took;
    }
    return net_->is_done() ? 0 : net_->step(picture_);
}

void BedPictures::lay_plain(Pixels& picture, int left) {
    constexpr uint8_t kSand[] = {kFlat, 0, 0, 0}, kNoNet[] = {kEven, kEven, kEven, kEven};
    for (int y = 0; y < kSide; y++) {
        uint8_t* pixel = &picture.rgba[static_cast<size_t>((y * picture.width + left) * 4)];
        for (int x = 0; x < kParts * kSide; x++, pixel += 4) std::copy_n(x < kSide ? kSand : kNoNet, 4, pixel);
    }
}

}  // namespace beyond
