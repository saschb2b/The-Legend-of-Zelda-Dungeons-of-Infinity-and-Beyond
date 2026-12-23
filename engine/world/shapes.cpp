#include "world/shapes.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include "core/fused.h"
#include "core/single.h"

namespace beyond {

using single::fused;

namespace {

// So close to its right or lower side a place already lies outside of a box.
constexpr float kRim = 0.00001f;

// One direction of a sprite, across or down.
struct Side {
    int first, last, origin;         // The box's first and last pixel, and the origin
    int size, border, other_border;  // For a sliced sprite: its whole size, the borders before and behind the middle
};

Side across(const CollisionShape& s) { return {s.left, s.right, s.origin_x, s.width, s.border_left, s.border_right}; }
Side down(const CollisionShape& s) { return {s.top, s.bottom, s.origin_y, s.height, s.border_top, s.border_bottom}; }

struct Range {
    float from, to;
};

// How far the edge before a pixel lies from the origin in a sliced sprite. The borders keep their size, unless there is
// no room for them, and the middle takes what is left.
float sliced_edge(const Side& side, int pixel, float scale) {
    const auto border = static_cast<float>(side.border), other_border = static_cast<float>(side.other_border);
    const auto before = static_cast<float>(pixel), behind = static_cast<float>(side.size - pixel);
    const float whole = std::fabs(scale) * static_cast<float>(side.size);
    float place;
    if (before <= border) {
        place = std::min(before, whole);
    } else if (behind <= other_border) {
        place = whole - behind;
    } else {
        const auto middle = static_cast<float>(side.size - side.border - side.other_border);
        place = border + (before - border) * (whole - border - other_border) / middle;
    }
    return (scale < 0 ? -place : place) - scale * static_cast<float>(side.origin);
}

// Both ends of the box as seen from the origin.
Range from_origin(const Side& side, float scale, bool sliced) {
    if (sliced) return {sliced_edge(side, side.first, scale), sliced_edge(side, side.last + 1, scale)};
    return {scale * static_cast<float>(side.first - side.origin), scale * static_cast<float>(side.last + 1 - side.origin)};
}

// Both ends of the box in the room when the body is not turned.
Range in_room(const Side& side, float scale, bool sliced, float position) {
    Range range;
    if (sliced) {
        range = from_origin(side, scale, true);
        range = {position + range.from, position + range.to};
    } else {
        range.from = fused(scale, static_cast<float>(side.first - side.origin), position);
        range.to = fused(scale, static_cast<float>(side.last + 1 - side.first), range.from);
    }
    if (range.from > range.to) std::swap(range.from, range.to);
    return range;
}

// The way from a place in the room to a pixel of a body's sprite.
//
// GameMaker has two ways. For areas it asks the middles of pixels, joins a product and a sum into one rounding and cuts the
// result to a whole number. For single points it rounds each step and goes down to the whole number below, which is
// another one where a box begins left of its picture. It also sees the body at a rounded position then.
class Mask {
public:
    Mask(const Body& body, float x, float y)
        : x_(x), y_(y), xscale_(body.xscale), yscale_(body.yscale), across_(1 / body.xscale), down_(1 / body.yscale) {
        const CollisionShape& shape = *body.shape;
        origin_x_ = static_cast<float>(shape.origin_x);
        origin_y_ = static_cast<float>(shape.origin_y);
        left_ = static_cast<float>(shape.left);
        top_ = static_cast<float>(shape.top);
        right_ = static_cast<float>(shape.right + 1);
        bottom_ = static_cast<float>(shape.bottom + 1);
        turned_ = std::fabs(body.angle) >= 0.0001f;
        if (turned_) {
            cosine_ = single::cosine(single::radians(body.angle));
            sine_ = single::sine(single::radians(body.angle));
        }
        if (!shape.masks) return;
        first_column_ = shape.left;
        first_row_ = shape.top;
        row_size_ = (shape.right - shape.left + 8) / 8;
        const int picture = body.picture % shape.mask_count, size = row_size_ * (shape.bottom - shape.top + 1);
        bits_ = shape.masks + std::ptrdiff_t{size} * (picture < 0 ? picture + shape.mask_count : picture);
    }

