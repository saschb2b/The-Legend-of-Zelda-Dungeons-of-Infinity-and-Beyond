#include "draw/letters.h"

#include <algorithm>
#include <charconv>

#include "core/text.h"

namespace beyond {

namespace {

std::string_view next_word(std::string_view& line) {
    line.remove_prefix(std::min(line.find_first_not_of(' '), line.size()));
    const std::string_view word = line.substr(0, line.find(' '));
    line.remove_prefix(word.size());
    return word;
}

int next_number(std::string_view& line) {
    const std::string_view word = next_word(line);
    int number = 0;
    std::from_chars(word.data(), word.data() + word.size(), number);
    return number;
}

uint32_t next_letter(std::string_view& line) {
    size_t at = 0;
    return read_character(next_word(line), at);
}

// "sheet sFont_Blue sFont_Green": whether the lines from here on tell of this sprite
bool names(std::string_view line, std::string_view sprite) {
    for (std::string_view name = next_word(line); !name.empty(); name = next_word(line)) {
        if (name == sprite) return true;
    }
    return false;
}

#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
// An East Asian language can take nearly six MiB even before its first SDL texture.
// Only the interval between 112 and 144 survives SdlFlat::letters on a distance
// sheet. Keep those samples verbatim and store runs of transparent or solid ink.
// The shadow in the second half of a pixel cell is unused by this renderer.
void pack_ink(const std::vector<uint8_t>& sheet, size_t stride, std::vector<uint8_t>& ink, std::vector<size_t>& starts) {
    const bool smooth = stride == 1600;
    const auto sample = [&](size_t i) -> uint8_t {
        if (!smooth) return sheet[i];
        return sheet[i] <= 112 ? 0 : sheet[i] >= 144 ? 255 : sheet[i];
    };
    starts.reserve(starts.size() + sheet.size() / stride);
    for (size_t first = 0; first < sheet.size(); first += stride) {
        starts.push_back(ink.size());
        const size_t end = first + (smooth ? 1600 : 400);
        for (size_t i = first; i < end;) {
            const uint8_t value = sample(i++);
            ink.push_back(value);
            if (value && value != 255) continue;
            uint8_t count = 1;
            while (count < 255 && i < end && sample(i) == value) {
                i++;
                count++;
            }
            ink.push_back(count);
        }
    }
}
#endif

// Only one cell is needed to measure or draw a letter.
struct Cell {
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
    uint8_t ink[1600];
#endif
    const uint8_t* data;
    Cell(const LetterPages& pages, size_t index, bool smooth, bool title) {
        const auto& sheet = smooth ? (title ? pages.heading : pages.world) : pages.pixels;
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
        const auto& starts = smooth ? (title ? pages.heading_starts : pages.world_starts) : pages.pixel_starts;
        if (!starts.empty()) {
            const uint8_t* in = sheet.data() + starts[index];
            uint8_t* out = ink;
            while (out < ink + (smooth ? 1600 : 400)) {
                const uint8_t value = *in++;
                const int count = value && value != 255 ? 1 : *in++;
                out = std::fill_n(out, count, value);
            }
            if (!smooth) std::fill_n(ink + 400, 400, uint8_t{0});
            data = ink;
            return;
        }
#endif
        data = sheet.data() + index * (smooth ? 1600 : 800);
    }
};

}  // namespace

LetterSheet LetterSheet::read(std::string_view file, std::string_view sprite) {
    LetterSheet sheet;
    bool is_meant = false;
    while (!file.empty()) {
        std::string_view line = file.substr(0, file.find('\n'));
        file.remove_prefix(std::min(line.size() + 1, file.size()));
        const std::string_view kind = next_word(line);
        if (kind == "sheet") is_meant = names(line, sprite);
        if (!is_meant) continue;
        if (kind == "signs") {  // everything behind one space
            for (size_t at = 1; at < line.size();) sheet.letters.push_back(read_character(line, at));
        } else if (kind == "from") {
            constexpr int kLast = 0x10ffff;  // of all signs that there are
            const int first = std::max(next_number(line), 0), last = std::min(next_number(line), kLast);
            for (int letter = first; letter <= last; letter++) sheet.letters.push_back(static_cast<uint32_t>(letter));
        } else if (kind == "codes") {
            while (!line.empty()) sheet.letters.push_back(static_cast<uint32_t>(next_number(line)));
        } else if (kind == "marked") {
            Marked one;
            one.letter = next_letter(line);
            one.base = next_letter(line);
            one.mark = static_cast<uint32_t>(next_number(line));
            one.x = next_number(line);
            one.y = next_number(line);
            sheet.marked.push_back(one);
        }
    }
    return sheet;
}

void LetterPages::read(const Archive& pack, const std::string& code, bool pixels_only) {
    *this = {};
    // Stable sorting and lower_bound keep the first drawing. The selected region takes precedence over menu names.
    for (const std::string& part : {code, std::string("names")}) {
        const auto append = [&](const char* file, std::vector<uint8_t>& to, size_t row) {
            const ArchiveEntry* entry = pack.find("letters/" + part + "/" + file);
            std::vector<uint8_t> data;
            std::string error;
            if (!entry || !pack.read(*entry, data, error)) return false;
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
            // Pack one face at a time. The raw language and menu names never
            // have to be joined into another multi-megabyte buffer.
            if (row && !pixels_only) {
                auto& starts = &to == &pixels ? pixel_starts : &to == &heading ? heading_starts : world_starts;
                if (data.size() % row || data.size() / row != signs.size() - starts.size()) return false;
                pack_ink(data, row, to, starts);
                return true;
            }
            if (row) to.reserve(to.size() + data.size());
#endif
            to.insert(to.end(), data.begin(), data.end());
            return !row || to.size() == signs.size() * row;
        };
        std::vector<uint8_t> text;
        if (!append("signs", text, 0)) continue;
        const std::string_view list(reinterpret_cast<const char*>(text.data()), text.size());
        for (size_t at = 0; at < list.size();) signs.push_back(read_character(list, at));
        if (!append("pixels", pixels, 800) || (!pixels_only && (!append("heading", heading, 1600) || !append("world", world, 1600)))) {
            *this = {};
            return;
        }
    }
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
    if (!pixels_only) {
        // shrink_to_fit() does nothing with the SDK's exception-free build.
        for (auto* ink : {&pixels, &heading, &world}) *ink = std::vector<uint8_t>(*ink);
    }
#endif
}

int LetterPages::advance(size_t index, std::string_view sprite) const {
    const bool title = sprite == "sNovaSerif", smooth = title || sprite == "sNovaSans";
    if (signs[index] == 0x3000) return smooth ? 17 : 6;
    if ((signs[index] >= 0x400 && signs[index] <= 0x4ff) || (signs[index] >= 0x5d0 && signs[index] <= 0x5ea)) {
        // Cyrillic and Hebrew, as in tools/letter_pages.py. Measure to the rightmost stroke, leaving room before the next.
        const Cell cell(*this, index, smooth, title);
        const uint8_t* source = cell.data;
        const int size = smooth ? 40 : 20;
        int right = 0;
        for (int y = 0; y < size; y++) {
            for (int x = size - 1; x > right; x--) {
                if (source[y * size + x] >= 128) right = x;
            }
        }
        if (smooth) return (right + 1) * 70 / 40 - 10 + 3;
        return sprite == "sNovaLetters" ? right - 1 : right;
    }
    return smooth ? 50 : sprite == "sNovaLetters" ? 12 : sprite == "sFont_Small" ? 13 : 14;
}

void LetterPages::paint(Pixels& page, int left, int top, size_t index, std::string_view sprite) const {
    const bool title = sprite == "sNovaSerif", smooth = title || sprite == "sNovaSans";
    const bool small = sprite == "sFont_Small", shaded = sprite == "sNovaLetters";
    const int size = smooth ? 40 : shaded ? 20 : small ? 12 : 16;
    const Cell cell(*this, index, smooth, title);
    const uint8_t* source = cell.data;
    const uint8_t ink = sprite == "sFont_Black" ? 183 : 255;
    const uint32_t border = sprite == "sFont_Grey" ? 0x383838 : sprite == "sFont_Green" ? 0x006000 : sprite == "sFont_Blue" ? 0x0000aa : 0;
    for (int y = 0; y < size; y++) {
        auto* out = page.rgba.data() + 4 * ((top + y) * page.width + left);
        for (int x = 0; x < size; x++, out += 4) {
            if (smooth) {
                out[0] = out[1] = out[2] = source[y * size + x];
                out[3] = 255;
            } else if (shaded) {
                out[0] = source[y * 20 + x];
                out[1] = source[y * 20 + x + 400];
                out[3] = 255;
            } else {
                const auto* point = source + (y + (small ? 4 : 2)) * 20 + x + (small ? 3 : 2);
                if (*point) {
                    out[0] = out[1] = out[2] = ink;
                    out[3] = 255;
                } else if (!small) {
                    for (int dy : {-20, 0, 20}) {
                        if (point[dy - 1] || point[dy] || point[dy + 1]) {
                            out[0] = static_cast<uint8_t>(border >> 16);
                            out[1] = static_cast<uint8_t>(border >> 8);
                            out[2] = static_cast<uint8_t>(border);
                            out[3] = 255;
                        }
                    }
                }
            }
        }
    }
}

}  // namespace beyond
