#include "view/masonry.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kPiece = 12;    // no face is larger, because the lighter qualities only know the light at its corners
constexpr double kAround = 100;  // degrees of a tower to both sides of the south that can be seen

int pieces_of(double length) { return std::max(static_cast<int>(std::ceil(std::fabs(length) / kPiece)), 1); }
}  // namespace

void Masonry::add(const Edge& a, const Edge& b, const Edge& c, const Edge& d, const Stuff& stuff) {
    const auto corner = [&](const Edge& edge) {
        PropBuilder::Look look;
        look.across = edge.across;
        look.down = edge.down;
        look.light = 1 - stuff.dark;
        look.matter = stuff.matter | (stuff.shines ? kFlames : 0);
        look.overhead = true;
        constexpr double kInset = 0.13;  // keeps the pixels beside the part out of it
        const double u = std::clamp(edge.u, kInset, stuff.part.width - kInset), v = std::clamp(edge.v, kInset, stuff.part.height - kInset);
        return PropBuilder::corner(edge.at.x, edge.at.y, edge.at.z, look, edge.light, stuff.part.x + u, stuff.part.y + v);
    };
    builder_.add({group_, row_, PropBuilder::kBodyTurn, static_cast<double>(count_++), 0}, {corner(a), corner(b), corner(c), corner(d)});
}

void Masonry::face(const Point (&at)[4], double across, double down, const Stuff& stuff) {
    const double right = stuff.part.width, bottom = stuff.part.height;
    add({at[0], across, down, 1, 0, 0}, {at[1], across, down, 1, right, 0}, {at[2], across, down, 0.8, 0, bottom},
        {at[3], across, down, 0.8, right, bottom}, stuff);
}

void Masonry::wall(double x0, double x1, double y, double low, double high, const Stuff& stuff) {
    const int down = pieces_of(high - low);
    const double turned = stuff.faces_away ? -1 : 1;
    for (double x = x0; x < x1 - 0.01;) {
        const double u = std::fmod(stuff.from + x - x0, stuff.part.width), wide = std::min({kPiece, x1 - x, stuff.part.width - u});
        for (int i = 0; i < down; i++) {
            const double top = high - (high - low) * i / down, bottom = high - (high - low) * (i + 1) / down;
            const double above = stuff.row + high - top, below = stuff.row + high - bottom, up = light_at(top, low, high), under = light_at(bottom, low, high);
            add({{x, y, top}, 0, turned, up, u, above}, {{x + wide, y, top}, 0, turned, up, u + wide, above},
                {{x, y, bottom}, 0, turned, under, u, below}, {{x + wide, y, bottom}, 0, turned, under, u + wide, below}, stuff);
        }
        x += wide;
    }
}

void Masonry::side(double x, double y0, double y1, double low, double high, bool west, const Stuff& stuff) {
    const double turned = west ? -1 : 1, wide = y1 - y0, u = stuff.from;
    add({{x, y0, high}, turned, 0, 1, u, static_cast<double>(stuff.row)}, {{x, y1, high}, turned, 0, 1, u + wide, static_cast<double>(stuff.row)},
        {{x, y0, low}, turned, 0, 0.7, u, stuff.row + high - low}, {{x, y1, low}, turned, 0, 0.7, u + wide, stuff.row + high - low}, stuff);
}

void Masonry::level(double x0, double x1, double y0, double y1, double z, const Stuff& stuff) {
    for (double x = x0; x < x1 - 0.01;) {
        const double u = std::fmod(stuff.from + x - x0, stuff.part.width), wide = std::min({kPiece, x1 - x, stuff.part.width - u});
        add({{x, y0, z}, 0, 0, 1, u, static_cast<double>(stuff.row)}, {{x + wide, y0, z}, 0, 0, 1, u + wide, static_cast<double>(stuff.row)},
            {{x, y1, z}, 0, 0, 1, u, stuff.row + y1 - y0}, {{x + wide, y1, z}, 0, 0, 1, u + wide, stuff.row + y1 - y0}, stuff);
        x += wide;
    }
}

void Masonry::tower(double x, double y, double radius, double low, double high, const Stuff& stuff) {
    const int around = std::max(static_cast<int>(radius * 0.7), 8), down = pieces_of(high - low);
    const auto edge = [&](int i, double z) {
        const double turn = (kAround * 2 * i / around - kAround) * kPi / 180, across = std::sin(turn), south = std::cos(turn);
        const double u = (turn / kPi + 0.5) * stuff.part.width;
        return Edge{{x + across * radius, y + south * radius, z}, across, south, light_at(z, low, high), u, stuff.row + high - z};
    };
    for (int i = 0; i < around; i++) {
        for (int k = 0; k < down; k++) {
            const double top = high - (high - low) * k / down, bottom = high - (high - low) * (k + 1) / down;
            add(edge(i, top), edge(i + 1, top), edge(i, bottom), edge(i + 1, bottom), stuff);
        }
    }
}

