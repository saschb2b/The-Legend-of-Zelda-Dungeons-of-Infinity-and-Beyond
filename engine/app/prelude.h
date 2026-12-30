// Some drivers only see what another process prepared if the game itself has not opened OpenGL yet.
#pragma once

#include "system/first_window.h"

namespace beyond {

struct Options;
class Home;
class Pack;
class Texts;

class Prelude {
public:
    // False only for a player who closes the light. On any failure the game starts as usual.
    bool start(const Options& options, const Home& home, const WindowSettings& settings, const Pack& pack, const Texts& texts);
    bool closed() const { return light_.closed(); }
    void first_picture();
    void stop() { light_.stop(); }

private:
    FirstWindow light_;
    double began_ = 0;
};

}  // namespace beyond
