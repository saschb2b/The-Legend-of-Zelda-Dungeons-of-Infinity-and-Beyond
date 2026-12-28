#include "app/statistics_words.h"

#include <algorithm>
#include <cmath>
#include <string_view>

#include "app/version.h"
#include "library/device_report.h"
#include "system/device.h"
#include "system/platform.h"

namespace beyond {

namespace {

constexpr size_t kMostLetters = 20;  // of a name in Umami

// Takes words away from the end until the name is short enough.
std::string shortened(std::string name) {
    while (name.size() > kMostLetters) {
        const size_t space = name.rfind(' ');
        name.resize(space == name.npos ? kMostLetters : space);
    }
    return name;
}

const char* kind_of_device() {
#if defined(__EMSCRIPTEN__)
    return "browser";
#elif defined(__SWITCH__)
    return "console";
#elif defined(__ANDROID__) || defined(__IPHONEOS__)
    return "phone";
#elif defined(__linux__) && !defined(__x86_64__)
    return "handheld";
#else
    return environment("CFW_NAME").empty() ? "computer" : "handheld";
#endif
}

// Umami finds the system in the brackets, and whoever has no such line is a robot. With the names in it two devices behind one address are two.
std::string agent_with(const std::string& system, const std::string& chip) {
#if defined(_WIN32)
    const std::string kind = "Windows NT 10.0; Win64; x64";
#elif defined(__IPHONEOS__)
    const std::string kind = system == "iPadOS" ? "iPad; CPU OS 14_0 like Mac OS X" : "iPhone; CPU iPhone OS 14_0 like Mac OS X";
#elif defined(__APPLE__)
    const std::string kind = "Macintosh; Intel Mac OS X 10_15_7";
#elif defined(__ANDROID__)
    const std::string kind = "Linux; Android 10";
#elif defined(__SWITCH__)
    const std::string kind = "Nintendo Switch";
#elif defined(__aarch64__)
    const std::string kind = "X11; Linux aarch64";
#else
    const std::string kind = "X11; Linux x86_64";
#endif
    return "Mozilla/5.0 (" + kind + "; " + system + "; " + chip + ") DungeonsOfInfinity";
}

// "shader relief" out of "drawing 205: shader relief 198, driver 31; steps 30": what took most of the time.
std::string longest_work(const std::string& why) {
    std::string work = why.substr(0, why.find(';'));
    if (const size_t colon = work.find(": "); colon != work.npos) work.erase(0, colon + 2);
    work = work.substr(0, work.find(','));
    return work.substr(0, work.rfind(' '));
}

}  // namespace

StatisticsQueue::Sender this_sender(const std::string& chip, int width, int height) {
    StatisticsQueue::Sender sender;
    sender.version = version();
    sender.chip = chip_in_short(chip);
    sender.system = system_without_numbers(this_device().system);
    sender.device = kind_of_device();
    sender.screen = std::to_string(width) + "x" + std::to_string(height);
    sender.language = system_language();
    sender.agent = agent_with(sender.system, sender.chip);
    return sender;
}

std::string system_without_numbers(const std::string& system) {
    const auto words_before_numbers = [](std::string_view text) {
        std::string words;
        while (!text.empty()) {
            const std::string_view word = text.substr(0, text.find(' '));
            if (word.find_first_of("0123456789") != word.npos) break;
            if (!word.empty()) words += (words.empty() ? "" : " ") + std::string(word);
            text.remove_prefix(std::min(word.size() + 1, text.size()));
        }
        return words;
    };
    std::string name = words_before_numbers(system);
    if (name.empty()) name = "other";
    for (const char* where : {" on ", " in "}) {
        const size_t at = system.rfind(where);
        const std::string more = at == system.npos || name.find(where) != name.npos ? "" : where + words_before_numbers(std::string_view(system).substr(at + 4));
        if (name.size() + more.size() <= kMostLetters) name += more;
    }
    return shortened(name);
}

std::string chip_in_short(const std::string& chip) {
    std::string name = short_name_of_chip(chip);
    for (const std::string maker : {"NVIDIA ", "AMD ", "Intel ", "Qualcomm ", "ARM "}) {
        if (name.size() > kMostLetters && name.compare(0, maker.size(), maker) == 0) name.erase(0, maker.size());
    }
    return shortened(name);
}

std::string view_in_short(const std::string& looks) {
    std::string word = looks.substr(0, looks.find_first_of(" ,"));
    for (char& letter : word) letter = static_cast<char>(letter >= 'A' && letter <= 'Z' ? letter + 32 : letter);
    return word;
}

const char* word_of(Download::Problem problem) {
    using Problem = Download::Problem;
    switch (problem) {
        case Problem::kNone: return "none";
        case Problem::kNoNetwork: return "network";
        case Problem::kNoAnswer: return "server";
        case Problem::kNotThere: return "missing";
        case Problem::kCertificate: return "certificate";
        case Problem::kBrokenOff: return "broken-off";
        case Problem::kNoWay: return "no-way";
    }
    return "none";
}

std::string describe_arrival(const Arrival::Story& story) {
    return std::string("{\"from\":\"") + (story.from_network ? "network" : "file") + "\",\"seconds\":" + std::to_string(seconds_in_steps(story.seconds)) +
           ",\"problem\":\"" + story.trouble + "\",\"arrived\":" + (story.arrived ? "true" : "false") + "}";
}

std::string describe_stay(const Pace::Place& stay) {
    constexpr double kMoment = 5, kLong = 0.1;  // seconds
    if (stay.seconds < kMoment || stay.is_limited) return {};
    const auto milliseconds = [](double seconds) { return std::to_string(rounded_up(seconds * 1000, {20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000})); };
    const auto pictures = [](double speed) { return std::to_string(nearest(speed, {5, 10, 15, 20, 25, 30, 40, 50, 60})); };
    std::string text = "{\"fps\":" + pictures(stay.average()) + ",\"lowest\":" + pictures(stay.lowest()) + ",\"longest\":" + milliseconds(stay.slowest);
    if (stay.begin >= kLong) text += ",\"loading\":" + milliseconds(stay.begin);
    text += ",\"minutes\":" + std::to_string(minutes_in_steps(stay.seconds));
    const std::string work = stay.slowest >= kLong ? longest_work(stay.why_slowest) : std::string();
    if (!work.empty()) text += ",\"by\":\"" + work + "\"";
    return text + "}";
}

int nearest(double number, std::initializer_list<int> steps) {
    return *std::min_element(steps.begin(), steps.end(), [&](int a, int b) { return std::abs(a - number) < std::abs(b - number); });
}

int rounded_up(double number, std::initializer_list<int> steps) {
    const auto found = std::find_if(steps.begin(), steps.end(), [&](int step) { return step >= number; });
    return found == steps.end() ? *(steps.end() - 1) : *found;
}

int seconds_in_steps(double seconds) { return rounded_up(seconds, {1, 2, 3, 5, 10, 20, 30, 60, 120, 300, 600}); }
int minutes_in_steps(double seconds) { return rounded_up(seconds / 60, {1, 2, 3, 5, 10, 20, 30, 60, 120, 300}); }

}  // namespace beyond
