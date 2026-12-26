#include "app/update_steps.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "app/statistics_words.h"

namespace beyond {

namespace {

constexpr double kPauses[] = {1, 3, 8};  // seconds. After these tries the page says what is wrong
constexpr const char* kStartsAgain = "The game starts again with the new version.";

}  // namespace

UpdateSteps::UpdateSteps(const std::string& installed, Platform platform)
    : has_version_(read_version(installed, version_)), platform_(std::move(platform)) {}

void UpdateSteps::change(const char* state, std::string message) {
    state_.state = state;
    state_.message = std::move(message);
    state_.trouble = "none";
}

void UpdateSteps::ask(std::string_view action) {
    const std::string& now = state_.state;
    if (action == "check" && platform_.way == Way::kLauncher) {
        change("elsewhere", "RecompLauncher keeps this game up to date.");
    } else if (action == "check" && now != "checking" && now != "downloading" && now != "ready") {
        state_ = {};
        change("checking", "Looking for a new version...");
        next_ = kLoadList;
        next_at_ = 0;
    } else if (action == "install" && now == "available" && platform_.way == Way::kReplaces) {
        change("downloading", "Loading the new version...");
        next_ = kLoadFile;
        next_at_ = 0;
        count_ = last_count_ = 0;
        tries_ = 0;
    } else if (action == "install" && now == "available" && platform_.way == Way::kReloads) {
        change("ready", kStartsAgain);
    } else if (action == "install" && now == "available" && platform_.way == Way::kOpensPage) {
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
    if (!read_releases(json, releases)) return failed("The list of versions cannot be read right now. Please try again later.");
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
        state_.opens = platform_.way == Way::kOpensPage;
        state_.notes = notes_between(releases, installed, release.version);
        switch (platform_.way) {
            case Way::kReplaces:
            case Way::kReloads: return change("available");
            case Way::kOpensPage:
            case Way::kTells: return change("available", platform_.words);
            case Way::kLauncher: return;
        }
    }
    change("current", "You have the newest version.");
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
    if (starts) change("ready", kStartsAgain);
    else failed("The new version does not start on this device, so this one stays.", "start");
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
        case Problem::kNoNetwork: return failed("There is no network. Connect this device and try again.", word);
        case Problem::kNoAnswer: return failed("The server does not answer. Please try again later.", word);
        case Problem::kCertificate: return failed("The date of this device seems to be wrong. Set its clock and try again.", word);
        case Problem::kBrokenOff: return failed("The connection broke off. Please try again.", word);
        case Problem::kNoWay: return failed("This device cannot look for new versions by itself.", word);
        default: break;
    }
    failed(state_.state == "checking" ? "The list of versions cannot be read right now. Please try again later."
                                      : "The server does not have the new version at the moment. Please try again later.", word);
}

void UpdateSteps::failed(const std::string& reason, const char* trouble) {
    state_.percent = 0;
    change("error", reason);
    state_.trouble = trouble;
}

}  // namespace beyond
