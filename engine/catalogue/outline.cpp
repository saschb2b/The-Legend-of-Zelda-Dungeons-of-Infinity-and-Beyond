#include "catalogue/outline.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

#include "catalogue/portraits.h"
#include "catalogue/triangles.h"

namespace beyond {

namespace {

constexpr double kDrawnUp = 0.6745;  // The game's camera sees each pixel of height so far up: the tangent of its tilt (view/camera.h).

struct Dot {
    double x = 0, y = 0;
};
struct Frame {
    double left = 1e9, top = 1e9, right = -1e9, bottom = -1e9;
    void add(const Dot& dot) { left = std::min(left, dot.x), top = std::min(top, dot.y), right = std::max(right, dot.x), bottom = std::max(bottom, dot.y); }
    double size() const { return std::max(right - left, bottom - top); }
};

// A picture that only knows where something is
struct Mask {
    Mask(const Frame& frame, double fine) : fine_(fine), left_(frame.left - 1), top_(frame.top - 1), wide(static_cast<int>((frame.right - frame.left + 2) * fine) + 1), tall(static_cast<int>((frame.bottom - frame.top + 2) * fine) + 1), on(static_cast<size_t>(wide) * static_cast<size_t>(tall)) {}
    size_t at(int x, int y) const { return static_cast<size_t>(y) * static_cast<size_t>(wide) + static_cast<size_t>(x); }
    double fine_, left_, top_;
    int wide, tall;
    std::vector<uint8_t> on;

    void fill(Dot a, Dot b, Dot c) {
        for (Dot* const dot : {&a, &b, &c}) dot->x = (dot->x - left_) * fine_ - 0.5, dot->y = (dot->y - top_) * fine_ - 0.5;
        const double all = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::fabs(all) < 1e-9) return;
        for (int y = std::max(static_cast<int>(std::ceil(std::min({a.y, b.y, c.y}))), 0); y <= std::min(static_cast<int>(std::max({a.y, b.y, c.y})), tall - 1); y++) {
            for (int x = std::max(static_cast<int>(std::ceil(std::min({a.x, b.x, c.x}))), 0); x <= std::min(static_cast<int>(std::max({a.x, b.x, c.x})), wide - 1); x++) {
                const double across = ((x - a.x) * (c.y - a.y) - (y - a.y) * (c.x - a.x)) / all, along = ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x)) / all;
                if (across > -1e-9 && along > -1e-9 && across + along < 1 + 1e-9) on[at(x, y)] = 1;
            }
        }
    }
};

double shared_by(const Mask& one, const Mask& other) {
    size_t both = 0, any = 0;
    for (size_t i = 0; i < one.on.size(); i++) both += one.on[i] && other.on[i], any += one.on[i] || other.on[i];
    return any ? static_cast<double>(both) / static_cast<double>(any) : 1;
}

// How far `reaches` goes out over the other one. A few dots alone are no outline.
double out_over(const Mask& other, const Mask& reaches) {
    constexpr float kAcross = 1.41421356f;
    constexpr size_t kFew = 5;
    std::vector<float> away(other.on.size());
    for (size_t i = 0; i < away.size(); i++) away[i] = other.on[i] ? 0.0f : 1e6f;
    // Every dot is one further than the nearest beside it. That goes over the picture once, and once back.
    for (const int way : {1, -1}) {
        for (int row = 0; row < other.tall; row++) {
            for (int column = 0; column < other.wide; column++) {
                const int x = way > 0 ? column : other.wide - 1 - column, y = way > 0 ? row : other.tall - 1 - row;
                float& here = away[other.at(x, y)];
                const auto ask = [&](int aside, int back, float step) {
                    const int from_x = x + aside, from_y = y - back * way;
                    if (from_x >= 0 && from_x < other.wide && from_y >= 0 && from_y < other.tall) here = std::min(here, away[other.at(from_x, from_y)] + step);
                };
                ask(-way, 0, 1), ask(0, 1, 1), ask(-1, 1, kAcross), ask(1, 1, kAcross);
            }
        }
    }
    std::vector<float> far;
    for (size_t i = 0; i < away.size(); i++) {
        if (reaches.on[i] && !other.on[i]) far.push_back(away[i]);
    }
    if (far.size() < kFew) return 0;
    std::nth_element(far.begin(), far.begin() + kFew - 1, far.end(), std::greater<float>());
    return static_cast<double>(far[kFew - 1]) / other.fine_;
}

std::vector<Triangle> form_of(const Built& built) {
    int empty = 0;
    return triangles_of(quads_of(built), empty);
}

std::vector<Triangle> leaves_of(const Built& built) {
    std::vector<Triangle> all;
    all.reserve(built.plants.size() / 2);
    for (size_t first = 0; first + 4 <= built.plants.size(); first += 4) {
        const auto place = [&](size_t corner) { return spot_of(built.plants[first + corner], true); };
        all.push_back({place(0), place(1), place(2), {}, 0, 0}), all.push_back({place(2), place(3), place(0), {}, 0, 0});
    }
    return all;
}

