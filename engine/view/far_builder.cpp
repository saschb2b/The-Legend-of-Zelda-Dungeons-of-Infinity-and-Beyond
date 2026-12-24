#include "view/far_builder.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {

namespace parts = far_parts;

constexpr double kPi = 3.14159265358979323846;
constexpr double kWide = 96, kFloor = 48;  // one piece of wall, which is one floor high
// The way to the moon behind the clouds on the left, high enough to shine on what we see
const Vector kMoonWay = unit({-0.66, 0.34, 0.62});

double smooth(double low, double high, double at) {
    const double part = std::clamp((at - low) / (high - low), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
uint32_t byte(double part) { return static_cast<uint32_t>(std::lround(std::clamp(part, 0.0, 1.0) * 255)); }
Rectangle all_of(const Area& part) {
    return {static_cast<float>(part.x), static_cast<float>(part.y), static_cast<float>(part.x + part.width), static_cast<float>(part.y + part.height)};
}

// From one place to another in pieces that end wherever the picture begins again.
template <class Call>
void each_part(double from, double to, double period, const Call& call) {
    constexpr double kLeast = 1e-6;
    while (from < to - kLeast) {
        const double begun = std::floor(from / period + kLeast) * period, end = std::min(begun + period, to);
        call(from, end, from - begun);
        from = end;
    }
}

}  // namespace

void FarBuilder::begin(double south) { pieces_.push_back({south, static_cast<uint32_t>(corners_.size() / 4), 0}); }

FarBuilder::Model FarBuilder::finish() {
    for (size_t i = 0; i < pieces_.size(); i++) {
        const uint32_t end = i + 1 < pieces_.size() ? pieces_[i + 1].first : static_cast<uint32_t>(corners_.size() / 4);
        pieces_[i].count = end - pieces_[i].first;
    }
    std::stable_sort(pieces_.begin(), pieces_.end(), [](const Piece& a, const Piece& b) { return a.south < b.south; });
    Model model;
    model.corners.reserve(corners_.size());
    for (Piece& piece : pieces_) {
        const auto first = corners_.begin() + static_cast<ptrdiff_t>(piece.first) * 4;
        piece.first = static_cast<uint32_t>(model.corners.size() / 4);
        model.corners.insert(model.corners.end(), first, first + static_cast<ptrdiff_t>(piece.count) * 4);
    }
    model.pieces = std::move(pieces_);
    corners_.clear();
    pieces_.clear();
    return model;
}

// --- One corner ------------------------------------------------------------------------------------------------------

uint32_t FarBuilder::light_at(const Vector& normal, double open) {
    return byte(std::max(dot(normal, kMoonWay), 0.0) * open) | byte((0.62 + 0.38 * normal.z) * open) << 8 | 0xff000000u;
}

void FarBuilder::put(const Vector& at, uint32_t colour, double u, double v, Kind kind) {
    corners_.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), colour,
                        static_cast<float>(u / parts::kWidth) + static_cast<float>(kind), static_cast<float>(v / parts::kHeight)});
}

void FarBuilder::add(const Patch& patch) {
    for (int i = 0; i < 4; i++) {
        put(patch.at[i], light_at(patch.normal[i], patch.open[i]), i == 1 || i == 2 ? patch.shows.right : patch.shows.left,
            i > 1 ? patch.shows.bottom : patch.shows.top, kSolid);
    }
}

void FarBuilder::face(const Vector (&at)[4], const Vector& normal, const Rectangle& shows, double open_top, double open_bottom) {
    Patch patch;
    for (int i = 0; i < 4; i++) {
        patch.at[i] = at[i];
        patch.normal[i] = normal;
        patch.open[i] = i > 1 ? open_bottom : open_top;
    }
    patch.shows = shows;
    add(patch);
}

// --- Walls -----------------------------------------------------------------------------------------------------------

