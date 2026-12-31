// What the window shows around the game's own picture. That is 4:3, or nearly a square, and it stays as large and as whole as it is; beside it, or above
// and below it, the same camera goes on, so that no black bars are left. This is a surface as large as the window, over whose middle the game's picture
// comes later. Whoever draws something over the finished picture that reaches to its edges draws it here, too.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/fitting.h"

namespace beyond {

class WindowPicture {
public:
    explicit WindowPicture(Graphics& graphics) : graphics_(graphics) {}

    // Before a picture: where the window shows the game's, how many pixels that has when it is finished, whether anything around it can be seen, and
    // whether some of that may be brighter than white.
    void fit(const Placing& placing, const Size& finished, bool is_seen, bool is_bright);
    void close();
    bool is_there() const { return surface_ != 0; }
    const Placing& placing() const { return placing_; }
    Rectangle all() const { return {0, 0, static_cast<float>(size_.width), static_cast<float>(size_.height)}; }  // in its own pixels

    // From now on everything is drawn there, and then again where it was before.
    void begin() const { graphics_.set_target(surface_); }
    void end() const { graphics_.reset_target(); }
    // Calls `draw(to, from)` for the pieces of the window around the game's picture: their place on the surface, and that in the window from 0 to 1.
    template <typename Draw>
    void each_piece(Draw&& draw) const {
        const Rectangle game = game_part(), whole = all();
        const auto piece = [&](float left, float top, float right, float bottom) {
            if (right > left && bottom > top) draw(Rectangle{left * whole.right, top * whole.bottom, right * whole.right, bottom * whole.bottom}, Rectangle{left, top, right, bottom});
        };
        piece(0, 0, 1, game.top);
        piece(0, game.top, game.left, game.bottom);
        piece(game.right, game.top, 1, game.bottom);
        piece(0, game.bottom, 1, 1);
    }
    // The part of the window that shows the game's picture, from 0 to 1. All of it, if nothing is around that.
    Rectangle game_part() const;
    // What lies evenly over the whole of the game's picture lies over all of the window.
    void cover(uint32_t colour) const;
    // Into this part of the present view. The game's picture may lie elsewhere by `now` than before this one: a phone has just been turned. Then all of it goes
    // along, and where it has nothing it is black.
    void show(const Rectangle& window, const Placing& now) const;

private:
    Graphics& graphics_;
    Placing placing_;
    Size size_;
    int surface_ = 0;
};

// The window in cells, so many of them across and down the game's picture. Those around that go on evenly from them, so what is worked out at their
// corners has no seam there. Their lines: where they are in the window from 0 to 1, and in the game's picture, below 0 or above 1 outside of it.
struct WindowLine {
    float at, there;
};
std::vector<WindowLine> lines_of(int window, int first, int shown, int cells);
// Calls `draw(left, top, right, bottom)` for each of them around the game's picture.
template <typename Draw>
void each_cell_beside(const Placing& placing, int cells, Draw&& draw) {
    const std::vector<WindowLine> across = lines_of(placing.window.width, placing.left, placing.shown.width, cells);
    const std::vector<WindowLine> down = lines_of(placing.window.height, placing.top, placing.shown.height, cells);
    for (size_t row = 0; row + 1 < down.size(); row++) {
        for (size_t column = 0; column + 1 < across.size(); column++) {
            const WindowLine &left = across[column], &top = down[row], &right = across[column + 1], &bottom = down[row + 1];
            if (left.there < 0 || top.there < 0 || right.there > 1 || bottom.there > 1) draw(left, top, right, bottom);
        }
    }
}
// The further away from the game's picture, the darker it gets, so that the eye stays there. Over a finished picture of the window that covers this
// rectangle, with `much` from 0 to 1. In Full only the end of the camera's reach fades to black, where the window needs more than the camera sees.
void darken_beside(Graphics& graphics, const Placing& placing, const TiltedCamera::Sides& sides, const Rectangle& window, float much = 1, bool full = false);

}  // namespace beyond
