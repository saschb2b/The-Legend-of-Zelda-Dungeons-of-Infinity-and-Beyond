#include "catalogue/likeness.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace beyond {

namespace {

// One number for each pixel of a square picture
struct Field {
    explicit Field(int size) : side(size), at(static_cast<size_t>(size) * static_cast<size_t>(size)) {}
    float* row(int y) { return &at[static_cast<size_t>(y) * static_cast<size_t>(side)]; }
    const float* row(int y) const { return &at[static_cast<size_t>(y) * static_cast<size_t>(side)]; }
    int side;
    std::vector<float> at;
};
// How bright, how red and how yellow it is, where equal steps look equally large (CIELAB)
using Colours = std::array<Field, 3>;

Colours none(int side) { return {Field(side), Field(side), Field(side)}; }

Colours colours_of(const Pixels& picture) {
    static const std::array<float, 256> lights = [] {
        std::array<float, 256> all{};
        for (size_t i = 0; i < all.size(); i++) {
            const double value = static_cast<double>(i) / 255;
            all[i] = static_cast<float>(value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4));
        }
        return all;
    }();
    const auto seen = [](float light) { return light > 0.008856f ? std::cbrt(light) : 7.787f * light + 16 / 116.0f; };
    Colours out = none(picture.width);
    for (size_t i = 0; i < out[0].at.size(); i++) {
        const uint8_t* const pixel = &picture.rgba[i * 4];
        const float red = lights[pixel[0]], green = lights[pixel[1]], blue = lights[pixel[2]];
        const float x = seen((0.4124f * red + 0.3576f * green + 0.1805f * blue) / 0.9505f), y = seen(0.2126f * red + 0.7152f * green + 0.0722f * blue);
        const float z = seen((0.0193f * red + 0.1192f * green + 0.9505f * blue) / 1.0890f);
        out[0].at[i] = 116 * y - 16, out[1].at[i] = 500 * (x - y), out[2].at[i] = 200 * (y - z);
    }
    return out;
}

// Each pixel gets what is around it as well, the less the further away it is.
Field blurred(const Field& from, double wide) {
    const int reach = static_cast<int>(wide * 3) + 1, side = from.side;
    std::vector<float> weights;
    float sum = 0;
    for (int i = -reach; i <= reach; i++) weights.push_back(static_cast<float>(std::exp(-i * i / (2 * wide * wide)))), sum += weights.back();
    for (float& weight : weights) weight /= sum;
    Field level(side), out(side);
    std::vector<float> longer(static_cast<size_t>(side + 2 * reach));
    for (int y = 0; y < side; y++) {
        const float* const row = from.row(y);
        for (int x = 0; x < static_cast<int>(longer.size()); x++) longer[static_cast<size_t>(x)] = row[std::clamp(x - reach, 0, side - 1)];
        float* const to = level.row(y);
        for (size_t i = 0; i < weights.size(); i++) {
            for (int x = 0; x < side; x++) to[x] += longer[i + static_cast<size_t>(x)] * weights[i];
        }
    }
    for (int y = 0; y < side; y++) {
        float* const to = out.row(y);
        for (int i = -reach; i <= reach; i++) {
            const float *const row = level.row(std::clamp(y + i, 0, side - 1)), weight = weights[static_cast<size_t>(i + reach)];
            for (int x = 0; x < side; x++) to[x] += row[x] * weight;
        }
    }
    return out;
}

Field moved(const Field& from, double right, double down) {
    const int across = static_cast<int>(std::floor(right)), along = static_cast<int>(std::floor(down)), last = from.side - 1;
    const auto aside = static_cast<float>(right - across), below = static_cast<float>(down - along);
    Field out(from.side);
    for (int y = 0; y <= last; y++) {
        const float *const here = from.row(std::clamp(y - along, 0, last)), *const above = from.row(std::clamp(y - along - 1, 0, last));
        for (int x = 0; x <= last; x++) {
            const int one = std::clamp(x - across, 0, last), other = std::clamp(x - across - 1, 0, last);
            out.row(y)[x] = (here[one] * (1 - aside) + here[other] * aside) * (1 - below) + (above[one] * (1 - aside) + above[other] * aside) * below;
        }
    }
    return out;
}

