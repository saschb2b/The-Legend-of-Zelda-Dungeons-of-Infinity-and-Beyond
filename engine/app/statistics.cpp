#include "app/statistics.h"

#include <chrono>
#include <utility>
#include <vector>

#include "app/statistics_words.h"
#include "app/version.h"
#include "core/log.h"
#include "library/options.h"
#include "system/clock.h"
#include "system/platform.h"
#include "system/program.h"
#include "system/real_files.h"

namespace beyond {

std::string Statistics::address_of(const Options& options) {
    const std::string refused = environment("DO_NOT_TRACK"), wanted = environment("BEYOND_STATISTICS");
    if ((!refused.empty() && refused != "0") || !can_send()) return {};
    if (!wanted.empty()) return can_be_loaded(wanted) ? wanted : std::string();
    const bool tried = options.benchmark || options.counted() || options.scripted || options.touched || options.hidden || options.seeded || options.time ||
                       options.count || !options.fingers.empty() || !options.second.empty() || !options.second_sticks.empty() || !options.third.empty() || !options.fourth.empty() || !options.keys.empty() || !options.mouse.empty() || !options.changes.empty() ||
                       !options.shots.empty() || !options.film.file.empty();
    const bool by_player = kCalledByDisplay ? host_of_page() == "saschb2b.github.io" : !options.log.empty();
    return by_player && !tried && std::string_view(version()) != "dev" ? kAddress : std::string();
}

void Statistics::start(Request request) {
    request_ = std::move(request);
    if (!can()) return;
    queue_ = StatisticsQueue(request_.sender);
    std::vector<uint8_t> file;
    if (!request_.file.empty() && read_file(request_.file, file)) queue_.read({reinterpret_cast<const char*>(file.data()), file.size()}, request_.before);
}

void Statistics::work(AboutProgram& about, const std::string& view, double now) {
    // Nothing is told of a benchmark, and no message may take a part of what it measures.
    if (!can() || about.journey.is_on) return;
    last_ = now;
    hear(about, now);
    view_ = view_in_short(view);
    const bool calm = about.pace.shows_page();
    if (sends_) take_answer(now);
    else if (queue_.is_due(now, calm)) send(now);
    // On a page nobody sees that a slow card takes a moment, and in a new place the first picture is late anyway.
    constexpr double kOften = 30;
    if (!std::exchange(arrived_, false) && (!calm || (!changed_ && now - kept_at_ < kOften))) return;
    write_will(about.pace, now);
    keep(now);
}

// Many handhelds end a program without telling it. Then the next start says how it went here.
void Statistics::write_will(const Pace& pace, double now) {
    if (place_.empty()) return;
    queue_.set_will({place_, "pace", describe_stay(pace.stay())}, {place_, "cut", "{\"minutes\":" + std::to_string(minutes_in_steps(pace.played())) + "}"}, view_, now);
}

void Statistics::hear(AboutProgram& about, double now) {
    StatisticsTalk& talk = about.statistics;
    if (const std::optional<bool> answer = std::exchange(talk.answer, {})) {
        queue_.answer(*answer);
        changed_ = true;
        if (!*answer) place_.clear();
        if (!*answer && std::exchange(sends_, false)) download_.stop();
    }
    for (const StatisticsTalk::Event& event : std::exchange(talk.told, {})) {
        if (event.name.empty()) {  // the player has come somewhere
            leave(about.pace, now);
            place_ = event.place;
            arrived_ = true;
        }
        queue_.add(event, view_, now);
        changed_ = true;
    }
    const std::string& update = about.update.state;
    if (update != update_ && update_ == "downloading" && (update == "ready" || update == "error")) {
        add({place_, "update", "{\"to\":\"" + about.update.available + "\",\"problem\":\"" + about.update.trouble + "\"}"}, now);
    }
    update_ = update;
}

// How the game ran where the player was until now.
void Statistics::leave(Pace& pace, double now) {
    const std::string stay = describe_stay(pace.take_stay());
    if (!place_.empty() && !stay.empty()) add({place_, "pace", stay}, now);
}

void Statistics::send(double now) {
    said_.clear();
    sends_ = true;
    download_.send(request_.address, queue_.take(now, date()));
}

void Statistics::take_answer(double now) {
    constexpr size_t kMost = 64 * 1024;  // of the answer. It has some hundred letters
    for (Bytes bytes = download_.take(); bytes.size > 0; bytes = download_.take()) {
        if (said_.size() < kMost) said_.append(reinterpret_cast<const char*>(bytes.data), bytes.size);
    }
    if (download_.running()) return;
    sends_ = false;
    queue_.heard(download_.problem(), download_.status(), said_, now);
    changed_ = true;
}

// On Windows, the Switch and phones a message ends with the program. So they wait for its answer, with the window closed and not for long.
void Statistics::stop() {
    if (!can()) return;
    if (!sends_ && queue_.is_worth_a_last_try()) {
        said_.clear();
        sends_ = true;
        Download::Message message = queue_.take(last_, date());
        message.is_last = kOutlivesProgram;
        download_.send(request_.address, message);
    }
    constexpr double kPatience = 1.5;
    for (const double end = Clock::now() + kPatience; sends_ && !kOutlivesProgram && Clock::now() < end; Clock::sleep(0.01)) take_answer(last_);
    if (sends_ && !kOutlivesProgram) queue_.heard(Download::Problem::kNoAnswer, 0, {}, last_);
    keep(last_);
    download_.stop();
    request_.address.clear();
}

void Statistics::end(AboutProgram& about, double now) {
    if (!can()) return;
    hear(about, now);
    leave(about.pace, now);
    place_.clear();
    queue_.clear_will();
}

void Statistics::rest(AboutProgram& about, double now) {
    if (!can()) return;
    hear(about, now);
    leave(about.pace, now);
    if (kMayEndAway && !sends_ && queue_.is_worth_a_last_try()) send(now);
    write_will(about.pace, now);  // without the stay that has just been told
    keep(now);
}

void Statistics::keep(double now) {
    kept_at_ = now;
    changed_ = false;
    if (request_.file.empty()) return;
    const std::string text = queue_.file(now, date());
    std::string error;
    if (text.empty()) return remove_file(request_.file);
    if (!write_quickly(request_.file, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error)) log_line("%s", error.c_str());
}

double Statistics::date() const { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }

}  // namespace beyond
