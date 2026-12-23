// For tests that ask our functions what GameMaker's player was asked: reads its answers from the reference folder, which
// docs/TESTS.md describes, and counts the differences.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace beyond {

// The folder with the cases, from the test's first argument. Empty, with a message, if they are not there.
inline std::string cases_of(int count, char** arguments) {
    const std::string cases = std::string(count > 1 ? arguments[1] : ".build/reference") + "/cases/";
    if (std::ifstream(cases + "language/random/case.json")) return cases;
    std::printf("no recordings in %s\n", cases.c_str());
    return {};
}

// The recordings hold numbers as the 16 hexadecimal digits of a double.
inline double from_hex(const std::string& digits) {
    const uint64_t bits = std::strtoull(digits.c_str(), nullptr, 16);
    double value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

// Numbers of GML are doubles, those of instances and shapes are floats.
inline float single_of(double value) { return static_cast<float>(value); }

// One value of a recorded line: a text, or a number that must agree in every bit.
struct Item {
    bool is_text = false;
    std::string text;
    double number = 0;

    Item(std::string value) : is_text(true), text(std::move(value)) {}
    Item(const char* value) : is_text(true), text(value) {}
    Item(double value) : number(value) {}
    Item(float value) : number(static_cast<double>(value)) {}
    Item(int64_t value) : number(static_cast<double>(value)) {}
    Item(int value) : number(value) {}

    bool operator==(const Item& other) const {
        if (is_text || other.is_text) return is_text == other.is_text && text == other.text;
        return std::memcmp(&number, &other.number, sizeof number) == 0;
    }
    std::string shown() const {
        if (is_text) return '"' + text + '"';
        char out[40];
        std::snprintf(out, sizeof out, "%.17g", number);
        return out;
    }
};
using Items = std::vector<Item>;

// Counts for each subject what was compared, and shows the first differences.
class Score {
public:
    // `describe` is only called for a difference that is shown, and says in a text what was asked and answered.
    template <typename Describe>
    void check(const std::string& subject, bool equal, Describe&& describe) {
        Count& count = subjects_[subject];
        count.compared++;
        if (equal || ++count.different > 10) return;
        std::printf("  %s, %s\n", subject.c_str(), describe().c_str());
    }

    void compare(const std::string& subject, const std::string& label, const Items& theirs, const Items& ours) {
        const auto shown = [](const Items& items, size_t i) { return i < items.size() ? items[i].shown() : "nothing"; };
        for (size_t i = 0; i < std::max(theirs.size(), ours.size()); i++) {
            check(subject, i < theirs.size() && i < ours.size() && theirs[i] == ours[i], [&] {
                return label + ", value " + std::to_string(i) + ": GameMaker " + shown(theirs, i) + ", ours " + shown(ours, i);
            });
        }
    }

    // The number of differences.
    int report() const {
        int all = 0;
        for (const auto& [subject, count] : subjects_) {
            std::printf("%-26s %8d compared, %d different\n", subject.c_str(), count.compared, count.different);
            all += count.different;
        }
        return all;
    }

private:
    struct Count {
        int compared = 0, different = 0;
    };
    std::map<std::string, Count> subjects_;
};

// The lines of a recorded file. A file that is missing counts as a difference.
inline std::vector<std::string> read_text(const std::string& path, Score& score) {
    std::vector<std::string> lines;
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    if (lines.empty()) score.check("files", false, [&] { return path + " is missing"; });
    return lines;
}

// `label = [number:4000000000000000,"text",[bool:3ff0000000000000]]`. The values of inner lists follow in their order.
struct Line {
    std::string label;
    Items items;
};

inline std::vector<Line> read_lines(const std::string& path, Score& score) {
    std::vector<Line> lines;
    for (const std::string& text : read_text(path, score)) {
        const size_t equals = text.find(" = ");
        if (equals == std::string::npos) continue;
        Line line{text.substr(0, equals), {}};
        for (size_t at = equals + 3; at < text.size();) {
            if (text[at] == '[' || text[at] == ']' || text[at] == ',') {
                at++;
            } else if (text[at] == '"') {
                const size_t close = std::min(text.find('"', at + 1), text.size());
                line.items.push_back(text.substr(at + 1, close - at - 1));
                at = close + 1;
            } else {
                const size_t end = std::min(text.find_first_of(",]", at), text.size()), colon = text.find(':', at);
                line.items.push_back(colon < end ? from_hex(text.substr(colon + 1, end - colon - 1)) : 0.0);
                at = end;
            }
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

// The lines of one recorded file by their labels. A label that is missing counts as a difference.
class Recording {
public:
    Recording(const std::string& path, Score& score, std::string subject) : score_(score), subject_(std::move(subject)) {
        for (Line& line : read_lines(path, score)) lines_[line.label] = std::move(line.items);
    }
    const Items& operator[](const std::string& label) { return lines_[label]; }
    void check(const std::string& label, const Items& ours) { score_.compare(subject_, label, lines_[label], ours); }
    // Compares only some of a line's values, from the place `first` on.
    void check_part(const std::string& label, size_t first, const Items& ours) {
        const Items& all = lines_[label];
        Items some;
        for (size_t i = first; i < std::min(first + ours.size(), all.size()); i++) some.push_back(all[i]);
        score_.compare(subject_, label, some, ours);
    }

private:
    Score& score_;
    std::string subject_;
    std::map<std::string, Items> lines_;
};

}  // namespace beyond
