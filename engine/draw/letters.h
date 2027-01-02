// Which letters a picture shows: pictures/letters.txt in the pack, which tools/letters.py writes together with the pictures.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/archive.h"
#include "core/png.h"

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

// One language's extra letters. The same ink serves every colour and the first page.
struct LetterPages {
    std::vector<uint32_t> signs;
    std::vector<uint8_t> pixels, heading, world;
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
    // Offsets of the packed masks. The short-lived first page keeps its raw pixels.
    std::vector<size_t> pixel_starts, heading_starts, world_starts;
#endif

    void read(const Archive& pack, const std::string& code, bool pixels_only = false);
    int advance(size_t index, std::string_view sprite) const;
    void paint(Pixels& page, int left, int top, size_t index, std::string_view sprite) const;
};

}  // namespace beyond
