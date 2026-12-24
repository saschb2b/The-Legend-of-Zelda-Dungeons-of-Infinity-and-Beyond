#include "view/marks.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"

namespace beyond {

void Marks::burn(double x, double y, bool low, int half, int life) {
    if (all_.size() >= kMost) all_.erase(all_.begin());
    const int left = static_cast<int>(std::lround(x)) - half, top = static_cast<int>(std::lround(y)) - half;
    Mark mark;
    mark.low = low;
    mark.life = life;
    // Rays of soot reach out from the middle, each as far as chance has it.
    constexpr int kRays = 14, kShades = 5;
    const auto shade = [&](int column, int row) {
        const double across = (column - half + 0.5) / half, down = (row - half + 0.5) / half, far = std::hypot(across, down);
        const double turn = (std::atan2(down, across) / 6.283185307179586 + 1) * kRays, part = turn - std::floor(turn);
        const int ray = static_cast<int>(turn) % kRays, next = (ray + 1) % kRays;
        const double reach = 0.62 + 0.38 * (chance(left, top, ray) * (1 - part) + chance(left, top, next) * part);
        const double much = 1 - far / reach + 0.16 * (chance(left + column, top + row, 99) - 0.5);
        return static_cast<int>(std::clamp(much * 1.9, 0.0, 1.0) * kShades + 0.35);
    };
    for (int row = 0; row < 2 * half; row++) {
        for (int column = 0; column < 2 * half;) {
            const int dark = shade(column, row), first = column;
            while (column < 2 * half && shade(column, row) == dark) column++;
            if (dark == 0) continue;
            mark.runs.push_back({left + first, top + row, column - first,
                                 static_cast<uint8_t>(dark * 150 / kShades)});
        }
    }
    all_.push_back(std::move(mark));
}

void Marks::step() {
    for (Mark& mark : all_) mark.age++;
    all_.erase(std::remove_if(all_.begin(), all_.end(), [](const Mark& mark) { return mark.age >= mark.life; }), all_.end());
}

void Marks::fade(int steps) {
    for (Mark& mark : all_) mark.life = std::min(mark.life, mark.age + steps);
}

void Marks::draw(Graphics& graphics, bool low) const {
    constexpr uint32_t kSoot = 0x140e10;
    const Graphics::Plain plain = graphics.plain();
    bool begun = false;
    for (const Mark& mark : all_) {
        if (mark.low != low) continue;
        if (!begun) graphics.set_blend_factors(5, 6, 1, 2);  // there is no floor where there was none before
        begun = true;
        const float rest = std::min(static_cast<float>(mark.life - mark.age) / (0.6f * static_cast<float>(mark.life)), 1.0f);
        Vertex* corner = graphics.quads(static_cast<int>(mark.runs.size()), plain.texture);
        for (const Run& run : mark.runs) {
            const uint32_t colour = kSoot | static_cast<uint32_t>(std::lround(static_cast<float>(run.dark) * rest)) << 24;
            const float left = static_cast<float>(run.x), top = static_cast<float>(run.y), right = left + static_cast<float>(run.wide), bottom = top + 1;
            *corner++ = {left, top, colour, plain.u, plain.v};
            *corner++ = {right, top, colour, plain.u, plain.v};
            *corner++ = {right, bottom, colour, plain.u, plain.v};
            *corner++ = {left, bottom, colour, plain.u, plain.v};
        }
    }
    if (begun) graphics.set_blend_factors(5, 6, 2, 6);  // as in the rest of the flat pictures
}

}  // namespace beyond
