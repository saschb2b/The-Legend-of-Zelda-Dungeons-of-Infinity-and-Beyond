// The letters of our pages, for the program's own one, where no script can draw them yet. They look as NovaUI_Text writes them
// (game/scripts/NovaUIText.gml), with the same picture and the same shader.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "app/page_layout.h"
#include "core/archive.h"
#include "draw/graphics.h"

namespace beyond {

class PageLetters {
public:
    static constexpr int kLineHeight = 15;  // from one line to the next
    static constexpr int kTop = 2, kHeight = 11;  // where the capitals of a line begin, and how high they are

    // Takes the picture out of the pack. False with a reason if something in it is wrong.
    bool start(Graphics& graphics, const Archive& pack, std::string& error, const std::string& language = {});

    // Texts are UTF-8. All sizes are pixels of the picture. A letter that it does not have is as wide as a space and stays empty.
    int width(std::string_view text) const;
    // Breaks a text into lines that are not wider than that. A word that is too long for a line breaks too, because it may be a path.
    std::vector<std::string> lines(std::string_view text, int most) const;

    // One line. `scale` is how many pixels of the window each one of the picture takes, and x and y are such pixels.
    void write(Graphics& graphics, float x, float y, std::string_view text, float scale, uint32_t colour, float opacity) const;

private:
    // Each letter lies in a cell of its own.
    static constexpr int kCell = 20, kOverlap = 5;
    struct Letter {
        uint32_t character = 0;
        int cell = 0, width = 0;
    };

    Letter find(uint32_t character) const;

    int texture_ = 0, shader_ = -1;
    int size_ = -1, pixel_ = -1, written_ = -1;  // uniforms
    int columns_ = 1;
    Size picture_;
    std::vector<Letter> letters_;  // sorted by character
    std::string vertex_, fragment_;  // the texts of the shader, which have to stay
};

// The text of a shader in the pack, with what has to stand before it. Empty if there is none.
std::string read_shader(const Archive& pack, const std::string& name, bool vertex);

}  // namespace beyond
