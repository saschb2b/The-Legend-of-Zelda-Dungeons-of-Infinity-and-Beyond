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

}  // namespace beyond
