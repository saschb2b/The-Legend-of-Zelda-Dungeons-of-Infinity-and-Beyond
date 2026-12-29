#include "view/shard_faces.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "view/all_around.h"
#include "view/matter.h"
#include "view/painted_shaders.h"
#include "view/pot_form.h"
#include "view/solids.h"

namespace beyond {

namespace {

constexpr size_t kMostPoints = 224, kMostFaces = 224;  // of one piece

// Where it is in the room. Whoever asks for the faces of many pieces does not want new memory for each.
class Placed {
public:
    Placed(const Shard& shard, const FlyingShard::Place& place) : body(shard), middle(place.at) {
        const Turn& t = place.turn;
        // The three ways of its body, as they lie now
        across = turned(Vector{1, 0, 0}, t), down = turned(Vector{0, 1, 0}, t), up = turned(Vector{0, 0, 1}, t);
    }
    Vector way(const Vector& own) const { return across * own.x + down * own.y + up * own.z; }
    Vector at(const Vector& own) const { return middle + way(own); }

    const Shard& body;
    Vector middle, across, down, up;
};

struct Seen {
    double near = 0;
    size_t face = 0;
};
using AllSeen = std::array<Seen, kMostFaces>;

bool is_soft(int matter) { return matter >= 0 && matter % 32 == Matter::kShade; }

// Glass is only its light: a little of it everywhere, and much of it where it turns to a window at its upper left (snow_globes.h). Such a face has no normal in its colour.
uint32_t colour_of_glass(const Vector& way, double light, int matter) {
    constexpr Vector kShines{-0.36, 0.26, 0.90};
    constexpr double kMuch = 0.6, kSharp = 60;
    const double shines = (matter & kGleams) ? kMuch * std::pow(std::fabs(dot(way, kShines)), kSharp) : 0;
    return body_colour(0, 0, 255 * std::clamp(light + shines, 0.0, 1.0), matter);
}

// The corner of a painted thing: the way that it faces, or for its line the way out of it, and what of it that is (painted_shaders.h)
uint32_t painted_colour(const Vector& way, PaintedPart::Kind kind, double light) {
    const auto part = [](double value) { return static_cast<uint32_t>(std::lround(127.5 + 127.5 * std::clamp(value, -1.0, 1.0))); };
    return part(way.x) | part(way.y) << 8 | part(way.z) << 16 | static_cast<uint32_t>(PaintedPart::alpha(kind, static_cast<int>(std::lround(63 * std::clamp(light, 0.0, 1.0))))) << 24;
}

// Those of its faces, from the back to the front. They come nearly in that order, and are few.
void put(const Placed& placed, const ShardLook& look, AllSeen& seen, size_t count, std::vector<Corner>& to) {
    for (size_t i = 1; i < count; i++) {
        const Seen one = seen[i];
        size_t k = i;
        for (; k > 0 && seen[k - 1].near > one.near; k--) seen[k] = seen[k - 1];
        seen[k] = one;
    }
    struct Point {
        float x, y, z;
    };
    const auto small = [](const Vector& way) { return Point{static_cast<float>(way.x), static_cast<float>(way.y), static_cast<float>(way.z)}; };
    std::array<Point, kMostPoints> points;
    const size_t all = std::min(placed.body.points.size(), points.size());
    for (size_t i = 0; i < all; i++) points[i] = small(placed.at(placed.body.points[i]));
    const Point a = small(placed.across), b = small(placed.down), c = small(placed.up);
    const float light = static_cast<float>(255 * look.light), open = static_cast<float>(look.open);
    const size_t first = to.size();
    to.resize(first + 4 * count);
    Corner* next = to.data() + first;
    if (look.is_painted) {
        for (size_t i = 0; i < count; i++, next += 4) {
            const Shard::Face& face = placed.body.faces[seen[i].face];
            for (size_t k = 0; k < 4; k++) {
                const Point& at = points[face.points[k]];
                const Vector way = placed.way({static_cast<double>(face.x[k]), static_cast<double>(face.y[k]), static_cast<double>(face.z[k])});
                const double lit = look.light * static_cast<double>(face.whole[k] + (face.light[k] - face.whole[k]) * open);
                next[k] = {at.x, at.y, at.z, painted_colour(way, face.is_raw ? PaintedPart::kRaw : PaintedPart::kPiece, lit), face.u[k], face.v[k]};
            }
        }
        return;
    }
    const uint32_t kept = body_colour(1, 1, 255, look.matter);  // all the bits that this matter leaves to a normal and its light
    const uint32_t narrow = is_polished(kept >> 24) ? 1u << 16 : 0;
    const Vector up{placed.across.z, placed.down.z, placed.up.z};
    for (size_t i = 0; i < count; i++, next += 4) {
        const Shard::Face& face = placed.body.faces[seen[i].face];
        const uint32_t shines = face.is_narrow ? narrow : 0;
        if (is_soft(face.matter)) {
            for (size_t k = 0; k < 4; k++) {
                const Point& at = points[face.points[k]];
                const Vector way = placed.way({static_cast<double>(face.x[k]), static_cast<double>(face.y[k]), static_cast<double>(face.z[k])});
                next[k] = {at.x, at.y, at.z, colour_of_glass(way, look.light * static_cast<double>(face.light[k]), face.matter), look.u + face.u[k], face.v[k]};
            }
            continue;
        }
        const uint32_t own = face.matter < 0 ? kept : body_colour(1, 1, 255, face.matter);
        std::array<float, 4> x, y;
        std::array<int, 4> colour;
        for (size_t k = 0; k < 4; k++) {
            x[k] = a.x * face.x[k] + b.x * face.y[k] + c.x * face.z[k];
            y[k] = a.y * face.x[k] + b.y * face.y[k] + c.y * face.z[k];
        }
        if (dot(face.out, up) < 0) {  // The shaders know only what looks up or aside.
            for (size_t k = 0; k < 4; k++) {
                const float level = 0.999f / std::sqrt(x[k] * x[k] + y[k] * y[k] + 1e-6f);
                x[k] *= level, y[k] *= level;
            }
        }
        for (size_t k = 0; k < 4; k++) {
            const float lit = light * (face.whole[k] + (face.light[k] - face.whole[k]) * open);
            colour[k] = static_cast<int>(128.5f + 127 * x[k]) | static_cast<int>(128.5f + 127 * y[k]) << 8 | static_cast<int>(lit + 0.5f) << 16;
        }
        for (size_t k = 0; k < 4; k++) {
            const Point& at = points[face.points[k]];
            next[k] = {at.x, at.y, at.z, (own & (static_cast<uint32_t>(colour[k]) | 0xff000000u)) | shines, look.u + face.u[k], face.v[k]};
        }
    }
}

// The dark line around a painted piece in the air: its far side, which its shader makes a little larger. So it comes first, and one sees no more of it than its edge.
void add_line(const Placed& placed, const Vector& eye, std::vector<Corner>& to) {
    const Shard& body = placed.body;
    std::array<Vector, kMostPoints> out{};  // of each corner the way that its faces go together, so a thin wall grows to its sides
    for (const Shard::Face& face : body.faces) {
        for (const uint16_t point : face.points) {
            if (point < out.size()) out[point] = out[point] + unit(face.out);
        }
    }
    constexpr float kLine = static_cast<float>(PotLine::kBlack) + 5;  // as black as the inside of the pot
    for (const Shard::Face& face : body.faces) {
        if (dot(face.out, eye) > 0) continue;
        for (const uint16_t point : face.points) {
            const Vector at = placed.at(body.points[point]);
            to.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), painted_colour(placed.way(unit(out[std::min<size_t>(point, out.size() - 1)])), PaintedPart::kLine, 1), 0, kLine});
        }
    }
}

}  // namespace

