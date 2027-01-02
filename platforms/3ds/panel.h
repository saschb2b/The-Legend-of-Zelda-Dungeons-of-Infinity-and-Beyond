// Panel pixels are 0xRRGGBBAA, the native GSP_RGBA8_OES format on this little-endian CPU.
#pragma once

#include <array>
#include <cstdint>

namespace beyond {
struct Engine;
}

namespace beyond::ctr {

constexpr int kHeight = 240, kTop = 400, kBottom = 320, kMap = 256;
constexpr int kInset = 8, kSide = kHeight - 2 * kInset;
using Panel = std::array<uint32_t, kBottom * kHeight>;
inline void clear_panel(Panel& panel) { panel.fill(0x000000ff); }
using Explored = std::array<uint8_t, kMap * kMap * 4>;

struct Status {
    int x, y;  // position on the 256 by 256 map
    int rooms, keys, rupees;
    int texture = 0;
};

// Invalidate immediately on a new floor, on losing the map or on hiding the HUD.
// Look for changes every sixth game picture while the map stays open.
class PanelClock {
public:
    enum Action { kHide, kKeep, kUpdate };
    Action advance(int floor) {
        if (floor != floor_ || floor < 0) {
            floor_ = floor;
            left_ = 0;
            return kHide;
        }
        if (left_-- > 0) return kKeep;
        left_ = 5;
        return kUpdate;
    }

private:
    int floor_ = -1;
    int left_ = 0;
};

enum class Symbol { Position, Rooms, Keys, Rupees };
void mark(Panel& panel, Symbol symbol, int x, int y, uint32_t background);
void show_legend();
void draw_panel(Panel& panel, const Explored& map, Status status);

// When only the player moves, restore the small square under the marker before drawing it at its new position.
class PanelPicture {
public:
    bool update(Panel& panel, const Explored& map, Status status);
    void reset() { previous_ = {}; }

private:
    Status previous_{};
    uint32_t behind_[11][11]{};
};
void show_panel(const Explored& map, Status status);
void hide_panel();
void update_panel(Engine& engine);

// The LCD reads each column from the bottom. SDL can add padding after a row.
// Keep the top surface in the same RGBA byte order as the game textures. Convert it once on the way to the LCD.
template <bool rgba_bytes = false>
inline void rotate(uint32_t* display, const uint32_t* pixels, int width, int pitch) {
    for (int x = 0; x < width; ++x) {
        for (int y = kHeight - 1; y >= 0; --y) {
            const uint32_t pixel = pixels[y * pitch + x];
            *display++ = rgba_bytes ? __builtin_bswap32(pixel) : pixel;
        }
    }
}

}  // namespace beyond::ctr
