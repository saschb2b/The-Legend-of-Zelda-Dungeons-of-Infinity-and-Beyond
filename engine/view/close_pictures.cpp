#include "view/close_pictures.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr int kSide = ClosePicture::kSide, kAll = kSide * kSide;
constexpr float kPixel = ClosePicture::kFine;  // texels

int around(int at) { return at & (kSide - 1); }
size_t place(int x, int y) { return static_cast<size_t>(around(y) * kSide + around(x)); }
float smooth(float from, float to, float value) {
    const float part = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// Soft numbers from 0 to 1, so many cells side by side and below each other, row by row. They go on past the edges of the picture.
class SoftRows {
public:
    SoftRows(int cells, int which) : cells_(cells), row_(kSide) {
        for (int at = 0; at < cells * cells; at++) numbers_.push_back(static_cast<float>(chance(at % cells, at / cells, which)));
        for (int x = 0; x < kSide; x++) {
            const float way = (static_cast<float>(x) + 0.5f) * static_cast<float>(cells) / kSide, part = way - std::floor(way);
            across_.push_back({static_cast<int>(way), (static_cast<int>(way) + 1) % cells, part * part * (3 - 2 * part)});
        }
    }
    const float* read(int y) {
        const Place down = across_[static_cast<size_t>(around(y))];
        const float *const above = &numbers_[static_cast<size_t>(down.first * cells_)], *const below = &numbers_[static_cast<size_t>(down.next * cells_)];
        for (size_t x = 0; x < row_.size(); x++) {
            const Place& here = across_[x];
            const float left = above[here.first] + (below[here.first] - above[here.first]) * down.part, right = above[here.next] + (below[here.next] - above[here.next]) * down.part;
            row_[x] = left + (right - left) * here.part;
        }
        return row_.data();
    }

private:
    struct Place { int first, next; float part; };
    const int cells_;
    std::vector<float> numbers_, row_;
    std::vector<Place> across_;
};

}  // namespace

// One matter while it is made: how high it is, in pixels of the game, how light, and how much of it is something else.
class ClosePicture::Heap {
public:
    explicit Heap(int which) : which_(which), high_(kAll), tone_(kAll), other_(kAll) {}

    struct Rows { int first, last; };  // of a part of a layer
    void add_noise(int cells, float high, float tone, int number, Rows rows) {
        SoftRows field(cells, which_ + number);
        for (int y = rows.first; y < rows.last; y++) {
            const float* const much = field.read(y);
            for (int x = 0; x < kSide; x++) high_[place(x, y)] += (much[x] - 0.5f) * high, tone_[place(x, y)] += (much[x] - 0.5f) * tone;
        }
    }
    // Places where the uppermost layer is gone. They have no hard edge anywhere: nothing on a stone may look like a crack.
    void flake(int cells, float from, float deep, float tone, int number, Rows rows) {
        SoftRows broad(cells, which_ + number), rough(cells * 4, which_ + number + 1);
        for (int y = rows.first; y < rows.last; y++) {
            const float *const one = broad.read(y), *const other = rough.read(y);
            for (int x = 0; x < kSide; x++) {
                const float gone = smooth(from, from + 0.13f, 0.72f * one[x] + 0.28f * other[x]);
                high_[place(x, y)] -= gone * deep, tone_[place(x, y)] += gone * tone;
            }
        }
    }

    // What the wind blows into rows: so many of them across the picture and down, in some places higher than in others
    void ripple(int across, int down, float high, float tone, int number, Rows rows) {
        SoftRows bends(6, which_ + number), much(9, which_ + number + 1);
        for (int y = rows.first; y < rows.last; y++) {
            const float *const bend = bends.read(y), *const there = much.read(y);
            for (int x = 0; x < kSide; x++) {
                const float turn = static_cast<float>(across * x + down * y) / kSide + 2.6f * bend[x], part = turn - std::floor(turn);
                const float wave = part < 0.68f ? smooth(0, 0.68f, part) : smooth(1, 0.68f, part), own = smooth(0.15f, 0.80f, there[x]);
                high_[place(x, y)] += (wave - 0.5f) * high * own, tone_[place(x, y)] += (wave - 0.5f) * tone * own;
            }
        }
    }