    // Whether the pixel at a place in the sprite is solid. Outside of the box nothing is.
    bool solid(float column, float row) const {
        if (!(column >= left_ && column < right_ && row >= top_ && row < bottom_)) return false;
        if (!bits_) return true;
        const int x = static_cast<int>(column) - first_column_, y = static_cast<int>(row) - first_row_;
        return (bits_[std::ptrdiff_t{y} * row_size_ + x / 8] << x % 8 & 0x80) != 0;
    }

    // For the middle of a pixel in the room.
    bool middle(float x, float y) const {
        if (!turned_) return solid(column(x), row(y));
        const float dx = x - x_, dy = y - y_;
        const float turned_dx = fused(cosine_, dx, -(sine_ * dy)), turned_dy = fused(cosine_, dy, sine_ * dx);
        return solid(fused(turned_dx, across_, origin_x_), fused(turned_dy, down_, origin_y_));
    }

    // The column and the row of a pixel's middle, as long as nothing is turned.
    float column(float x) const { return fused(x - x_, across_, origin_x_); }
    float row(float y) const { return fused(y - y_, down_, origin_y_); }
    float next_column() const { return across_; }

    // For a single point in the room.
    bool point(float x, float y) const {
        float dx = x - x_, dy = y - y_;
        if (turned_) {
            const float turned_dx = cosine_ * dx - sine_ * dy;
            dy = cosine_ * dy + sine_ * dx;
            dx = turned_dx;
        }
        return solid(std::floor(dx / xscale_ + origin_x_), std::floor(dy / yscale_ + origin_y_));
    }

private:
    float x_, y_, xscale_, yscale_, across_, down_;
    float origin_x_, origin_y_, left_, top_, right_, bottom_;
    float cosine_ = 1, sine_ = 0;
    bool turned_;
    const uint8_t* bits_ = nullptr;
    int first_column_ = 0, first_row_ = 0, row_size_ = 0;
};

// What two boxes share.
Box shared(const Box& a, const Box& b) {
    return {std::max(a.left, b.left), std::max(a.top, b.top), std::min(a.right, b.right), std::min(a.bottom, b.bottom)};
}

// Whether the pixels of an area can be counted by adding 1. Floats far outside of every room are too coarse for that.
bool countable(const Box& area) {
    constexpr float kFar = 0x1p22f;
    return area.left > -kFar && area.top > -kFar && area.right < kFar && area.bottom < kFar;
}

// The box between two corners, whichever comes first.
Box between(float x1, float y1, float x2, float y2) {
    return {std::min(x1, x2), std::min(y1, y2), std::max(x1, x2), std::max(y1, y2)};
}

bool outside(const Box& box, const Box& area) {
    return area.left >= box.right || area.right < box.left || area.top >= box.bottom || area.bottom < box.top;
}

}  // namespace

CollisionShape shape_of(const Game::Sprite& sprite) {
    CollisionShape shape;
    shape.left = sprite.left;
    shape.top = sprite.top;
    shape.right = sprite.right;
    shape.bottom = sprite.bottom;
    shape.origin_x = sprite.origin_x;
    shape.origin_y = sprite.origin_y;
    if (sprite.has_nine_slice && sprite.nine_slice.enabled) {
        shape.sliced = true;
        shape.width = sprite.width;
        shape.height = sprite.height;
        shape.border_left = sprite.nine_slice.left;
        shape.border_top = sprite.nine_slice.top;
        shape.border_right = sprite.nine_slice.right;
        shape.border_bottom = sprite.nine_slice.bottom;
    }
    if (sprite.separate_masks == 1 && sprite.mask_count > 0) {
        shape.masks = sprite.masks.data;
        shape.mask_count = sprite.mask_count;
    }
    return shape;
}

Box box_of(const CollisionShape& shape, float x, float y, float xscale, float yscale, float angle) {
    if (angle == 0) {
        const Range columns = in_room(across(shape), xscale, shape.sliced, x);
        const Range rows = in_room(down(shape), yscale, shape.sliced, y);
        return {columns.from, rows.from, columns.to, rows.to};
    }
    const auto [left, right] = from_origin(across(shape), xscale, shape.sliced);
    const auto [top, bottom] = from_origin(down(shape), yscale, shape.sliced);
    const float c = single::cosine(single::radians(angle)), s = single::sine(single::radians(angle));
    return {x + std::min(c * left, c * right) + std::min(s * top, s * bottom),
            y + std::min(c * top, c * bottom) - std::max(s * left, s * right),
            x + std::max(c * left, c * right) + std::max(s * top, s * bottom),
            y + std::max(c * top, c * bottom) - std::min(s * left, s * right)};
}

bool meet_closely(const Body& a, const Body& b) {
    const Box area = shared(a.box, b.box);
    if (!a.shape || !b.shape || area.right <= area.left || area.bottom <= area.top) return false;
    if (!a.shape->masks && !b.shape->masks) {
        // They must share the middle of a pixel
        return std::floor(area.left + 0.49999f) != std::floor(area.right + 0.5f) &&
               std::floor(area.top + 0.49999f) != std::floor(area.bottom + 0.5f);
    }
    if (!countable(area)) return false;
    const Mask mask_a(a, a.x, a.y), mask_b(b, b.x, b.y);
    const float first_x = std::floor(area.left) + 0.5f, first_y = std::floor(area.top) + 0.5f;
    if (a.angle != 0 || b.angle != 0) {
        for (float y = first_y; y <= area.bottom; y++) {
            for (float x = first_x; x <= area.right; x++) {
                if (mask_a.middle(x, y) && mask_b.middle(x, y)) return true;
            }
        }
        return false;
    }
    // Without turning, GameMaker only works out the first column and goes on from there. Its small errors add up.
    for (float y = first_y; y <= area.bottom; y++) {
        const float row_a = mask_a.row(y), row_b = mask_b.row(y);
        float column_a = mask_a.column(first_x), column_b = mask_b.column(first_x);
        for (float x = first_x; x <= area.right; x++) {
            if (mask_a.solid(column_a, row_a) && mask_b.solid(column_b, row_b)) return true;
            column_a += mask_a.next_column();
            column_b += mask_b.next_column();
        }
    }
    return false;
}

bool holds_point(const Body& body, float x, float y, bool precise) {
    const Box& box = body.box;
    if (!(x >= box.left && x < box.right - kRim && y >= box.top && y < box.bottom - kRim) || !body.shape) return false;
    if (!precise || !body.shape->masks) return true;
    return Mask(body, std::floor(body.x), std::floor(body.y)).point(x, y);
}

bool holds_rectangle(const Body& body, float x1, float y1, float x2, float y2, bool precise) {
    const Box rectangle = between(x1, y1, x2, y2);
    if (outside(body.box, rectangle) || !body.shape) return false;
    const Box area = shared(body.box, rectangle);
    if (!precise || !body.shape->masks) {
        return std::floor(area.left + 0.5f) != std::floor(area.right + 0.5f) &&
               std::floor(area.top + 0.5f) != std::floor(area.bottom + 0.5f);
    }
    if (!countable(area)) return false;
    const Mask mask(body, body.x, body.y);
    const auto left = static_cast<float>(body.shape->left), right = static_cast<float>(body.shape->right + 1);
    for (float x = std::ceil(area.left - 0.5f) + 0.5f; x <= area.right; x++) {
        // GameMaker leaves out columns that the sprite would not have if it were not turned
        const float column = mask.column(x);
        if (!(column >= left && column < right)) continue;
        for (float y = std::ceil(area.top - 0.5f) + 0.5f; y <= area.bottom; y++) {
            if (mask.middle(x, y)) return true;
        }
    }
    return false;
}

bool holds_ellipse(const Body& body, float x1, float y1, float x2, float y2, bool precise) {
    const Box& box = body.box;
    const Box exact = between(x1, y1, x2, y2);
    if (outside(box, exact) || !body.shape) return false;
    const Box ellipse{std::rint(exact.left), std::rint(exact.top), std::rint(exact.right), std::rint(exact.bottom)};
    if (ellipse.left == ellipse.right || ellipse.top == ellipse.bottom) return holds_rectangle(body, x1, y1, x2, y2, precise);
    const float middle_x = (ellipse.left + ellipse.right) / 2, middle_y = (ellipse.top + ellipse.bottom) / 2;
    const float radius_x = (ellipse.right - ellipse.left) / 2, radius_y = (ellipse.bottom - ellipse.top) / 2;

    if (!precise || !body.shape->masks) {
        // Over, under or beside the middle of the ellipse a box that is not outside touches it. This middle is not rounded.
        const float x = (x1 + x2) / 2, y = (y1 + y2) / 2;
        if ((x >= box.left && x <= box.right) || (y >= box.top && y <= box.bottom)) return true;
        const float dx = ((x < box.left ? box.left : box.right) - middle_x) / radius_x;
        const float dy = ((y < box.top ? box.top : box.bottom) - middle_y) / radius_y;
        return fused(dx, dx, dy * dy) <= 1;
    }
    const Box area = shared(box, ellipse);
    if (!countable(area)) return false;
    const Mask mask(body, std::rint(body.x) - 0.5f, std::rint(body.y) - 0.5f);
    for (float y = std::floor(area.top); y <= area.bottom; y++) {
        const float dy = (y - middle_y) / radius_y;
        for (float x = std::floor(area.left); x <= area.right; x++) {
            const float dx = (x - middle_x) / radius_x;
            if (fused(dx, dx, dy * dy) <= 1 && mask.point(x, y)) return true;
        }
    }
    return false;
}

bool holds_line(const Body& body, float x1, float y1, float x2, float y2, bool precise) {
    const Box& box = body.box;
    if (outside(box, between(x1, y1, x2, y2)) || !body.shape) return false;
    // From left to right, cut at both sides of the box
    if (x1 > x2) {
        std::swap(x1, x2);
        std::swap(y1, y2);
    }
    const float slope = (y2 - y1) / (x2 - x1), right = box.right - kRim;
    if (x1 < box.left) {
        y1 += (box.left - x1) * slope;
        x1 = box.left;
    }
    if (x2 > right) {
        y2 += (right - x2) * slope;
        x2 = right;
    }
    if ((y1 < box.top && y2 < box.top) || (y1 >= box.bottom && y2 >= box.bottom)) return false;
    if (!precise || !body.shape->masks) return true;
    if (x1 == x2 && y1 == y2) return holds_point(body, x1, y1, true);

    // The rest is walked in steps of one unit along the longer way, a steep line downwards from the box's top
    if (!countable(box)) return false;
    const Mask mask(body, body.x, body.y);
    if (x2 - x1 >= std::fabs(y2 - y1)) {
        for (float x = x1, y = y1; x <= x2; x++, y += slope) {
            if (mask.point(x, y)) return true;
        }
        return false;
    }
    if (y1 > y2) {
        std::swap(x1, x2);
        std::swap(y1, y2);
    }
    const float step = (x2 - x1) / (y2 - y1);
    if (y1 < box.top) {
        x1 += (box.top - y1) * step;
        y1 = box.top;
    }
    for (float x = x1, y = y1; y <= y2 && y < box.bottom; y++, x += step) {
        if (mask.point(x, y)) return true;
    }
    return false;
}

float distance(const Box& a, const Box& b) {
    const float dx = std::max(std::max(b.left - a.right, a.left - b.right), 0.0f);
    const float dy = std::max(std::max(b.top - a.bottom, a.top - b.bottom), 0.0f);
    return single::length(dx, dy);
}

double distance(const Box& box, double x, double y) {
    const double dx = std::max(std::max(static_cast<double>(box.left) - x, x - static_cast<double>(box.right)), 0.0);
    const double dy = std::max(std::max(static_cast<double>(box.top) - y, y - static_cast<double>(box.bottom)), 0.0);
    return std::sqrt(fused(dx, dx, dy * dy));
}

}  // namespace beyond
