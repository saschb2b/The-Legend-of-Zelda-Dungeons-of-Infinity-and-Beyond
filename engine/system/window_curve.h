// Whether the window keeps the numbers that are drawn into it.
//
// Our shaders write colours as every ordinary picture has them, and just so they have to stand in the window. But a window can also be of a kind that takes amounts of
// light and stores them on the curve of ordinary pictures (sRGB). OpenGL then bends each number on its way in: a grey of 105 becomes one of 172, and the whole game is
// much too white. A normal OpenGL does that only when it is told to, an OpenGL ES in every such window from the start. Nobody asks for one here, but on Windows the
// driver may choose it all the same (a Radeon's does), and SDL 2 has no words for "not that one".
#pragma once

#include <string>

namespace beyond {

struct WindowCurve {
    enum State { kNone, kOff, kOn };   // the window bends nothing, it did or could until that was switched off, or its driver does not let us
    static constexpr int kGrey = 105;  // of 255, where the curve does most

    State state = kNone;
    int before = 0, after = 0;         // what kGrey was in the window, and what it is since we have switched that off. 0: nobody has looked, or nobody could

    // Asks the window of a new context and switches the bending off. `is_curved`: the system says that it is such a window. `looks`: draws the grey and looks what
    // became of it, whatever anybody says. Nothing of that is ever shown, and the context is as new afterwards.
    static WindowCurve switch_off(void* (*find)(const char* name), bool is_curved, bool looks);
    std::string describe() const;      // for the log and for what a player sends us
};

}  // namespace beyond