void Masonry::cone(double x, double y, double radius, double low, double high, const Stuff& stuff) {
    const int around = std::max(static_cast<int>(radius * 0.8), 10);
    constexpr int kRows = 8;
    constexpr double kAside = 1.6;  // so that no gap between the slates runs straight down the middle
    const double steep = std::hypot(radius, high - low), aside = (high - low) / steep;
    const auto edge = [&](int i, int row) {
        const double turn = (kAround * 2 * i / around - kAround) * kPi / 180, across = std::sin(turn), south = std::cos(turn), part = row / static_cast<double>(kRows);
        // The eaves turn up a little.
        const double wide = radius * (part * 0.94 + 0.06 * part * part * part * part);
        // Every slate keeps its size. Towards the tip there are fewer around it.
        return Edge{{x + across * wide, y + south * wide, high - (high - low) * part}, across * aside, south * aside, 0.80 + 0.20 * part,
                    turn * wide + kAside, part * steep};
    };
    for (int i = 0; i < around; i++) {
        for (int k = 0; k < kRows; k++) {
            Edge a = edge(i, k), b = edge(i + 1, k), c = edge(i, k + 1), d = edge(i + 1, k + 1);
            // The picture begins again and again, but never within a face. For that it is a bit larger.
            const double again = stuff.again, from_u = std::floor(std::min(a.u, c.u) / again) * again, from_v = std::floor(a.v / again) * again;
            for (Edge* const at : {&a, &b, &c, &d}) {
                at->u -= from_u;
                at->v -= from_v;
            }
            add(a, b, c, d, stuff);
        }
    }
}

void Masonry::disc(double x, double y, double inner, double outer, double z, const Stuff& stuff) {
    constexpr int kParts = 24;
    const auto edge = [&](int i, double radius) {
        const double turn = 2 * kPi * i / kParts, at_x = std::sin(turn) * radius, at_y = std::cos(turn) * radius;
        return Edge{{x + at_x, y + at_y, z}, 0, 0, radius > inner ? 1 : 0.75, stuff.part.width / 2 + at_x, stuff.part.height / 2 + at_y};
    };
    for (int i = 0; i < kParts; i++) add(edge(i + 1, inner), edge(i, inner), edge(i + 1, outer), edge(i, outer), stuff);
}

namespace {
constexpr double kMerlonWide = 9, kMerlonHigh = 9, kMerlonDeep = 4, kGap = 7;

Masonry::Stuff one_of(Masonry::Stuff all, int number) {
    all.part.width /= all.kinds;
    all.part.x += all.part.width * (number * 5 % 7 % all.kinds);
    return all;
}
}  // namespace

void Masonry::battlements(double x0, double x1, double y, double z, const Stuff& front, const Stuff& top) {
    const int count = static_cast<int>((x1 - x0 + kGap) / (kMerlonWide + kGap));
    const double between = count > 1 ? (x1 - x0 - kMerlonWide) / (count - 1) : 0;
    for (int i = 0; i < count; i++) {
        const double left = x0 + i * between, right = left + kMerlonWide, high = z + kMerlonHigh;
        const Stuff own = one_of(front, i);
        // One only sees the side that is turned to the middle of the picture. The other one lies behind the front.
        side(left, y - kMerlonDeep, y, z, high, true, own);
        side(right, y - kMerlonDeep, y, z, high, false, own);
        level(left, right, y - kMerlonDeep, y, high, top);
        face({{left, y, high}, {right, y, high}, {left, y, z}, {right, y, z}}, 0, 1, own);
    }
}

void Masonry::crown(double x, double y, double radius, double z, bool behind, const Stuff& front, const Stuff& top) {
    const int count = static_cast<int>(2 * kPi * radius / (kMerlonWide + kGap));
    const double wide = kMerlonWide / radius / 2, high = z + kMerlonHigh;
    for (int number = 0; number < count; number++) {
        // From the north to the south on both sides
        const int i = (number + 1) / 2 * (number % 2 ? 1 : -1);
        const double middle = kPi + 2 * kPi * i / count + kPi / count;
        const Stuff own = one_of(front, number);
        if ((std::cos(middle) < 0) != behind) continue;
        const auto at = [&](double turn, double far, double height) {
            return Point{x + std::sin(turn) * far, y + std::cos(turn) * far, height};
        };
        const double from = middle - wide, to = middle + wide, inner = radius - kMerlonDeep, across = std::sin(middle), south = std::cos(middle);
        const double near = behind ? inner : radius, turned = behind ? -1 : 1;
        const double left = std::sin(from) < std::sin(to) ? from : to, right = left == from ? to : from;
        face({at(left, inner, high), at(right, inner, high), at(left, radius, high), at(right, radius, high)}, 0, 0, top);
        // The one of its sides that looks south
        const double end = across > 0 ? from : to, away = end == from ? -1 : 1, far = behind ? radius : inner;
        face({at(end, far, high), at(end, near, high), at(end, far, z), at(end, near, z)}, away * south, -away * across, own);
        face({at(left, near, high), at(right, near, high), at(left, near, z), at(right, near, z)}, across * turned, south * turned, own);
    }
}

}  // namespace beyond
