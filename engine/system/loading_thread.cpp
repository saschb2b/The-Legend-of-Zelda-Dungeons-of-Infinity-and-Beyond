#include <SDL_platform.h>
#if defined(_WIN32) || defined(__SWITCH__) || defined(__IPHONEOS__)

#include "system/loading_thread.h"

#include <algorithm>
#include <cstring>

namespace beyond {

namespace {

using System = Download::Connection::System;

constexpr size_t kMost = 4 * 1024 * 1024;  // bytes that wait to be taken
#if defined(__SWITCH__)
constexpr size_t kStack = 256 * 1024;  // what a thread gets by itself there is little for a network
#else
constexpr size_t kStack = 0;           // as much as usual
#endif

struct Locked {
    explicit Locked(SDL_mutex* of) : lock(of) { SDL_LockMutex(lock); }
    ~Locked() { SDL_UnlockMutex(lock); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
    SDL_mutex* const lock;
};

int run(void* argument) {
    const std::unique_ptr<std::shared_ptr<System>> system(static_cast<std::shared_ptr<System>*>(argument));
    (*system)->end(load(**system));
    return 0;
}

}  // namespace

// --- What the thread calls ------------------------------------------------------------------------------------------------------------

void System::say(const Answer& said) {
    const Locked locked(lock_);
    answer_ = said;
}

bool System::put(const uint8_t* bytes, size_t count) {
    const Locked locked(lock_);
    bytes_.insert(bytes_.end(), bytes, bytes + count);
    while (bytes_.size() - begin_ > kMost && !left_) SDL_CondWait(taken_, lock_);
    return !left_;
}

bool System::is_wanted() {
    const Locked locked(lock_);
    return !left_;
}

void System::end(Download::Problem reason) {
    const Locked locked(lock_);
    problem_ = reason;
    ended_ = true;
}

// --- What the game calls ---------------------------------------------------------------------------------------------------------------

size_t System::take(uint8_t* to, size_t most, Connection& connection) {
    const Locked locked(lock_);
    const size_t count = std::min(most, bytes_.size() - begin_);
    if (count > 0) memcpy(to, bytes_.data() + begin_, count);
    begin_ += count;
    if (begin_ == bytes_.size() || begin_ > kMost / 2) {
        bytes_.erase(bytes_.begin(), bytes_.begin() + static_cast<ptrdiff_t>(begin_));
        begin_ = 0;
        SDL_CondSignal(taken_);
    }
    connection.answer = answer_;
    connection.ended = ended_ && bytes_.empty();
    connection.problem = problem_;
    return count;
}

void System::leave() {
    const Locked locked(lock_);
    left_ = true;
    SDL_CondSignal(taken_);
}

Download::Connection::Connection() : system(std::make_shared<System>()) {}

Download::Connection::~Connection() {
    system->leave();
#if defined(__SWITCH__)
    SDL_WaitThread(system->thread, nullptr);  // the menu gets the memory of this program when it ends, so nothing of it may go on then
#endif
}

void Download::Connection::start(const Request& request) {
    system->request = request;
    auto* const shared = new std::shared_ptr<System>(system);
    system->thread = SDL_CreateThreadWithStackSize(run, "download", kStack, shared);
    if (system->thread) {
#if !defined(__SWITCH__)
        SDL_DetachThread(system->thread);
#endif
        return;
    }
    delete shared;
    ended = true;
    problem = Problem::kNoWay;
}

size_t Download::Connection::read(uint8_t* to, size_t most) { return system->take(to, most, *this); }

}  // namespace beyond

#endif
