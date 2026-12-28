// The fixed stars in two equal-area discs. Every sky uses the same directions, irrespective of the adventure.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/hours.h"

namespace beyond {

class SkyStars {
public:
    // The hour turns the sky. A falling star runs at the speed of the game, even when the clock is set by hand.
    struct Motion {
        float cosine, sine;
        float east, south, height, falling;
    };
    static Motion motion(const Hour& hour, float time);

    void prepare(Graphics& graphics);
    void put_in_sky(Graphics& graphics, const Motion& at, float pixel, float time, int fallback) const;
    void close(Graphics& graphics);

private:
    struct Point {
        uint8_t x, y, light, tint;
    };
    void add(float x, float y, int half, int light, int tint);
    void scatter(int index);
    void groups();

    int texture_ = 0, made_ = 0, rows_ = 0, fade_ = 0;
    std::vector<Point> points_;
};

}  // namespace beyond
