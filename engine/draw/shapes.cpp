// Rectangles, circles, triangles and lines in the colour and alpha that are set.
#include <algorithm>
#include <cmath>

#include "core/single.h"
#include "draw/drawing.h"

namespace beyond {

// GameMaker moves lines, filled triangles and the outlines of rectangles and triangles a little to the right and down, but no other
// shape. So a line at whole numbers, which runs exactly between two rows of pixels, lies in the lower one on every graphics processor.
// This is measured in the units of the coordinates. 0.0084 to 0.013 give the same pictures as in the recordings.
constexpr float kShift = 0.01f;

float Drawing::pixel_size() const {
    const Matrix all = graphics.matrix(Graphics::kWorld) * graphics.matrix(Graphics::kView) * graphics.matrix(Graphics::kProjection);
    const Area& port = graphics.port();
    const float across = all.at[0] * static_cast<float>(port.width) / 2, down = all.at[1] * static_cast<float>(port.height) / 2;
    const float length = std::sqrt(across * across + down * down);
    return length > 0 ? 1 / length : 1;
}

void Drawing::lines(const Point* points, int count, float shift) {
    const Graphics::Plain plain = graphics.plain();
    const uint32_t colour = blend(colour_, alpha());
    // OpenGL draws the pixels whose middle a line passes, but not the last one.
    Vertex* vertex = graphics.lines(count, plain.texture);
    for (int i = 0; i < 2 * count; i++) vertex[i] = {points[i].x + shift, points[i].y + shift, colour, plain.u, plain.v};
}

void Drawing::line(double x1, double y1, double x2, double y2) {
    const Point ends[] = {{static_cast<float>(x1), static_cast<float>(y1)}, {static_cast<float>(x2), static_cast<float>(y2)}};
    lines(ends, 1, kShift);
}

// Fills a shape without dents. Its corners go around it.
void Drawing::fill(const Point* corners, int count) {
    const Graphics::Plain plain = graphics.plain();
    const uint32_t colour = blend(colour_, alpha());
    // Each quad makes two triangles that begin at the first corner.
    Vertex* vertex = graphics.quads((count - 1) / 2, plain.texture);
    for (int i = 1; i + 1 < count; i += 2) {
        for (const Point& point : {corners[0], corners[i], corners[i + 1], corners[std::min(i + 2, count - 1)]}) {
            *vertex++ = {point.x, point.y, colour, plain.u, plain.v};
        }
    }
}

void Drawing::outline(const Point* corners, int count, float shift) {
    Point ends[2 * kMostCorners];
    for (int i = 0; i < count; i++) {
        ends[2 * i] = corners[i];
        ends[2 * i + 1] = corners[(i + 1) % count];
    }
    lines(ends, count, shift);
}

void Drawing::rectangle(double x1, double y1, double x2, double y2, bool outlined) {
    const float left = static_cast<float>(x1), top = static_cast<float>(y1), right = static_cast<float>(x2), bottom = static_cast<float>(y2);
    if (!outlined) {
        const Point corners[] = {{left, top}, {right + 1, top}, {right + 1, bottom + 1}, {left, bottom + 1}};
        fill(corners, 4);
        return;
    }
    const Point corners[] = {{left, top}, {right, top}, {right, bottom}, {left, bottom}};
    outline(corners, 4, kShift);
    // The lines leave out the last corner. GameMaker draws one more pixel on each, which shows if they are half transparent.
    const float pixel = pixel_size();
    Point ends[8];
    for (int i = 0; i < 4; i++) {
        ends[2 * i] = corners[i];
        ends[2 * i + 1] = {corners[i].x + pixel, corners[i].y};
    }
    lines(ends, 4, kShift);
}

void Drawing::set_circle_precision(int corners) { circle_corners_ = std::clamp(corners, 4, kMostCorners) / 4 * 4; }

void Drawing::circle(double x, double y, double radius, bool outlined) {
    round(static_cast<float>(x), static_cast<float>(y), static_cast<float>(radius), static_cast<float>(radius), outlined);
}

void Drawing::ellipse(double x1, double y1, double x2, double y2, bool outlined) {
    const float left = static_cast<float>(x1), top = static_cast<float>(y1), right = static_cast<float>(x2), bottom = static_cast<float>(y2);
    round((left + right) / 2, (top + bottom) / 2, (right - left) / 2, (bottom - top) / 2, outlined);
}

void Drawing::round(float x, float y, float x_radius, float y_radius, bool outlined) {
    Point corners[kMostCorners];
    for (int i = 0; i < circle_corners_; i++) {
        const float angle = single::radians(360.0f * static_cast<float>(i) / static_cast<float>(circle_corners_));
        corners[i] = {x + x_radius * single::cosine(angle), y + y_radius * single::sine(angle)};
    }
    outlined ? outline(corners, circle_corners_, 0) : fill(corners, circle_corners_);
}

void Drawing::triangle(double x1, double y1, double x2, double y2, double x3, double y3, bool outlined) {
    Point corners[] = {{static_cast<float>(x1), static_cast<float>(y1)}, {static_cast<float>(x2), static_cast<float>(y2)},
                       {static_cast<float>(x3), static_cast<float>(y3)}};
    if (outlined) return outline(corners, 3, kShift);
    for (Point& corner : corners) corner = {corner.x + kShift, corner.y + kShift};
    fill(corners, 3);
}

// --- The pen ---------------------------------------------------------------------------------------------------------

// Where the side of a line lies that is 1 away from its middle. Two pieces meet there, so that nothing lies upon another and a half transparent
// line is even. In a very sharp corner that would be far outside.
Drawing::Point Drawing::side_at(size_t point, bool closed) const {
    const size_t count = path_.size();
    const auto towards = [&](size_t from, size_t to) {
        const Point way{path_[to].x - path_[from].x, path_[to].y - path_[from].y};
        const float length = std::hypot(way.x, way.y);
        return Point{way.x / length, way.y / length};
    };
    const bool begins = !closed && point == 0, ends = !closed && point + 1 == count;
    const Point after = ends ? towards(point - 1, point) : towards(point, (point + 1) % count);
    const Point before = begins ? after : towards((point + count - 1) % count, point);
    const Point both{before.x + after.x, before.y + after.y};
    const float stretch = 2 / std::max(both.x * both.x + both.y * both.y, 1.0f);
    return {-both.y * stretch, both.x * stretch};
}

void Drawing::pen(const std::vector<float>& points, double x, double y, double xscale, double yscale, double width) {
    const auto same = [](const Point& a, const Point& b) { return std::fabs(a.x - b.x) + std::fabs(a.y - b.y) < 1e-3f; };
    path_.clear();
    for (size_t i = 0; i + 1 < points.size(); i += 2) {
        const Point point{static_cast<float>(x + static_cast<double>(points[i]) * xscale), static_cast<float>(y + static_cast<double>(points[i + 1]) * yscale)};
        if (path_.empty() || !same(path_.back(), point)) path_.push_back(point);
    }
    const bool closed = path_.size() > 3 && same(path_.front(), path_.back());
    if (closed) path_.pop_back();
    const size_t count = path_.size();
    if (count < 2) return;
    const size_t pieces = std::min(closed ? count : count - 1, static_cast<size_t>(Graphics::kMostQuads / 3));

    // From one side to the other: over one pixel it comes, then it is there, and over one pixel it goes. What is thinner than a pixel is faint.
    const float pixel = pixel_size(), half = std::max(static_cast<float>(width), pixel) / 2;
    const float across[] = {-half - pixel / 2, pixel / 2 - half, half - pixel / 2, half + pixel / 2};
    const uint32_t full = blend(colour_, alpha() * std::min(1.0, width / static_cast<double>(pixel))), none = blend(colour_, 0);
    const uint32_t colours[] = {none, full, full, none};
    const Graphics::Plain plain = graphics.plain();
    Vertex* vertex = graphics.quads(static_cast<int>(3 * pieces), plain.texture);
    Point from = path_[0], from_side = side_at(0, closed);
    for (size_t i = 0; i < pieces; i++) {
        const size_t next = (i + 1) % count;
        const Point to = path_[next], to_side = side_at(next, closed);
        for (int k = 0; k < 3; k++) {
            const auto corner = [&](const Point& at, const Point& side, int edge) {
                *vertex++ = {at.x + side.x * across[edge], at.y + side.y * across[edge], colours[edge], plain.u, plain.v};
            };
            corner(from, from_side, k);
            corner(to, to_side, k);
            corner(to, to_side, k + 1);
            corner(from, from_side, k + 1);
        }
        from = to;
        from_side = to_side;
    }
}

}  // namespace beyond
