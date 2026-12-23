// Sprites that the game makes while it runs.
#include <cmath>

#include "draw/drawing.h"

namespace beyond {

Drawing::Picture Drawing::whole_texture(int texture) const {
    return {texture, 0, 0, 1, 1, 0, 0, static_cast<float>(graphics.width(texture)), static_cast<float>(graphics.height(texture))};
}

// The graphics processor copies the part, so nothing has to wait for it.
Drawing::Picture Drawing::copy_part(int texture, const Area& part) {
    const int copy = graphics.add_surface(part.width, part.height);
    graphics.copy(copy, 0, 0, texture, part);
    return whole_texture(copy);
}

Area Drawing::area_of(const Picture& picture) const {
    const float width = static_cast<float>(graphics.width(picture.texture));
    const float height = static_cast<float>(graphics.height(picture.texture));
    const auto pixel = [](float place) { return static_cast<int>(std::lround(place)); };
    return {pixel(picture.u1 * width), pixel(picture.v1 * height), pixel(picture.width), pixel(picture.height)};
}

int Drawing::add_sprite(Sprite sprite) {
    sprites_.push_back(std::move(sprite));
    return static_cast<int>(sprites_.size()) - 1;
}

int Drawing::add_sprite(int surface, const Area& part, int origin_x, int origin_y) {
    if (!graphics.is_surface(surface) || part.width < 1 || part.height < 1) return -1;
    Sprite sprite{part.width, part.height, origin_x, origin_y, {copy_part(surface, part)}};
    sprite.made = true;
    return add_sprite(std::move(sprite));
}

int Drawing::add_sprite(const Pixels& strip, int count, int origin_x, int origin_y) {
    if (count < 1 || strip.width < count || strip.height < 1) return -1;
    Sprite sprite{strip.width / count, strip.height, origin_x, origin_y};
    sprite.made = true;
    const Picture all = whole_texture(graphics.add_texture(strip));
    for (int i = 0; i < count; i++) {
        sprite.pictures.push_back(part_of(all, static_cast<float>(i * sprite.width), 0, static_cast<float>(sprite.width), all.height));
    }
    return add_sprite(std::move(sprite));
}

int Drawing::duplicate_sprite(int sprite) {
    const Sprite* one = find_sprite(sprite);
    if (!one) return -1;
    Sprite twin = *one;  // The pages of the game file stay, so its sprites can share them
    if (twin.made) {
        for (Picture& picture : twin.pictures) picture = copy_part(picture.texture, area_of(picture));
    }
    return add_sprite(std::move(twin));
}

void Drawing::add_picture(int sprite, int surface, const Area& part) {
    const Sprite* one = find_sprite(sprite);
    if (!one || !one->made || !graphics.is_surface(surface) || part.width < 1 || part.height < 1) return;
    sprites_[static_cast<size_t>(sprite)].pictures.push_back(copy_part(surface, part));
}

void Drawing::remove_sprite(int sprite) {
    if (!find_sprite(sprite)) return;
    Sprite& one = sprites_[static_cast<size_t>(sprite)];
    if (one.made) {
        for (const Picture& picture : one.pictures) graphics.remove_texture(picture.texture);
    }
    one = {};
}

bool Drawing::read_picture(int sprite, double picture, Pixels& pixels) {
    const Sprite* one = find_sprite(sprite);
    if (!one) return false;
    const Picture& from = picture_of(*one, picture);
    pixels = {one->width, one->height, std::vector<uint8_t>(static_cast<size_t>(one->width) * static_cast<size_t>(one->height) * 4)};
    const int surface = graphics.add_surface(one->width, one->height);
    graphics.copy(surface, static_cast<int>(from.left), static_cast<int>(from.top), from.texture, area_of(from));
    graphics.read(surface, {0, 0, one->width, one->height}, pixels.rgba.data());
    graphics.remove_texture(surface);
    return true;
}

}  // namespace beyond
