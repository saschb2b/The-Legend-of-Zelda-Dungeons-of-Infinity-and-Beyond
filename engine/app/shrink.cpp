#include "app/shrink.h"

#include <algorithm>

namespace beyond {

namespace {

// A column or a row of the picture lies in one of the smaller picture, or in one and the next.
struct Share {
    size_t place = 0;
    float here = 0, next = 0;  // how much of the smaller one it fills
};

std::vector<Share> share_out(int from, int to) {
    std::vector<Share> shares(static_cast<size_t>(from));
    const float step = static_cast<float>(to) / static_cast<float>(from);
    for (int i = 0; i < from; i++) {
        const float begin = static_cast<float>(i) * step, end = std::min(static_cast<float>(i + 1) * step, static_cast<float>(to));
        const int place = std::min(static_cast<int>(begin), to - 1);
        const float border = static_cast<float>(place + 1);
        shares[static_cast<size_t>(i)] = {static_cast<size_t>(place), std::min(end, border) - begin, place + 1 < to ? std::max(0.0f, end - border) : 0};
    }
    return shares;
}

}  // namespace

void multiply_opacity(Pixels& picture) {
    for (size_t i = 0; i < picture.rgba.size(); i += 4) {
        const int opacity = picture.rgba[i + 3];
        if (opacity == 255) continue;
        for (size_t channel = i; channel < i + 3; channel++) picture.rgba[channel] = static_cast<uint8_t>((picture.rgba[channel] * opacity + 127) / 255);
    }
}

Pixels shrink(const Pixels& picture, int width, int height) {
    const std::vector<Share> columns = share_out(picture.width, width), rows = share_out(picture.height, height);
    const size_t length = 4 * static_cast<size_t>(width);
    Pixels small{width, height, std::vector<uint8_t>(length * static_cast<size_t>(height))};
    std::vector<float> row(length + 4), sum(length), next(length);  // the last pixel of a row gets nothing
    const uint8_t* from = picture.rgba.data();
    for (size_t y = 0; y < rows.size(); y++) {
        std::fill(row.begin(), row.end(), 0.0f);
        for (const Share& column : columns) {
            float* const to = &row[4 * column.place];
            for (size_t channel = 0; channel < 4; channel++, from++) {
                to[channel] += static_cast<float>(*from) * column.here;
                to[channel + 4] += static_cast<float>(*from) * column.next;
            }
        }
        for (size_t i = 0; i < length; i++) {
            sum[i] += row[i] * rows[y].here;
            next[i] += row[i] * rows[y].next;
        }
        if (y + 1 < rows.size() && rows[y + 1].place == rows[y].place) continue;
        uint8_t* const to = &small.rgba[rows[y].place * length];
        for (size_t i = 0; i < length; i++) to[i] = static_cast<uint8_t>(std::min(sum[i] + 0.5f, 255.0f));
        sum.swap(next);
        std::fill(next.begin(), next.end(), 0.0f);
    }
    return small;
}

}  // namespace beyond
