// Start, and the pictures of the game file.
#include <algorithm>
#include <numeric>

#include "draw/drawing.h"
#include "draw/sheets.h"

#if defined(BEYOND_SDL_FLAT)
#include "draw/sdl_flat.h"
#endif

namespace beyond {

namespace {

// The outermost pixels are repeated around it. So a filter finds there what it would find beyond the edge of a texture.
Pixels with_border(const Pixels& picture) {
    constexpr size_t kPixel = 4;
    const size_t size = static_cast<size_t>(picture.width) * kPixel;
    Pixels wide{picture.width + 2, picture.height + 2, {}};
    wide.rgba.reserve(static_cast<size_t>(wide.width) * static_cast<size_t>(wide.height) * kPixel);
    for (int line = -1; line <= picture.height; line++) {
        const uint8_t* const from = picture.rgba.data() + static_cast<size_t>(std::clamp(line, 0, picture.height - 1)) * size;
        wide.rgba.insert(wide.rgba.end(), from, from + kPixel);
        wide.rgba.insert(wide.rgba.end(), from, from + size);
        wide.rgba.insert(wide.rgba.end(), from + size - kPixel, from + size);
    }
    return wide;
}

}  // namespace

bool Drawing::start(const Game& game, OpenGL::Find find, std::string& error, bool together, const std::function<void()>& meanwhile) {
    if (!graphics.start(find, error, !together)) return false;
    game_ = &game;
#if defined(BEYOND_SDL_FLAT)
    std::vector<std::string_view> sheets(game.textures.size());
    for (const auto& sprite : game.sprites) {
        if (sprite.name != "sNovaLetters" && sprite.name != "sNovaSans" && sprite.name != "sNovaSerif") continue;
        for (const int item : sprite.pictures) {
            if (item >= 0) sheets[static_cast<size_t>(game.texture_items[static_cast<size_t>(item)].page)] = sprite.name;
        }
    }
    for (const auto& page : game.textures) {
        const std::string_view sheet = sheets[pages_.size()];
        const int id = graphics.add_page(page.width, page.height, [&page, sheet](Pixels& pixels) {
            if (!read_page(page, pixels)) return false;
            SdlFlat::letters(pixels, sheet);
            return true;
        });
        if (!id) {
            error = "A page is larger than this display can draw.";
            return false;
        }
#if defined(__3DS__)
        const bool letters = sheet == "sNovaLetters" && page.width <= 1024;
        if (page.file.size && page.patches.empty() && (letters || (sheet.empty() && page.width * page.height >= 512 * 512))) {
            SdlFlat::stream_page(graphics, id, page.file, letters);
        } else SdlFlat::prepare_letters(graphics, id, sheet);
#endif
        pages_.push_back(Page{id});
    }
    if (meanwhile) meanwhile();
#else
    shares_pages_ = together;
    add_pages(game, together);
    if (!send_pages(meanwhile)) {
        error = "a texture page of the game file is damaged";
        return false;
    }
#endif
    add_file_sprites(game);
    add_file_fonts(game);
    add_file_tile_sets(game);
    for (const Game::Shader& shader : game.shaders) graphics.add_shader(shader.name, shader.vertex, shader.fragment);
    return true;
}

void Drawing::stop() {
    graphics.stop();
    *this = {};
}

bool Drawing::renew(OpenGL::Find find, std::string& error) { return graphics.renew(find, error) && send_pages({}); }

// Finds a place for each. Pages of tiles always stay apart, because tiles are drawn by themselves, and so do pictures that filters read beyond
// their edges and those whose shaders need a texture of their own.
void Drawing::add_pages(const Game& game, bool together) {
    const size_t count = game.textures.size();
    std::vector<bool> apart(count, !together);
    for (size_t number = 0; number < count; number++) apart[number] = apart[number] || game.textures[number].apart;
    const auto leave_apart = [&](int picture) {
        const Game::TextureItem& item = game.texture_items[static_cast<size_t>(picture)];
        apart[static_cast<size_t>(item.page)] = true;
    };
    for (const Game::Tileset& set : game.tilesets) {
        if (set.picture >= 0) leave_apart(set.picture);
    }
    for (const Game::Filter& one : game.filters) {
        for (const Effect::Setting& setting : make_effect(one.name).settings) {
            if (setting.sprite >= 0) leave_apart(game.sprites[static_cast<size_t>(setting.sprite)].pictures[0]);
        }
    }

    std::vector<size_t> order(count);
    std::iota(order.begin(), order.end(), size_t{0});
    const auto higher = [&](size_t one, size_t other) { return game.textures[one].height > game.textures[other].height; };
    std::stable_sort(order.begin(), order.end(), higher);
    const int side = std::min(2048, graphics.largest_texture());
    Sheets sheets(side);
    std::vector<int> textures;
    const auto place_with_others = [&](int width, int height) {
        const Sheets::Place place = sheets.add(width, height);
        while (static_cast<int>(textures.size()) < sheets.count()) textures.push_back(graphics.add_empty_texture(side, side, false, true));
        return Page{textures[static_cast<size_t>(place.sheet)], place.x, place.y, true};
    };
    pages_.resize(count);
    for (const size_t number : order) {
        const Game::Texture& page = game.textures[number];
        const bool is_alone = apart[number] || !sheets.fits(page.width, page.height);
        pages_[number] = is_alone ? Page{graphics.add_empty_texture(page.width, page.height, false, true)} : place_with_others(page.width, page.height);
    }
    if (textures.empty()) return;
    white_ = place_with_others(1, 1);
    graphics.set_white(white_.texture, white_.x, white_.y);
}

bool Drawing::send_pages(const std::function<void()>& meanwhile) {
    const auto send = [this](const Page& to, const Pixels& pixels) {
        if (!to.with_others) return graphics.fill_texture(to.texture, {0, 0, pixels.width, pixels.height}, pixels.rgba.data());
        const Pixels wide = with_border(pixels);
        graphics.fill_texture(to.texture, {to.x - 1, to.y - 1, wide.width, wide.height}, wide.rgba.data());
    };
    Pixels page;
    for (size_t number = 0; number < pages_.size(); number++) {
        if (!read_page(game_->textures[number], page)) return false;
        send(pages_[number], page);
        if (meanwhile) meanwhile();
    }
    if (white_.texture) send(white_, {1, 1, {255, 255, 255, 255}});
    return true;
}

Drawing::Picture Drawing::make_picture(const Game::TextureItem& item) const {
    const Page& page = pages_[static_cast<size_t>(item.page)];
    const float width = static_cast<float>(graphics.width(page.texture)), height = static_cast<float>(graphics.height(page.texture));
    Picture picture;
    picture.texture = page.texture;
    picture.u1 = static_cast<float>(page.x + item.source_x) / width;
    picture.v1 = static_cast<float>(page.y + item.source_y) / height;
    picture.u2 = static_cast<float>(page.x + item.source_x + item.source_width) / width;
    picture.v2 = static_cast<float>(page.y + item.source_y + item.source_height) / height;
    picture.left = static_cast<float>(item.target_x);
    picture.top = static_cast<float>(item.target_y);
    picture.width = static_cast<float>(item.target_width);
    picture.height = static_cast<float>(item.target_height);
    picture.empty = {static_cast<float>(item.empty_left), static_cast<float>(item.empty_top), static_cast<float>(item.empty_right),
                     static_cast<float>(item.empty_bottom)};
    return picture;
}

Drawing::Picture Drawing::part_of(const Picture& picture, float x, float y, float width, float height) {
    const float u = (picture.u2 - picture.u1) / picture.width, v = (picture.v2 - picture.v1) / picture.height;
    const float left = picture.u1 + (x - picture.left) * u, top = picture.v1 + (y - picture.top) * v;
    return {picture.texture, left, top, left + width * u, top + height * v, 0, 0, width, height};
}

Drawing::Picture Drawing::without_empty(const Picture& picture) {
    const Rectangle& empty = picture.empty;
    const float u = (picture.u2 - picture.u1) / picture.width, v = (picture.v2 - picture.v1) / picture.height;
    Picture part = picture;
    part.u1 += empty.left * u;
    part.v1 += empty.top * v;
    part.u2 -= empty.right * u;
    part.v2 -= empty.bottom * v;
    part.left += empty.left;
    part.top += empty.top;
    part.width -= empty.left + empty.right;
    part.height -= empty.top + empty.bottom;
    part.empty = {};
    return part;
}

}  // namespace beyond
