// The dark in which the title begins, and in its middle the small light that waits there. A player whose game is on the device sees nothing else while it
// is opened: no picture of ours that the title would have to take away again. No script can run yet, so this one draws what NovaLoading.gml draws in the
// first steps of the title, which goes on with it as if it had been there from the beginning (NovaTitle_Init).
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "app/page_layout.h"
#include "app/page_letters.h"
#include "core/archive.h"
#include "draw/graphics.h"

namespace beyond {

class WaitingLight {
public:
    // Needs the window's OpenGL context, and the framebuffer that stands for the window has to be bound. The bytes of the pack have to stay until stop().
    // False with a reason if something is wrong with them or with OpenGL. `can_lose_context`: renew() may follow.
    bool start(Bytes pack, std::string& error, bool can_lose_context = false, const std::string& language = {});
    void stop();
    bool started() const { return started_; }
    // With a new context in place of one that was lost
    bool renew(std::string& error);

    // The framebuffer that stands for the window from now on. It has to be bound.
    void set_canvas(uint32_t framebuffer) { graphics_.set_window_framebuffer(framebuffer); }
    // Into the framebuffer that is bound, for the picture after so many steps, 60 in a second. After one second `word` comes and says what it waits for.
    // `game` is the part of the window that the title measures by (NovaTouch_Part). If somebody knows how much of that is there, from 0 to 1, a line grows out
    // of the light together with the word.
    void draw(Size window, const Area& game, int64_t steps, std::string_view word, double part = -1, std::string_view detail = {});

private:
    void draw_box(float left, float top, float right, float bottom, uint32_t colour);
    void draw_light(float opacity, float grown);
    void draw_track(float half, float opacity);
    void draw_shape(const float (&box)[4], float reach, float opacity, float thick, const float (&colour)[4]);
    void draw_word(std::string_view word, float opacity, float below, float scale, uint32_t colour);

    bool started_ = false;
    enum { kUnknown, kThere, kMissing } letters_are_ = kUnknown;  // only a start that takes its time needs them
    Archive archive_;
    std::string language_;
    Graphics graphics_;
    PageLetters letters_;
    std::string vertex_, fragment_;  // the texts of the shader, which have to stay
    int shader_ = -1;
    float x_ = 0, y_ = 0, unit_ = 1;  // the middle of the window, and how many pixels a unit of our pages has
    float line_ = 0;                  // so much of the line is there
    int64_t drawn_at_ = 0;            // the step of the last picture
};

}  // namespace beyond
