// The first thing that a player sees who has not played yet: our title above the place where every adventure begins, and below it what happens while the
// original game is loading (app/first_start.h). The same page without the text stands there while the game is being opened, and covers its first
// pictures. Later starts only have it if there is something to say (app/opening.h). No script can run yet, so it draws by itself, with the pictures, letters and shaders that lie in the pack for our other pages.
//
//   page.start(pack, error);
//   page.show(text);                                 as often as the text changes, only if there is something to say
//   page.draw(window, safe, now);                    in every picture
//   page.finish(); … draw … while (!page.settled())  the bar runs to its end, and the text goes
//   page.draw(window, safe, now, darkness, name);    over the first pictures of the game, whose title goes on where the page ends
//   page.stop();
#pragma once

#include <string>
#include <vector>

#include "app/first_start.h"
#include "app/page_layout.h"
#include "app/page_letters.h"
#include "core/archive.h"
#include "core/png.h"
#include "draw/graphics.h"

namespace beyond {

class FirstPage {
public:
    // Needs the window's OpenGL context, and the framebuffer that stands for the window has to be bound. The bytes of the pack have to
    // stay until stop(). False with a reason if something is wrong with them or with OpenGL.
    // `can_lose_context`: renew() may follow.
    bool start(Bytes pack, std::string& error, bool can_lose_context = false, const std::string& language = {});
    void stop();
    bool started() const { return started_; }
    // With a new context in place of one that was lost
    bool renew(std::string& error);

    void show(const FirstStart::Page& text);
    void finish() { finishes_ = true; }
    // Whether nothing but the title is left, and nothing moves to its end any more.
    bool settled() const { return !shown_ || (finishes_ && text_part_ <= 0 && flash_ <= 0); }

    // The framebuffer that stands for the window from now on. It has to be bound.
    void set_canvas(uint32_t framebuffer) { graphics_.set_window_framebuffer(framebuffer); }
    // Into the framebuffer that is bound. `safe` is the part of the window that no notch covers, `now` seconds of any clock. `darkness` from 0 to 1 is how
    // dark the place is behind the name, and the text goes with it. With 1 there is only the name over whatever was there before, and `name` says how much of
    // that is left.
    void draw(Size window, const Area& safe, double now, float darkness = 0, float name = 1);

private:
    // One of the two pictures. It is kept as it was, because every size of the window needs another texture.
    struct Picture {
        Pixels pixels;
        int texture = 0;
    };

    bool read_picture(const char* name, Picture& picture, std::string& error);
    bool start_text();
    void fit(Picture& picture, int width, int height);
    void move(double seconds);

    void draw_quad(int texture, float left, float top, float right, float bottom, uint32_t colour = 0xffffffff);
    void draw_scene(double now);
    void draw_drops(double now, Size window);
    void draw_shade(float top, float bottom, float upper, float lower);
    void draw_glass(const Area& box, const struct Glass& glass, float opacity);
    void draw_text(float part);
    void draw_spark(double now);

    bool started_ = false, has_text_ = false;  // the second: whether letters and shaders are there
    Archive archive_;
    std::string language_;
    Graphics graphics_;
    Picture scene_, title_;
    int light_ = 0;                            // a texture: white, softer and softer from its middle
    Size window_;
    Area safe_;
    PageLayout layout_;

    PageLetters letters_;
    std::string panel_texts_[2], spark_texts_[2];
    int panel_ = -1, spark_ = -1;              // shaders
    int panel_box_ = -1, panel_scale_ = -1, panel_look_ = -1, panel_glass_ = -1, panel_line_ = -1, panel_shape_ = -1, panel_shade_ = -1;

    FirstStart::Page text_;
    bool shown_ = false, finishes_ = false;
    double last_ = -1;                         // when it was drawn
    // What moves, all from 0 to 1.
    float progress_ = 0, text_part_ = 0, spark_part_ = 0, flash_ = 0;
};

}  // namespace beyond
