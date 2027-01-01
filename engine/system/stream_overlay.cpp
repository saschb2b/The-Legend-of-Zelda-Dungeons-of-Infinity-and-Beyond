#include "system/stream_overlay.h"

#include <algorithm>

#include "core/base64.h"
#include "system/files.h"
#include "system/quiet_files.h"
#include "system/stream_page.h"

namespace beyond {

void StreamOverlay::enable(Files& files, QuietFiles& writer, bool wanted) {
    if (wanted && !on_) {
        if (files.custom_mode() != 2 || files.is_sealed()) return;
        // Test the destination once, while in the options. During play the same worker as for stairs takes the changes.
        failed_ = !Files::write_stream(files.save_folder(), "overlay.html", kStreamPage);
        if (failed_) return;
        on_ = true;
        show(writer, {});
    } else if (!wanted) {
        clear(writer);
        *this = {};
    }
}

void StreamOverlay::begin(bool fresh) {
    if (!on_) return;
    if (fresh) ++attempts_;
    floor_ = -1;
}

void StreamOverlay::clear(QuietFiles& writer) {
    if (on_ && floor_ >= 0) {
        floor_ = -1;
        show(writer, {});
    }
}

bool StreamOverlay::changed(int floor, int bosses, bool explorer, double best, const std::string& language) {
    if (!on_ || (floor == floor_ && bosses == bosses_ && explorer == explorer_ && best == best_ && language == language_)) return false;
    attempts_ = std::max(attempts_, 1);  // first seen on Continue or when switched on in Pause
    deepest_ = std::max(deepest_, floor);
    floor_ = floor;
    bosses_ = bosses;
    explorer_ = explorer;
    best_ = best;
    language_ = language;
    return true;
}

void StreamOverlay::show(QuietFiles& writer, const Lines& lines) {
    if (!on_) return;
    constexpr std::array<const char*, 8> names = {
        "floor.txt", "location.txt", "path.txt", "challenges.txt", "attempt.txt", "deepest.txt", "bosses.txt", "best.txt"};
    // One replacement for the browser so that it never mixes two adventures. Even a custom translation is only text.
    std::string data = "show([";
    for (size_t i = 0; i < lines.size(); ++i) {
        const auto& line = lines[i];
        if (floor_ < 0 || last_[i] != line) writer.stream(names[i], line);
        if (i) data += ',';
        data += '"' + to_base64({reinterpret_cast<const uint8_t*>(line.data()), line.size()}) + '"';
    }
    writer.stream("run.js", data + "]);");
    last_ = lines;
}

}  // namespace beyond