// `way` says where something stands so far along the wall, and `step` after how much of it it may bend.
template <class Way>
void FarBuilder::clad(const Way& way, double length, double step, double low, double high, const Style& style) {
    const double grain = style.grain, floor = kFloor * grain;
    const int floors = std::max(static_cast<int>(std::ceil((high - low) / floor - 1e-6)), 1);
    const auto own = [&](int row, int cell, int which) { return chance(style.seed * 131 + row, cell, which); };
    const auto open_at = [&](double z) { return (0.50 + 0.50 * smooth(0, 90 * grain, z - style.ground)) * (0.70 + 0.30 * smooth(0, 26 * grain, high - z)); };
    for (int row = 0; row < floors; row++) {
        const double bottom = low + row * floor, top = std::min(bottom + floor, high), begins = kWide * own(row, 0, 401);
        const double kind = own(row, 0, 402);
        const bool is_whole = top > bottom + floor * 0.98, is_last = row + 1 == floors;
        const Area* all = nullptr;  // the same all around
        if (is_whole && style.grand && row == floors - 2) all = &parts::kHall;
        else if (is_whole && style.grand && row == floors / 2) all = &parts::kArcade;
        else if (is_whole && !is_last && row > 0 && kind < 0.20) all = &parts::kBand;
        const auto piece = [&](int cell) -> const Area& {
            if (all && all != &parts::kBand) return *all;
            const double which = own(row, cell, 403);
            const bool has_windows = is_whole && which < style.windows;
            if (all) return has_windows ? parts::kBandOne : parts::kBand;
            if (!has_windows) return own(row, cell, 404) < 0.35 ? parts::kWorn : parts::kPlain;
            return which < style.windows * 0.45 ? parts::kOne : which < style.windows * 0.70 ? parts::kTwo : parts::kSlits;
        };
        each_part(begins, begins + length / grain, kWide, [&](double from, double to, double column) {
            const int cell = static_cast<int>(std::floor(from / kWide + 1e-6));
            const Area& part = piece(cell);
            const double first = (from - begins) * grain, last = (to - begins) * grain;
            each_part(first, last, step, [&](double left, double right, double) {
                const Place a = way(left), b = way(right);
                Patch patch;
                const Vector normals[2] = {{a.nx, a.ny, 0}, {b.nx, b.ny, 0}};
                for (int i = 0; i < 4; i++) {
                    const bool is_right = i == 1 || i == 2;
                    const Place& at = is_right ? b : a;
                    patch.at[i] = {at.x, at.y, i > 1 ? bottom : top};
                    patch.normal[i] = normals[is_right];
                    patch.open[i] = open_at(patch.at[i].z);
                }
                const double u = part.x + column + (left - first) / grain;
                patch.shows = {static_cast<float>(u), static_cast<float>(part.y + kFloor - (top - bottom) / grain), static_cast<float>(u + (right - left) / grain),
                               static_cast<float>(part.y + kFloor)};
                add(patch);
            });
            // Light in its windows
            int number = 0;
            for (const parts::Window& window : parts::kWindows) {
                if (window.wall != &part) continue;
                number++;
                const double middle = window.x + window.width / 2.0 - column, half = window.width / 2.0;
                if (middle < half || middle > to - from - half || own(row, cell * 4 + number, 405) > style.lit) continue;
                if (first + (middle - half) * grain < style.hidden || first + (middle + half) * grain > length - style.hidden) continue;
                pane(way(first + middle * grain), bottom + (kFloor - window.y - window.height / 2.0) * grain, grain, window.height > 20 ? parts::kLitHall : parts::kLitWindow,
                     own(row, cell * 4 + number, 406));
            }
        });
    }
}

void FarBuilder::pane(const Place& at, double z, double grain, const Area& lit, double phase) {
    const double half = lit.width / 2.0 * grain, high = lit.height / 2.0 * grain, off = 0.4;
    const Vector middle{at.x + at.nx * off, at.y + at.ny * off, z}, along{at.ny * half, -at.nx * half, 0}, up{0, 0, high};
    const Rectangle shows = all_of(lit);
    const uint32_t colour = 0xffffffu | byte(phase) << 24;
    put(middle - along + up, colour, shows.left, shows.top, kWindow);
    put(middle + along + up, colour, shows.right, shows.top, kWindow);
    put(middle + along - up, colour, shows.right, shows.bottom, kWindow);
    put(middle - along - up, colour, shows.left, shows.bottom, kWindow);
}

void FarBuilder::wall(const Vector& from, const Vector& to, double low, double high, const Style& style) {
    const Vector along = unit({to.x - from.x, to.y - from.y, 0});
    const double far = std::hypot(to.x - from.x, to.y - from.y);
    clad([&](double at) { return Place{from.x + along.x * at, from.y + along.y * at, -along.y, along.x}; }, far, 1e9, low, high, style);
}

namespace {
// Around a tower from the west to the east. Those further away have fewer sides.
double side_of(double radius, double grain) { return kPi * radius / std::clamp(std::ceil(kPi * radius / (15 * grain)), 5.0, 14.0); }
}  // namespace

