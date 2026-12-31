// The first light and preparation screen, before the game may open OpenGL. The display is the one where a centred SDL window opens.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/png.h"

namespace beyond {

struct WindowSettings;

struct FirstDisplay {
    unsigned vendor = 0, device = 0;
    uint64_t driver = 0;
    bool hdr = false;
    int width = 0, height = 0, available_mb = 0;
};

#if defined(_WIN64) && !defined(BEYOND_XBOX)
FirstDisplay first_display();
#endif

// The small rectangle to blit on black, in the middle, as top-down BGR pixels for Windows.
struct FirstLight {
    int width = 0, height = 0;
    std::vector<uint32_t> pixels;
    void draw(int across, int down, double seconds, double part);
};

// Atmospheric stormy-castle backdrop and animated progress bar rendered purely on CPU (no OpenGL),
// matching FirstPage so shader preparation never looks frozen.
struct FirstBackdrop {
    int width = 0, height = 0;
    int bar_x = 0, bar_y = 0, bar_w = 0, bar_h = 0;
    double unit = 1;
    std::vector<uint32_t> pixels;  // top-down BGRX for Windows DIB or RGBA conversion in tests

    bool prepare(int across, int down, const Pixels& scene, const Pixels& title, bool calm = false);
    void draw(double seconds, double part, double fade = 1.0);
    bool ready() const { return !base_.empty(); }

private:
    std::vector<uint32_t> base_;
    double scene_x_ = 0, scene_y_ = 0, scene_w_ = 0, scene_h_ = 0;
    double gate_x_ = 0, gate_y_ = 0, title_w_ = 0;
    bool calm_ = false;
};

struct FirstScene {
    Pixels scene;               // setup/scene.png
    Pixels title;               // setup/title.png
    std::string headline;       // above the bar
    std::string detail;         // quiet helper line below
    std::string count_format;   // e.g. "{percent}% · {done} of {all}"
    std::string still_working;  // shown if a single heavy shader pauses progress for a while
    bool calm = false;          // true when the system asks for reduced motion
};

class FirstWindow {
public:
    FirstWindow() = default;
    ~FirstWindow() { stop(); }
    FirstWindow(const FirstWindow&) = delete;
    FirstWindow& operator=(const FirstWindow&) = delete;
    bool start(const WindowSettings& settings, FirstDisplay& display, FirstScene scene = {});
    void show(int percent, int done = 0, int total = 0);
    bool closed() const;
    bool failed() const;
    void stop();

private:
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    struct State;
    std::shared_ptr<State> state_;
#endif
};

}  // namespace beyond
