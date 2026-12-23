// Fonts, measuring and drawing text.
#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "draw/drawing.h"

namespace beyond {

const Drawing::Glyph* Drawing::Font::find(uint32_t character) const {
    const auto place = std::lower_bound(glyphs.begin(), glyphs.end(), character, [](const Glyph& glyph, uint32_t wanted) { return glyph.character < wanted; });
    return place != glyphs.end() && place->character == character ? &*place : nullptr;
}

const Drawing::Glyph* Drawing::Font::show(uint32_t character) const {
    const Glyph* glyph = find(character);
    if (glyph || sprite >= 0) return glyph;
    constexpr uint32_t kBox = 9647;
    return find(kBox);
}

float Drawing::Font::advance(uint32_t character) const {
    if (const Glyph* glyph = show(character)) return glyph->advance;
    return character == ' ' ? space : 0;
}

void Drawing::add_file_fonts(const Game& game) {
    for (const Game::Font& from : game.fonts) {
        Font font;
        font.name = from.name;
        font.size = from.size;
        font.first = from.first;
        font.last = from.last;
        const Picture page = make_picture(game.texture_items[static_cast<size_t>(from.picture)]);
        for (const Game::Glyph& one : from.glyphs) {
            Glyph glyph;
            glyph.character = static_cast<uint32_t>(one.character);
            // GameMaker draws one pixel more on every side, from the page's empty border.
            glyph.picture = part_of(page, static_cast<float>(one.x - 1), static_cast<float>(one.y - 1), static_cast<float>(one.width + 2),
                                    static_cast<float>(one.height + 2));
            glyph.x = static_cast<float>(one.offset - 1);
            glyph.y = -1;
            glyph.advance = static_cast<float>(one.shift);
            glyph.kerning = &one.kerning;
            font.glyphs.push_back(glyph);
            font.height = std::max(font.height, static_cast<float>(one.height));
        }
        fonts_.push_back(std::move(font));
    }
}

int Drawing::add_sprite_font(int sprite, std::string_view characters, bool proportional, int separation) {
    const Sprite* from = find_sprite(sprite);
    if (!from) return -1;
    Font font;
    font.sprite = sprite;
    font.height = static_cast<float>(from->height);
    font.space = static_cast<float>(from->width + separation);
    size_t at = 0;
    for (const Picture& picture : from->pictures) {
        if (at >= characters.size()) break;
        Glyph glyph;
        glyph.character = read_character(characters, at);
        if (std::any_of(font.glyphs.begin(), font.glyphs.end(), [&](const Glyph& other) { return other.character == glyph.character; })) continue;
        glyph.picture = picture;
        glyph.x = proportional ? 0 : picture.left;
        glyph.y = picture.top;
        glyph.advance = (proportional ? picture.width : static_cast<float>(from->width)) + static_cast<float>(separation);
        font.glyphs.push_back(glyph);
    }
    std::sort(font.glyphs.begin(), font.glyphs.end(), [](const Glyph& a, const Glyph& b) { return a.character < b.character; });
    if (!font.glyphs.empty()) {
        font.first = static_cast<int>(font.glyphs.front().character);
        font.last = static_cast<int>(font.glyphs.back().character);
    }
    fonts_.push_back(std::move(font));
    return static_cast<int>(fonts_.size()) - 1;
}

int Drawing::add_sprite_font(int sprite, int first, bool proportional, int separation) {
    const Sprite* from = find_sprite(sprite);
    if (!from) return -1;
    std::string characters;
    for (size_t i = 0; i < from->pictures.size(); i++) append_character(characters, static_cast<uint32_t>(first) + static_cast<uint32_t>(i));
    return add_sprite_font(sprite, characters, proportional, separation);
}

const Drawing::Font* Drawing::find_font(int font) const {
    return font >= 0 && static_cast<size_t>(font) < fonts_.size() ? &fonts_[static_cast<size_t>(font)] : nullptr;
}

// --- Lines -----------------------------------------------------------------------------------------------------------

// Lines end at a line break, and at the last space before they would become wider than `most`. That space is dropped. A word that
// is wider than that stays whole.
void Drawing::break_lines(const Font& font, std::string_view text, float most) {
    lines_.clear();
    Line line;
    size_t gap = 0;  // the last space of this line, if it is not at the line's beginning
    float gap_width = 0;
    const auto next = [&](size_t begin) {
        lines_.push_back(line);
        line = {begin, begin, 0};
        gap = begin;
    };
    for (size_t at = 0; at < text.size();) {
        const size_t here = at;
        const uint32_t character = read_character(text, at);
        if (character == '\n' || character == '\r') {
            if (character == '\r' && at < text.size() && text[at] == '\n') at++;
            next(at);
            continue;
        }
        if (character == ' ') {
            gap = here;
            gap_width = line.width;
        }
        const float advance = font.advance(character);
        if (most >= 0 && line.width + advance > most && gap > line.begin) {
            line.end = gap;
            line.width = gap_width;
            at = gap + 1;
            next(at);
            continue;
        }
        line.width += advance;
        line.end = at;
    }
    lines_.push_back(line);
}

float Drawing::text_width(std::string_view text) { return text_width_ext(text, -1, -1); }
float Drawing::text_height(std::string_view text) { return text_height_ext(text, -1, -1); }

float Drawing::text_width_ext(std::string_view text, double, double width) {
    const Font* font = find_font(font_);
    if (!font || text.empty()) return 0;
    break_lines(*font, text, static_cast<float>(width));
    float most = 0;
    for (const Line& line : lines_) most = std::max(most, line.width);
    return most;
}

float Drawing::text_height_ext(std::string_view text, double separation, double width) {
    const Font* font = find_font(font_);
    if (!font || text.empty()) return 0;
    break_lines(*font, text, static_cast<float>(width));
    return font->height + static_cast<float>(lines_.size() - 1) * (separation < 0 ? font->height : static_cast<float>(separation));
}

// --- Drawing ---------------------------------------------------------------------------------------------------------

void Drawing::text(double x, double y, std::string_view text) { text_ext_transformed(x, y, text, -1, -1, 1, 1, 0); }

void Drawing::text_ext(double x, double y, std::string_view text, double separation, double width) {
    text_ext_transformed(x, y, text, separation, width, 1, 1, 0);
}

void Drawing::text_transformed(double x, double y, std::string_view text, double xscale, double yscale, double angle) {
    text_ext_transformed(x, y, text, -1, -1, xscale, yscale, angle);
}

void Drawing::text_ext_transformed(double x, double y, std::string_view text, double separation, double width, double xscale,
                                   double yscale, double angle) {
    const Font* font = find_font(font_);
    if (!font || text.empty()) return;
    break_lines(*font, text, static_cast<float>(width));
    const Place place = place_at(x, y, angle, blend(colour_, alpha()));
    const float x_scale = static_cast<float>(xscale), y_scale = static_cast<float>(yscale);
    const float step = separation < 0 ? font->height : static_cast<float>(separation), further = static_cast<float>(lines_.size() - 1);
    // GameMaker cuts the half of an odd width or height.
    const float tops[] = {0, -std::floor(font->height / 2) - further * std::floor(step / 2), -font->height - further * step};
    float top = tops[vertical_];
    for (const Line& line : lines_) {
        const float pens[] = {0, -std::floor(line.width / 2), -line.width};
        float pen = pens[horizontal_];
        uint32_t before = 0;
        for (size_t at = line.begin; at < line.end;) {
            const uint32_t character = read_character(text, at);
            const Glyph* glyph = font->show(character);
            if (!glyph) {
                pen += font->advance(character);
                continue;
            }
            if (glyph->kerning && before) {
                for (const Game::Kerning& pair : *glyph->kerning) {
                    if (static_cast<uint32_t>(pair.character) == before) pen += static_cast<float>(pair.amount);
                }
            }
            if (character != ' ') {  // a sprite font may have a picture for it, which is not drawn
                const Picture& picture = glyph->picture;
                const float left = (pen + glyph->x) * x_scale, up = (top + glyph->y) * y_scale;
                quad(picture.texture, {left, up, left + picture.width * x_scale, up + picture.height * y_scale},
                     {picture.u1, picture.v1, picture.u2, picture.v2}, place);
            }
            pen += glyph->advance;
            before = character;
        }
        top += step;
    }
}

}  // namespace beyond
