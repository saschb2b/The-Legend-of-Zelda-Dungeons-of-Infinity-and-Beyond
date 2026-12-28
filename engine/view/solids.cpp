#include "view/solids.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "view/all_around.h"

namespace beyond {

namespace {

constexpr double kInset = 0.13;  // keeps the pixels beside a picture out of it, which the shader blends that far
constexpr double kBevel = 1;     // edges are a little broken, so that they catch the light
constexpr double kPi = 3.14159265;

uint32_t byte(double value) { return static_cast<uint32_t>(std::clamp(value, 0.0, 255.0) + 0.5); }

// A solid where it stands, relative to the foot of the picture.
struct Part {
    const Solid* solid;
    double y, z, high;  // of its foot, and how high it is
};

double height_of(const Solid& solid) {
    if (solid.body != Solid::kBox && solid.body != Solid::kRound) return 0;
    return solid.high ? solid.high : std::min((solid.foot - solid.front) * kSolidRise, kSolidTallest);
}

// All cards of a picture are one plane, whatever part of it they show.
Part part_of(const Solid* parts, int number, int rows) {
    const Solid& solid = parts[number];
    if (!solid.on) return {&solid, solid.is_card() ? 0.0 : solid.foot - rows, 0, height_of(solid)};
    const Part below = part_of(parts, solid.on - 1, rows);
    const double level = below.solid->front - below.solid->top;
    return {&solid, below.y - std::clamp<double>(below.solid->front - solid.foot, 0, level), below.z + below.high, height_of(solid)};
}

// Light on an upright face: less at its foot.
double lit(double part) { return 255 * (0.66 + 0.34 * std::clamp(part, 0.0, 1.0)); }

class Maker {
public:
    Maker(const SolidPlace& place, const Part& part, SolidFaces& to) : place_(place), part_(part), solid_(*part.solid), to_(to) {}
    void make();

private:
    // A corner of the body, its normal and its light, and the column and row of the picture that it shows.
    Corner corner(double x, double y, double z, double across, double down, double light, double column, double row) const;
    void add(const Corner& a, const Corner& b, const Corner& c, const Corner& d) {
        to_.corners.insert(to_.corners.end(), {a, b, c, d});
        find_small_light(&to_.corners[to_.corners.size() - 4]);
    }
    void add_card();
    void add_box();
    void add_round();
    void add_flat();
    void add_foot();

