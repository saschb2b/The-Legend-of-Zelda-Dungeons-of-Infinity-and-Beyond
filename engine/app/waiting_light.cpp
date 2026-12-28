#include "app/waiting_light.h"

#include <algorithm>
#include <cmath>

#include "core/log.h"
#include "system/window.h"

namespace beyond {

namespace {

constexpr float kGold[4] = {0xf8 / 255.0f, 0xd0 / 255.0f, 0x60 / 255.0f, 0.6f};  // NovaGold, and the strength of the glow around it
constexpr uint32_t kQuiet = 0xcec6ce;                                            // NovaQuiet. The lowest byte is red
constexpr uint32_t kBlack = 0xff000000, kWhite = 0xffffffff;

// NovaTitle_Smooth
float smooth(float from, float to, float at) {
    const float part = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

}  // namespace

bool WaitingLight::start(Bytes pack, std::string& error, bool can_lose_context, const std::string& language) {
    language_ = language;
    if (can_lose_context) graphics_.keep_copies();
    started_ = archive_.open(pack, error) && graphics_.start(Window::find_function, error);
    if (!started_) return false;
    vertex_ = read_shader(archive_, "shd_NovaLight", true);
    fragment_ = read_shader(archive_, "shd_NovaLight", false);
    shader_ = graphics_.add_shader("shd_NovaLight", vertex_, fragment_);
    graphics_.suspend();
    return true;
}

void WaitingLight::stop() {
    if (!started_) return;
    graphics_.resume();
    graphics_.stop();
    *this = {};
}

bool WaitingLight::renew(std::string& error) {
    if (!started_) return true;
    const bool is_there = graphics_.renew(Window::find_function, error);
    if (is_there) graphics_.suspend();
    return is_there;
}

// As NovaTitle_Draw has it at the same step.
void WaitingLight::draw(Size window, const Area& game, int64_t steps, std::string_view word) {
    constexpr float kBreath = 170, kTurn = 6.2831853f;
    const float waited = static_cast<float>(steps), wide = static_cast<float>(window.width), high = static_cast<float>(window.height);
    graphics_.resume();
    graphics_.set_window(window.width, window.height);
    graphics_.set_filter(true);
    x_ = wide / 2, y_ = high / 2;
    unit_ = std::min(static_cast<float>(game.width) / 400, static_cast<float>(game.height) / 300);
    draw_box(0, 0, wide, high, kBlack);
    if (graphics_.shader_works(shader_)) draw_light(0.75f + 0.25f * std::cos(waited * kTurn / kBreath));
    if (waited > 60) draw_word(word, 0.8f * smooth(60, 120, waited));
    graphics_.suspend();
}

void WaitingLight::draw_box(float left, float top, float right, float bottom, uint32_t colour) {
    const Graphics::Plain plain = graphics_.plain();
    Vertex* const corners = graphics_.quads(1, plain.texture);
    corners[0] = {left, top, colour, plain.u, plain.v};
    corners[1] = {right, top, colour, plain.u, plain.v};
    corners[2] = {right, bottom, colour, plain.u, plain.v};
    corners[3] = {left, bottom, colour, plain.u, plain.v};
}

// NovaLoading_DrawLight
void WaitingLight::draw_light(float opacity) {
    const float half = 3 * unit_, reach = 8 * unit_;
    const float box[4] = {x_ - half, y_ - half, x_ + half, y_ + half}, scale = 1, look[4] = {unit_, opacity, 0, 0};
    graphics_.set_shader(shader_);
    graphics_.set_uniform(graphics_.find_uniform(shader_, "u_Box"), box, 4);
    graphics_.set_uniform(graphics_.find_uniform(shader_, "u_Scale"), &scale, 1);
    graphics_.set_uniform(graphics_.find_uniform(shader_, "u_Look"), look, 4);
    graphics_.set_uniform(graphics_.find_uniform(shader_, "u_Colour"), kGold, 3);
    graphics_.set_uniform(graphics_.find_uniform(shader_, "u_Glow"), kGold, 4);
    draw_box(x_ - reach, y_ - reach, x_ + reach, y_ + reach, kWhite);
    graphics_.set_shader(-1);
}

// NovaLoading_DrawWord
void WaitingLight::draw_word(std::string_view word, float opacity) {
    if (letters_are_ == kUnknown) {
        std::string error;
        letters_are_ = letters_.start(graphics_, archive_, error, language_) ? kThere : kMissing;
        if (letters_are_ == kMissing) log_line("beyond: the first page has no text: %s", error.c_str());
    }
    if (letters_are_ == kMissing) return;
    const float size = 0.95f * unit_, half = static_cast<float>(letters_.width(word)) * size / 2;
    letters_.write(graphics_, std::nearbyint(x_ - half), std::nearbyint(y_ + 14 * unit_), word, size, kQuiet, opacity);
}

}  // namespace beyond
