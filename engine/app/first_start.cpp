#include "app/first_start.h"

#include <algorithm>
#include <utility>

#include "app/statistics_words.h"

namespace beyond {

namespace {

constexpr double kPauses[] = {1, 2, 4};  // seconds. After these tries the page says what is wrong
constexpr double kLater = 10;            // from then on it tries by itself so often, for networks that come
constexpr uint64_t kFair = 1024 * 1024;  // bytes. A connection that brought as many was a good one
constexpr double kNever = 1e300;

std::string megabytes(uint64_t bytes) { return std::to_string((bytes + 512 * 1024) >> 20); }

}  // namespace

// What was wrong stays on the page until something arrives, because most tries that nobody asked for change nothing.
FirstStart::Do FirstStart::next(double now) {
    if (loads_ || now < next_at_) return kNothing;
    loads_ = true;
    if (next_ == kBegin) count_ = 0;
    first_ = count_;
    return next_;
}

FirstStart::Page FirstStart::page() const {
    Page page;
    page.progress = all_ > 0 ? std::min(1.0, static_cast<double>(count_) / static_cast<double>(all_)) : 0;
    page.stands = !problem_.empty();
    if (page.stands) {
        page.line = problem_;
        page.detail = help_;
        return page;
    }
    page.line = source_ == kNetwork ? "Loading the original game" : "Unpacking the original game";
    if (!pause_.empty()) page.detail = pause_;
    else if (all_ > 0) page.detail = megabytes(count_) + " of " + megabytes(all_) + " MB";
    return page;
}

void FirstStart::arrived(uint64_t count, uint64_t of) {
    all_ = of;
    if (count <= count_) return;
    count_ = count;
    problem_.clear(), help_.clear(), pause_.clear();
    if (count_ >= first_ + kFair) tries_ = 0;
}

void FirstStart::broke_off(Download::Problem problem, double now) {
    using Problem = Download::Problem;
    loads_ = false;
    trouble_ = word_of(problem);
    next_ = count_ > 0 ? kContinue : kBegin;
    if (problem == Problem::kCertificate && needs_certificate_) {  // the page says nothing of it
        needs_certificate_ = false;
        next_at_ = now;
        return;
    }
    if (problem_.empty() && problem != Problem::kNoWay && tries_ < static_cast<int>(std::size(kPauses))) {
        next_at_ = now + kPauses[tries_++];
        pause_ = problem == Problem::kNoNetwork ? "Waiting for the network" : "Waiting for the server";
        return;
    }
    next_at_ = now + kLater;
    switch (problem) {
        case Problem::kNoNetwork: return stand("There is no network.", "Connect this device. " + any_button("tries again."));
        case Problem::kNotThere: return stand("The server does not have the game at the moment.", any_button("tries again."));
        case Problem::kBrokenOff:
            return stand("The connection broke off.", any_button(count_ > kFair ? "goes on from " + megabytes(count_) + " MB." : "tries again."));
        case Problem::kNoWay:
            next_at_ = kNever;
            return stand("This device cannot load the game by itself.",
                         "Put zeldadoi.zip from PortMaster into " + words_.folder + ". " + any_button("goes on."));
        default: return stand("The server does not answer.", any_button("tries again."));
    }
}

void FirstStart::failed(Failure failure, double now, const std::string& reason, uint64_t free) {
    loads_ = false;
    next_ = kBegin;
    next_at_ = kNever;
    constexpr const char* kWords[] = {"space", "writing", "wrong-file", "busy"};
    trouble_ = kWords[static_cast<int>(failure)];
    switch (failure) {
        case Failure::kNoSpace:
            return stand("There is no space left.", "The game needs 100 MB, " + megabytes(free) + " are free. " + any_button("tries again."));
        case Failure::kNoWriting:
            return stand("The game cannot be stored.", words_.folder + ": " + reason + ". " + any_button("tries again."));
        case Failure::kBusy:
            next_at_ = now + 1;
            return stand("Another window is loading the game.", "This one goes on when it is there.");
        case Failure::kWrongFile: break;
    }
    if (source_ == kNetwork) return stand("What came is not the right file.", any_button("loads it again."));
    stand("zeldadoi.zip is damaged or another version.", any_button("loads the game from the network."));
}

// The short pause shows that the button was heard, also if the next try fails at once.
void FirstStart::pressed(double now) {
    if (problem_.empty() || loads_) return;
    problem_.clear(), help_.clear();
    pause_ = "Trying again";
    next_at_ = now + 0.6;
}

void FirstStart::stand(std::string problem, std::string help) {
    problem_ = std::move(problem);
    help_ = std::move(help);
    pause_.clear();
}

std::string FirstStart::any_button(const std::string& does) const { return (words_.fingers ? "A tap " : "Any button ") + does; }

}  // namespace beyond