void FarBuilder::shaft(double x, double y, double radius, double low, double high, const Style& style) {
    clad([&](double at) {
        const double turn = at / radius - kPi / 2;
        return Place{x + radius * std::sin(turn), y + radius * std::cos(turn), std::sin(turn), std::cos(turn)};
    }, kPi * radius, side_of(radius, style.grain), low, high, style);
}

// --- On top of them --------------------------------------------------------------------------------------------------

// A strip of a picture along the edge of something.
template <class Way>
void FarBuilder::rim(const Way& way, double length, double step, double low, double high, const Area& part, double grain, double open) {
    each_part(0, length / grain, part.width, [&](double from, double to, double column) {
        each_part(from * grain, to * grain, step, [&](double left, double right, double) {
            const Place a = way(left), b = way(right);
            Patch patch;
            for (int i = 0; i < 4; i++) {
                const Place& at = i == 1 || i == 2 ? b : a;
                patch.at[i] = {at.x, at.y, i > 1 ? low : high};
                patch.normal[i] = {at.nx, at.ny, 0};
                patch.open[i] = open;
            }
            const double u = part.x + column + left / grain - from;
            patch.shows = {static_cast<float>(u), static_cast<float>(part.y), static_cast<float>(u + (right - left) / grain), static_cast<float>(part.y + part.height)};
            add(patch);
        });
    });
}

void FarBuilder::crown(double x, double y, double radius, double high, const Style& style) {
    const double grain = style.grain, tall = parts::kBattlements.height * grain, step = side_of(radius, grain);
    const auto south = [&](double wide) {
        return [=](double at) {
            const double turn = at / wide - kPi / 2;
            return Place{x + wide * std::sin(turn), y + wide * std::cos(turn), std::sin(turn), std::cos(turn)};
        };
    };
    const auto north = [&](double at) {
        const double wide = radius - 2 * grain, turn = at / wide - kPi / 2;
        return Place{x + wide * std::sin(turn), y - wide * std::cos(turn), -std::sin(turn), std::cos(turn)};
    };
    // One sees the floor and what stands behind it only from above.
    const Area& stones = parts::kPlain;
    constexpr int kStrips = 6;
    for (int i = 0; i < kStrips; i++) {
        const auto edge = [&](int side) { return radius * std::sin((static_cast<double>(side) / kStrips - 0.5) * kPi); };
        const double x0 = edge(i), x1 = edge(i + 1), deep0 = std::sqrt(std::max(radius * radius - x0 * x0, 0.0)), deep1 = std::sqrt(std::max(radius * radius - x1 * x1, 0.0));
        const Vector at[4] = {{x + x0, y - deep0, high}, {x + x1, y - deep1, high}, {x + x1, y + deep1, high}, {x + x0, y + deep0, high}};
        const float left = static_cast<float>(stones.x + 12 * i);
        face(at, {0, 0, 1}, {left, static_cast<float>(stones.y), left + 12, static_cast<float>(stones.y + stones.height)}, 0.62, 0.80);
    }
    rim(north, kPi * (radius - 2 * grain), step, high, high + tall, parts::kBattlements, grain, 0.50);
    rim(south(radius), kPi * radius, step, high - parts::kRing.height * grain, high, parts::kRing, grain, 0.92);
    if (grain < 1.5) rim(south(radius - 2.6 * grain), kPi * (radius - 2.6 * grain), step, high, high + tall - 0.6, parts::kBattlements, grain, 0.45);
    rim(south(radius), kPi * radius, step, high, high + tall, parts::kBattlements, grain, 1);
}

