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
void show_legend(bool companion);

// A single press belongs to the lower LCD from touch down to release. A new
// page, sleep or a drag disarms it until the stylus leaves the screen.
class Stylus {
public:
    void cancel() { state_ = kWait; }
    bool sample(bool down, int x, int y, int& at_x, int& at_y) {
        at_x = at_y = -1;
        if (!down) {
            const bool tapped = state_ == kDown;
            state_ = kReady;
            if (tapped) {
                at_x = last_x_;
                at_y = last_y_;
            }
            return tapped;
        }
        if (x < 0 || y < 0 || x >= kBottom || y >= kHeight) cancel();
        if (state_ == kWait) return false;
        if (state_ == kReady) {
            state_ = kDown;
            first_x_ = x;
            first_y_ = y;
        }
        constexpr int slop = 7;
        if (x < first_x_ - slop || x > first_x_ + slop || y < first_y_ - slop || y > first_y_ + slop) cancel();
        last_x_ = x;
        last_y_ = y;
        return false;
    }

private:
    enum { kWait, kReady, kDown } state_ = kWait;
    int first_x_ = 0, first_y_ = 0, last_x_ = 0, last_y_ = 0;
};
void reset_stylus();
void read_stylus(int& x, int& y);
Panel& companion_pixels();
void show_companion();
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
