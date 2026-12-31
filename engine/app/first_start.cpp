#include "app/first_start.h"

#include <algorithm>
#include <utility>

#include "app/statistics_words.h"
#include "language/keys.h"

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
        page.line = texts_->say(problem_);
        page.detail = texts_->say(help_);
        page.does = texts_->say(does_);
        return page;
    }
    page.line = texts_->say(source_ == kNetwork ? text::start_loading : text::start_unpacking);
    if (!pause_.empty()) page.detail = texts_->say(pause_);
    else if (all_ > 0) page.detail = texts_->say(text::start_amount, {{value::loaded, megabytes(count_)}, {value::all, megabytes(all_)}});
    return page;
}

void FirstStart::show_folder() {
    if (source_ == kNetwork) problem_ = {text::start_missing_media};
#if defined(BEYOND_XBOX)
    help_ = {text::start_xbox_help};
#else
    help_ = {text::start_no_way_help, {{value::folder, words_.folder}}};
#endif
}

void FirstStart::wait_for_package(bool damaged) {
    loads_ = false;
    source_ = kFile;
    next_ = kBegin;
    next_at_ = kNever;
    stand_until_again(damaged ? text::start_wrong_package : text::start_missing_media, {text::start_no_way_help, {{value::folder, words_.folder}}});
}

void FirstStart::arrived(uint64_t count, uint64_t of) {
    all_ = of;
    if (count <= count_) return;
    count_ = count;
    problem_ = help_ = does_ = pause_ = {};
    if (count_ >= first_ + kFair) tries_ = 0;
}

void FirstStart::broke_off(Download::Problem problem, double now) {
    using Problem = Download::Problem;
    loads_ = false;
    trouble_ = word_of(problem);
    next_ = count_ > 0 ? kContinue : kBegin;
#if !defined(BEYOND_XBOX)
    if (problem == Problem::kCertificate && needs_certificate_) {  // the page says nothing of it
        needs_certificate_ = false;
        next_at_ = now;
        return;
    }
#endif
    if (problem_.empty() && problem != Problem::kNoWay && tries_ < static_cast<int>(std::size(kPauses))) {
        next_at_ = now + kPauses[tries_++];
        pause_ = {problem == Problem::kNoNetwork ? text::start_waits_for_network : text::start_waits_for_server};
        return;
    }
    next_at_ = now + kLater;
    switch (problem) {
        case Problem::kNoNetwork: return stand_until_again(text::start_no_network, {text::start_no_network_help});
        case Problem::kNotThere: return stand_until_again(text::start_not_there);
        case Problem::kBrokenOff:
            if (count_ <= kFair) return stand_until_again(text::start_broke_off);
            return stand(text::start_broke_off, text::start_button_goes_on_from, text::start_tap_goes_on_from, {}, {{value::loaded, megabytes(count_)}});
        case Problem::kNoWay:
            next_at_ = kNever;
#if defined(BEYOND_XBOX)
            return stand(text::start_no_way, text::start_button_goes_on, text::start_tap_goes_on, {text::start_xbox_help});
#else
            return stand(text::start_no_way, text::start_button_goes_on, text::start_tap_goes_on, {text::start_no_way_help, {{value::folder, words_.folder}}});
#endif
        default: return stand_until_again(text::start_no_answer);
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
            return stand_until_again(text::start_no_space, {text::start_no_space_help, {{value::free, megabytes(free)}}});
        case Failure::kNoWriting:
            return stand_until_again(text::start_no_writing, {text::start_no_writing_help, {{value::folder, words_.folder}, {value::reason, reason}}});
        case Failure::kBusy:
            next_at_ = now + 1;
            return stand(text::start_busy, -1, -1, {text::start_busy_help});
        case Failure::kWrongFile: break;
    }
    if (source_ == kNetwork) return stand(text::start_wrong_file, text::start_button_loads_again, text::start_tap_loads_again);
    stand(text::start_wrong_package, text::start_button_loads_from_network, text::start_tap_loads_from_network);
}

// The short pause shows that the button was heard, also if the next try fails at once.
void FirstStart::pressed(double now) {
    if (problem_.empty() || loads_) return;
    problem_ = help_ = does_ = {};
    pause_ = {text::start_tries_again};
    next_at_ = now + 0.6;
}

void FirstStart::stand(int problem, int button, int tap, Sentence help, std::vector<Sentence::Given> given) {
    problem_ = {problem};
    help_ = std::move(help);
    does_ = {words_.fingers ? tap : button, std::move(given)};
    pause_ = {};
}

void FirstStart::stand_until_again(int problem, Sentence help) {
    stand(problem, text::start_button_tries_again, text::start_tap_tries_again, std::move(help));
}

}  // namespace beyond