void FarBuilder::cone(double x, double y, double radius, double low, double high, const Style& style) {
    constexpr double kAgain = 40;  // after so many pixels the slates begin anew
    const Area& part = parts::kSlates;
    const double grain = style.grain, slope = std::hypot(radius, high - low), lean = radius / slope, step = side_of(radius, grain);
    const auto at = [&](double along, double up) {
        const double turn = along / radius - kPi / 2, wide = radius * (1 - up / slope);
        return Vector{x + wide * std::sin(turn), y + wide * std::cos(turn), low + (high - low) * up / slope};
    };
    const auto normal = [&](double along) {
        const double turn = along / radius - kPi / 2, flat = (high - low) / slope;
        return Vector{std::sin(turn) * flat, std::cos(turn) * flat, lean};
    };
    // The shadow below its edge. Without that one would see through between it and the wall.
    const Area shadow{parts::kPlain.x, parts::kPlain.y + 3, parts::kPlain.width, 7};
    rim([&](double along) {
        const double turn = along / radius - kPi / 2, wide = radius - 0.7 * grain;
        return Place{x + wide * std::sin(turn), y + wide * std::cos(turn), std::sin(turn), std::cos(turn)};
    }, kPi * radius, step, low - 3 * grain, low + 3 * grain, shadow, grain, 0.16);
    each_part(0, slope / grain, kAgain, [&](double from, double to, double) {
        each_part(0, kPi * radius / grain, kAgain, [&](double begun, double ended, double) {
            each_part(begun * grain, ended * grain, step, [&](double left, double right, double) {
                Patch patch;
                const double bottom = from * grain, top = to * grain;
                const Vector corners[4] = {at(left, top), at(right, top), at(right, bottom), at(left, bottom)};
                for (int i = 0; i < 4; i++) {
                    patch.at[i] = corners[i];
                    patch.normal[i] = normal(i == 1 || i == 2 ? right : left);
                    patch.open[i] = 0.82 + 0.18 * smooth(0, slope * 0.5, i > 1 ? bottom : top);
                }
                const double u = part.x + left / grain - begun;
                patch.shows = {static_cast<float>(u), static_cast<float>(part.y + kAgain - (to - from)), static_cast<float>(u + (right - left) / grain), static_cast<float>(part.y + kAgain)};
                add(patch);
            });
        });
    });
    // Its tip
    const double thin = 0.9 * grain, tall = 11 * grain;
    const Vector tip[4] = {{x - thin * 0.4, y + 1, high + tall}, {x + thin * 0.4, y + 1, high + tall}, {x + thin, y + 1, high - 3 * grain}, {x - thin, y + 1, high - 3 * grain}};
    face(tip, {0, 1, 0}, {static_cast<float>(part.x + 2), static_cast<float>(part.y + 2), static_cast<float>(part.x + 4), static_cast<float>(part.y + 12)}, 0.6, 0.6);
}

void FarBuilder::battlements(double x0, double x1, double y, double high, const Style& style, bool inside) {
    const double grain = style.grain, tall = parts::kBattlements.height * grain;
    const auto way = [&](double off) { return [=](double at) { return Place{x0 + at, y + off, 0, 1}; }; };
    if (inside) {
        rim(way(0), x1 - x0, 1e9, high, high + tall, parts::kBattlements, grain, 0.5);
        return;
    }
    rim(way(0), x1 - x0, 1e9, high - parts::kRing.height * grain, high, parts::kRing, grain, 0.92);
    if (grain < 1.5) rim(way(-2.6 * grain), x1 - x0, 1e9, high, high + tall - 0.6, parts::kBattlements, grain, 0.45);
    rim(way(0), x1 - x0, 1e9, high, high + tall, parts::kBattlements, grain, 1);
}

// Four sides that lean, of which the northern one is never seen.
void FarBuilder::hip(double x0, double x1, double south, double north, double low, double high, const Style& style) {
    constexpr double kAgain = 40;
    const Area& part = parts::kSlates;
    const double grain = style.grain, deep = (south - north) / 2, middle = (south + north) / 2, inset = std::min(deep, (x1 - x0) / 2), rise = high - low;
    // One of its sides: from its left corner to its right one, with the ridge between two places over them
    const auto side = [&](const Vector& left, const Vector& right, const Vector& up_left, const Vector& up_right) {
        const Vector normal = unit(cross(right - left, up_left - left)), out = normal.z < 0 ? normal * -1 : normal;
        const double wide = length(right - left), slope = std::hypot(rise, length((left + right) * 0.5 - (up_left + up_right) * 0.5 - Vector{0, 0, left.z - up_left.z}));
        each_part(0, slope / grain, kAgain, [&](double from, double to, double) {
            const double a = from * grain / slope, b = to * grain / slope;
            const Vector lows[2] = {left + (up_left - left) * a, right + (up_right - right) * a}, highs[2] = {left + (up_left - left) * b, right + (up_right - right) * b};
            each_part(0, wide / grain, kAgain, [&](double begun, double ended, double) {
                const double first = begun * grain / wide, last = ended * grain / wide;
                const Vector at[4] = {highs[0] + (highs[1] - highs[0]) * first, highs[0] + (highs[1] - highs[0]) * last, lows[0] + (lows[1] - lows[0]) * last,
                                      lows[0] + (lows[1] - lows[0]) * first};
                face(at, out, {static_cast<float>(part.x), static_cast<float>(part.y + kAgain - (to - from)), static_cast<float>(part.x + ended - begun), static_cast<float>(part.y + kAgain)},
                     0.82 + 0.18 * b, 0.82 + 0.18 * a);
            });
        });
    };
    const Vector west{x0 + inset, middle, high}, east{x1 - inset, middle, high};
    side({x0, north, low}, {x0, south, low}, west, west);
    side({x1, south, low}, {x1, north, low}, east, east);
    side({x0, south, low}, {x1, south, low}, west, east);
}