Field strength(const Colours& all) {
    Field out(all[0].side);
    for (size_t i = 0; i < out.at.size(); i++) out.at[i] = all[0].at[i] * all[0].at[i] + all[1].at[i] * all[1].at[i] + all[2].at[i] * all[2].at[i];
    return out;
}

// Where the body is, without its outermost pixels: one if it is there
Field inner(const Pixels& picture, int edge) {
    const int side = picture.width;
    Field away(side);
    for (size_t i = 0; i < away.at.size(); i++) away.at[i] = picture.rgba[i * 4 + 3] > 127 ? static_cast<float>(edge + 1) : 0;
    // Each pixel is one further from the edge than the nearest beside it. That goes over the picture once, and once back.
    for (const int way : {1, -1}) {
        for (int row = 0; row < side; row++) {
            for (int column = 0; column < side; column++) {
                const int x = way > 0 ? column : side - 1 - column, y = way > 0 ? row : side - 1 - row;
                const float beside = x - way >= 0 && x - way < side ? away.row(y)[x - way] : 0, above = y - way >= 0 && y - way < side ? away.row(y - way)[x] : 0;
                away.row(y)[x] = std::min({away.row(y)[x], beside + 1, above + 1});
            }
        }
    }
    for (float& one : away.at) one = one > static_cast<float>(edge) ? 1.0f : 0.0f;
    return away;
}

// What differs from its surroundings within one and a half pixels of the game. An eye also sees faint grain, so what is strong counts for less than its share.
Colours detail_of(const Colours& seen, const Field& where, double scale) {
    constexpr double kFine = 0.25, kAround = 1.5;
    constexpr float kFaint = 1, kSoft = 3;
    Colours out = none(where.side);
    for (size_t i = 0; i < out.size(); i++) {
        const Field near = blurred(seen[i], kFine * scale), around = blurred(seen[i], kAround * scale);
        for (size_t k = 0; k < out[i].at.size(); k++) out[i].at[k] = near.at[k] - around.at[k];
    }
    const Field much = strength(out);
    for (size_t k = 0; k < much.at.size(); k++) {
        const float size = std::sqrt(much.at[k]), kept = where.at[k] * std::max(size - kFaint, 0.0f) / std::max(size, 1e-6f) / std::sqrt(size + kSoft);
        for (Field& one : out) one.at[k] *= kept;
    }
    return out;
}

constexpr double kTogether = 0.8;  // pixels of the game: what lies closer is judged together

// How much of `one` has nothing like it in the other one: in its place, or half a pixel of the game beside it
Field missing(const Colours& one, const Field& much, const Colours& other, double scale) {
    constexpr double kStep = 0.5;
    Field least(much.side), there(much.side);
    std::fill(least.at.begin(), least.at.end(), 1e9f);
    for (int number = 0; number < 9; number++) {
        Colours beside = other, off = one;
        for (size_t i = 0; i < beside.size(); i++) {
            if (number != 4) beside[i] = moved(other[i], (number % 3 - 1) * kStep * scale, (number / 3 - 1) * kStep * scale);
            for (size_t k = 0; k < off[i].at.size(); k++) off[i].at[k] -= beside[i].at[k];
        }
        const Field error = blurred(strength(off), kTogether * scale), own = blurred(strength(beside), kTogether * scale);
        for (size_t k = 0; k < least.at.size(); k++) {
            if (error.at[k] < least.at[k]) least.at[k] = error.at[k], there.at[k] = own.at[k];
        }
    }
    for (size_t k = 0; k < least.at.size(); k++) least.at[k] *= much.at[k] / std::max(much.at[k] + there.at[k], 1e-6f);
    return least;
}

double sum_of(const Field& field) {
    double all = 0;
    for (const float one : field.at) all += static_cast<double>(one);
    return all;
}

