#include "app/opening.h"

#include <algorithm>

#include "core/log.h"
#include "system/files.h"
#include "system/real_files.h"

namespace beyond {

namespace {

// Steps of the game. Its title stays dark for more than all of them, so nobody sees where one ends and the other begins.
constexpr int kStands = 6, kDarkens = 28, kClears = 10;

Size size_of(const Window& window) { return {window.whole_width(), window.whole_height()}; }

// What no notch covers.
Area safe_part(Window& window) {
    const TouchScreen& screen = window.touch_screen();
    return {screen.left, screen.top, window.whole_width() - screen.left - screen.right, window.whole_height() - screen.top - screen.bottom};
}

}  // namespace

void Opening::start(Bytes pack, const Arrival::Request& request, bool can_lose_context) {
    std::string error;
    request_ = request;
    goes_on_ = true;
    if (!page_.start(pack, error, can_lose_context)) log_line("there is no first page: %s", error.c_str());
    if (!Arrival::is_there(request)) arrival_.emplace(request);
}

void Opening::stop() {
    if (arrival_) story_ = arrival_->story();
    arrival_.reset();
    page_.stop();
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

void Opening::draw(Window& window, double now) {
    const Size size = size_of(window);
    pictures_ = size.width == window_.width && size.height == window_.height ? pictures_ + 1 : 1;
    window_ = size;
    if (page_.started()) page_.draw(size, safe_part(window), now);
}

// In the browser the page stands while the game is opened, and its first picture may still be on the way to the display then. So there are a
// few of them first. Some systems give a window its real size only after a moment, too.
bool Opening::ready() const {
    constexpr int kSame = 3;
    return !arrival_ && !failed_ && (!page_.started() || (page_.settled() && pictures_ >= kSame));
}

void Opening::failed(const std::string& reason) {
    if (Arrival::is_there(request_) && !Arrival::is_right(request_)) {
        log_line("%s is damaged and has to be loaded again", Files::kPackage);
        remove_file(request_.folder + "/" + Files::kPackage);
        arrival_.emplace(request_);
        return;
    }
    failed_ = true;
    page_.show({"The game cannot begin.", reason + ". Any button ends the program.", -1, true});
}

void Opening::refuse(const char* what, const char* help) {
    log_line("%s", what);
    arrival_.reset();
    failed_ = true;
    page_.show({what, help, -1, true});
}

void Opening::cover(Window& window, double now, int64_t step) {
    const float dark = static_cast<float>(step - kStands) / kDarkens, clear = static_cast<float>(step - kStands - kDarkens) / kClears;
    if (dark < 1) page_.draw(size_of(window), safe_part(window), now, std::max(0.0f, dark));
    else if (clear < 1) page_.draw_dark(size_of(window), 1 - clear);
    else page_.stop();
}

}  // namespace beyond
