// Reads the files in which the words of the game stand for translators: gettext's PO (docs/TEXT.md).
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace beyond {

struct PoFile {
    struct Entry {
        std::string key;                 // msgctxt
        std::vector<std::string> texts;  // msgstr, or msgstr[0], msgstr[1] … for the forms of a number
        int line = 0;
    };
    std::vector<Entry> entries;
    std::string header;                  // lines like "Language: fr"

    // Whatever cannot be read is left out, and `troubles` gets a line for it: "12: a text stands between two \"".
    static PoFile read(std::string_view text, std::vector<std::string>& troubles);
    // What stands behind a name in the header.
    std::string_view field(std::string_view name) const;
};

}  // namespace beyond
