// Drawing sprites.
#include <algorithm>
#include <cmath>

#include "core/single.h"
#include "draw/drawing.h"

namespace beyond {

void Drawing::add_file_sprites(const Game& game) {
    for (const Game::Sprite& from : game.sprites) {
        Sprite sprite;
        sprite.width = from.width;
        sprite.height = from.height;
        sprite.origin_x = from.origin_x;
        sprite.origin_y = from.origin_y;
        sprite.sliced = from.has_nine_slice && from.nine_slice.enabled;
        sprite.nine_slice = from.nine_slice;
        for (const int number : from.pictures) sprite.pictures.push_back(make_picture(game.texture_items[static_cast<size_t>(number)]));
        sprites_.push_back(std::move(sprite));
    }
}

namespace {

// Worked out in 32 bits: 0.4, when it is what adding and subtracting left of it, still gives 102. What is not a number gives 0.
int opacity(double alpha) { return alpha > 0 ? static_cast<int>(std::min(static_cast<float>(alpha), 1.0f) * 255.0f) : 0; }

}  // namespace

void Drawing::set_alpha(double alpha) { alpha_ = opacity(alpha); }

uint32_t Drawing::blend(int colour, double alpha) {
    return (static_cast<uint32_t>(colour) & 0xffffff) | static_cast<uint32_t>(opacity(alpha)) << 24;
}

Drawing::Place Drawing::place_at(double x, double y, double angle, uint32_t colour) {
    Place place{static_cast<float>(x), static_cast<float>(y), 1, 0, colour};
    if (angle < 0 || angle > 0) {
        const float turn = radians(static_cast<float>(angle));
        place.cosine = single::cosine(turn);
        place.sine = single::sine(turn);
    }
    return place;
}

const Drawing::Sprite* Drawing::find_sprite(int sprite) const {
    const auto* list = &sprites_;
    if (local_sprite(sprite)) {
        const int bank = (sprite - kLocal) / kBankSize;
        if (bank >= kLocalBanks) return nullptr;
        list = &banks_[static_cast<size_t>(bank)].sprites;
        sprite = (sprite - kLocal) % kBankSize;
    }
    if (static_cast<size_t>(sprite) >= list->size()) return nullptr;
    const Sprite& one = (*list)[static_cast<size_t>(sprite)];
    return one.pictures.empty() ? nullptr : &one;
}

const Drawing::Picture& Drawing::picture_of(const Sprite& sprite, double picture) {
    const double count = static_cast<double>(sprite.pictures.size());
    double place = std::trunc(picture);
    if (!(place >= 0 && place < count)) {
        place = std::fmod(place, count);
        place = place < 0 ? place + count : place > 0 ? place : 0;  // 0 also for what is not a number
    }
    return sprite.pictures[static_cast<size_t>(place)];
}

Vertex* Drawing::one_quad(int texture, const Rectangle& where, const Rectangle& from, const Place& place) {
    Vertex corners[4] = {{where.left, where.top, place.colour, from.left, from.top},
                         {where.right, where.top, place.colour, from.right, from.top},
                         {where.right, where.bottom, place.colour, from.right, from.bottom},
                         {where.left, where.bottom, place.colour, from.left, from.bottom}};
    turn(corners, 4, place);
    if (graphics.is_beside(corners, 4)) return nullptr;
    Vertex* const room = graphics.quads(1, texture);
    std::copy_n(corners, 4, room);
    return room;
}

void Drawing::turn(Vertex* vertices, int count, const Place& place) {
    using single::fused;  // GameMaker's player rounds a product and a sum together, in this order. It shows at 45 degrees
    const bool turned = place.sine < 0 || place.sine > 0 || place.cosine < 1;
    for (Vertex* vertex = vertices; vertex < vertices + count; vertex++) {
        const float x = vertex->x, y = vertex->y;
        vertex->x = turned ? fused(x, place.cosine, fused(y, place.sine, place.x)) : place.x + x;
        vertex->y = turned ? fused(-x, place.sine, fused(y, place.cosine, place.y)) : place.y + y;
    }
}

Vertex* Drawing::put(const Picture& picture, Rectangle part, const Mapping& across, const Mapping& down, const Place& place) {
    part.left = std::max(part.left, picture.left);
    part.top = std::max(part.top, picture.top);
    part.right = std::min(part.right, picture.left + picture.width);
    part.bottom = std::min(part.bottom, picture.top + picture.height);
    if (part.left >= part.right || part.top >= part.bottom) return nullptr;
    const float u = (picture.u2 - picture.u1) / picture.width, v = (picture.v2 - picture.v1) / picture.height;
    const Rectangle from{picture.u1 + (part.left - picture.left) * u, picture.v1 + (part.top - picture.top) * v,
                         picture.u1 + (part.right - picture.left) * u, picture.v1 + (part.bottom - picture.top) * v};
    return one_quad(picture.texture, {across(part.left), down(part.top), across(part.right), down(part.bottom)}, from, place);
}

void Drawing::whole(const Sprite& sprite, const Picture& picture, float width, float height, const Mapping& across, const Mapping& down,
                    const Place& place) {
    if (sprite.sliced) return slices(sprite, picture, width, height, across(0), down(0), place);
    put(picture, {picture.left, picture.top, picture.left + picture.width, picture.top + picture.height}, across, down, place);
}

namespace {

// A stretch of the picture and the room that it fills, along one side.
struct Span {
    float from = 0, length = 0;  // in the picture
    float to = 0, room = 0;      // on the target
};

// The borders keep their size. Where the room is too small for both, the first one comes first and the second is cut off.
void cut(int size, int border, int other_border, float whole, Span spans[3]) {
    const float first = static_cast<float>(border), last = static_cast<float>(other_border), all = static_cast<float>(size);
    const float end = std::min(first, whole), start = std::max(end, whole - last);
    spans[0] = {0, end, 0, end};
    spans[1] = {first, all - first - last, end, start - end};
    spans[2] = {all - last, whole - start, start, whole - start};
}

}  // namespace

void Drawing::slices(const Sprite& sprite, const Picture& picture, float width, float height, float left, float top, const Place& place) {
    const Game::NineSlice& slice = sprite.nine_slice;
    Span across[3], down[3];
    cut(sprite.width, slice.left, slice.right, std::fabs(width), across);
    cut(sprite.height, slice.top, slice.bottom, std::fabs(height), down);
    const float x_sign = width < 0 ? -1.0f : 1.0f, y_sign = height < 0 ? -1.0f : 1.0f;
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            const Span &x = across[column], &y = down[row];
            if (x.length <= 0 || x.room <= 0 || y.length <= 0 || y.room <= 0) continue;
            // The corners and the short side of a border have just the size they need. The rest is stretched or repeated.
            constexpr int kModes[3][3] = {{-1, 1, -1}, {0, 4, 2}, {-1, 3, -1}};  // the places of `modes`
            const int mode = kModes[row][column] < 0 ? 0 : slice.modes[kModes[row][column]];
            const float x_step = mode == 0 ? x.room : x.length, x_scale = x_step / x.length;
            const float y_step = mode == 0 ? y.room : y.length, y_scale = y_step / y.length;
            for (float down_to = 0; down_to < y.room; down_to += y_step) {
                for (float right_to = 0; right_to < x.room; right_to += x_step) {
                    const Rectangle part{x.from, y.from, x.from + std::min(x.length, (x.room - right_to) / x_scale),
                                         y.from + std::min(y.length, (y.room - down_to) / y_scale)};
                    Vertex* corners = put(picture, part, {x.from, x_sign * x_scale, left + x_sign * (x.to + right_to)},
                                          {y.from, y_sign * y_scale, top + y_sign * (y.to + down_to)}, place);
                    // Here, unlike everywhere else, GameMaker's two triangles meet between the upper right and the lower left corner.
                    // It shows on the edges of a window that is turned by 135 degrees.
                    if (corners) std::rotate(corners, corners + 3, corners + 4);
                }
            }
        }
    }
}

