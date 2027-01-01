// The black lines that the drawings of the game have around everything and between its parts.
//
// They stand for shade, which this view has of its own, and nothing in a world with light has a black line around it. So every pixel of one gets
// the colour of what it belongs to, and the skin (skin_painter.h) has a thin groove there in a darker tone of that. What is dark by itself, like a
// hole, keeps its colour, and so does what must be read (skin_hands.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace beyond {

class Outlines {
public:
    // Takes them out of a picture, whose pixels have red in the lowest byte. `hands` says how each of them is treated. `lines` gets how much darker
    // it is in the middle of a line there, 0 for none and 255 for black.
    void take(std::vector<uint32_t>& picture, const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines) {
        look_at(picture, width);
        find(hands, width);
        take_found(picture, hands, width, lines);
    }
    // The same in three steps
    void look_at(const std::vector<uint32_t>& picture, int width);
    void find(const std::vector<uint8_t>& hands, int width);
    void take_found(std::vector<uint32_t>& picture, const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines);
    // What was thin in the last one, even if it is only a little darker or lighter than what is beside it. The parts of a thing meet there.
    enum Seam : uint8_t { kNoSeam, kDarkSeam, kLightSeam };
    void find_seams(int width, std::vector<uint8_t>& seams);
    void clear();
    // Every pixel of a line in the last one, with the place of the pixel whose colour it got.
    template <typename Visit>
    void each(Visit&& visit) const {
        for (size_t i = 0; i < found_.size(); i++) {
            if (owners_[i] != found_[i]) visit(static_cast<size_t>(found_[i]), static_cast<size_t>(owners_[i]));
        }
    }

private:
    void find_knots(const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines);

    std::vector<uint8_t> bright_, closed_, wide_;  // of every pixel, and what that would be without anything dark and thin, or small
    std::vector<uint8_t> rows_;
    std::vector<uint32_t> before_;
    std::vector<uint32_t> found_, owners_;         // the places of all their pixels, and of those that they belong to
    std::vector<uint32_t> knot_;                   // those of a dark spot
};

}  // namespace beyond
