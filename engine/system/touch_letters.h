// The letters for what the buttons on a touch screen say, PAUSE, BAG and STATUS in every language. They lie in touch/controls.png, and touch/letters.txt says
// which ones there are and how wide. tools/touch_picture.py makes both.
#pragma once

#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace beyond {

// A word of these letters. Its lengths are in sizes of the letters.
struct TouchWord {
    struct Letter {
        int cell = 0;      // which one of the picture,
        float middle = 0;  // and where the middle of that goes, from the beginning of the word
    };
    std::vector<Letter> letters{};
    float width = 0, size = 1;  // that one is less where the word had to get smaller
};

class TouchLetters {
public:
    // Where they are, in pixels of the picture: so many cells in a row, how large each is, where the rows begin and on which line of them the letters stand.
    static constexpr int kInRow = 64, kWidth = 32, kHeight = 40, kRows[] = {10, 204, 244}, kLine = 30, kSize = 28;

    void read(std::string_view file);
    // In capitals. Nothing if a letter is not there.
    TouchWord write(std::string_view text, bool turkish = false) const;

private:
    struct Letter {
        uint32_t character = 0;
        int width = 0;                                // in thousandths of the size
        std::vector<std::pair<uint32_t, int>> more{};  // before such a letter it is so much wider, mostly less than 0
    };
    const Letter* find(uint32_t character) const;

    std::vector<Letter> letters_;
};

}  // namespace beyond
