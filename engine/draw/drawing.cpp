// Start, and the pictures of the game file.
#include <algorithm>
#include <numeric>

#include "draw/drawing.h"
#include "draw/sheets.h"

namespace beyond {

bool Drawing::start(const Game& game, OpenGL::Find find, std::string& error, bool together, const std::function<void()>& meanwhile) {
    if (!graphics.start(find, error, !together)) return false;
    game_ = &game;
    shares_pages_ = together;
    if (!add_pages(game, together, meanwhile)) {
        error = "a texture page of the game file is damaged";
        return false;
    }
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

// Pages of tiles always stay apart, because tiles are drawn by themselves, and so do pictures that filters read beyond their edges and
// those whose shaders need a texture of their own.
bool Drawing::add_pages(const Game& game, bool together, const std::function<void()>& meanwhile) {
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
    Sheets sheets(std::min(2048, graphics.largest_texture()));
    std::vector<Sheets::Place> places(count);
    pages_.resize(count);
    for (const size_t number : order) {
        Pixels page;
        if (!read_page(game.textures[number], page)) return false;
        if (apart[number] || !sheets.fits(page)) pages_[number].texture = graphics.add_texture(page);
        else places[number] = sheets.add(page);
        if (meanwhile) meanwhile();
    }
    if (sheets.sheets().empty()) return true;
    const Sheets::Place white = sheets.add({1, 1, {255, 255, 255, 255}});  // for plain colours

    std::vector<int> textures;
    for (const Pixels& sheet : sheets.sheets()) {
        textures.push_back(graphics.add_texture(sheet));
        if (meanwhile) meanwhile();
    }
    for (size_t number = 0; number < count; number++) {
        const Sheets::Place& place = places[number];
        if (pages_[number].texture == 0) pages_[number] = {textures[static_cast<size_t>(place.sheet)], place.x, place.y};
    }
    graphics.set_white(textures[static_cast<size_t>(white.sheet)], white.x, white.y);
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
