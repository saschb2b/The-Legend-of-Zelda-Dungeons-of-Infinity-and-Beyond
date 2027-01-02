// The 3DS companion is always attached. The game paints the same surface as on Android.
// The software renderer gives that surface to the lower LCD in update_panel.
#include "panel.h"
#include "system/companion.h"

namespace beyond {

bool Companion::available() const { return true; }

void Companion::enable(bool on) {
    width = on ? ctr::kBottom : 0;
    height = on ? ctr::kHeight : 0;
    x = y = -1;
    texture = 0;
    ctr::reset_stylus();
}

bool Companion::next() {
    if (!width) return false;
    ctr::read_stylus(x, y);
    return true;
}

// There is no second GL context to switch to.
bool Companion::begin() const { return false; }
void Companion::end() const {}

}  // namespace beyond