void Drawing::sprite(int sprite, double picture, double x, double y) {
    sprite_ext(sprite, picture, x, y, 1, 1, 0, 0xffffff, alpha());
}

void Drawing::sprite_ext(int sprite, double picture, double x, double y, double xscale, double yscale, double angle, int colour,
                         double alpha, int costume) {
    if (filter.leaves_out && filter.leaves_out(filter.self, sprite, x, y)) return;
    // HD identifies body parts and side views by their original numbers.
    const int original = sprite;
    if (filter.instead) sprite = filter.instead(filter.self, sprite);
    if (costume >= 0 && sprite == original) sprite = costume;
    const Sprite* one = find_sprite(sprite);
    if (one) sprite_around(sprite, picture, x, y, one->origin_x, one->origin_y, xscale, yscale, angle, colour, alpha);
}

void Drawing::sprite_around(int sprite, double picture, double x, double y, double origin_x, double origin_y, double xscale, double yscale,
                            double angle, int colour, double alpha) {
    const Sprite* one = find_sprite(sprite);
    if (!one) return;
    const float wide = static_cast<float>(xscale), high = static_cast<float>(yscale);
    whole(*one, picture_of(*one, picture), wide * static_cast<float>(one->width), high * static_cast<float>(one->height),
          {static_cast<float>(origin_x), wide}, {static_cast<float>(origin_y), high}, place_at(x, y, angle, blend(colour, alpha)));
}

