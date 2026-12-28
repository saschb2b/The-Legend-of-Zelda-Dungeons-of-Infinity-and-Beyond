// How the fog on the ground of the forest flows: a thin layer of cold air in cells over a part of a room. The wind drives it, trunks and walls stand
// in it, and whoever walks or strikes pushes it aside (stir.h). What is pushed has to go somewhere: so it flows around whatever is in its way and
// closes behind that in curls. What is blown away comes back within about three seconds.
//
// Every cell asks where its air has been one step earlier (J. Stam, "Stable Fluids", SIGGRAPH 1999), and small curls, which that dries up, get back
// what they lose (R. Fedkiw, J. Stam and H. W. Jensen, "Visual Simulation of Smoke", SIGGRAPH 2001). It also remembers from how far away its fog has
// come, so that the fine structure of that comes along (N. Max and B. Becker, "Flow Visualization Using Moving Textures", 1995). It forgets that
// slowly, and so the structure never tears.
//
// Between walls there is no wind, and no fog either until something lets some out there (Pour). That spreads as cold air does, away from where most of it
// is, and dries up soon.
//
// Plain data in and out, so it can be tested by itself. The same steps always give the same fog.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/stir.h"

namespace beyond {

class FogFlow {
public:
    static constexpr float kMost = 1.6f;  // fog at any place. 1 is what lies on open ground
    // What a place of the ground is like. Every cell asks for it once, when it comes near, and again when somebody says that more is known.
    struct Ground {
        float rest = 0;              // so much fog lies there when nobody stirs it,
        float open = 1;              // and none flows through it where this is 0
        float seen = 1;              // 0 where it would lie on a wall
        float moon = 1;              // how much of the moon no tree keeps from there
        float across = 0, down = 0;  // where cold air runs by itself, in pixels for a step
        float high = 0;              // so high does the ground lie there
    };
    using Ask = Ground (*)(const void* self, float x, float y);
    struct Source {
        Pour pour;
        float gone = 0;  // so many pixels of it have come out until now. Its structure comes along with it
    };

    // Cells of so many pixels, that move on after every so many steps. All of them at once take long to begin with: so many rows of them do each time.
    void open(int cell, int every, int rows_at_once = 1 << 20);
    void clear() { columns_ = rows_ = 0; }
    bool is_empty() const { return columns_ == 0; }
    void go_inside(bool inside) {  // between walls. Then all begins anew
        if (inside != is_inside_) clear();
        is_inside_ = inside;
    }
    // Up to this step of the game, over this part of the ground, which may get larger and smaller. What comes into it lies as it would have by itself. The stirs
    // are those since the last time, and it pours from the sources in all of these steps.
    void go_on(int64_t step, const Rectangle& part, const void* self, Ask ask, const std::vector<Stir>& stirs, const std::vector<Source>& sources = {});
    // About the ground, because there is more of it now, as many rows at once as to begin with. Where there was none before the fog lies as it would have by
    // itself.
    void ask_again() { asked_ = 0; }
    float thickest() const;  // the most there is anywhere

    // --- For the picture ---------------------------------------------------------------------------------------------
    struct Air {
        float across = 0, down = 0;              // its way in a step
        float much = 0;                          // fog
        float came_across = 0, came_down = 0;    // from there to where its structure is at home
    };
    int cell() const { return cell_; }
    int columns() const { return columns_; }
    int rows() const { return rows_; }
    float x(int column) const { return (static_cast<float>(left_ + column) + 0.5f) * static_cast<float>(cell_); }  // of the middle of a cell
    float y(int row) const { return (static_cast<float>(top_ + row) + 0.5f) * static_cast<float>(cell_); }
    Air at(float x, float y) const;  // in the cell there, or nothing where there is none
    // The two last states, and which part of the way from the first to the second a picture has gone that lies so many steps before `step`.
    const Air* before(int row) const { return &last_[static_cast<size_t>(row * columns_)]; }
    const Air* now(int row) const { return &now_[static_cast<size_t>(row * columns_)]; }
    float part_of(int64_t step, float early) const;
    const Ground* ground(int row) const { return &ground_[static_cast<size_t>(row * columns_)]; }

private:
    struct Way {
        float across = 0, down = 0;
    };
    static Way wind_at(float x, float y, float time);
    static float seconds(int64_t step) { return static_cast<float>(step % 100000); }  // as the shaders count it
    void begin(int64_t step);
    void move_to(int left, int top);
    void resize(int left, int top, int columns, int rows);
    void settle(int left, int top, int right, int bottom, bool all = true);
    void look_for_wind(bool all);
    void advance(const std::vector<Source>& sources);
    void blow();
    void stir(const Stir& stir);
    void let_in(const Source& source);
    void press();
    void curl();
    void spread();
    void carry();

    int cell_ = 4, every_ = 1, at_once_ = 1 << 20;
    bool is_inside_ = false;
    int spreads_ = 0;                                  // steps for which it still does after the last of it has come in
    int left_ = 0, top_ = 0, columns_ = 0, rows_ = 0;  // in cells
    int settled_ = 0;                                  // the rows of them that have begun,
    int asked_ = 0;                                    // and those whose ground is known as it is now
    int64_t time_ = 0;                                 // the step of the newer state
    const void* self_ = nullptr;
    Ask ask_ = nullptr;
    std::vector<Air> now_, last_, next_;
    std::vector<Ground> ground_;
    std::vector<float> across_, down_, press_, pressed_, out_, turn_, turns_;  // while a step is worked out. The pressure stays for the next one
    std::vector<Stir> stirs_;
    // The wind is looked for at some places only.
    static constexpr int kApart = 32, kInTurns = 4;
    int first_column_ = 0, first_row_ = 0, places_across_ = 0, places_down_ = 0;
    std::vector<Way> wind_, line_;  // there, and in one row of cells
};

}  // namespace beyond