Pixels reduced(const Pixels& from, int times) {
    Pixels out{from.width / times, from.height / times, {}};
    out.rgba.resize(static_cast<size_t>(out.width) * static_cast<size_t>(out.height) * 4);
    for (size_t i = 0; i < out.rgba.size(); i++) {
        const int column = static_cast<int>(i / 4) % out.width * times, row = static_cast<int>(i / 4) / out.width * times;
        int all = 0;
        for (int k = 0; k < times * times; k++) all += from.rgba[(static_cast<size_t>(row + k / times) * static_cast<size_t>(from.width) + static_cast<size_t>(column + k % times)) * 4 + i % 4];
        out.rgba[i] = static_cast<uint8_t>(all / (times * times));
    }
    return out;
}

// Only where more than a quarter of something that one sees is gone. The picture stays visible below it.
void tint(Pixels& picture, const Field& gone, const Field& much, const std::array<float, 3>& colour) {
    const int times = picture.width / gone.side;
    for (int y = 0; y < picture.height; y++) {
        for (int x = 0; x < picture.width; x++) {
            const float all = much.row(y / times)[x / times], part = gone.row(y / times)[x / times] / (all + 0.3f);
            const float cover = std::clamp((part - 0.25f) / 0.4f, 0.0f, 1.0f) * std::clamp(all / 2.5f, 0.0f, 1.0f) * 0.7f;
            uint8_t* const pixel = &picture.rgba[(static_cast<size_t>(y) * static_cast<size_t>(picture.width) + static_cast<size_t>(x)) * 4];
            for (size_t i = 0; i < 3; i++) pixel[i] = static_cast<uint8_t>(static_cast<float>(pixel[i]) * (1 - cover) + colour[i] * cover);
        }
    }
}

}  // namespace

Likeness compare_pictures(Pixels& was, Pixels& now, double scale) {
    constexpr int kSide = 144;  // is enough to tell, and takes an eighth of the time
    const int times = std::max(was.width / kSide, 1);
    scale /= times;
    const std::array<Pixels, 2> small{reduced(was, times), reduced(now, times)};
    const int edge = std::max(static_cast<int>(std::lround(scale / 2)), 1);
    const std::array<Field, 2> where{inner(small[0], edge), inner(small[1], edge)};
    constexpr double kFew = 30;
    if (sum_of(where[0]) < kFew) return {};
    const std::array<Colours, 2> seen{colours_of(small[0]), colours_of(small[1])}, detail{detail_of(seen[0], where[0], scale), detail_of(seen[1], where[1], scale)};
    const std::array<Field, 2> much{blurred(strength(detail[0]), kTogether * scale), blurred(strength(detail[1]), kTogether * scale)};
    const std::array<Field, 2> gone{missing(detail[0], much[0], detail[1], scale), missing(detail[1], much[1], detail[0], scale)};
    // Larger fields, where both of them are
    const size_t count = where[0].at.size();
    Field both(small[0].width);
    for (size_t k = 0; k < count; k++) both.at[k] = small[0].rgba[k * 4 + 3] > 127 && small[1].rgba[k * 4 + 3] > 127 ? 1.0f : 0.0f;
    const Field weights = blurred(both, scale);
    Colours off = none(both.side);
    for (size_t i = 0; i < off.size(); i++) {
        for (size_t k = 0; k < count; k++) off[i].at[k] = (seen[0][i].at[k] - seen[1][i].at[k]) * both.at[k];
        off[i] = blurred(off[i], scale);
    }
    const Field apart = strength(off);
    double tone = 0;
    for (size_t k = 0; k < count; k++) tone += both.at[k] > 0 ? std::sqrt(static_cast<double>(apart.at[k])) / std::max(static_cast<double>(weights.at[k]), 1e-3) : 0;
    tint(was, gone[0], much[0], {255, 0, 191});
    tint(now, gone[1], much[1], {0, 217, 255});
    const auto part = [&](size_t i) { return sum_of(gone[i]) * 100 / std::max(sum_of(much[i]), 1e-6); };
    return {part(0), part(1), tone / std::max(sum_of(both), 1.0)};
}

}  // namespace beyond
