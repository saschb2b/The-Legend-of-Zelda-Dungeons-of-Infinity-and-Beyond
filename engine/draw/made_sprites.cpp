// Sprites that the game makes while it runs.
#include <algorithm>
#include <cmath>

#include "draw/drawing.h"

namespace beyond {

namespace {

// Making a texture takes its time, and the hero alone is made of two hundred pictures as a game begins. So the small ones share a few
// textures. Those are small as well, because many graphics processors read and write the whole of a surface for every copy.
constexpr int kPage = 128, kSmall = 40;

}  // namespace

bool Drawing::MadePage::has_place(int width, int height) {
    if (x + width > kPage) {
        y += row;
        x = row = 0;
    }
    return y + height <= kPage;
}

Drawing::Picture Drawing::whole_texture(int texture) const {
    return {texture, 0, 0, 1, 1, 0, 0, static_cast<float>(graphics.width(texture)), static_cast<float>(graphics.height(texture))};
}

// Nobody makes a sprite once more when the context is lost.
int Drawing::add_canvas(int width, int height) {
    const int canvas = graphics.add_surface(width, height);
    graphics.set_fate(canvas, Graphics::Fate::kSaved);
    return canvas;
}

// The graphics processor copies the part, so nothing has to wait for it. It cannot copy from a texture to the same one.
Drawing::Picture Drawing::copy_part(int texture, const Area& part) {
    const bool is_page = std::any_of(made_pages_.begin(), made_pages_.end(), [&](const MadePage& page) { return page.texture == texture; });
    if (!shares_pages_ || is_page || part.width > kSmall || part.height > kSmall) {
        const int copy = add_canvas(part.width, part.height);
        graphics.copy(copy, 0, 0, texture, part);
        return whole_texture(copy);
    }
    if (made_pages_.empty() || !made_pages_.back().has_place(part.width, part.height)) made_pages_.push_back({add_canvas(kPage, kPage)});
    MadePage& page = made_pages_.back();
    graphics.copy(page.texture, page.x, page.y, texture, part);
    const auto share = [](int pixels) { return static_cast<float>(pixels) / kPage; };
    const Picture picture{page.texture, share(page.x), share(page.y), share(page.x + part.width), share(page.y + part.height),
                          0, 0, static_cast<float>(part.width), static_cast<float>(part.height)};
    page.x += part.width + 1;  // an empty pixel between two
    page.row = std::max(page.row, part.height + 1);
    page.uses++;
    return picture;
}

void Drawing::remove_copy(int texture) {
    const auto page = std::find_if(made_pages_.begin(), made_pages_.end(), [&](const MadePage& one) { return one.texture == texture; });
    if (page != made_pages_.end()) {
        if (--page->uses > 0) return;
        made_pages_.erase(page);
    }
    graphics.remove_texture(texture);
}

Area Drawing::area_of(const Picture& picture) const {
    const float width = static_cast<float>(graphics.width(picture.texture));
    const float height = static_cast<float>(graphics.height(picture.texture));
    const auto pixel = [](float place) { return static_cast<int>(std::lround(place)); };
    return {pixel(picture.u1 * width), pixel(picture.v1 * height), pixel(picture.width), pixel(picture.height)};
}

void Drawing::begin_local(int bank) {
    local_ = bank;
    made_pages_.swap(banks_[static_cast<size_t>(bank)].pages);
}

void Drawing::end_local() {
    made_pages_.swap(banks_[static_cast<size_t>(local_)].pages);
    local_ = -1;
}

void Drawing::clear_local(int bank) {
    begin_local(bank);
    auto& list = banks_[static_cast<size_t>(bank)].sprites;
    for (const Sprite& one : list) {
        if (one.made) for (const Picture& picture : one.pictures) remove_copy(picture.texture);
    }
    list.clear();
    end_local();
}

int Drawing::add_sprite(Sprite sprite) {
    if (local_ >= 0) {
        auto& list = banks_[static_cast<size_t>(local_)].sprites;
        if (list.size() >= kBankSize) {
            for (const Picture& picture : sprite.pictures) remove_copy(picture.texture);
            return -1;
        }
        list.push_back(std::move(sprite));
        return kLocal + local_ * kBankSize + static_cast<int>(list.size()) - 1;
    }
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
    if (local_ >= 0) {
        const int slot = sprite - kLocal - local_ * kBankSize;
        auto& list = banks_[static_cast<size_t>(local_)].sprites;
        if (static_cast<size_t>(slot) < list.size()) list[static_cast<size_t>(slot)].pictures.push_back(copy_part(surface, part));
    } else if (!local_sprite(sprite)) {
        sprites_[static_cast<size_t>(sprite)].pictures.push_back(copy_part(surface, part));
    }
}

void Drawing::remove_sprite(int sprite) {
    if (local_sprite(sprite) || !find_sprite(sprite)) return;
    Sprite& one = sprites_[static_cast<size_t>(sprite)];
    if (one.made) {
        for (const Picture& picture : one.pictures) remove_copy(picture.texture);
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
