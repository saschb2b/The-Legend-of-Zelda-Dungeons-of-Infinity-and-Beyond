// One stream per computer. Neither a saved room nor a friend's copy of the game can turn it on or wind its counters back.
#pragma once

#include <array>
#include <string>

namespace beyond {

class Files;
class QuietFiles;

class StreamOverlay {
public:
    using Lines = std::array<std::string, 8>;
    bool on() const { return on_; }
    bool failed() const { return failed_; }
    void enable(Files& files, QuietFiles& writer, bool wanted);
    void begin(bool fresh);
    void clear(QuietFiles& writer);
    // Only on a change do the scripts have to put the words together.
    bool changed(int floor, int bosses, bool explorer, double best, const std::string& language);
    int attempts() const { return attempts_; }
    int deepest() const { return deepest_; }
    void show(QuietFiles& writer, const Lines& lines);

private:
    bool on_ = false, failed_ = false;
    int attempts_ = 0, deepest_ = 0;
    int floor_ = -1, bosses_ = 0;
    bool explorer_ = false;
    double best_ = 0;
    std::string language_;
    Lines last_;
};

}  // namespace beyond
