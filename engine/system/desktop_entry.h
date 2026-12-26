// An entry in the list of apps of a Linux desktop: a small text file, the same for every desktop.
// https://specifications.freedesktop.org/desktop-entry-spec/latest/
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace beyond {

class DesktopEntry {
public:
    explicit DesktopEntry(std::string text) : text_(std::move(text)) {}
    const std::string& text() const { return text_; }

    // The value of a key as it was meant, empty if there is none. What stands below another title belongs to something else.
    std::string get(std::string_view key) const;
    bool is(std::string_view key) const { return get(key) == "true"; }
    // In the place of the old value, or below all others.
    void set(std::string_view key, std::string_view value);

    // The words of Exec: the program, and what it gets.
    std::vector<std::string> command() const;
    // Makes it start this file. The desktop leaves the entry out as soon as the file is gone.
    void start(std::string_view program);
    // Whether every desktop does so, whatever letters the path has.
    static bool can_start(std::string_view program);

private:
    // Where the value of a key stands. Without one that is an empty place below all others.
    struct Place {
        size_t begin, end;
        bool found;
    };
    Place find(std::string_view key) const;

    std::string text_;
};

}  // namespace beyond