void Drawing::sprite_part(int sprite, double picture, double left, double top, double width, double height, double x, double y) {
    sprite_part_ext(sprite, picture, left, top, width, height, x, y, 1, 1, 0xffffff, alpha());
}

void Drawing::sprite_part_ext(int sprite, double picture, double left, double top, double width, double height, double x, double y,
                              double xscale, double yscale, int colour, double alpha) {
    const Sprite* one = find_sprite(sprite);
    if (!one) return;
    const float x1 = static_cast<float>(left), y1 = static_cast<float>(top);
    const float x2 = static_cast<float>(left + width), y2 = static_cast<float>(top + height);
    put(picture_of(*one, picture), {x1, y1, x2, y2}, {x1, static_cast<float>(xscale)}, {y1, static_cast<float>(yscale)},
        place_at(x, y, 0, blend(colour, alpha)));
}

void Drawing::sprite_stretched(int sprite, double picture, double x, double y, double width, double height) {
    sprite_stretched_ext(sprite, picture, x, y, width, height, 0xffffff, alpha());
}

void Drawing::sprite_stretched_ext(int sprite, double picture, double x, double y, double width, double height, int colour,
                                   double alpha) {
    const Sprite* one = find_sprite(sprite);
    if (!one) return;
    if (filter.leaves_out && filter.leaves_out(filter.self, sprite, x + one->origin_x * width / one->width, y + one->origin_y * height / one->height)) return;
    const float wide = static_cast<float>(width), high = static_cast<float>(height);
    whole(*one, picture_of(*one, picture), wide, high, {0, wide / static_cast<float>(one->width)},
          {0, high / static_cast<float>(one->height)}, place_at(x, y, 0, blend(colour, alpha)));
}

void Drawing::sprite_tiled(int sprite, double picture, double x, double y, bool across, bool down, int colour, double alpha) {
    const Sprite* one = find_sprite(sprite);
    if (!one || one->width < 1 || one->height < 1) return;
    const Rectangle seen = graphics.visible();
    const auto first = [](double place, int size, double edge) { return place + std::floor((edge - place) / size) * size; };
    if (across) x = first(x, one->width, seen.left);
    if (down) y = first(y, one->height, seen.top);
    for (double row = y; row < seen.bottom; row += one->height) {
        for (double column = x; column < seen.right; column += one->width) {
            sprite_ext(sprite, picture, column, row, 1, 1, 0, colour, alpha);
            if (!across) break;
        }
        if (!down) break;
    }
}

}  // namespace beyond
