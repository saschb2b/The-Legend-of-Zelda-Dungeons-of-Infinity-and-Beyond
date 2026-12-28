// Where somebody walks who pushes aside what lies there: marks and pieces (remembered.h, broken_things.h).
#pragma once

namespace beyond {

struct Feet {
    int room = -1;  // the game's number for it
    bool low = false;
    double x = 0, y = 0;
};

}  // namespace beyond
