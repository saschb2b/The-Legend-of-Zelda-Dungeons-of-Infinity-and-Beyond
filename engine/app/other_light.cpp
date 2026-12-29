// The part of Play that goes over to pictures with light that is brighter than white, in the first OpenGL context that can have it (new_context.cpp).
//
// The view has shaders of its own for that, and a driver that has never seen them needs its time. So those for ordinary light are left out in the new context,
// because nobody draws with them any more. The others are made in portions, and then the first picture is drawn in portions as well, where nobody sees it: some
// drivers only end their work on a shader there (draw/portions.cpp).
#include <utility>

#include "app/play.h"
#include "library/engine.h"

namespace beyond {

// This context is the first that can have HDR. From now on the view draws with other shaders, and nobody needs those of before.
void Play::change_light(uint32_t framebuffer, bool is_bright) {
    if (!begun_) return;
    set_canvas(framebuffer, is_bright);
    const ShaderSet& shaders = engine_->hd_view.shaders();
    if ((!engine_->hd_view.on() && !engine_->vista.is_open()) || !shaders.is_asked() || !shaders.has_other_light()) return;
    drawing_.graphics.not_again(shaders.of_other_light());
    changes_light_ = !program_->options.counted();  // A test waits for whatever is missing when it draws.
}

bool Play::prepare_again() {
    resume();
    const bool makes = drawing_.graphics.prepare_again() || (changes_light_ && work_on_shaders());
    suspend();
    return makes || (changes_light_ && draw_aside());
}

// The first picture with that light, on a canvas that nobody sees. False when all of it is drawn: from then on every shader is ready.
bool Play::draw_aside() {
    constexpr double kPortion = 0.025;  // seconds
    Graphics& graphics = drawing_.graphics;
    resume();
    if (!aside_) {
        ShaderSet& shaders = engine_->hd_view.shaders();
        if (shaders.has_other_light()) shaders.choose(shaders.quality());  // now, because the canvases of this picture go by it
        aside_ = graphics.add_surface(program_->window.whole_width(), program_->window.whole_height());
        graphics.set_bright(aside_, true);
        graphics.hold_back();
        const uint32_t canvas = std::exchange(canvas_, graphics.open_gl_framebuffer(aside_));
        waits_ = true;  // It belongs to no step, so the game must not notice.
        draw();
        waits_ = false;
        canvas_ = canvas;
        resume();
        graphics.end_holding();
        of_aside_ = graphics.count_held();
    }
    graphics.set_window_framebuffer(graphics.open_gl_framebuffer(aside_));
    const bool goes_on = graphics.send_portion(kPortion);
    graphics.set_window_framebuffer(canvas_);
    if (!goes_on) {
        graphics.remove_texture(aside_);
        aside_ = 0;
        changes_light_ = false;
    }
    suspend();
    return goes_on;
}

// How much of that is there, from 0 to 1. The first picture took nearly as long as the shaders where anybody has seen it.
double Play::made() const {
    constexpr double kOfShaders = 0.55;
    if (!changes_light_) return 0;
    const double drawn = aside_ && of_aside_ > 0 ? 1 - static_cast<double>(drawing_.graphics.count_held()) / static_cast<double>(of_aside_) : 0;
    return kOfShaders * engine_->hd_view.shaders().share() + (1 - kOfShaders) * drawn;
}

}  // namespace beyond
