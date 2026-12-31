#include "app/page_letters.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/line_words.h"
#include "core/reading_order.h"
#include "core/text.h"
#include "data/additions.h"
#include "draw/letters.h"
#include "draw/sdl_flat.h"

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

bool PageLetters::start(Graphics& graphics, const Archive& pack, std::string& error, const std::string& language) {
    const std::string name = "pictures/sNovaLetters.png";
    const ArchiveEntry *const entry = pack.find(name), *const list = pack.find(LetterSheet::kFile);
    std::vector<uint8_t> file, signs;
    Pixels pixels;
    if (!entry || !list || !pack.read(*list, signs, error) || !pack.read(*entry, file, error) || !read_png({file.data(), file.size()}, pixels) ||
        pixels.width < kCell) {
        error = name + " is missing or cannot be read";
        return false;
    }
    columns_ = pixels.width / kCell;
    picture_ = {pixels.width, pixels.height};
    const LetterSheet sheet = LetterSheet::read({reinterpret_cast<const char*>(signs.data()), signs.size()}, "sNovaLetters");
    const int count = static_cast<int>(sheet.letters.size());
    if (count == 0 || (count + columns_ - 1) / columns_ * kCell > pixels.height) {
        error = name + " has too few letters";
        return false;
    }
    // Every letter fills its cell from the left as far as its shade goes, and there it is opaque.
    for (int cell = 0; cell < count; cell++) {
        const size_t row = static_cast<size_t>(cell / columns_ * kCell * pixels.width);
        const size_t at = 4 * (row + static_cast<size_t>(cell % columns_ * kCell)) + 3;
        int width = 0;
        while (width < kCell && pixels.rgba[at + 4 * static_cast<size_t>(width)] != 0) width++;
        letters_.push_back({sheet.letters[static_cast<size_t>(cell)], cell, width});
    }
    if (!language.empty() && pack.find("letters/" + language + "/pixels")) {
        LetterPages extra;
        extra.read(pack, language, true);
        const int cells = count + static_cast<int>(extra.signs.size());
        // The narrow Latin sheet would grow taller than a handheld's 2048-pixel texture limit.
        const int old_columns = columns_;
        columns_ = std::max(columns_, static_cast<int>(std::ceil(std::sqrt(cells))));
        picture_ = {columns_ * kCell, (cells + columns_ - 1) / columns_ * kCell};
        if (std::max(picture_.width, picture_.height) > graphics.largest_texture()) {
            error = "too many letters for the first page";
            return false;
        }
        Pixels wider{picture_.width, picture_.height, std::vector<uint8_t>(static_cast<size_t>(picture_.width * picture_.height * 4))};
        for (int cell = 0; cell < count; cell++) {
            for (int y = 0; y < kCell; y++) {
                const auto offset = [=](int columns, int width) { return 4 * ((cell / columns * kCell + y) * width + cell % columns * kCell); };
                std::copy_n(pixels.rgba.data() + offset(old_columns, pixels.width), kCell * 4, wider.rgba.data() + offset(columns_, wider.width));
            }
        }
        pixels = std::move(wider);
        for (size_t i = 0; i < extra.signs.size(); i++) {
            const int cell = count + static_cast<int>(i);
            extra.paint(pixels, cell % columns_ * kCell, cell / columns_ * kCell, i, "sNovaLetters");
            letters_.push_back({extra.signs[i], cell, extra.advance(i, "sNovaLetters") + kOverlap});
        }
    }
    std::stable_sort(letters_.begin(), letters_.end(), [](const Letter& a, const Letter& b) { return a.character < b.character; });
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
#if defined(BEYOND_SDL_FLAT)
    SdlFlat::letters(pixels, "sNovaLetters");
#endif
    texture_ = graphics.add_texture(pixels);
    return true;
}

PageLetters::Letter PageLetters::find(uint32_t character) const {
    for (const uint32_t wanted : {character, plain_letter(character), uint32_t{' '}}) {
        const auto place = std::lower_bound(letters_.begin(), letters_.end(), wanted, [](const Letter& one, uint32_t other) { return one.character < other; });
        if (place == letters_.end() || place->character != wanted) continue;
        Letter letter = *place;
        if (character == kNarrowSpace) letter.width -= (letter.width - kOverlap) / 2;
        if (character == kSoftHyphen) letter.width = kOverlap;
        return letter;
    }
    return {};
}

int PageLetters::width(std::string_view text) const {
    int width = 0;
    for (size_t at = 0; at < text.size();) width += find(read_character(text, at)).width - kOverlap;
    return width;
}

std::vector<std::string> PageLetters::lines(std::string_view text, int most) const {
    std::vector<std::string> lines;
    std::string line;
    const auto words = line_words(text);
    for (const auto part : wrap_words(words, most, [&](std::string_view one) { return width(one); })) lines.emplace_back(part);
    // A path on the first page may be wider than the screen, even without any spaces.
    while (words.empty() && !text.empty()) {
        const size_t end = std::min(text.find(' '), text.size());
        std::string_view word = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        const std::string longer = line.empty() ? std::string(word) : line + " " + std::string(word);
        if (width(longer) <= most) {
            line = longer;
            continue;
        }
        if (!line.empty()) lines.push_back(line);
        while (width(word) > most && count_characters(word) > 1) {
            size_t count = count_characters(word);
            while (count > 1 && width(word.substr(0, find_character(word, count))) > most) count--;
            const size_t bytes = find_character(word, count);
            lines.emplace_back(word.substr(0, bytes));
            word.remove_prefix(bytes);
        }
        line = word;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

void PageLetters::write(Graphics& graphics, float x, float y, std::string_view text, float scale, uint32_t colour, float opacity) const {
    if (text.empty()) return;
    std::string ordered;
    if (right_to_left(text)) {
        ordered = visual_line(text);
        text = ordered;
    }
    const float across = 1 / static_cast<float>(picture_.width), down = 1 / static_cast<float>(picture_.height);
    const float size[2] = {1 / across, 1 / down}, pixel[3] = {scale, across, down}, written[2] = {1e6f, 1};
    graphics.set_shader(shader_);
    graphics.set_uniform(size_, size, 2);
    graphics.set_uniform(pixel_, pixel, 3);
    graphics.set_uniform(written_, written, 2);
    // The shade comes first, so that it lies on no letter.
    for (const uint32_t with : {with_opacity(kShade, opacity), with_opacity(colour, opacity)}) {
        Vertex* corners = graphics.quads(static_cast<int>(count_characters(text)), texture_);
        float pen = x - 3 * scale;  // the letters begin behind their shade
        for (size_t at = 0; at < text.size();) {
            const Letter letter = find(read_character(text, at));
            const float wide = static_cast<float>(letter.width), left = pen, top = y - 2 * scale;
            const float right = left + wide * scale, bottom = top + kCell * scale;
            const float u = static_cast<float>(letter.cell % columns_ * kCell) * across, v = static_cast<float>(letter.cell / columns_ * kCell) * down;
            const float u_end = u + wide * across, v_end = v + kCell * down;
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
