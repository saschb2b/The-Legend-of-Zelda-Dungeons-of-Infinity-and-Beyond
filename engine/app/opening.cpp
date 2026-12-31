#include "app/opening.h"

#include <algorithm>
#include <cmath>

#include "core/log.h"
#include "language/keys.h"
#include "system/files.h"
#include "system/real_files.h"

namespace beyond {

namespace {

// Steps of the game. Its title is dark for at least all of them, but for the light or the name, so nobody sees where one ends and the other begins. The
// light only stands: from the second step on the title draws the same.
constexpr int kStands = 6, kDarkens = 28, kClears = 10;

Size size_of(const Window& window) { return {window.whole_width(), window.whole_height()}; }

// What no notch covers.
Area safe_part(Window& window) {
    const TouchScreen& screen = window.touch_screen();
    return {screen.left, screen.top, window.whole_width() - screen.left - screen.right, window.whole_height() - screen.top - screen.bottom};
}

// What the buttons of a touch screen leave to the game.
Area game_part(const Window& window, const TouchControls& touch) {
    const TouchControls::Part part = touch.part();
    return touch.shown() ? Area{part.x, part.y, part.width, part.height} : Area{0, 0, window.whole_width(), window.whole_height()};
}

}  // namespace

void Opening::start(Bytes pack, const Texts& texts, const Arrival::Request& request, bool can_lose_context) {
    pack_ = pack;
    texts_ = &texts;
    can_lose_context_ = can_lose_context;
    request_ = request;
    goes_on_ = true;
    is_quiet_ = Arrival::is_there(request);
#if defined(BEYOND_XBOX)
    if (!is_quiet_) failed({});
#else
    if (!is_quiet_) arrival_.emplace(texts, request);
#endif
}

void Opening::stop() {
    if (arrival_) story_ = arrival_->story();
    arrival_.reset();
    page_.stop();
    light_.stop();
}

void Opening::work(double seconds) {
    if (!arrival_) return;
    const bool there = !arrival_->work(seconds);
    page_.show(arrival_->page());
    if (!there) return;
    story_ = arrival_->story();
    arrival_.reset();
    page_.finish();
}

bool Opening::step(const Input& input) {
    if (input.back_pressed() || (failed_ && input.anything_pressed())) return false;
    if (arrival_ && input.anything_pressed()) arrival_->press();
    return true;
}

void Opening::draw(Window& window, const Input& input, uint32_t canvas, double now) {
    const Size size = size_of(window);
    pictures_ = size.width == window_.width && size.height == window_.height ? pictures_ + 1 : 1;
    window_ = size;
    std::string error;
    if (!is_quiet_) light_.stop();
    if (!draws() && !is_missing_) {
        is_missing_ = is_quiet_ ? !light_.start(pack_, error, can_lose_context_, texts_->language()) : !page_.start(pack_, error, can_lose_context_, texts_->language());
        if (is_missing_) log_line("there is no first page: %s", error.c_str());
        lit_ = now;
    }
    if (page_.started()) say_what_goes_on(now), draw_page(window, canvas, now);
    if (light_.started()) draw_light(window, input, canvas, now);
}

// The bar has run to its end, and the game is not there yet: it is read, and the driver makes its shaders. If that takes a moment the page says so.
void Opening::say_what_goes_on(double now) {
    constexpr double kMoment = 1;  // seconds
    if (is_preparing_) return;
    if (arrival_ || failed_ || !page_.settled() || silent_ == 0) silent_ = now;
    is_preparing_ = now - silent_ > kMoment;
    if (is_preparing_) page_.show({texts_->say(text::start_prepares), texts_->say(text::start_prepares_help), -1});
}

void Opening::draw_page(Window& window, uint32_t canvas, double now, float darkness, float name) {
    page_.set_canvas(canvas);
    page_.draw(size_of(window), safe_part(window), now, darkness, name);
}

void Opening::draw_light(const Window& window, const Input& input, uint32_t canvas, double now) {
    const int64_t steps = waited(now);
    light_.set_canvas(canvas);
    if (steps >= 120) light_.draw(size_of(window), game_part(window, input.touch), steps, texts_->say(text::start_prepares), -1, texts_->say(text::start_prepares_help));
    else light_.draw(size_of(window), game_part(window, input.touch), steps, texts_->say(text::start_wait));
}

int64_t Opening::waited(double now) const { return light_.started() ? std::llround((now - lit_) * 60) : 0; }

// In the browser the page stands while the game is opened, and its first picture may still be on the way to the display then. So there are a
// few of them first. Some systems give a window its real size only after a moment, too.
bool Opening::ready() const {
    constexpr int kSame = 3;
    return !arrival_ && !failed_ && (is_missing_ || ((page_.settled() || is_preparing_) && pictures_ >= kSame));
}

void Opening::failed(const std::string& reason) {
    is_quiet_ = is_preparing_ = false;
#if defined(BEYOND_XBOX)
    // The player supplies the file. Leave even a damaged copy in place.
    if (!Arrival::is_there(request_) || !Arrival::is_right(request_)) {
        failed_ = true;
        page_.show({texts_->say(text::start_missing_media), texts_->say(text::start_xbox_help), -1, true, texts_->say(text::start_button_ends)});
        return;
    }
#else
    if (Arrival::is_there(request_) && !Arrival::is_right(request_)) {
        log_line("%s is damaged and has to be loaded again", Files::kPackage);
        remove_file(request_.folder + "/" + Files::kPackage);
        arrival_.emplace(*texts_, request_);
        return;
    }
#endif
    failed_ = true;
    const int ends = request_.fingers ? text::start_tap_ends : text::start_button_ends;
    page_.show({texts_->say(text::start_cannot_begin), reason + ".", -1, true, texts_->say(ends)});
}

void Opening::refuse(int what, int help) {
    log_line("%s", Texts::english(what).text.c_str());
    arrival_.reset();
    is_quiet_ = false;
    failed_ = true;
    page_.show({texts_->say(what), texts_->say(help), -1, true});
}

void Opening::cover(Window& window, const Input& input, uint32_t canvas, double now, int64_t step) {
    if (light_.started()) return step < kStands ? draw_light(window, input, canvas, now) : light_.stop();
    if (step == 0) say_what_goes_on(now);  // before the first one
    const float dark = static_cast<float>(step - kStands) / kDarkens, clear = static_cast<float>(step - kStands - kDarkens) / kClears;
    if (clear < 1) draw_page(window, canvas, now, std::clamp(dark, 0.0f, 1.0f), 1 - std::max(0.0f, clear));
    else page_.stop();
}

}  // namespace beyond