    SolidPlace place_;
    const Part part_;
    const Solid& solid_;
    SolidFaces& to_;
};

Corner Maker::corner(double x, double y, double z, double across, double down, double light, double column, double row) const {
    // What it is made of stops at the edge of its picture.
    const double u = std::clamp(column, solid_.left + kInset, solid_.right - kInset),
        v = std::clamp(row, solid_.back + kInset, solid_.foot - kInset);
    return {static_cast<float>(place_.x + x), static_cast<float>(place_.y + y), static_cast<float>(place_.z + z),
            body_colour(across, down, light, solid_.matter | place_.flags), static_cast<float>(place_.u + u),
            static_cast<float>(place_.v + v)};
}

void Maker::add_card() {
    constexpr int kWide = 40;
    place_.flags |= kIsCard;
    if (solid_.matter == Matter::kLeaves) place_.flags =
        static_cast<uint8_t>(place_.flags | kSways | (solid_.right - solid_.left > kWide ? kIsLarge : 0));
    const double wide = solid_.right - solid_.left, tall = solid_.foot - solid_.back, deep = solid_.body == Solid::kBall && !AllAround::is_on() ? solid_.front : 0;
    const double under = solid_.on ? 0 : place_.rows - solid_.foot;
    // A ball comes forward in its middle.
    const auto pieces = [&](double size) { return deep > 0 ? static_cast<int>(std::clamp(std::ceil(size / 4), 4.0, 12.0)) : 1; };
    const int across = pieces(wide), down = pieces(tall);
    for (int row = 0; row < down; row++) {
        for (int column = 0; column < across; column++) {
            Corner corners[4];
            for (int i = 0; i < 4; i++) {
                const double a = (column + i % 2) / static_cast<double>(across), b = (row + i / 2) / static_cast<double>(down);
                double turned = 0, sunk = 0, near = 0;
                if (deep > 0) {
                    turned = a * 2 - 1;
                    sunk = b * 2 - 1;
                    const double far = std::sqrt(turned * turned + sunk * sunk);
                    near = far < 1 ? deep * std::sqrt(1 - far * far) : 0;
                    if (far > 0.94) turned *= 0.94 / far, sunk *= 0.94 / far;
                }
                corners[i] = corner(solid_.left + a * wide, part_.y + near * kTowardsY, part_.z + near * kTowardsZ, turned, sunk,
                                    tall * (1 - b) + under,
                                    solid_.left + a * wide, solid_.back + b * tall);
            }
            add(corners[0], corners[1], corners[2], corners[3]);
            if (!AllAround::is_on()) continue;
            // Another one stands across it.
            const double middle = place_.x + (solid_.left + solid_.right) / 2.0;
            for (Corner& corner : corners) {
                corner.y += static_cast<float>(corner.x - middle);
                corner.x = static_cast<float>(middle);
            }
            add(corners[0], corners[1], corners[2], corners[3]);
        }
    }
}

void Maker::add_box() {
    const double left = solid_.left, right = solid_.right, y = part_.y, z = part_.z, high = part_.high, top = z + high;
    const double back = y - (solid_.front - solid_.top), bevel = high > 2 ? kBevel : 0;
    const double front = solid_.front, foot = solid_.foot, far_row = solid_.top;
    const double below = front + bevel / (high / std::max(foot - front, 1.0));  // the row of the front where its broken edge ends
    for (int side = 0; side < 2 && high > 0; side++) {
        if (place_.joined[side] == (side ? solid_.right : solid_.left)) continue;
        // Its sides show the edge of its front.
        const double x = side ? right : left, turned = side ? 1 : -1, near = side ? right - 1.5 : left + 1.5,
            far = side ? right - 3.5 : left + 3.5;
        add(corner(x, back, top - bevel, turned, 0, lit(1), far, front + bevel),
            corner(x, y, top - bevel, turned, 0, lit(1), near, front + bevel),
            corner(x, back, z, turned, 0, lit(0), far, foot), corner(x, y, z, turned, 0, lit(0), near, foot));
    }
    if (solid_.top > solid_.back) {
        const double up = top + std::min((solid_.top - solid_.back) * kSolidRise, kSolidTallest);
        add(corner(left, back, up, 0, 1, 255, left, solid_.back), corner(right, back, up, 0, 1, 255, right, solid_.back),
            corner(left, back, top, 0, 1, lit(0.4), left, far_row), corner(right, back, top, 0, 1, lit(0.4), right, far_row));
    }
    if (solid_.front > solid_.top) {
        const double l = left + bevel, r = right - bevel, near = y - bevel;
        add(corner(l, back, top, 0, 0, 255, l, far_row), corner(r, back, top, 0, 0, 255, r, far_row),
            corner(l, near, top, 0, 0, 255, l, front - bevel),
            corner(r, near, top, 0, 0, 255, r, front - bevel));
        if (bevel > 0) {
            add(corner(left, back, top - bevel, -0.7, 0, 255, left, far_row), corner(l, back, top, -0.7, 0, 255, l, far_row),
                corner(left, y, top - bevel, -0.7, 0, 255, left, front), corner(l, near, top, -0.7, 0, 255, l, front - bevel));
            add(corner(r, back, top, 0.7, 0, 255, r, far_row), corner(right, back, top - bevel, 0.7, 0, 255, right, far_row),
                corner(r, near, top, 0.7, 0, 255, r, front - bevel), corner(right, y, top - bevel, 0.7, 0, 255, right, front));
        }
    }
    if (high <= 0) return;
    if (AllAround::is_on()) {
        // Its back is like its front.
        add(corner(right, back, top - bevel, 0, -1, lit(1), right, below), corner(left, back, top - bevel, 0, -1, lit(1), left, below),
            corner(right, back, z, 0, -1, lit(0), right, foot), corner(left, back, z, 0, -1, lit(0), left, foot));
    }
    if (bevel > 0) {
        add(corner(left + bevel, y - bevel, top, 0, 0.7, 255, left + bevel, front - bevel),
            corner(right - bevel, y - bevel, top, 0, 0.7, 255, right - bevel, front - bevel),
            corner(left, y, top - bevel, 0, 0.7, 255, left, below), corner(right, y, top - bevel, 0, 0.7, 255, right, below));
    }
    add(corner(left, y, top - bevel, 0, 1, lit(1), left, below), corner(right, y, top - bevel, 0, 1, lit(1), right, below),
        corner(left, y, z, 0, 1, lit(0), left, foot), corner(right, y, z, 0, 1, lit(0), right, foot));
}

void Maker::add_round() {
    constexpr int kStrips = 10;
    const double middle = (solid_.left + solid_.right) / 2.0, wide = (solid_.right - solid_.left) / 2.0;
    const double deep = (solid_.front - solid_.top) / 2.0, row = (solid_.front + solid_.top) / 2.0, y = part_.y - deep,
        top = part_.z + part_.high;
    for (const bool is_top : {false, true}) {
        for (int strip = 0; strip < (is_top || !AllAround::is_on() ? kStrips : 2 * kStrips); strip++) {
            Corner corners[4];
            for (int i = 0; i < 4; i++) {
                const bool lower = i / 2;
                const double angle = kPi * (strip + i % 2) / kStrips, a = -std::cos(angle), b = std::sin(angle), x = middle + a * wide;
                if (is_top) {
                    const double down = lower ? b : -b;
                    corners[i] = corner(x, y + down * deep, top, a * 0.18, down * 0.18, 255, x, row + down * deep);
                } else {
                    // The normal of the round front, which turns up a little to its upper edge.
                    const double across = a * deep, down = b * wide, size = std::sqrt(across * across + down * down) * (lower ? 1.0 : 1.12);
                    corners[i] = corner(x, y + b * deep, lower ? part_.z : top, across / size, down / size, lit(lower ? 0 : 1), x,
                                        row + std::fabs(b) * deep + (lower ? solid_.foot - solid_.front : 0));
                }
            }
            add(corners[0], corners[1], corners[2], corners[3]);
        }
    }
}

void Maker::add_flat() {
    // An eye with depths (AllAround) would see it and the floor below it in turns.
    const double left = solid_.left, right = solid_.right, y = part_.y, back = y - (solid_.foot - solid_.back), z = part_.z + (AllAround::is_on() ? 0.3 : 0);
    add(corner(left, back, z, 0, 0, 255, left, solid_.back), corner(right, back, z, 0, 0, 255, right, solid_.back),
        corner(left, y, z, 0, 0, 255, left, solid_.foot), corner(right, y, z, 0, 0, 255, right, solid_.foot));
}

void Maker::add_foot() {
    if (solid_.on || solid_.body == Solid::kFlat || (solid_.is_card() && solid_.foot < place_.rows)) return;
    const double x = place_.x + (solid_.left + solid_.right) / 2.0, half = (solid_.right - solid_.left) / 2.0, y = place_.y + part_.y;
    if (solid_.is_card()) {
        to_.feet.push_back({x, y - 1, place_.z, half * 0.86 + 1, std::min(half * 0.42, 7.0) + 1, true});
    } else {
        const double deep = (solid_.front - solid_.top) / 2.0;
        to_.feet.push_back({x, y - deep, place_.z, half + 2.5, deep + 2.5, solid_.body == Solid::kRound});
    }
}

void Maker::make() {
    add_foot();
    switch (solid_.body) {
        case Solid::kCard:
        case Solid::kBall: add_card(); break;
        case Solid::kBox: add_box(); break;
        case Solid::kRound: add_round(); break;
        case Solid::kFlat: add_flat(); break;
    }
}

}  // namespace

bool Solid::operator==(const Solid& other) const {
    return body == other.body && matter == other.matter && left == other.left && right == other.right && back == other.back &&
        top == other.top && front == other.front && foot == other.foot && on == other.on && high == other.high;
}

uint32_t body_colour(double across, double down, double light, int matter) {
    const auto number = static_cast<uint32_t>(matter);
    return byte(128 + 127 * across) | byte(128 + 127 * down) << 8 | (byte(light) & (is_polished(number) ? 254u : 255u)) << 16 | number << 24;
}

void find_small_light(Corner* face, bool alone, bool meant) {
    constexpr int kSame = 2;            // so much two bytes of a normal may differ that is one
    constexpr float kNarrow = 1.3f, kPoint = 0.01f;  // pixels
    if (!is_polished(face[0].colour >> 24)) return;
    const auto turns = [&](int other) {
        for (const int shift : {0, 8}) {
            if (std::abs(static_cast<int>(face[0].colour >> shift & 255) - static_cast<int>(face[other].colour >> shift & 255)) > kSame) return true;
        }
        return false;
    };
    const auto far = [&](int one, int other) { return std::hypot(face[one].x - face[other].x, face[one].y - face[other].y, face[one].z - face[other].z); };
    const auto is_edge = [&] {
        const float across[] = {far(0, 1), far(2, 3)}, down[] = {far(0, 2), far(1, 3)};
        const float least = std::min(std::min(across[0], across[1]), std::min(down[0], down[1]));
        return least > kPoint && std::min(std::max(across[0], across[1]), std::max(down[0], down[1])) < kNarrow;
    };
    if (!meant && !turns(1) && !turns(2) && !turns(3) && !(alone && is_edge())) return;
    // What turns within a pixel, like the rim of an eye in bone, would show crumbs of it. On metal they are a spark, and along an edge that runs across the picture they join into
    // a line. An edge up the picture leans a little there, and has no more than a row of dots.
    const auto turned = [&](int one, int other) {
        const auto way_of = [&](int corner) {
            const float across = static_cast<float>(face[corner].colour & 255) / 127 - 1, down = static_cast<float>(face[corner].colour >> 8 & 255) / 127 - 1;
            return std::array<float, 3>{across, down, std::sqrt(std::max(1 - across * across - down * down, 0.0f))};
        };
        const auto a = way_of(one), b = way_of(other);
        return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
    };
    const auto is_line = [&](int from, int to) {
        constexpr float kLong = 3;
        return far(from, to) >= kLong && std::abs(face[to].x - face[from].x) > std::hypot(face[to].y - face[from].y, face[to].z - face[from].z);
    };
    const auto is_crumb = [&] {
        constexpr float kTight = 1.2f;
        const float wide = std::max(far(0, 1), far(2, 3)), tall = std::max(far(0, 2), far(1, 3));
        return (wide < kTight * std::max(turned(0, 1), turned(2, 3)) && !is_line(0, 2) && !is_line(1, 3)) ||
            (tall < kTight * std::max(turned(0, 2), turned(1, 3)) && !is_line(0, 1) && !is_line(2, 3));
    };
    if (!meant && kSurfaces[(face[0].colour >> 24) % 32].metal <= 0 && is_crumb()) return;
    for (int i = 0; i < 4; i++) face[i].colour |= 1u << 16;
}

bool is_soft(const Corner& corner) {
    constexpr uint32_t kMatters = 31, kRunsDown = 128;
    const uint32_t what = corner.colour >> 24, matter = what & kMatters;
    return matter == Matter::kShade || (matter == Matter::kWet && (what & kRunsDown));
}

void add_solids(const Solid* parts, int count, const SolidPlace& place, SolidFaces& to) {
    for (int i = 0; i < count; i++) Maker(place, part_of(parts, i, place.rows), to).make();
}

SolidSpot find_solid(const Solid* parts, int count, int rows, double column, double row) {
    for (int i = count - 1; i >= 0; i--) {
        const Solid& solid = parts[i];
        if (column < solid.left || column >= solid.right || row < solid.back || row >= solid.foot + (solid.on ? 0 : 1)) continue;
        const Part part = part_of(parts, i, rows);
        SolidSpot spot{SolidSpot::kSolid, -part.y, part.z};
        if (solid.is_card() || solid.body == Solid::kFlat) {
            spot.kind = SolidSpot::kCard;
        } else if (row >= solid.front) {
            spot.rise += part.high * (1 - (row - solid.front) / (solid.foot - solid.front));
        } else {
            spot.rise += part.high;
            spot.north += solid.front - std::max<double>(row, solid.top);
        }
        return spot;
    }
    return {};
}

}  // namespace beyond
