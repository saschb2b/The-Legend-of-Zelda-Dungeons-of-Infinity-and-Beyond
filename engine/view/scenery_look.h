// What every shader of scenery wants to know: where its tiles lie on the canvas of the flat pictures, its shape and the wind.
#pragma once

#include <algorithm>
#include <cstdint>

#include "view/atlas.h"
#include "view/shader_tools.h"
#include "view/sheet.h"

namespace beyond {

struct SceneryLook {
    float wind = 0, time = 0;

    // Sets that for the present shader.
    void use(Graphics& graphics, const Atlas& atlas, Atlas::Place place = Atlas::kScenery) const {
        const Area area = atlas.area(place);
        const float width = static_cast<float>(atlas.width()), height = static_cast<float>(atlas.height());
        put(graphics, "Window", {atlas.x, atlas.y, Atlas::kWidth, Atlas::kHeight});
        put(graphics, "Map", {static_cast<float>(area.x) / width, static_cast<float>(area.y) / height, 1.0f / Atlas::kColumns, 1.0f / Atlas::kRows});
        put(graphics, "Wind", {wind, time});
        float balls[4 * Ball::kKinds], leaves[4 * Ball::kKinds] = {};
        for (int kind = 0; kind < Ball::kKinds; kind++) {
            const Ball& ball = kBalls[kind];
            const float numbers[4] = {ball.middle, ball.across, ball.up, ball.soft};
            std::copy_n(numbers, 4, balls + 4 * kind);
            leaves[4 * kind] = ball.leaves;
            leaves[4 * kind + 1] = ball.round;
        }
        put(graphics, "Balls", balls);
        put(graphics, "Leaves", leaves);
    }
};

}  // namespace beyond
