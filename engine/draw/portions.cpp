// The part of Graphics that sends a picture in portions.
//
// From hold_back() to end_holding() every submit() puts its commands at the end of a queue, in the order in which they would have gone, with copies of all
// lists that belong to them. send_portion() goes on with that queue. What somebody removes in the meantime stays until the queue is empty, and no new surface
// gets the place of one that may still be needed there.
#include <algorithm>
#include <limits>

#include "draw/graphics.h"

namespace beyond {

void Graphics::hold_back() {
    submit();
    holds_back_ = true;
}

void Graphics::end_holding() {
    submit();
    holds_back_ = false;
}

// In place of send_passes(). Recordings may still need the present lists.
void Graphics::hold_passes() {
    order_passes();
    LeftOut& lists = held_.emplace_back().lists;
    for (const int first : order_) {
        for (int number = first; number >= 0; number = passes_[index(number)].next) put_aside(passes_[index(number)], lists);
    }
    lists.used = used_;
    lists.vertices.assign(vertices_.begin(), vertices_.begin() + static_cast<ptrdiff_t>(used_));
    lists.matrices = matrices_;
    lists.uniform_values = uniform_values_;
    lists.uniform_places = uniform_places_;
}

bool Graphics::send_portion(double seconds) {
    const Stopwatch::Lap lap(driver_time);
    looks_.last = Stopwatch::now();
    const double until = looks_.last + seconds;
    do {
        if (!held_.empty() && !send_held(held_.front(), until)) held_.pop_front();
    } while (!held_.empty() && Stopwatch::now() < until);
    if (!keeps_removed()) delete_removed(later_.begin());
    return !held_.empty();
}

void Graphics::send_held() {
    if (!held_.empty()) send_portion(std::numeric_limits<double>::infinity());
}

size_t Graphics::count_held() const {
    size_t count = 0;
    for (const Held& part : held_) count += part.lists.commands.size() - part.next;
    return count;
}

// As many of these as there is time for. False if that was the last one.
bool Graphics::send_held(Held& from, double until) {
#if !defined(BEYOND_SDL_FLAT)
    if (!from.buffer && from.lists.used > 0) {
        gl_.GenBuffers(1, &from.buffer);
        gl_.BindBuffer(gl::kArrayBuffer, from.buffer);
        gl_.BufferData(gl::kArrayBuffer, static_cast<ptrdiff_t>(from.lists.used * sizeof(Vertex)), from.lists.vertices.data(), gl::kStaticDraw);
    }
#endif
    const uint32_t number = begin_older(), buffer = std::exchange(buffers_[buffer_], from.buffer);
    exchange_lists(from.lists);
    do {
        const Command& command = commands_[from.next++];
        looks_.missing += is_new(command);
        send(command);
#if !defined(BEYOND_SDL_FLAT)
        if (looks_.missing >= looks_.after) wait_for(command);
#endif
    } while (from.next < commands_.size() && Stopwatch::now() < until);
    const bool goes_on = from.next < commands_.size();
    exchange_lists(from.lists);
    buffers_[buffer_] = buffer;
    submits_ = number;
    if (!goes_on && from.buffer) delete_buffer(from.buffer);
    return goes_on;
}

// Until the graphics chip has drawn this one, whose target is still bound: some drivers do their work on the side, and the clock does not see it. The chip of
// a phone has to stop in the middle of its picture for that. So where new kinds of drawing take no longer than others only every fourth is waited for.
void Graphics::wait_for(const Command& command) {
    constexpr double kLong = 0.005;  // seconds
    constexpr int kMostAtOnce = 4;
    uint8_t pixel[4];
    textures_[index(command.state.target)].bright ? gl_.read_bright(0, 0, 1, 1, pixel) : gl_.read(0, 0, 1, 1, pixel);
    const double now = Stopwatch::now();
    looks_.after = now - looks_.last > kLong ? 1 : std::min(2 * looks_.after, kMostAtOnce);
    looks_.last = now;
    looks_.missing = 0;
}

// Whether something that is held back draws on this one or with it. `but_empties`: more than that it empties it.
bool Graphics::is_held(size_t slot, bool but_empties) const {
    const int number = static_cast<int>(slot);
    const auto needs = [&](const Command& command) {
        const State& state = command.state;
        if (state.target == number) return !but_empties || command.kind != Command::kClear;
        return slot != 0 && command.kind != Command::kClear && std::find(std::begin(state.textures), std::end(state.textures), number) != std::end(state.textures);
    };
    return std::any_of(held_.begin(), held_.end(), [&](const Held& part) {
        return std::any_of(part.lists.commands.begin() + static_cast<ptrdiff_t>(part.next), part.lists.commands.end(), needs);
    });
}

// Before this texture gets other pixels, or somebody reads them
void Graphics::submit_for(size_t slot) {
    submit();
    if (is_held(slot)) send_held();
}

// Before this surface gets new pixels. If all that is held back only empties it, that can come later as well: the new ones are emptied after it. So one that was
// just made for this picture does not bring all of it at once.
void Graphics::submit_drawn(size_t slot) {
    submit();
    if (is_held(slot, true)) send_held();
}

}  // namespace beyond
