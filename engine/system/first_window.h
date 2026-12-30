// The first light, before the game may open OpenGL. The display is the one where a centred SDL window opens.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace beyond {

struct WindowSettings;

struct FirstDisplay {
    unsigned vendor = 0, device = 0;
    uint64_t driver = 0;
    bool hdr = false;
    int width = 0, height = 0, available_mb = 0;
};

#if defined(_WIN64)
FirstDisplay first_display();
#endif

// The small rectangle to blit on black, in the middle, as top-down BGR pixels for Windows.
struct FirstLight {
    int width = 0, height = 0;
    std::vector<uint32_t> pixels;
    void draw(int across, int down, double seconds, double part);
};

class FirstWindow {
public:
    FirstWindow() = default;
    ~FirstWindow() { stop(); }
    FirstWindow(const FirstWindow&) = delete;
    FirstWindow& operator=(const FirstWindow&) = delete;
    bool start(const WindowSettings& settings, FirstDisplay& display, std::string headline = {}, std::string detail = {});
    void show(int percent);
    bool closed() const;
    bool failed() const;
    void stop();

private:
#if defined(_WIN64)
    struct State;
    std::shared_ptr<State> state_;
#endif
};

}  // namespace beyond