void add_flying(const Shard& body, const FlyingShard::Place& place, const ShardLook& look, const Vector& eye, std::vector<Corner>& to) {
    const Placed placed(body, place);
    const Vector way = unit(eye - place.at), own{dot(way, placed.across), dot(way, placed.down), dot(way, placed.up)};  // to the eye, seen from the body
    if (look.is_painted) add_line(placed, own, to);
    AllSeen seen;
    size_t count = 0;
    for (size_t i = 0; i < body.faces.size() && count < seen.size(); i++) {
        const Shard::Face& face = body.faces[i];
        if (dot(face.out, own) > 0) seen[count++] = {dot(face.middle, own), i};
    }
    put(placed, look, seen, count, to);
}

void add_lying(const FlyingShard& piece, const ShardLook& look, std::vector<Corner>& to) {
    const double down = AllAround::is_on() ? -0.996 : -0.35;  // what no eye above the floor sees
    const Placed placed(piece.body, {piece.at, piece.turn});
    AllSeen seen;
    size_t count = 0;
    for (size_t i = 0; i < piece.body.faces.size() && count < seen.size(); i++) {
        const Shard::Face& face = piece.body.faces[i];
        const Vector out = unit(placed.way(face.out)), middle = placed.way(face.middle);
        if (out.z < down) continue;
        const double hidden = out.y * kTowardsY + out.z * kTowardsZ < 0 ? -100 : 0;  // What this one does not see is hidden by the others.
        seen[count++] = {hidden + middle.y * kTowardsY + middle.z * kTowardsZ, i};
    }
    put(placed, look, seen, count, to);
}

ShardShade shade_of(const FlyingShard& piece, const FlyingShard::Place& place) {
    constexpr double kFar = 22, kWide = 0.92, kSlant = 0.12, kMore = 0.7;
    const double high = std::max(piece.low + place.at.z - piece.at.z, 0.0);
    if (high > kFar) return {};
    const Placed placed(piece.body, place);
    // As far as it reaches to its sides
    double left = 0, right = 0, back = 0, front = 0;
    for (const Vector& point : piece.body.points) {
        const Vector at = placed.way(point);
        left = std::min(left, at.x), right = std::max(right, at.x), back = std::min(back, at.y), front = std::max(front, at.y);
    }
    constexpr double kThroughGlass = 0.3;
    const double near = 1 - high / kFar, dark = piece.body.glass == Shard::kWholly ? kThroughGlass : 1;
    return {place.at.x + (left + right) / 2 + high * kSlant, place.at.y + (back + front) / 2, ((right - left) / 2 + kMore) * kWide + high * 0.05, ((front - back) / 2 + kMore) * kWide + high * 0.05, near * near * dark};
}

}  // namespace beyond
