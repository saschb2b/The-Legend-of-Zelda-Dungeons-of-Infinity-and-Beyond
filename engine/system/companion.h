// The second display on Android. The UI thread owns the window. The game thread paints the texture once, before the main swap.
#pragma once

#include <cstdint>

namespace beyond {

struct Companion {
    bool available() const;
    void enable(bool on);
    bool next();  // true if there is a surface to draw on. Size and released tap in its pixels, negative x for no tap.
    int width = 0, height = 0, x = -1, y = -1;
    uint32_t texture = 0;  // OpenGL name for this picture only

    bool begin() const;  // a successful switch must be paired with end(), which returns to the main display
    void end() const;
};

}  // namespace beyond
