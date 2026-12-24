#include "app/page_letters.h"

#include <algorithm>

#include "data/additions.h"

namespace beyond {

namespace {

constexpr uint32_t kShade = 0x0e0508;  // NovaShade, #08050E. The lowest byte is red

uint32_t with_opacity(uint32_t colour, float opacity) {
    return colour | static_cast<uint32_t>(std::clamp(opacity, 0.0f, 1.0f) * 255 + 0.5f) << 24;
}

}  // namespace

std::string read_shader(const Archive& pack, const std::string& name, bool vertex) {
    const std::string file = "shaders/" + name + (vertex ? ".vsh" : ".fsh");
    const ArchiveEntry* const entry = pack.find(file);
    std::vector<uint8_t> text;
    std::string error;
    if (!entry || !pack.read(*entry, text, error)) return {};
    return std::string(vertex ? kBeforeVertexShader : kBeforeFragmentShader).append(text.begin(), text.end());
}

bool PageLetters::start(Graphics& graphics, const Archive& pack, std::string& error) {
    const std::string name = "pictures/sNovaLetters.png";
    const ArchiveEntry* const entry = pack.find(name);
    std::vector<uint8_t> file;
    Pixels pixels;
    if (!entry || !pack.read(*entry, file, error) || !read_png({file.data(), file.size()}, pixels) || pixels.width < kCell) {
        error = name + " is missing or cannot be read";
        return false;
    }
    columns_ = pixels.width / kCell;
    picture_ = {pixels.width, pixels.height};
    if ((kLetters + columns_ - 1) / columns_ * kCell > pixels.height) {
        error = name + " has too few letters";
        return false;
    }
    // Every letter fills its cell from the left as far as its shade goes, and there it is opaque.
    for (int letter = 0; letter < kLetters; letter++) {
        const size_t row = static_cast<size_t>(letter / columns_ * kCell * pixels.width);
        const size_t at = 4 * (row + static_cast<size_t>(letter % columns_ * kCell)) + 3;
        int& width = widths_[letter];
        for (width = 0; width < kCell && pixels.rgba[at + 4 * static_cast<size_t>(width)] != 0; width++) {
        }
    }
    vertex_ = read_shader(pack, "shd_NovaLetters", true);
    fragment_ = read_shader(pack, "shd_NovaLetters", false);
    shader_ = graphics.add_shader("shd_NovaLetters", vertex_, fragment_);
    if (!graphics.shader_works(shader_)) {
        error = "the shader of the letters does not work";
        return false;
    }
    size_ = graphics.find_uniform(shader_, "u_Size");
    pixel_ = graphics.find_uniform(shader_, "u_Pixel");
    written_ = graphics.find_uniform(shader_, "u_Written");
    texture_ = graphics.add_texture(pixels);
    return true;
}

int PageLetters::width_of(char letter) const {
    const int number = letter - kFirst;
    return widths_[number >= 0 && number < kLetters ? number : 0];
}

int PageLetters::width(std::string_view text) const {
    int width = 0;
    for (const char letter : text) width += width_of(letter) - kOverlap;
    return width;
}

std::vector<std::string> PageLetters::lines(std::string_view text, int most) const {
    std::vector<std::string> lines;
    std::string line;
    while (!text.empty()) {
        const size_t end = std::min(text.find(' '), text.size());
        std::string_view word = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        const std::string longer = line.empty() ? std::string(word) : line + " " + std::string(word);
        if (width(longer) <= most) {
            line = longer;
            continue;
        }
        if (!line.empty()) lines.push_back(line);
        while (width(word) > most && word.size() > 1) {
            size_t count = word.size();
            while (count > 1 && width(word.substr(0, count)) > most) count--;
            lines.emplace_back(word.substr(0, count));
            word.remove_prefix(count);
        }
        line = word;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

void PageLetters::write(Graphics& graphics, int x, int y, std::string_view text, int scale, uint32_t colour, float opacity) const {
    if (text.empty()) return;
    const float across = 1 / static_cast<float>(picture_.width), down = 1 / static_cast<float>(picture_.height);
    const float size[2] = {1 / across, 1 / down}, pixel[3] = {static_cast<float>(scale), across, down}, written[2] = {1e6f, 1};
    graphics.set_shader(shader_);
    graphics.set_uniform(size_, size, 2);
    graphics.set_uniform(pixel_, pixel, 3);
    graphics.set_uniform(written_, written, 2);
    // The shade comes first, so that it lies on no letter.
    for (const uint32_t with : {with_opacity(kShade, opacity), with_opacity(colour, opacity)}) {
        Vertex* corners = graphics.quads(static_cast<int>(text.size()), texture_);
        int pen = x - 3 * scale;  // the letters begin behind their shade
        for (const char letter : text) {
            const int number = letter > kFirst && letter < kFirst + kLetters ? letter - kFirst : 0, wide = width_of(letter);
            const float left = static_cast<float>(pen), top = static_cast<float>(y - 2 * scale);
            const float right = left + static_cast<float>(wide * scale), bottom = top + static_cast<float>(kCell * scale);
            const float u = static_cast<float>(number % columns_ * kCell) * across, v = static_cast<float>(number / columns_ * kCell) * down;
            const float u_end = u + static_cast<float>(wide) * across, v_end = v + kCell * down;
            *corners++ = {left, top, with, u, v};
            *corners++ = {right, top, with, u_end, v};
            *corners++ = {right, bottom, with, u_end, v_end};
            *corners++ = {left, bottom, with, u, v_end};
            pen += (wide - kOverlap) * scale;
        }
    }
    graphics.set_shader(-1);
}

}  // namespace beyond
