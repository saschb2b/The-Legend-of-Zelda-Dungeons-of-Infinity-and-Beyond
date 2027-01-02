// Fonts, measuring and drawing text.
#include <algorithm>
#include <cmath>

#include "core/line_words.h"
#include "core/reading_order.h"
#include "core/text.h"
#include "draw/drawing.h"

#if defined(BEYOND_SDL_FLAT)
#include "draw/sdl_flat.h"
#endif

namespace beyond {

const Drawing::Glyph* Drawing::Font::find(uint32_t character) const {
    const auto place = std::lower_bound(glyphs.begin(), glyphs.end(), character, [](const Glyph& glyph, uint32_t wanted) { return glyph.character < wanted; });
    return place != glyphs.end() && place->character == character ? &*place : nullptr;
}

const Drawing::Glyph* Drawing::Font::show(uint32_t character) const {
    if (character == kSoftHyphen) return nullptr;
    if (const Glyph* glyph = find(character)) return glyph;
    constexpr uint32_t kBox = 9647;
    return find(sprite >= 0 ? plain_letter(character) : kBox);
}

float Drawing::Font::advance(uint32_t character) const {
    if (character == kFirmSpace) return advance(' ');
    if (character == kNarrowSpace) return std::ceil(advance(' ') / 2);
    if (const Glyph* glyph = show(character)) return glyph->advance;
    return character == ' ' ? space : 0;
}

void Drawing::Font::sort() {
    std::stable_sort(glyphs.begin(), glyphs.end(), [](const Glyph& a, const Glyph& b) { return a.character < b.character; });
    if (glyphs.empty()) return;
    first = static_cast<int>(glyphs.front().character);
    last = static_cast<int>(glyphs.back().character);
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
    for (const Picture& stored : from->pictures) {
        if (at >= characters.size()) break;
        const Picture picture = without_empty(stored);
        Glyph glyph;
        glyph.character = read_character(characters, at);
        glyph.picture = picture;
        glyph.x = proportional ? 0 : picture.left;
        glyph.y = picture.top;
        glyph.advance = (proportional ? picture.width : static_cast<float>(from->width)) + static_cast<float>(separation);
        font.glyphs.push_back(glyph);
    }
    font.sort();
    // A character that comes twice has its first picture
    const auto same = [](const Glyph& a, const Glyph& b) { return a.character == b.character; };
    font.glyphs.erase(std::unique(font.glyphs.begin(), font.glyphs.end(), same), font.glyphs.end());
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

int Drawing::add_letters(int sprite, const LetterSheet& sheet, int separation, std::string_view name) {
    std::string characters;
    for (const uint32_t letter : sheet.letters) append_character(characters, letter);
    const int number = add_sprite_font(sprite, characters, true, separation);
    if (number < 0) return number;
    Font& font = fonts_[static_cast<size_t>(number)];
    std::vector<Glyph> more;
    for (const LetterSheet::Marked& one : sheet.marked) {
        const Glyph* const base = font.find(one.base);
        const Glyph* const mark = font.find(one.mark);
        if (!base || !mark) continue;
        Glyph glyph = *base;
        glyph.character = one.letter;
        glyph.mark = mark->picture;
        glyph.mark_x = static_cast<float>(one.x) + mark->x;
        glyph.mark_y = static_cast<float>(one.y) + mark->y;
        more.push_back(glyph);
    }
    font.glyphs.insert(font.glyphs.end(), more.begin(), more.end());
    font.sheet = name;
    extend(font);
    return number;
}

// Only the selected language needs its extra pages. The font numbers that scripts keep do not change.
void Drawing::use_letters(const Archive& pack, const std::string& code) {
    // A switch between languages with the same sheets keeps their textures.
    const std::string chosen = pack.find("letters/" + code + "/signs") ? code : "names";
    if (language_ == chosen) return;
    language_ = chosen;
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
    letters_ = std::make_shared<LetterPages>();
    letters_->read(pack, code);
#else
    letters_.read(pack, code);
#endif
    for (Font& font : fonts_) {
        if (font.sheet.empty()) continue;
        const auto extra = [&](const Glyph& glyph) {
            return std::find(font.pages.begin(), font.pages.end(), glyph.picture.texture) != font.pages.end();
        };
        font.glyphs.erase(std::remove_if(font.glyphs.begin(), font.glyphs.end(), extra), font.glyphs.end());
        for (int texture : font.pages) graphics.remove_texture(texture);
        font.pages.clear();
        extend(font);
    }
}

void Drawing::extend(Font& font) {
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
    const auto& letters = letters_;
#else
    const auto* letters = &letters_;
#endif
    if (letters && !letters->signs.empty() && !font.sheet.empty() && !font.glyphs.empty()) {
        const bool smooth = font.sheet == "sNovaSerif" || font.sheet == "sNovaSans";
        const bool small = font.sheet == "sFont_Small", shaded = font.sheet == "sNovaLetters";
        const int size = smooth ? 40 : shaded ? 20 : small ? 12 : 16;
        const int texture = font.glyphs.front().picture.texture;
        const int original = shaded ? graphics.height(texture) : 0;
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
        // Group a few neighbours so an isolated character never needs a whole
        // 960-square texture in the page cache.
        const int across = smooth ? 4 : 8, down = smooth ? 2 : 4;
        // Keep the original columns for pixel lettering so SDL rounds each edge
        // to the same texel. Two rows need just 35,200 bytes during the map draw.
        const int shaded_height = std::min(2 * size, original);
        font.glyphs.reserve(font.glyphs.size() + letters->signs.size());
#else
        const int across = 24, down = 24;
        // The shader snaps to the texels of the original sheet, even in a line with both alphabets.
        const int shaded_height = original;
#endif
        const int width = shaded ? graphics.width(texture) : std::min(across, static_cast<int>(letters->signs.size())) * size;
        const int columns = width / size;
        const int height = shaded ? shaded_height : std::min(down, (static_cast<int>(letters->signs.size()) + columns - 1) / columns) * size;
        const size_t count = static_cast<size_t>(columns * (height / size));
        for (size_t first = 0; count && first < letters->signs.size(); first += count) {
            const size_t end = std::min(first + count, letters->signs.size());
            const auto ink = [=, name = font.sheet](Pixels& page) {
                page = {width, height, std::vector<uint8_t>(static_cast<size_t>(width * height * 4))};
                for (size_t i = first; i < end; i++) {
                    const int cell = static_cast<int>(i - first);
                    letters->paint(page, cell % columns * size, cell / columns * size, i, name);
                }
#if defined(BEYOND_SDL_FLAT)
                SdlFlat::letters(page, name);
#endif
                return true;
            };
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
            const Picture sheet = whole_texture(graphics.add_page(width, height, ink));
#else
            Pixels page;
            ink(page);
            const Picture sheet = whole_texture(graphics.add_texture(page));
#endif
            font.pages.push_back(sheet.texture);
            for (size_t i = first; i < end; i++) {
                const int cell = static_cast<int>(i - first);
                Glyph glyph;
                glyph.character = letters->signs[i];
                glyph.picture = part_of(sheet, static_cast<float>(cell % columns * size), static_cast<float>(cell / columns * size),
                                        static_cast<float>(size), static_cast<float>(size));
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
                if (shaded && height < original) {
                    // SDL truncates the source edges to texels. Compute them in
                    // the original sheet first, then move them to the two-row page.
                    const int row = static_cast<int>(i / static_cast<size_t>(columns)) % (original / size);
                    const float step = 1.0f / static_cast<float>(original);
                    const float top = static_cast<float>(row * size) * step;
                    const float offset = static_cast<float>((row - cell / columns) * size);
                    const auto local = [&](float v) { return (v * static_cast<float>(original) - offset) / static_cast<float>(height); };
                    glyph.picture.v1 = local(top);
                    glyph.picture.v2 = local(top + static_cast<float>(size) * step);
                }
#endif
                if (smooth) {
                    glyph.picture.width = 70;
                    glyph.picture.height = 74;
                }
                glyph.advance = static_cast<float>(letters->advance(i, font.sheet));
                font.glyphs.push_back(glyph);
            }
        }
    }
    font.sort();
}

const Drawing::Font* Drawing::find_font(int font) const {
    return font >= 0 && static_cast<size_t>(font) < fonts_.size() ? &fonts_[static_cast<size_t>(font)] : nullptr;
}

// --- Lines -----------------------------------------------------------------------------------------------------------

// Lines end at a line break, and before the last word that would make them too wide. Only a real space is dropped. A word that
// is wider than that stays whole.
void Drawing::break_lines(const Font& font, std::string_view text, float most) {
    lines_.clear();
    Line line;
    size_t gap = 0;
    float gap_width = 0;
    const auto next = [&](size_t begin) {
        lines_.push_back(line);
        line = {begin, begin, 0};
        gap = begin;
    };
    for (size_t at = 0; at < text.size();) {
        if (most >= 0 && (at == 0 || text[at - 1] == '\n' || text[at - 1] == '\r')) {
            const size_t end = text.find_first_of("\r\n", at);
            const auto words = line_words(text.substr(at, end - at));
            if (!words.empty()) {
                const auto width = [&](std::string_view word) {
                    float used = 0;
                    for (size_t i = 0; i < word.size();) used += font.advance(read_character(word, i));
                    return used;
                };
                for (const auto row : wrap_words(words, most, width)) {
                    const auto begin = static_cast<size_t>(row.data() - text.data());
                    lines_.push_back({begin, begin + row.size(), width(row)});
                }
                if (end == text.npos) return;
                at = end + 1;
                if (text[end] == '\r' && at < text.size() && text[at] == '\n') at++;
                gap = at;
                line = {at, at, 0};
                continue;
            }
        }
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
                                   double yscale, double angle, bool ordered) {
    const Font* font = find_font(font_);
    if (!font || text.empty()) return;
    break_lines(*font, text, static_cast<float>(width));
    const float x_scale = static_cast<float>(xscale), y_scale = static_cast<float>(yscale);
    const float step = separation < 0 ? font->height : static_cast<float>(separation), further = static_cast<float>(lines_.size() - 1);
    // GameMaker goes from letter to letter with the scaled widths and rounds each place that it comes to. A letter's edge often
    // lies exactly on the middle of a pixel, and then that decides.
    const auto go = [&](Place& pen, float across, float down) {
        across *= x_scale, down *= y_scale;
        pen.x += across * pen.cosine + down * pen.sine;
        pen.y += down * pen.cosine - across * pen.sine;
    };
    // It cuts the half of an odd width or height, but only of a text in its natural size.
    const bool natural = !(x_scale < 1 || x_scale > 1 || y_scale < 1 || y_scale > 1 || angle < 0 || angle > 0);
    const auto half = [&](float length) { return natural ? std::floor(length / 2) : length / 2; };
    const float tops[] = {0, -half(font->height) - further * half(step), -font->height - further * step};
    Place first = place_at(x, y, angle, blend(colour_, alpha()));  // of the line
    go(first, 0, tops[vertical_]);
    for (const Line& line : lines_) {
        const float lefts[] = {0, -half(line.width), -line.width};
        Place pen = first;
        go(pen, lefts[horizontal_], 0);
        const Place begin = pen;
        uint32_t before = 0;
        std::string_view row = text.substr(line.begin, line.end - line.begin);
        std::string visual;
        if (!ordered && right_to_left(row)) {
            visual = visual_line(row);
            row = visual;
        }
        for (size_t at = 0; at < row.size();) {
            const uint32_t character = read_character(row, at);
            const Glyph* glyph = font->show(character);
            if (!glyph) {
                go(pen, font->advance(character), 0);
                continue;
            }
            if (glyph->kerning && before) {
                for (const Game::Kerning& pair : *glyph->kerning) {
                    if (static_cast<uint32_t>(pair.character) == before) go(pen, static_cast<float>(pair.amount), 0);
                }
            }
            const auto show = [&](const Picture& picture, float across, float down) {
                const float left = across * x_scale, top = down * y_scale;
                one_quad(picture.texture, {left, top, left + picture.width * x_scale, top + picture.height * y_scale},
                         {picture.u1, picture.v1, picture.u2, picture.v2}, pen);
            };
            const bool blank = character == 0x3000 || character == ' ' || character == kFirmSpace || character == kNarrowSpace;
            if (!blank) show(glyph->picture, glyph->x, glyph->y);  // a sprite font may have a picture of a space, which is not drawn
            if (glyph->mark.texture) show(glyph->mark, glyph->mark_x, glyph->mark_y);
            go(pen, glyph->advance, 0);
            before = character;
        }
        if (seen_lines) note_line(text.substr(line.begin, line.end - line.begin), begin, pen, font->height * y_scale);
        go(first, 0, step);
    }
}

void Drawing::note_line(std::string_view text, const Place& begin, const Place& end, float height) {
    const Matrix& projection = graphics.matrix(Graphics::kProjection);
    const Matrix all = graphics.matrix(Graphics::kWorld) * graphics.matrix(Graphics::kView) * projection;
    const Area& port = graphics.port();
    const float down_x = height * begin.sine, down_y = height * begin.cosine;
    SeenLine seen = {std::string(text), graphics.target(), {1e9f, 1e9f, -1e9f, -1e9f}};
    for (const Point& corner : {Point{begin.x, begin.y}, Point{end.x, end.y}, Point{begin.x + down_x, begin.y + down_y}, Point{end.x + down_x, end.y + down_y}}) {
        const auto place = [&](int side) { return corner.x * all.at[side] + corner.y * all.at[4 + side] + all.at[12 + side]; };
        const float across = place(0) / place(3), down = place(1) / place(3) * (projection.at[5] < 0 ? -1.0f : 1.0f);  // a window has its first row at the top
        const float x = static_cast<float>(port.x) + (across + 1) / 2 * static_cast<float>(port.width);
        const float y = static_cast<float>(port.y) + (down + 1) / 2 * static_cast<float>(port.height);
        seen.box = {std::min(seen.box.left, x), std::min(seen.box.top, y), std::max(seen.box.right, x), std::max(seen.box.bottom, y)};
    }
    seen_lines->push_back(std::move(seen));
}

}  // namespace beyond