// --- Whole ones ------------------------------------------------------------------------------------------------------

void FarBuilder::tower(double x, double y, double radius, double low, double high, double roof, bool gallery, const Style& style) {
    const double grain = style.grain;
    begin(y);
    shaft(x, y, radius, low, high, style);
    if (roof <= 0) {
        crown(x, y, radius * 1.08 + 3 * grain, high, style);
        return;
    }
    if (!gallery) {
        cone(x, y, radius * 1.10 + 3.5 * grain, high - 1, high + roof, style);
        return;
    }
    // Between the battlements a smaller drum carries the roof.
    const double inner = radius * 0.80, drum = high + 26 * grain;
    crown(x, y, radius * 1.08 + 3 * grain, high, style);
    begin(y + 0.01);
    Style upper = style;
    upper.seed += 7;
    upper.ground = high;
    upper.grand = false;
    // It stands behind the front of the crown, so that is drawn once more.
    shaft(x, y, inner, high, drum, upper);
    cone(x, y, inner * 1.12 + 3 * grain, drum - 1, drum + roof, style);
    const double wide = radius * 1.08 + 3 * grain, step = side_of(wide, grain);
    rim([&](double at) {
        const double turn = at / wide - kPi / 2;
        return Place{x + wide * std::sin(turn), y + wide * std::cos(turn), std::sin(turn), std::cos(turn)};
    }, kPi * wide, step, high, high + parts::kBattlements.height * grain, parts::kBattlements, grain, 1);
}

void FarBuilder::keep(double x0, double x1, double south, double north, double low, double high, double roof, const Style& style) {
    const double grain = style.grain, out = 2 * grain;
    begin(south);
    Style side = style;
    side.seed += 3;
    side.grand = false;
    if (x0 > 0) wall({x0, north, 0}, {x0, south, 0}, low, high, side);
    if (x1 < 0) wall({x1, south, 0}, {x1, north, 0}, low, high, side);
    wall({x0, south, 0}, {x1, south, 0}, low, high, style);
    if (roof > 0) {
        hip(x0 - out, x1 + out, south + out, north - out, high - 1, high + roof, style);
        return;
    }
    level(x0, x1, north, south, high, parts::kPlain, grain);
    battlements(x0, x1, north + 2, high, style, true);
    battlements(x0 - out, x1 + out, south + out, high, style);
}

