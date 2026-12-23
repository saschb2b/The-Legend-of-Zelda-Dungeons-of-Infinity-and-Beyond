// Ini files: named sections with keys and their values.
//
//     [Audio]
//     # a remark, which stays as it is
//     MusicVol=0.9
//
// Players keep and change these files by hand. So a file that is read and written again only differs where the game changed
// something: remarks, empty lines, the order and even odd lines are left alone. What the game writes looks like GameMaker's,
// key="value" and Windows line ends.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace beyond {

class Ini {
public:
    // Replaces everything by the content of a file.
    void read(std::string_view text);
    // The content for the file.
    std::string text() const;
    // Whether text() would now differ from what was read.
    bool changed() const { return changed_; }

    // The names of sections and keys count with the case of their letters. nullptr if there is no such key.
    const std::string* find(std::string_view section, std::string_view key) const;
    bool has_section(std::string_view section) const { return find_section(section) != nullptr; }

    // A new key comes behind the others of its section, a new section at the end.
    void set(std::string_view section, std::string_view key, std::string_view value);
    void remove(std::string_view section, std::string_view key);
    void remove_section(std::string_view section);

private:
    struct Line {
        std::string text;   // the line as it stands in the file, without its end
        std::string key;    // empty for a remark, an empty line and whatever else it may be
        std::string value;
    };
    struct Section {
        std::string name;
        std::string title;  // its line in the file
        std::vector<Line> lines;

        const Line* find(std::string_view key) const;
        Line* find(std::string_view key) { return const_cast<Line*>(static_cast<const Section*>(this)->find(key)); }
    };
    const Section* find_section(std::string_view name) const;
    Section* find_section(std::string_view name) { return const_cast<Section*>(static_cast<const Ini*>(this)->find_section(name)); }

    std::vector<Line> before_;  // the lines above the first section
    std::vector<Section> sections_;
    bool changed_ = false;
};

}  // namespace beyond
