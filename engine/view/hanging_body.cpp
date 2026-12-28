#include "view/hanging_body.h"

#include <algorithm>
#include <cmath>

#include "view/matter.h"
#include "view/solids.h"

namespace beyond {

namespace {

constexpr int kAcross = 8, kDown = 10;  // so many pieces, and their corners know how far they have gone

// What of it moves: the rows between which it goes from hanging fast to its lower end, and only this matter. Matter::kNone: all of it
struct Shape {
    double top, bottom;
    int matter;
};
constexpr Shape kShapes[Swing::kKinds] = {
    {0, 1, Matter::kNone},
    {5.0, 24, Matter::kCloth},     // below its rod
    {0, 31, Matter::kNone},
    {7.0, 11.8, Matter::kCloth},   // below the arch
    {2.8, 20.8, Matter::kNone},    // around its knob
    {3.0, 20, Matter::kBone},      // from the rings
};
constexpr double kKnob = 16;       // the column of it

constexpr int kMatters = 31;       // the bits of alpha that say it (solids.h)
int matter_of(const Corner& corner) { return static_cast<int>(corner.colour >> 24) & kMatters; }

Vector vector_of(const WallFrame::Place& place) { return {place.x, place.y, place.z}; }

}  // namespace

void HangingBody::clear() {
    corners_.clear();
    places_.clear();
}

void HangingBody::hang(Swing::Kind kind, const WallFrame& frame, double flat, std::vector<Corner> corners, double lies) {
    kind_ = kind;
    flat_ = flat;
    corner_ = vector_of(frame.at(0, 0, 0));
    along_ = vector_of(frame.at(1, 0, 0)) - corner_;
    down_ = vector_of(frame.at(0, 1, 0)) - corner_;
    out_ = vector_of(frame.at(0, 0, 1)) - corner_;
    wide_ = frame.wide();
    first_ = static_cast<float>(std::max(frame.first(frame.tall() / 2), -kAcross * wide_));
    last_ = static_cast<float>(std::min(frame.last(frame.tall() / 2), kAcross * wide_));
    corners_ = std::move(corners);
    places_.assign(corners_.size(), {});
    const Shape& shape = kShapes[kind];
    for (size_t i = 0; i < corners_.size(); i++) {
        const Corner& corner = corners_[i];
        if (shape.matter != Matter::kNone && matter_of(corner) != shape.matter) continue;
        const Vector from = Vector{corner.x, corner.y, corner.z} - corner_;
        const double along = dot(from, along_) / dot(along_, along_), down = dot(from, down_) / dot(down_, down_);
        const double low = (down - shape.top) / (shape.bottom - shape.top);
        if ((low <= 0 && kind != Swing::kIron) || down > lies) continue;
        places_[i] = {static_cast<float>(std::clamp(along / wide_, 0.0, 1.0) * kAcross), static_cast<float>(std::clamp(low, 0.0, 1.0) * kDown)};
    }
}

// Iron does not bend: all of it turns around the knob.
void HangingBody::turn(const Swing& swing, float early, std::vector<Corner>& to) const {
    const Shape& shape = kShapes[kind_];
    const double angle = swing.at(0.5f, 1, early).along / (shape.bottom - shape.top), sine = std::sin(angle), rest = 1 - std::cos(angle);
    const Vector knob = corner_ + along_ * kKnob + down_ * shape.top;
    const double wide = dot(along_, along_), tall = dot(down_, down_);
    for (Corner corner : corners_) {
        const Vector from = Vector{corner.x, corner.y, corner.z} - knob;
        const double along = dot(from, along_) / wide, down = dot(from, down_) / tall;
        const Vector way = along_ * (down * sine - along * rest) + down_ * (-along * sine - down * rest);
        corner.x += static_cast<float>(way.x);
        corner.y += static_cast<float>(way.y);
        corner.z += static_cast<float>(way.z);
        to.push_back(corner);
    }
}

void HangingBody::move(const Swing& swing, float early, std::vector<Corner>& to) const {
    if (swing.is_still()) {
        to.insert(to.end(), corners_.begin(), corners_.end());
        return;
    }
    if (kind_ == Swing::kIron) return turn(swing, early, to);
    const Shape& shape = kShapes[kind_];
    // Where the wind has taken a few places of it, and how the surface leans there
    struct Node {
        float along, down, out, leans_along, leans_down;
    } nodes[kDown + 1][kAcross + 1];
    const float tall = static_cast<float>(shape.bottom - shape.top), high = tall / kDown, wide = static_cast<float>(wide_) / kAcross;
    for (int row = 0; row <= kDown; row++) {
        const float low = static_cast<float>(row) / kDown;
        for (int column = 0; column <= kAcross; column++) {
            const Swing::Way way = swing.at(static_cast<float>(column) / kAcross, low, early);
            // It does not get longer: what goes aside is higher up.
            const float up = (way.along * way.along + way.out * way.out) / (2 * std::max(low * tall, 4.0f));
            nodes[row][column] = {way.along, -up, way.out, 0, 0};
        }
    }
    for (int row = 0; row <= kDown; row++) {
        for (int column = 0; column <= kAcross; column++) {
            const int left = std::max(column - 1, 0), right = std::min(column + 1, kAcross), above = std::max(row - 1, 0), below = std::min(row + 1, kDown);
            nodes[row][column].leans_along = (nodes[row][right].out - nodes[row][left].out) / (static_cast<float>(right - left) * wide);
            nodes[row][column].leans_down = (nodes[below][column].out - nodes[above][column].out) / (static_cast<float>(below - above) * high);
        }
    }
    const Vector along = unit(along_), down = unit(down_);
    const size_t first = to.size();
    to.insert(to.end(), corners_.begin(), corners_.end());
    for (size_t i = 0; i < corners_.size(); i++) {
        const Place& place = places_[i];
        if (place.across < 0) continue;
        const int column = std::min(static_cast<int>(place.across), kAcross - 1), row = std::min(static_cast<int>(place.low), kDown - 1);
        const float right = place.across - static_cast<float>(column), below = place.low - static_cast<float>(row);
        const Node &a = nodes[row][column], &b = nodes[row][column + 1], &c = nodes[row + 1][column], &d = nodes[row + 1][column + 1];
        const auto between = [&](float Node::* what) {
            const float upper = a.*what + (b.*what - a.*what) * right, lower = c.*what + (d.*what - c.*what) * right;
            return upper + (lower - upper) * below;
        };
        Corner& corner = to[first + i];
        const Vector from = Vector{corner.x, corner.y, corner.z} - corner_;
        // Never into the wall, nor into the one beside it
        constexpr double kLeast = 0.3;
        const double stands = dot(from, out_), was = dot(from, along_) / dot(along_, along_);
        double out = between(&Node::out) * flat_;
        if (stands + out < kLeast) out = std::min(kLeast, stands) - stands;
        double aside = between(&Node::along);
        if (was + aside < first_) aside = std::min<double>(first_, was) - was;
        if (was + aside > last_) aside = std::max<double>(last_, was) - was;
        const Vector way = along_ * aside + down_ * between(&Node::down) + out_ * out;
        corner.x += static_cast<float>(way.x);
        corner.y += static_cast<float>(way.y);
        corner.z += static_cast<float>(way.z);
        const double leans_along = between(&Node::leans_along) * flat_, leans_down = between(&Node::leans_down) * flat_;
        if (std::fabs(leans_along) + std::fabs(leans_down) < 0.004) continue;
        // Red and green are its normal (solids.h).
        const auto part = [&](int shift) { return (static_cast<double>(corner.colour >> shift & 255) - 128) / 127; };
        Vector faces{part(0), part(8), 0};
        faces.z = std::sqrt(std::max(1 - faces.x * faces.x - faces.y * faces.y, 0.0));
        faces = unit(faces - along * leans_along - down * leans_down);
        corner.colour = body_colour(faces.x, faces.y, static_cast<double>(corner.colour >> 16 & 255), static_cast<int>(corner.colour >> 24));
    }
}

}  // namespace beyond