    struct Grains {
        int count, number;
        float least, most;      // half as wide, in texels
        float flat, sinks;      // how high for its width, and how much of that lies below the earth around it
        float tone, varies;     // how much lighter it is, and how differently
        float other = 0;        // whether it is something else
        float uneven = 0;       // how little it is a ball
        bool spares = false;    // It does not lie on what is something else.
    };
    // Each of them lies on what was there before it.
    void strew(const Grains& all, int first, int last) {
        for (int i = first; i < last; i++) {
            const auto own = [&](int what) { return static_cast<float>(chance(i, what, which_ + all.number)); };
            const float size = own(3), wide = all.least + (all.most - all.least) * size * size, x = own(0) * kSide, y = own(1) * kSide, turn = own(4) * 3.1416f, thin = 1 - 0.38f * own(5);
            const float cosine = std::cos(turn), sine = std::sin(turn), high = wide / kPixel * all.flat * (0.75f + 0.5f * own(6)), tone = all.tone + all.varies * (own(7) - 0.5f);
            const float lean_x = (own(8) - 0.5f) * 0.8f, lean_y = (own(9) - 0.5f) * 0.8f, bent = own(10) * 6.28f;
            const int far = static_cast<int>(wide * 1.25f) + 2, column = static_cast<int>(x), row = static_cast<int>(y);
            if (all.spares && other_[place(column, row)] > 0.3f) continue;
            const float ground = high_[place(column, row)] - high * all.sinks;
            for (int down = -far; down <= far; down++) {
                for (int right = -far; right <= far; right++) {
                    const float off_x = static_cast<float>(column + right) + 0.5f - x, off_y = static_cast<float>(row + down) + 0.5f - y;
                    const float along = (off_x * cosine + off_y * sine) / wide, beside = (off_y * cosine - off_x * sine) / (wide * thin);
                    float out = along * along + beside * beside;
                    if (out > 1.6f) continue;
                    out = std::sqrt(out);
                    if (all.uneven > 0 && out > 0.01f) {
                        const float way = std::atan2(beside, along);
                        out *= 1 + all.uneven * std::sin(3 * way + bent) + 0.5f * all.uneven * std::sin(5 * way + 2 * bent);
                    }
                    if (out >= 1.12f) continue;
                    const size_t at = place(column + right, row + down);
                    // Right beside it lies its shade.
                    if (out >= 1) {
                        tone_[at] -= 0.10f * all.flat * (1.12f - out) / 0.12f;
                        continue;
                    }
                    const float top = ground + high * std::sqrt(1 - out * out) * (1 + 0.35f * (lean_x * along + lean_y * beside));
                    if (top <= high_[at]) continue;
                    const float covers = smooth(1.0f, 0.82f, out);
                    high_[at] = top;
                    tone_[at] += (tone - 0.16f * out * out - tone_[at]) * covers;
                    other_[at] += (all.other - other_[at]) * covers;
                }
            }
        }
    }
    struct Holes {
        int count, number;
        float least, most, deep, dark;
    };
    void dig(const Holes& all, int first, int last) {
        for (int i = first; i < last; i++) {
            const auto own = [&](int what) { return static_cast<float>(chance(i, what, which_ + all.number)); };
            const float size = own(2), wide = all.least + (all.most - all.least) * size * size * size, x = own(0) * kSide, y = own(1) * kSide, thin = 1 - 0.45f * own(3);
            const int far = static_cast<int>(wide) + 1, column = static_cast<int>(x), row = static_cast<int>(y);
            for (int down = -far; down <= far; down++) {
                for (int right = -far; right <= far; right++) {
                    const float off_x = (static_cast<float>(column + right) + 0.5f - x) / wide, off_y = (static_cast<float>(row + down) + 0.5f - y) / (wide * thin), out = off_x * off_x + off_y * off_y;
                    if (out >= 1) continue;
                    const size_t at = place(column + right, row + down);
                    high_[at] -= all.deep * wide / kPixel * (1 - out), tone_[at] -= all.dark * (1 - out * out);
                }
            }
        }
    }
    // Straws and thin roots
    void lay_straws(int first, int last, float long_ones, int number) {
        for (int i = first; i < last; i++) {
            const auto own = [&](int what) { return static_cast<float>(chance(i, what, which_ + number)); };
            float x = own(0) * kSide, y = own(1) * kSide, way = own(2) * 6.2832f;
            const float bends = (own(3) - 0.5f) * 0.045f, wide = 0.6f + 0.6f * own(4), tone = own(5) < 0.6f ? 0.30f + 0.25f * own(6) : -0.22f, high = high_[place(static_cast<int>(x), static_cast<int>(y))] + 0.05f;
            const int steps = static_cast<int>(long_ones * (0.4f + own(7)));
            for (int step = 0; step < steps; step++, x += std::cos(way), y += std::sin(way), way += bends) {
                for (int down = -2; down <= 2; down++) {
                    for (int right = -2; right <= 2; right++) {
                        const int column = static_cast<int>(std::floor(x)) + right, row = static_cast<int>(std::floor(y)) + down;
                        const float covers = smooth(wide + 0.6f, wide - 0.4f, std::hypot(static_cast<float>(column) + 0.5f - x, static_cast<float>(row) + 0.5f - y));
                        if (covers <= 0) continue;
                        const size_t at = place(column, row);
                        high_[at] = std::max(high_[at], high + 0.05f * covers), tone_[at] += (tone - tone_[at]) * covers * 0.5f;
                    }
                }
            }
        }
    }
    // Lichen: round patches with a frayed edge, paler at their rims, that eat each other up
    void grow(int first, int last, float least, float most, float tone, int number) {
        SoftRows frays(64, which_ + number), dots(170, which_ + number + 1);
        for (int i = first; i < last; i++) {
            const auto own = [&](int what) { return static_cast<float>(chance(i, what, which_ + number)); };
            const float wide = least + (most - least) * own(2) * own(2), x = own(0) * kSide, y = own(1) * kSide;
            const int far = static_cast<int>(wide * 1.4f) + 1, column = static_cast<int>(x), row = static_cast<int>(y);
            for (int down = -far; down <= far; down++) {
                const float *const fray = frays.read(row + down), *const dot = dots.read(row + down);
                for (int right = -far; right <= far; right++) {
                    const int across = around(column + right);
                    const float off = std::hypot(static_cast<float>(right), static_cast<float>(down)) / wide + 0.75f * (fray[across] - 0.5f);
                    if (off >= 1) continue;
                    const float there = smooth(1.0f, 0.86f, off) * smooth(0.22f, 0.46f, dot[across] + 0.35f * off);
                    const size_t at = place(across, row + down);
                    tone_[at] += (tone * (0.55f + 0.45f * off * off) - tone_[at]) * 0.8f * there;
                    other_[at] = std::max(other_[at], there), high_[at] += 0.018f * there;
                }
            }
        }
    }

