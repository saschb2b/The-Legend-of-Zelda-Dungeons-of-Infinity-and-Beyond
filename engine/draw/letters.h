// Which letters a picture shows: pictures/letters.txt in the pack, which tools/letters.py writes together with the pictures.
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace beyond {

struct LetterSheet {
    static constexpr const char* kFile = "pictures/letters.txt";

    // Two pictures that are one letter: the mark begins at this place in the cell of the other one.
    struct Marked {
        uint32_t letter = 0, base = 0, mark = 0;
        int x = 0, y = 0;
    };
    std::vector<uint32_t> letters;  // in the order of the pictures
    std::vector<Marked> marked;

    // The part of the file that tells of this sprite. Empty if there is none.
    static LetterSheet read(std::string_view file, std::string_view sprite);
};

}  // namespace beyond
