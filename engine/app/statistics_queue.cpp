#include "app/statistics_queue.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "script/json.h"

namespace beyond {

namespace {

// Our website in our own Umami. Its host is a name for the reports and leads nowhere.
constexpr std::string_view kBegin = R"({"type":"event","payload":{"website":"dc9e84a7-e431-499d-b892-8a64882aa8dd",)"
                                    R"("hostname":"dungeons-of-infinity-and-beyond.saschb2b.com")";
constexpr size_t kLongest = 1500;       // letters of an event
constexpr char kIfCut = '?';            // before the line of the file that only counts if the program did not end by itself
constexpr double kFirstDay = 1798070400;  // 24 December 2026. A device that is before it has the wrong date

bool is_plain(std::string_view text) {
    return std::all_of(text.begin(), text.end(), [](char letter) { return letter >= ' ' && letter <= '~'; });
}

std::string quoted(std::string_view text) {
    std::string result = "\"";
    for (const char letter : text) {
        if (letter < ' ' || letter > '~') continue;
        if (letter == '"' || letter == '\\') result += '\\';
        result += letter;
    }
    return result + '"';
}

// The end of the battery can leave half a line, and one of them would spoil a whole message.
bool is_event(std::string_view line) {
    if (line.size() > kLongest || line.substr(0, kBegin.size()) != kBegin || !is_plain(line)) return false;
    Memory memory;
    Value value;
    std::string error;
    return read_json(memory, *make_text(line), value, error);
}

// Empty if the server has not taken what it got. For a robot, as it believes, it has another answer.
std::string token_in(std::string_view answer) {
    constexpr std::string_view kName = "\"cache\":\"";
    constexpr size_t kMostLetters = 4000;
    const size_t at = answer.find(kName);
    if (at == answer.npos) return {};
    const std::string_view rest = answer.substr(at + kName.size()), token = rest.substr(0, rest.find('"'));
    const bool good = std::all_of(token.begin(), token.end(), [](char letter) {
        return (letter >= '0' && letter <= '9') || (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z') || letter == '-' || letter == '_' || letter == '.';
    });
    return good && token.size() < kMostLetters ? std::string(token) : std::string();
}

}  // namespace

void StatisticsQueue::read(std::string_view file, End end) {
    while (!file.empty()) {
        std::string_view line = file.substr(0, file.find('\n'));
        file.remove_prefix(std::min(line.size() + 1, file.size()));
        const bool if_cut = !line.empty() && line[0] == kIfCut;
        if (if_cut) line.remove_prefix(1);
        if ((if_cut && end == End::kGood) || !is_event(line)) continue;
        std::string text(line);
        constexpr std::string_view kCut = R"("name":"cut")";
        if (const size_t at = text.find(kCut); if_cut && end == End::kCrash && at != text.npos) text.replace(at, kCut.size(), R"("name":"crash")");
        waiting_.push_back({{}, {}, 0, std::move(text)});
    }
    while (waiting_.size() > kMost) waiting_.pop_front();
    old_ = waiting_.size();
}

std::string StatisticsQueue::file(double now, double date) const {
    std::string text;
    for (size_t i = under_way_; i < waiting_.size(); i++) {
        // As long as nobody was asked only this is kept: it may be the reason why nobody can be asked.
        if (answer_ || !waiting_[i].text.empty() || waiting_[i].event.name == "install") text += text_of(waiting_[i], now, date) + '\n';
    }
    if (!answer_ || will_.empty()) return text;
    if (!will_[0].event.data.empty()) text += text_of(will_[0], now, date) + '\n';
    return text + kIfCut + text_of(will_[1], now, date) + '\n';
}

void StatisticsQueue::answer(bool yes) {
    answer_ = yes;
    if (yes) return;
    waiting_.clear();
    will_.clear();
    token_.clear();
    old_ = under_way_ = 0;
}

void StatisticsQueue::add(const Event& event, const std::string& view, double now) {
    if (answer_ == false || !is_plain(event.data)) return;
    if (waiting_.size() == kMost) forget(1);
    // The server counts whole seconds. Two events in one of them would have no order.
    last_moment_ = std::max(now, last_moment_ + 1);
    waiting_.push_back({event, view, last_moment_, {}});
}

void StatisticsQueue::set_will(const Event& stay, const Event& end, const std::string& view, double now) {
    const double moment = std::max(now, last_moment_ + 1);
    will_ = {{stay, view, moment, {}}, {end, view, moment + 1, {}}};
}

// The first ones.
void StatisticsQueue::forget(size_t count) {
    waiting_.erase(waiting_.begin(), waiting_.begin() + static_cast<std::ptrdiff_t>(count));
    old_ -= std::min(old_, count);
    under_way_ -= std::min(under_way_, count);
}

bool StatisticsQueue::is_due(double now, bool calm) {
    if (!calm) calm_since_ = -1;
    else if (calm_since_ < 0) calm_since_ = now;
    const bool may = answer_ == true && under_way_ == 0 && !waiting_.empty() && failures_ < kTries && now >= next_at_;
    return may && calm && now - calm_since_ >= kCalm;
}

// Those of earlier starts go alone, because they are no part of this visit.
Download::Message StatisticsQueue::take(double now, double date) {
    under_way_ = old_ > 0 ? old_ : waiting_.size();
    Download::Message message;
    for (size_t i = 0; i < under_way_; i++) message.json += (i == 0 ? "[" : ",") + text_of(waiting_[i], now, date);
    message.json += ']';
    message.agent = sender_.agent;
    if (old_ == 0 && !token_.empty()) message.header = "x-umami-cache: " + token_;
    return message;
}

void StatisticsQueue::heard(Download::Problem problem, int status, std::string_view answer, double now) {
    using Problem = Download::Problem;
    constexpr int kTooSlow = 408, kTooMany = 429;
    const std::string token = token_in(answer);
    const bool were_old = old_ > 0;
    works_ = problem == Problem::kNone && !token.empty();
    // What it does not want now it will not want later either.
    const bool refused = !works_ && (problem == Problem::kNone || (status >= 400 && status < 500 && status != kTooSlow && status != kTooMany));
    if (works_ || refused) forget(under_way_);
    under_way_ = 0;
    if (works_) {
        if (!were_old) token_ = token;
        next_at_ = were_old ? now : now + kBetween;
        return;
    }
    failures_ = problem == Problem::kNoWay ? kTries : failures_ + 1;
    next_at_ = now + kLater;
}

std::string StatisticsQueue::text_of(const Waiting& one, double now, double date) const {
    if (!one.text.empty()) return one.text;
    const Event& event = one.event;
    std::string text(kBegin);
    const auto add = [&](const char* name, const std::string& value) {
        if (!value.empty()) text += std::string(",\"") + name + "\":" + quoted(value);
    };
    add("url", event.place + (one.view.empty() ? "" : "?view=" + one.view));
    add("title", sender_.chip + ", " + sender_.system);
    add("tag", sender_.version);
    add("browser", sender_.chip);
    add("os", sender_.system);
    add("device", sender_.device);
    add("screen", sender_.screen);
    add("language", sender_.language);
    add("name", event.name);
    if (!event.data.empty()) text += ",\"data\":" + event.data;
    if (date >= kFirstDay) text += ",\"timestamp\":" + std::to_string(static_cast<int64_t>(std::floor(date - now + one.moment)));
    return text + "}}";
}

}  // namespace beyond