// Two forms that shall be compared. Trees and bushes have nothing but leaves.
std::array<std::vector<Triangle>, 2> forms_of(const Built& one, const Built& other) {
    std::array<std::vector<Triangle>, 2> both{form_of(one), form_of(other)};
    if (!both[0].empty() && !both[1].empty()) return both;
    for (const auto& [form, built] : {std::pair{&both[0], &one}, std::pair{&both[1], &other}}) {
        const std::vector<Triangle> leaves = leaves_of(*built);
        form->insert(form->end(), leaves.begin(), leaves.end());
    }
    return both;
}

template <typename See>
Mask mask_of(const std::vector<Triangle>& all, const Frame& frame, double fine, See&& see) {
    Mask mask(frame, fine);
    for (const Triangle& one : all) mask.fill(see(one.a), see(one.b), see(one.c));
    return mask;
}

}  // namespace

std::array<Moved, kOutlines> compare_outlines(const Built& was, const Built& now, const Built& was_drawn, const Built& now_drawn) {
    constexpr Sight kSights[kOutlines] = {{0, 56}, {0, 10}, {90, 10}, {180, 10}, {270, 10}, {0, 89}};
    constexpr double kFine = 6, kMost = 900, kDegree = 3.14159265358979 / 180;  // dots for a pixel of the game, and of a picture
    const auto drawn = forms_of(was_drawn, now_drawn), whole = forms_of(was, now);
    std::array<Moved, kOutlines> found;
    for (size_t i = 0; i < found.size(); i++) {
        const auto& [before, after] = i ? whole : drawn;
        if (before.empty() || after.empty()) continue;
        const double around = kSights[i].around * kDegree, above = kSights[i].above * kDegree;
        const Vector right{std::cos(around), std::sin(around), 0}, down = Vector{-std::sin(around), std::cos(around), 0} * std::sin(above) - Vector{0, 0, std::cos(above)};
        const auto see = [&](const Vector& place) { return Dot{dot(place, right), dot(place, down)}; };
        Frame frame;
        for (const std::vector<Triangle>* const all : {&before, &after}) {
            for (const Triangle& one : *all) frame.add(see(one.a)), frame.add(see(one.b)), frame.add(see(one.c));
        }
        const double fine = std::min(kFine, kMost / std::max(frame.size(), 1.0));
        const Mask old = mask_of(before, frame, fine, see), here = mask_of(after, frame, fine, see);
        found[i] = {shared_by(old, here), out_over(old, here), out_over(here, old)};
    }
    return found;
}

double fit_of(const Body& body, const Built& form, const Pixels& drawing) {
    constexpr int kFine = 4, kStep = 2, kAside = 1 * kFine, kDown = 2 * kFine;  // dots for a pixel, and how far the drawing may have to go
    const bool stands = body.place == Body::kStands || body.place == Body::kOnFurniture || body.place == Body::kLeans;
    const std::vector<Triangle> all = stands ? form_of(form) : std::vector<Triangle>();
    const auto is_drawn = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < drawing.width && y < drawing.height && drawing.rgba[(static_cast<size_t>(y) * static_cast<size_t>(drawing.width) + static_cast<size_t>(x)) * 4 + 3] > 127;
    };
    Frame body_frame, drawn;
    for (int y = 0; y < drawing.height; y++) {
        for (int x = 0; x < drawing.width; x++) {
            if (is_drawn(x, y)) drawn.add({static_cast<double>(x), static_cast<double>(y)}), drawn.add({x + 1.0, y + 1.0});
        }
    }
    if (all.empty() || drawn.right < drawn.left) return 0;
    const auto see = [](const Vector& place) { return Dot{place.x, place.y - place.z * kDrawnUp}; };
    for (const Triangle& one : all) body_frame.add(see(one.a)), body_frame.add(see(one.b)), body_frame.add(see(one.c));
    // First its middle lies on that of the body, and its lower edge too.
    const double right = (body_frame.left + body_frame.right - drawn.left - drawn.right) / 2, down = body_frame.bottom - drawn.bottom;
    Frame frame = body_frame;
    frame.add({drawn.left + right - 1, drawn.top + down - 2}), frame.add({drawn.right + right + 1, drawn.bottom + down + 2});
    const Mask mask = mask_of(all, frame, kFine, see);
    double best = 0;
    for (int below = -kDown; below <= kDown; below += kStep) {
        for (int aside = -kAside; aside <= kAside; aside += kStep) {
            Mask other(frame, kFine);
            for (int y = 0; y < other.tall; y++) {
                for (int x = 0; x < other.wide; x++) {
                    const double column = (x + 0.5 - aside) / kFine + other.left_ - right, row = (y + 0.5 - below) / kFine + other.top_ - down;
                    other.on[other.at(x, y)] = is_drawn(static_cast<int>(std::floor(column)), static_cast<int>(std::floor(row)));
                }
            }
            best = std::max(best, shared_by(mask, other));
        }
    }
    return best;
}

}  // namespace beyond
