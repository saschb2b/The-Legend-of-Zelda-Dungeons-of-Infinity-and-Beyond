#include "app/update_steps.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "app/statistics_words.h"
#include "language/keys.h"

namespace beyond {

namespace {

constexpr double kPauses[] = {1, 3, 8};  // seconds. After these tries the page says what is wrong

}  // namespace

UpdateSteps::UpdateSteps(const std::string& installed, Platform platform)
    : has_version_(read_version(installed, version_)), platform_(std::move(platform)) {}

void UpdateSteps::change(const char* state, Sentence message) {
    state_.state = state;
    state_.message = std::move(message);
    state_.trouble = "none";
}

void UpdateSteps::ask(std::string_view action) {
    const std::string& now = state_.state;
    if (action == "check" && platform_.way == Way::kLauncher) {
        change("elsewhere", {text::menus_updates_says_launcher});
    } else if (action == "check" && now != "checking" && now != "downloading" && now != "ready") {
        state_ = {};
        change("checking", {text::menus_updates_says_looks});
        next_ = kLoadList;
        next_at_ = 0;
    } else if (action == "install" && now == "available" && platform_.way == Way::kReplaces) {
        change("downloading", {text::menus_updates_says_loads});
        next_ = kLoadFile;
        next_at_ = 0;
        count_ = last_count_ = 0;
        tries_ = 0;
    } else if (action == "install" && now == "available" && platform_.way == Way::kReloads) {
        change("ready", {text::menus_updates_says_starts_again});
    } else if (action == "install" && now == "available") {
        next_ = kOpenPage;
    } else if (action == "restart" && now == "ready") {
        restarts_ = true;
    } else if (action == "cancel" && now != "idle") {
        state_ = {};
        next_ = kStop;
        next_at_ = 0;
        restarts_ = false;
    }
}

UpdateSteps::Do UpdateSteps::next(double now) {
    return now < next_at_ ? kNothing : std::exchange(next_, kNothing);
}

// The newest version that this device can have counts. A release may have nothing for it, or its files are still on their way there.
void UpdateSteps::listed(std::string_view json) {
    if (state_.state != "checking") return;
    std::vector<Release> releases;
    if (!read_releases(json, releases)) return failed({text::menus_updates_says_no_list});
    const Version* const installed = has_version_ ? &version_ : nullptr;
    for (const Release& release : releases) {
        if (installed && release.version <= *installed) break;
        if (!release.is_for(installed)) continue;
        const ReleaseFile* const file = release.find(platform_.file);
        if (!platform_.file.empty() && !file) continue;
        if (file) file_ = *file;
        page_ = release.page;
        state_.available = text_of(release.version);
        state_.preview = release.preview;
        state_.notes = notes_between(releases, installed, release.version);
        switch (platform_.way) {
            case Way::kReplaces:
            case Way::kReloads: return change("available");
            case Way::kOpensPage: return change("available", {platform_.words});
            case Way::kLauncher: return;
        }
    }
    change("current", {text::menus_updates_says_newest});
}

void UpdateSteps::arrived(uint64_t count) {
    if (state_.state != "downloading") return;
    count_ = count;
    state_.percent = static_cast<int>(std::min<uint64_t>(100, count * 100 / std::max<uint64_t>(1, file_.size)));
}

void UpdateSteps::stored() {
    if (state_.state == "downloading") next_ = kTry;
}

void UpdateSteps::tried(bool starts) {
    if (state_.state != "downloading") return;
    if (starts) change("ready", {text::menus_updates_says_starts_again});
    else failed({text::menus_updates_says_does_not_start}, "start");
}

void UpdateSteps::broke_off(Download::Problem problem, double now) {
    using Problem = Download::Problem;
    if (count_ >= last_count_ + Patience::kLeast) tries_ = 0;  // or a server that sends a byte each time would be asked for ever
    last_count_ = count_;
    const bool may_come_back = problem == Problem::kBrokenOff || problem == Problem::kNoAnswer || problem == Problem::kNoNetwork;
    if (state_.state == "downloading" && count_ > 0 && may_come_back && tries_ < static_cast<int>(std::size(kPauses))) {
        next_ = kGoOn;
        next_at_ = now + kPauses[tries_++];
        return;
    }
    const char* const word = word_of(problem);
    switch (problem) {
        case Problem::kNoNetwork: return failed({text::menus_updates_says_no_network}, word);
        case Problem::kNoAnswer: return failed({text::menus_updates_says_no_answer}, word);
        case Problem::kCertificate: return failed({text::menus_updates_says_wrong_date}, word);
        case Problem::kBrokenOff: return failed({text::menus_updates_says_broke_off}, word);
        case Problem::kNoWay: return failed({text::menus_updates_says_no_way}, word);
        default: break;
    }
    failed({state_.state == "checking" ? text::menus_updates_says_no_list : text::menus_updates_says_not_there}, word);
}

void UpdateSteps::failed(const Sentence& reason, const char* trouble) {
    state_.percent = 0;
    change("error", reason);
    state_.trouble = trouble;
}

}  // namespace beyond