    // What lies deeper than all around it gets less light. In three parts
    void shade(float much, int part) {
        constexpr int kFar = 5;
        if (part == 2) {
            for (size_t at = 0; at < high_.size(); at++) tone_[at] -= std::clamp((broad_[at] - high_[at]) * much, -0.12f, 0.34f);
            return;
        }
        if (part == 0) rows_.resize(kAll), broad_.resize(kAll);
        const std::vector<float>& from = part ? rows_ : high_;
        std::vector<float>& to = part ? broad_ : rows_;
        for (int line = 0; line < kSide; line++) {
            const auto at = [&](int step) { return part ? place(line, step) : place(step, line); };
            float sum = 0;
            for (int step = -kFar; step <= kFar; step++) sum += from[at(step)];
            for (int step = 0; step < kSide; step++) {
                to[at(step)] = sum / (2 * kFar + 1);
                sum += from[at(step + kFar + 1)] - from[at(step - kFar)];
            }
        }
    }

    void write(Pixels& picture, Rows rows) {
        if (rows.first == 0) {
            mean_ = 0;
            for (const float tone : tone_) mean_ += tone / static_cast<float>(kAll);
        }
        const auto byte = [](float part) { return static_cast<uint8_t>(std::clamp(part, 0.0f, 1.0f) * 255 + 0.5f); };
        for (int y = rows.first; y < rows.last; y++) {
            uint8_t* to = &picture.rgba[static_cast<size_t>(y * kSide) * 4];
            for (int x = 0; x < kSide; x++, to += 4) {
                const size_t at = place(x, y);
                const auto fall = [&](size_t next) { return 0.5f + 0.5f * (high_[at] - high_[next]) * kPixel / kSteep; };
                to[0] = byte(fall(place(x + 1, y))), to[1] = byte(fall(place(x, y + 1))), to[2] = byte(0.5f + 0.5f * (tone_[at] - mean_) / kTone), to[3] = byte(other_[at]);
            }
        }
    }

private:
    const int which_;
    std::vector<float> high_, tone_, other_, rows_, broad_;
    float mean_ = 0;
};

ClosePicture::ClosePicture(Matter matter) : matter_(matter), heap_(std::make_unique<Heap>(900 + matter * 100)), picture_{kSide, kSide, std::vector<uint8_t>(static_cast<size_t>(4 * kAll))} {}
ClosePicture::~ClosePicture() = default;

