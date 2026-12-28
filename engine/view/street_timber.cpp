#include "view/street_timber.h"

#include <algorithm>
#include <cmath>

namespace beyond {

StreetTimber::Paint StreetTimber::wood(PaintBox::Colour colour, double light, Modeller::Fibres fibres) {
    Paint paint = painted(colour, Matter::kWood, light, 1);
    paint.fibres = fibres;
    return paint;
}

void StreetTimber::sheet(double left, double right, double low, double high, double out, const Paint& paint, int columns) {
    if (right - left < 0.05 || high - low < 0.05) return;
    model_.surface(columns, 1, paint, [&](double across, double below) { return Vector{left + (right - left) * across, out, high + (low - high) * below}; });
}

void StreetTimber::floor(double left, double right, double back, double before, double high, const Paint& paint, int columns) {
    model_.surface(columns, 1, paint, [&](double across, double below) { return Vector{left + (right - left) * across, back + (before - back) * below, high}; });
}

void StreetTimber::side(double x, double low, double high, double back, double out, bool faces_right, const Paint& paint) {
    const double from = faces_right ? out : back, to = faces_right ? back : out;
    model_.surface(1, 1, paint, [&](double across, double below) { return Vector{x, from + (to - from) * across, high + (low - high) * below}; });
}

// Its front, its top, and between them an edge that is worn off
void StreetTimber::beam(const Size& size, const Paint& paint, Ends ends) {
    const double worn = is_fine() ? std::min(0.5, (size.high - size.low) * 0.3) : 0;
    std::vector<Dot> dots{{size.out, size.low}, {size.out, size.high - worn}};
    if (worn > 0) dots.push_back({size.out - worn, size.high});
    dots.push_back({size.back, size.high});
    const int rows = static_cast<int>(dots.size()) - 1;
    model_.mantle(1, rows, paint, [&](double across, double above) {
        const Dot& dot = dots[static_cast<size_t>(std::lround(above * rows))];
        return Vector{size.left + (size.right - size.left) * across, dot.x, dot.y};
    });
    Paint end = paint;
    end.light *= 0.86;
    if (paint.matter == Matter::kWood) end.fibres = Modeller::kCutEnd;
    if (ends & kLeftEnd) side(size.left, size.low, size.high, size.back, size.out, false, end);
    if (ends & kRightEnd) side(size.right, size.low, size.high, size.back, size.out, true, end);
}

// Its left side, its front and its right side
void StreetTimber::post(const Size& size, const Paint& paint) {
    const double worn = is_fine() ? std::min(0.5, (size.right - size.left) * 0.2) : 0;
    std::vector<Dot> dots{{size.left, size.back}};
    if (worn > 0) dots.insert(dots.end(), {{size.left, size.out - worn}, {size.left + worn, size.out}, {size.right - worn, size.out}, {size.right, size.out - worn}});
    else dots.insert(dots.end(), {{size.left, size.out}, {size.right, size.out}});
    dots.push_back({size.right, size.back});
    const int columns = static_cast<int>(dots.size()) - 1;
    model_.mantle(columns, 1, paint, [&](double across, double above) {
        const Dot& dot = dots[static_cast<size_t>(std::lround(across * columns))];
        return Vector{dot.x, dot.y, size.low + (size.high - size.low) * above};
    });
}

}  // namespace beyond
