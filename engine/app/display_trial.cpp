#include "app/display_trial.h"

#include <cmath>
#include <cstdlib>
#include <utility>
#include <vector>

#include "core/log.h"
#include "library/ini.h"
#include "system/files.h"
#include "system/real_files.h"

namespace beyond {

namespace {

constexpr const char *kSettings = "options.ini", *kSection = "Display", *kStarts = "Starts", *kFailed = "Failed";

// What decides how much is drawn and with which shaders. HDR has its own net.
struct Choice {
    const char* key;
    double most;   // More than this is more than a new game asks for. Of the qualities that is the lowest, because the program chooses among all of them.
    bool is_less;  // whether a new game has just this, and a choice asks for less the further it is from that. Then nobody takes it back.
};
constexpr Choice kChoices[] = {{"HD2D", 1, true}, {"HD2DQuality", 1, false}, {"HD2DBlur", 5, false}, {"ExtendedView", 0, true},
                               {"Camera", 0, false}, {"SmoothMotion", 2, false}, {"Companion", 0, false}};

std::string path_in(const std::string& folder) { return folder + "/display.txt"; }

std::string text_in(const std::string& path) {
    std::vector<uint8_t> file;
    read_file(path, file);
    return {file.begin(), file.end()};
}

void write(const std::string& path, const std::string& text, bool waits) {
    const Bytes bytes{reinterpret_cast<const uint8_t*>(text.data()), text.size()};
    std::string error;
    if (!(waits ? write_file(path, bytes, error) : write_soon(path, bytes, error))) log_line("%s cannot be written: %s", path.c_str(), error.c_str());
}

double number(const std::string* text) { return text ? std::strtod(text->c_str(), nullptr) : 0; }

std::string chosen(const std::string& options, const char* before_each) {
    Ini settings;
    settings.read(options);
    std::string text;
    for (const Choice& choice : kChoices) {
        if (const std::string* const value = settings.find(kSection, choice.key)) ((text += before_each) += choice.key) += "=" + *value;
    }
    return text;
}

// What display.txt says when these have worked
std::string notes_of(const std::string& options) { return "[" + std::string(kSection) + "]" + chosen(options, "\n") + "\n"; }

// Whether the game went on for a while in the start with this log. Up to 3.4.0 it did not say so, but after 20 seconds it told where it had stood still.
bool has_held(const std::string& log) {
    const auto has = [&](const char* begin) { return log.find(std::string("\n") + begin) != std::string::npos; };
    return has(has(kDisplayBegins) ? kDisplayHolds : "The longest standstills in the first ");
}

}  // namespace

void DisplayTrial::look_back(const std::string& folder, const std::string& saves, const std::string& said, const std::string& end) {
    const std::string path = saves + "/" + kSettings, options = text_in(path);
    if (options.empty()) return;
    Ini settings, notes;
    settings.read(options);
    notes.read(text_in(path_in(folder)));
    const bool is_known = notes.has_section(kSection), has_ended = end == "ended", held = has_held(said);
    if (!is_known && (has_ended || (held && end == "cut"))) return write(path_in(folder), notes_of(options), false);
    if (has_ended || (!is_known && held)) return;

    const int failed = static_cast<int>(number(notes.find(kStarts, kFailed))) + (held ? 0 : 1);
    const bool all = failed >= kTries;
    std::string changes;
    for (const Choice& choice : kChoices) {
        const std::string *const now = settings.find(kSection, choice.key), *const then = all ? nullptr : notes.find(kSection, choice.key);
        const auto away = [&](const std::string* value) { return value ? std::abs(number(value) - choice.most) : 0; };
        if (!now || (then && *then == *now)) continue;
        if (choice.is_less ? away(now) >= away(then) : !all && !is_known && number(now) <= choice.most) continue;
        ((changes += changes.empty() ? " " : ", ") += choice.key) += " from " + *now + " to " + (then ? *then : "what a new game has");
        if (then) settings.set(kSection, choice.key, *then);
        else settings.remove(kSection, choice.key);
    }
    if (!changes.empty()) {
        log_line("It may have ended because of a display option. So back to %s:%s", is_known && !all ? "what has worked" : "what should work", changes.c_str());
        write(path, settings.text(), true);
    }
    if (held) return;
    if (all) notes.remove_section(kSection);
    notes.set(kStarts, kFailed, std::to_string(failed));
    write(path_in(folder), notes.text(), true);
}

void DisplayTrial::start(const std::string& folder, const std::string& saves) {
    path_ = path_in(folder);
    kept_ = text_in(path_);
    log_line("%s%s", kDisplayBegins, chosen(text_in(saves + "/" + kSettings), " ").c_str());
}

void DisplayTrial::shown(bool counts, const Files& files) {
    if (path_.empty()) return;
    if (std::exchange(changes_, files.changes()) != files.changes()) {
        std::vector<uint8_t> file;
        files.read(kSettings, file);
        std::string text = notes_of({file.begin(), file.end()});
        if (text != now_) now_ = std::move(text), pictures_ = 0;
    }
    if (!counts || pictures_ == kEnough || ++pictures_ < kEnough) return;
    log_line("%s", kDisplayHolds);
    if (kept_ != now_) write(path_, kept_ = now_, false);
}

}  // namespace beyond
