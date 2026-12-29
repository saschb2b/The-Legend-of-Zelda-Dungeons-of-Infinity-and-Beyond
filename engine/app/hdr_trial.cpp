#include "app/hdr_trial.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <utility>

#include "core/log.h"
#include "system/real_files.h"

namespace beyond {

namespace {

constexpr std::string_view kOnTrial = "on trial", kGood = "good on ";

std::string path_in(const std::string& folder) { return folder + "/hdr.txt"; }

}  // namespace

HdrTrial::Notes HdrTrial::read(const std::string& path) {
    Notes notes;
    std::vector<uint8_t> file;
    read_file(path, file);
    std::string_view rest(reinterpret_cast<const char*>(file.data()), file.size());
    while (!rest.empty()) {
        const std::string_view line = rest.substr(0, rest.find('\n'));
        rest.remove_prefix(std::min(line.size() + 1, rest.size()));
        if (line == kOnTrial) notes.is_on_trial = true;
        else if (line.substr(0, kGood.size()) == kGood) notes.good.emplace_back(line.substr(kGood.size()));
    }
    return notes;
}

bool HdrTrial::write(const std::string& path, const Notes& notes) {
    std::string text = notes.is_on_trial ? std::string(kOnTrial) + "\n" : "", error;
    for (const std::string& chip : notes.good) text += std::string(kGood) + chip + "\n";
    if (text.empty()) return remove_file(path), true;
    // On the disk before anything else happens: a driver may take all of the PC with it.
    if (write_file(path, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error)) return true;
    log_line("%s cannot be written: %s", path.c_str(), error.c_str());
    return false;
}

bool HdrTrial::was_left(const std::string& folder) { return read(path_in(folder)).is_on_trial; }

void HdrTrial::forget(const std::string& folder) {
    Notes notes = read(path_in(folder));
    notes.is_on_trial = false;
    write(path_in(folder), notes);
}

void HdrTrial::start(const std::string& folder) {
    path_ = path_in(folder);
    notes_ = read(path_);
}

bool HdrTrial::is_good() const { return std::find(notes_.good.begin(), notes_.good.end(), chip_) != notes_.good.end(); }

void HdrTrial::know(const std::string& chip) {
    chip_ = chip;
    if (std::exchange(waits_for_name_, false)) begin();
}

void HdrTrial::begin() {
    if (path_.empty() || notes_.is_on_trial || is_good()) return;
    // One of them was good at an earlier start, and most likely it is the same again. Its name comes in a moment.
    if (chip_.empty() && !notes_.good.empty()) {
        waits_for_name_ = true;
        return;
    }
    notes_.is_on_trial = true;
    walked_ = 0;
    write(path_, notes_);
    log_line("HDR is on trial here. If nobody plays on with it, the next start goes without");
}

void HdrTrial::walk(int steps, bool is_shown) {
    if (!notes_.is_on_trial) return;
    if (std::exchange(was_shown_, is_shown) != is_shown) walked_ = 0;
    walked_ += steps;
    if (walked_ < kEnough) return;
    if (is_shown) trust();
    else leave();
}

void HdrTrial::trust() {
    if (path_.empty() || is_good()) return;
    notes_.is_on_trial = false;
    notes_.good.push_back(chip_);
    write(path_, notes_);
    log_line("HDR is good on %s. Whoever plays has seen it", chip_.c_str());
}

void HdrTrial::leave() {
    if (std::exchange(notes_.is_on_trial, false)) write(path_, notes_);
}

}  // namespace beyond
