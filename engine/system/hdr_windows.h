// The way of a picture to a display with HDR on Windows.
//
// OpenGL cannot say to a display there that a colour is brighter than white, Direct3D 11 can. So OpenGL draws the finished picture into a texture that both
// can use, which the drivers of AMD, NVIDIA and Intel have for that (WGL_NV_DX_interop2), and Direct3D copies it to the display. Both of its libraries belong to
// Windows and are looked for while the program runs.
//
// One window takes its pictures from OpenGL or from Direct3D, not from both. So Direct3D gets a window of its own inside the game's, over all of it. The mouse
// goes through it and keys never come there, so nobody else has to know of it. When it goes one sees the game's window again.
//
// The picture has 16 bits for each colour, as numbers with a point (scRGB). They are the light itself, with the red, green and blue of ordinary displays:
// 1 is 80 candelas for a square metre, and they go on far above that. Windows fits nothing in that the display cannot show, it cuts it off. So whoever draws
// has to ask before how much there is (hdr_display.h).
//
// Only an ordinary OpenGL can do this. The driver of a Radeon has the functions in an OpenGL ES as well, but there nothing can be drawn into such a texture
// (measured with driver 26.11.2). It also never gives the memory of one back. So there is a single one, as large as the display, and it stays until the
// OpenGL context goes.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "system/hdr_way.h"

namespace beyond {

class HdrWindows final : public HdrWay {
public:
    HdrWindows();
    ~HdrWindows() override;

    // Whatever the display says: whether the driver has what it takes, and whether that works in this very OpenGL context.
    static bool is_possible();
    static bool fits_context();

    // It does not ask whether the display has HDR: without it the picture goes there as well, and everything brighter than white becomes white.
    bool open(SDL_Window* window, std::string& reason) override;
    void close() override;
    void let_go() override;
    // OpenGL's driver may have up to three pictures that wait for the display.
    int pictures_until_closed() const override { return 3; }
    bool is_open() const override;
    // The window has come to another display. That may be one without HDR, and it has another white in any case.
    bool is_outdated() const override;

    // It has the size of the window, and follows it.
    uint32_t begin() override;
    int width() const override;
    int height() const override;
    bool show() override;
    // It costs a copy, but nothing is drawn.
    bool show_again() override;
    // At a strip across the middle, as Direct3D has it.
    uint32_t look_back() override;

    void announce(const HdrDisplay&, float, float) override {}  // Windows wants to hear nothing of that, nobody would do anything with it
    const std::string& reason() const override { return reason_; }
    std::string description() const override;

    // For tests: what the display got last, its upper row first. Four numbers of 16 bits with a point for each pixel. Empty if that is not possible.
    std::vector<uint16_t> read();

private:
    struct Parts;
    bool finish(bool good);
    std::vector<uint16_t> read(int from, int rows);

    std::unique_ptr<Parts> parts_;
    std::string reason_;
};

}  // namespace beyond
