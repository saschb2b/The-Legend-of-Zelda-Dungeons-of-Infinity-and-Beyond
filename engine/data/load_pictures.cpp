// Everything about pictures: where they lie, sprites, tile sets, fonts, shaders and effects.
#include <algorithm>
#include <cstring>

#include "core/png.h"
#include "data/loader.h"

namespace beyond {
namespace {

// Whether the pixels from `first` to `last` are at least one, and few enough that no arithmetic with them overflows.
bool is_side(int first, int last) { return last >= first && int64_t{last} - first < 65536; }

}  // namespace

void Loader::texture_items() {
    item_addresses_ = list(enter("TPAG").at, 22);
    for (const size_t at : item_addresses_) {
        const Bytes in = file_.part(at, 22);
        Game::TextureItem item;
        item.source_x = in.u16(0);
        item.source_y = in.u16(2);
        item.source_width = in.u16(4);
        item.source_height = in.u16(6);
        item.target_x = in.u16(8);
        item.target_y = in.u16(10);
        item.target_width = in.u16(12);
        item.target_height = in.u16(14);
        item.bound_width = in.u16(16);
        item.bound_height = in.u16(18);
        item.page = in.i16(20);
        game_.texture_items.push_back(item);
    }
}

int Loader::texture_item(uint32_t address) const {
    const auto found = std::lower_bound(item_addresses_.begin(), item_addresses_.end(), address);
    return found != item_addresses_.end() && *found == address ? static_cast<int>(found - item_addresses_.begin()) : -1;
}

void Loader::textures() {
    std::vector<size_t> starts;
    for (const size_t at : list(enter("TXTR").at, 28)) starts.push_back(file_.u32(at + 24));
    starts.push_back(chunk_.end);  // each file ends where the next one begins
    for (size_t i = 0; i + 1 < starts.size(); ++i) {
        Game::Texture texture;
        if (starts[i] < chunk_.begin || starts[i] > starts[i + 1]) return wrong("a texture page has no place", starts[i]);
        texture.file = file_.part(starts[i], starts[i + 1] - starts[i]);
        if (!read_png_size(texture.file, texture.width, texture.height)) return wrong("a texture page is no PNG file", starts[i]);
        game_.textures.push_back(texture);
    }
}

bool read_page(const Game::Texture& texture, Pixels& page) {
    if (texture.file.size == 0) {
        page = {texture.width, texture.height, std::vector<uint8_t>(4 * static_cast<size_t>(texture.width) * static_cast<size_t>(texture.height))};
    } else if (!read_png(texture.file, page)) {
        return false;
    }
    for (const Game::Patch& patch : texture.patches) {
        const size_t row = 4 * static_cast<size_t>(patch.pixels.width);
        for (int y = 0; y < patch.pixels.height; ++y) {
            const size_t to = 4 * (static_cast<size_t>(patch.y + y) * static_cast<size_t>(page.width) + static_cast<size_t>(patch.x));
            memcpy(page.rgba.data() + to, patch.pixels.rgba.data() + static_cast<size_t>(y) * row, row);
        }
    }
    return true;
}

void Loader::sprites() {
    for (const size_t at : list(enter("SPRT").at, 64)) {
        Cursor in = cursor(at);
        Game::Sprite sprite;
        sprite.name = text(in);
        sprite.width = in.whole();
        sprite.height = in.whole();
        sprite.left = in.whole();
        sprite.right = in.whole();
        sprite.bottom = in.whole();
        sprite.top = in.whole();
        sprite.transparent = in.yes();
        sprite.smooth = in.yes();
        sprite.preload = in.yes();
        sprite.box_mode = in.whole();
        sprite.separate_masks = in.whole();
        sprite.origin_x = in.whole();
        sprite.origin_y = in.whole();
        if (!is_side(1, sprite.width) || !is_side(1, sprite.height)) wrong("a sprite has a wrong size", at);
        if (!is_side(sprite.left, sprite.right) || !is_side(sprite.top, sprite.bottom)) wrong("a sprite has a wrong box", at);
        // Sprites from newer versions of GameMaker have more fields here. The others play 30 pictures a second.
        if (in.in.i32(in.at) == -1) {
            in.skip(4);
            const int form = in.whole(), kind = in.whole();
            if ((form != 2 && form != 3) || kind != 0) wrong("an unknown kind of sprite", at);
            sprite.speed = in.real();
            sprite.speed_kind = in.whole();
            in.skip(4);  // pointer to messages of its time line, none in this game
            const size_t slices = form >= 3 ? in.bits() : 0;
            if (slices) {
                if (slices < chunk_.begin || !in.in.has(slices, 40)) wrong("a nine-slice has no place", at);
                Cursor slice = cursor(slices);
                sprite.has_nine_slice = true;
                sprite.nine_slice.left = slice.whole();
                sprite.nine_slice.top = slice.whole();
                sprite.nine_slice.right = slice.whole();
                sprite.nine_slice.bottom = slice.whole();
                sprite.nine_slice.enabled = slice.yes();
                for (int& mode : sprite.nine_slice.modes) mode = slice.whole();
            }
        }
        for (const uint32_t picture : pointers(in.at)) {
            sprite.pictures.push_back(texture_item(picture));
            if (sprite.pictures.back() < 0) wrong("a sprite's picture is missing", at);
        }
        if (sprite.pictures.empty()) wrong("a sprite has no picture", at);
        in.skip(4 + 4 * sprite.pictures.size());
        const size_t masks = count(in, 1);
        if (masks > 0 && good()) {  // the size of a mask is only sensible with a sensible box
            if ((masks != 1 && masks != sprite.pictures.size()) || sprite.mask_size() > (chunk_.end - in.at) / masks) {
                wrong("a sprite's masks do not fit", at);
            } else {
                sprite.mask_count = static_cast<int>(masks);
                sprite.masks = file_.part(in.at, masks * sprite.mask_size());
            }
        }
        game_.sprites.push_back(std::move(sprite));
    }
}

void Loader::tilesets() {
    for (const size_t at : list(enter("BGND").at, 64)) {
        Cursor in = cursor(at);
        Game::Tileset tileset;
        tileset.name = text(in);
        in.skip(12);
        tileset.picture = texture_item(in.bits());
        if (tileset.picture < 0) wrong("a tile set's picture is missing", at);
        in.skip(4);
        tileset.tile_width = in.whole();
        tileset.tile_height = in.whole();
        tileset.border_x = in.whole();
        tileset.border_y = in.whole();
        tileset.columns = in.whole();
        tileset.frames = in.whole();
        tileset.tiles = in.whole();
        tileset.sprite = in.whole();
        tileset.frame_length_us = in.in.i64(in.next(8));
        // Others divide by these.
        for (const int number : {tileset.tile_width, tileset.tile_height, tileset.columns, tileset.frames, tileset.tiles}) {
            if (number <= 0) wrong("a tile set has a wrong size", at);
        }
        if (tileset.frame_length_us <= 0) wrong("a tile set stands still", at);
        const uint64_t ids = uint64_t{static_cast<uint32_t>(tileset.frames)} * static_cast<uint32_t>(tileset.tiles);
        if (ids > (chunk_.end - in.at) / 4) return wrong("the tiles do not fit", at);
        tileset.tile_ids.resize(static_cast<size_t>(ids));
        for (uint32_t& id : tileset.tile_ids) id = in.bits();
        game_.tilesets.push_back(std::move(tileset));
    }
}

void Loader::fonts() {
    for (const size_t at : list(enter("FONT").at, 60)) {
        Cursor in = cursor(at);
        Game::Font font;
        font.name = text(in);
        font.face = text(in);
        font.size = in.real();
        font.bold = in.yes();
        font.italic = in.yes();
        font.first = in.in.u16(in.next(4));
        font.last = in.whole();
        font.picture = texture_item(in.bits());
        if (font.picture < 0) wrong("a font's picture is missing", at);
        font.scale_x = in.real();
        font.scale_y = in.real();
        font.ascender_offset = in.whole();
        font.ascender = in.whole();
        font.sdf_spread = in.whole();
        font.line_height = in.whole();
        for (const size_t start : list(in.at, 16)) {
            const Bytes from = in.in;
            Game::Glyph glyph;
            glyph.character = from.u16(start);
            glyph.x = from.u16(start + 2);
            glyph.y = from.u16(start + 4);
            glyph.width = from.u16(start + 6);
            glyph.height = from.u16(start + 8);
            glyph.shift = from.i16(start + 10);
            glyph.offset = from.i16(start + 12);
            const size_t pairs = from.u16(start + 14);
            if (!from.has(start + 16, 4 * pairs)) return wrong("a character does not fit", start);
            for (size_t i = 0; i < pairs; ++i) glyph.kerning.push_back({from.i16(start + 16 + 4 * i), from.i16(start + 18 + 4 * i)});
            font.glyphs.push_back(std::move(glyph));
        }
        game_.fonts.push_back(std::move(font));
    }
}

void Loader::shaders() {
    for (const size_t at : list(enter("SHDR").at, 44)) {
        Cursor in = cursor(at);
        Game::Shader shader;
        shader.name = text(in);
        shader.kind = static_cast<int>(in.bits() & 0x7FFFFFFF);
        shader.vertex = text(in);
        shader.fragment = text(in);
        in.skip(24);  // the same shader for other systems
        shader.attributes.resize(count(in, 4));
        for (std::string_view& attribute : shader.attributes) attribute = text(in);
        game_.shaders.push_back(std::move(shader));
    }
}

void Loader::filters() {
    Cursor chunk = enter("FEDS");
    if (chunk.whole() != 1) wrong("an unknown version", chunk_.begin);
    for (const size_t at : list(chunk.at, 8)) {
        Cursor in = cursor(at);
        Game::Filter filter;
        filter.name = text(in);
        filter.definition = text(in);
        game_.filters.push_back(filter);
    }
}

}  // namespace beyond