float ClosePicture::step() {
    if (!heap_) return 0;
    Heap& heap = *heap_;
    const int part = part_;
    // Of a layer that is done in so many parts: its rows, or those of its grains that belong to this one
    const auto next = [&](int parts) {
        if (++part_ >= parts) layer_++, part_ = 0;
        return Heap::Rows{part * kSide / parts, (part + 1) * kSide / parts};
    };
    const auto strew = [&](const Heap::Grains& all, int parts, float takes) {
        next(parts);
        heap.strew(all, all.count * part / parts, all.count * (part + 1) / parts);
        return takes;
    };
    const auto dig = [&](const Heap::Holes& all, int parts, float takes) {
        next(parts);
        heap.dig(all, all.count * part / parts, all.count * (part + 1) / parts);
        return takes;
    };
    const auto noise = [&](int cells, float high, float tone, int number) { return heap.add_noise(cells, high, tone, number, next(2)), 130.0f + 1.4f * static_cast<float>(cells); };
    const auto finish = [&](int first, float much) {
        if (layer_ == first) return next(3), heap.shade(much, part), 500.0f;
        if (layer_ == first + 1) return heap.write(picture_, next(4)), 400.0f;
        heap_.reset();
        return 1.0f;
    };
    if (matter_ == kSoil) {
        // Trodden earth: soft lumps, crumbs of every size, a few pebbles, straws and holes
        switch (layer_) {
            case 0: return noise(9, 0.42f, 0.16f, 0);
            case 1: return noise(23, 0.24f, 0.14f, 1);
            case 2: return noise(64, 0.12f, 0.10f, 2);
            case 3: return noise(170, 0.05f, 0.16f, 3);
            case 4: return strew({520, 20, 4, 13, 0.42f, 0.35f, -0.02f, 0.22f, 0, 0.16f}, 6, 1200);
            case 5: return dig({260, 10, 2.5f, 9, 0.55f, 0.16f}, 1, 200);
            case 6: return strew({9500, 30, 1.1f, 4.2f, 0.80f, 0.25f, 0.02f, 0.42f, 0, 0.10f}, 12, 1300);
            case 7: return next(1), heap.lay_straws(0, 34, 30, 60), 200;
            case 8: return strew({95, 40, 4.5f, 15, 0.62f, 0.45f, 0.26f, 0.30f, 1, 0.06f}, 2, 500);
            case 9: return strew({5200, 50, 0.8f, 1.9f, 0.9f, 0.2f, 0.08f, 0.60f, 0, 0, true}, 3, 400);
            default: return finish(10, 2.4f);
        }
    }
    if (matter_ == kSnow) {
        // Snow that has lain for some days: soft dents, small lumps that have fallen into it, grains, and here and there a crystal
        switch (layer_) {
            case 0: return noise(8, 0.34f, 0.03f, 0);
            case 1: return noise(21, 0.20f, 0.03f, 1);
            case 2: return noise(58, 0.10f, 0.04f, 2);
            case 3: return noise(150, 0.05f, 0.07f, 3);
            case 4: return strew({150, 20, 3, 11, 0.30f, 0.45f, 0.01f, 0.04f, 0, 0.14f}, 2, 600);
            case 5: return strew({9000, 30, 0.9f, 2.6f, 0.55f, 0.30f, 0.01f, 0.16f, 0, 0.08f}, 8, 900);
            case 6: return strew({620, 40, 0.7f, 1.3f, 0.5f, 0.2f, 0.12f, 0.10f, 1}, 1, 300);
            default: return finish(7, 1.5f);
        }
    }
    if (matter_ == kSand) {
        // Sand that the wind has carried: it lies soft, in faint ripples of its own, and all of it is grains. Here and there one is large, and some are of another rock.
        switch (layer_) {
            case 0: return noise(8, 0.30f, 0.05f, 0);
            case 1: return noise(20, 0.15f, 0.05f, 1);
            case 2: return heap.ripple(13, 27, 0.085f, 0.05f, 5, next(3)), 330;
            case 3: return noise(120, 0.035f, 0.09f, 3);
            case 4: return strew({210, 20, 2.2f, 5.5f, 0.55f, 0.40f, -0.04f, 0.20f, 0, 0.12f}, 1, 260);
            case 5: return strew({15000, 30, 0.75f, 1.7f, 0.70f, 0.35f, 0.00f, 0.50f}, 9, 900);
            case 6: return strew({900, 40, 0.8f, 1.8f, 0.60f, 0.30f, 0.10f, 0.36f, 1}, 1, 300);
            default: return finish(7, 1.7f);
        }
    }
    // Stone that has lain under the sky for a hundred years: dents, layers that have come off, pores, and lichen
    switch (layer_) {
        case 0: return noise(7, 0.55f, 0.10f, 0);
        case 1: return noise(17, 0.30f, 0.12f, 1);
        case 2: return noise(44, 0.12f, 0.12f, 2);
        case 3: return noise(120, 0.045f, 0.13f, 3);
        case 4: return noise(256, 0.022f, 0.20f, 4);
        case 5: return heap.flake(11, 0.52f, 0.10f, 0.06f, 10, next(3)), 260;
        case 6: return heap.flake(19, 0.56f, 0.07f, -0.06f, 20, next(3)), 260;
        case 7: return dig({430, 30, 1.2f, 6.0f, 0.36f, 0.18f}, 2, 40);
        case 8: return dig({2600, 40, 0.8f, 2.0f, 0.5f, 0.16f}, 2, 80);
        case 9: return next(4), heap.grow(34 * part / 4, 34 * (part + 1) / 4, 7, 40, 0.20f, 50), 750;
        default: return finish(10, 2.2f);
    }
}

}  // namespace beyond
