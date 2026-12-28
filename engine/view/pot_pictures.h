// The pictures of a floor's clay pots and their skins (pot_paint.h) in the graphics chip, all twelve side by side.
//
// Nobody waits for all of them: a pot that is seen has its own at once, and with every picture of the game after that one more is painted.
#pragma once

#include <cstdint>

#include "draw/graphics.h"
#include "view/fitting.h"
#include "view/pot_paint.h"

namespace beyond {

class PotPictures {
public:
    explicit PotPictures(Graphics& graphics) : graphics_(graphics) {}
    void open(bool full) { full_ = full; }
    void close();
    void enter(int floor);   // Its pots look different.
    void need(int number);   // somebody sees that one now
    void paint_next();       // one of those that are still missing
    bool has_all() const { return painted_ == kAll; }

    // Tells the present shader where they lie, one of bodies or of what a floor mirrors. Gives their texture. Look::put_flat and Structure::put_things tell it of
    // the game's pictures again.
    int put(const Density& density) const;

private:
    static constexpr uint32_t kAll = (1u << PotKind::kKinds) - 1;
    void paint(int number);

    Graphics& graphics_;
    bool full_ = true;
    int floor_ = -1;
    int colours_ = 0, skins_ = 0;
    uint32_t painted_ = 0;  // a bit for each
};

}  // namespace beyond