// Its front with high windows ends in a gable, and its roof goes back to the north from there.
void FarBuilder::hall(double x0, double x1, double south, double north, double low, double high, double roof, const Style& style) {
    constexpr double kAgain = 40;
    begin(south);
    const double grain = style.grain, middle = (x0 + x1) / 2, half = (x1 - x0) / 2, ridge = high + roof, slope = std::hypot(half, roof);
    const Area& slates = parts::kSlates;
    // Both sides of the roof, of which one sees a little
    for (const int side : {-1, 1}) {
        const double low_x = middle + side * (half + 3 * grain);
        const Vector normal = unit({side * roof, 0, half});
        each_part(0, (south - north) / grain, kAgain, [&](double from, double to, double) {
            each_part(0, slope / grain, kAgain, [&](double begun, double ended, double) {
                const auto at = [&](double along, double up) {
                    return Vector{low_x + (middle - low_x) * up * grain / slope, north + along * grain, high - 2 + (ridge - high + 2) * up * grain / slope};
                };
                const Vector corners[4] = {at(from, ended), at(to, ended), at(to, begun), at(from, begun)};
                face(corners, normal, {static_cast<float>(slates.x), static_cast<float>(slates.y + kAgain - (ended - begun)), static_cast<float>(slates.x + to - from),
                                       static_cast<float>(slates.y + kAgain)}, 1, 0.85);
            });
        });
    }
    wall({x0, south, 0}, {x1, south, 0}, low, high, style);
    // The gable, in strips
    const Area& part = parts::kPlain;
    constexpr int kStrips = 8;
    for (int i = 0; i < kStrips; i++) {
        const double a = x0 + (x1 - x0) * i / kStrips, b = x0 + (x1 - x0) * (i + 1) / kStrips;
        const auto top = [&](double x) { return high + roof * (1 - std::fabs(x - middle) / half); };
        for (double bottom = high; bottom < ridge; bottom += kFloor * grain) {
            const double za = std::clamp(top(a), bottom, bottom + kFloor * grain), zb = std::clamp(top(b), bottom, bottom + kFloor * grain);
            if (za <= bottom && zb <= bottom) continue;
            const Vector at[4] = {{a, south, za}, {b, south, zb}, {b, south, bottom}, {a, south, bottom}};
            const double column = std::fmod((a - x0) / grain, kWide - (x1 - x0) / kStrips / grain);
            for (int k = 0; k < 4; k++) {
                put(at[k], light_at({0, 1, 0}, 0.95), part.x + column + (k == 1 || k == 2 ? (b - a) / grain : 0), part.y + kFloor - (at[k].z - bottom) / grain, kSolid);
            }
        }
    }
    pane({middle, south, 0, 1}, high + roof * 0.34, grain * 1.25, parts::kLitHall, 0.5);
    // A ledge along it
    const Area& ledge = parts::kRing;
    for (const int side : {-1, 1}) {
        const double low_x = middle + side * (half + 4 * grain);
        const Vector at[4] = {{side < 0 ? low_x : middle, south + 1, side < 0 ? high - 2 : ridge + 3 * grain}, {side < 0 ? middle : low_x, south + 1, side < 0 ? ridge + 3 * grain : high - 2},
                              {side < 0 ? middle : low_x, south + 1, side < 0 ? ridge - 3 * grain : high - 8 * grain}, {side < 0 ? low_x : middle, south + 1, side < 0 ? high - 8 * grain : ridge - 3 * grain}};
        face(at, unit({side * 0.3, 0.5, 0.8}), {static_cast<float>(ledge.x), static_cast<float>(ledge.y), static_cast<float>(ledge.x + 48), static_cast<float>(ledge.y + 5)}, 1, 1);
    }
}

void FarBuilder::bridge(double x0, double x1, double y, double high, const Style& style) {
    begin(y);
    const double grain = style.grain, deep = 14 * grain;
    const Area& arch = parts::kArch;
    const int arches = std::max(static_cast<int>(std::lround((x1 - x0) / (arch.width * grain))), 1);
    const double wide = (x1 - x0) / arches, tall = arch.height * grain;
    for (const int back : {1, 0}) {
        const double row = y - back * deep;
        for (int i = 0; i < arches; i++) {
            const double left = x0 + i * wide;
            const Vector at[4] = {{left, row, high}, {left + wide, row, high}, {left + wide, row, high - tall}, {left, row, high - tall}};
            face(at, {0, 1, 0}, all_of(arch), back ? 0.35 : 1, back ? 0.2 : 0.75);
        }
    }
    level(x0, x1, y - deep, y, high, parts::kPlain, grain);
    rim([&](double at) { return Place{x0 + at, y, 0, 1}; }, x1 - x0, 1e9, high, high + parts::kBattlements.height * grain * 0.7, parts::kBattlements, grain * 0.7, 1);
}

// --- The ground ------------------------------------------------------------------------------------------------------

void FarBuilder::level(double x0, double x1, double north, double south, double z, const Area& part, double grain) {
    each_part(0, (south - north) / grain, part.height, [&](double from, double to, double row) {
        each_part(0, (x1 - x0) / grain, part.width, [&](double left, double right, double column) {
            const Vector at[4] = {{x0 + left * grain, north + from * grain, z}, {x0 + right * grain, north + from * grain, z}, {x0 + right * grain, north + to * grain, z},
                                  {x0 + left * grain, north + to * grain, z}};
            face(at, {0, 0, 1}, {static_cast<float>(part.x + column), static_cast<float>(part.y + row), static_cast<float>(part.x + column + right - left), static_cast<float>(part.y + row + to - from)},
                 0.7, 0.9);
        });
    });
}

}  // namespace beyond
