// What a display says of itself, and how the colours of ordinary programs look on it. Whether there is one with HDR cannot be tried here.
#include "system/hdr_display.h"

#include <cmath>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

void check_near(float is, double wanted, const std::string& what) { check(std::fabs(is - wanted) < 0.002 * std::max(wanted, 1.0), what + ": " + std::to_string(is) + " instead of " + std::to_string(wanted)); }

// The words of a display with the colours of DCI-P3, and an addition with some blocks of data. The one about HDR is the last.
std::vector<uint8_t> words_of(const std::vector<uint8_t>& about_hdr) {
    std::vector<uint8_t> words(256);
    for (size_t i = 1; i < 7; i++) words[i] = 255;
    const int places[] = {696, 328, 271, 707, 154, 61, 320, 337};  // of 1024: x and y of red, green, blue and white
    for (size_t i = 0; i < 8; i++) {
        words[27 + i] = static_cast<uint8_t>(places[i] >> 2);
        words[i < 4 ? 25 : 26] = static_cast<uint8_t>(words[i < 4 ? 25 : 26] | (places[i] & 3) << (6 - 2 * (i % 4)));
    }
    std::vector<uint8_t> blocks = {2 << 5 | 3, 16, 31, 4, 7 << 5 | 2, 5, 192};  // pictures that it can show, and the colours it knows
    blocks.insert(blocks.end(), about_hdr.begin(), about_hdr.end());
    words[128] = 2;
    words[129] = 3;
    words[130] = static_cast<uint8_t>(4 + blocks.size());
    std::copy(blocks.begin(), blocks.end(), words.begin() + 132);
    return words;
}

void check_words() {
    const HdrDisplay unknown;
    HdrDisplay display;
    read_edid({}, display);
    read_edid(std::vector<uint8_t>(256, 7), display);
    check(display == unknown, "what is no EDID changes nothing");

    read_edid(words_of({7 << 5 | 6, 6, 5, 1, 138, 115, 20}), display);
    check(display.measured && !display.on, "a display that says how bright it gets");
    check_near(display.brightest, 993.5, "its brightest");
    check_near(display.whole, 603.7, "and that of the whole picture");
    check_near(display.red.x, 0.6797, "its red");
    check_near(display.green.y, 0.6904, "its green");
    check_near(display.neutral.y, 0.3291, "its white");

    display = {};
    read_edid(words_of({7 << 5 | 4, 6, 5, 1, 96}), display);
    check(display.measured && display.brightest == 400 && display.whole == 200, "of the whole picture it says nothing");
    for (const std::vector<uint8_t>& other : {std::vector<uint8_t>{7 << 5 | 3, 6, 5, 1}, {7 << 5 | 4, 6, 1, 1, 96}, {}}) {
        display = {};
        read_edid(words_of(other), display);
        check(!display.measured && display.brightest == unknown.brightest && display.whole == unknown.whole, "without numbers, or without PQ, it stays unknown");
    }

    // Damaged ones may say anything, but nobody reads past their end.
    std::vector<uint8_t> words = words_of({7 << 5 | 6, 6, 5, 1, 138, 115, 20});
    words[130] = 255;
    for (int first = 0; first < 256; first++) {
        words[132] = static_cast<uint8_t>(first);
        read_edid(words, display);
        read_edid({words.begin(), words.begin() + 128 + first / 2}, display);
    }
    words[27] = 0;  // a red that is none
    display = {};
    read_edid(words, display);
    check(display.red.x == unknown.red.x, "colours that cannot be are left out");
}

void check_colours() {
    HdrDisplay display;
    const auto look = [&](const char* what, std::initializer_list<double> wanted) {
        const ColourChange change = ordinary_colours(display);
        size_t i = 0;
        for (const double one : wanted) check_near(change.rows[i], one, std::string(what) + ", number " + std::to_string(i)), i++;
        for (size_t row = 0; row < 3; row++) check_near(change.rows[3 * row] + change.rows[3 * row + 1] + change.rows[3 * row + 2], 1, std::string(what) + ": white stays white");
    };
    // ITU-R BT.2087 has these for ordinary colours.
    look("an ordinary display", {0.6274, 0.3293, 0.0433, 0.0691, 0.9195, 0.0114, 0.0164, 0.0880, 0.8956});
    // One with fuller colours shows ordinary pictures in those, as far as the player wants.
    display.red = {0.68f, 0.31f};
    display.green = {0.265f, 0.69f};
    display.blue = {0.15f, 0.06f};
    const float full = ordinary_colours(display).rows[0];
    display.spread = 0;
    look("with the colours of ordinary ones", {0.6274, 0.3293, 0.0433});
    display.spread = 0.5f;
    const float half = ordinary_colours(display).rows[0];
    check(full > half && half > 0.63f, "or something in between");
    // A phone gets the lights of Display P3.
    display = {};
    display.headroom = 4;
    look("a phone", {0.8225, 0.1775, 0, 0.0332, 0.9668, 0, 0.0171, 0.0724, 0.9105});
    // Windows sees to all of that by itself.
    display = {};
    display.takes_light = true;
    look("Windows", {1, 0, 0, 0, 1, 0, 0, 0, 1});
}

}  // namespace

int main() {
    check_words();
    check_colours();
    return result();
}
