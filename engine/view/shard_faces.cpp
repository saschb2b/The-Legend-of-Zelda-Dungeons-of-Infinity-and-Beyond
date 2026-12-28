#include "view/shard_faces.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "view/all_around.h"
#include "view/matter.h"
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
    const float light = static_cast<float>(255 * look.light), open = static_cast<float>(look.open), opened = open > 0 ? look.opened : 0;
    const size_t first = to.size();
    to.resize(first + 4 * count);
    Corner* next = to.data() + first;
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
        const float down = face.is_inner ? opened : 0;
        for (size_t k = 0; k < 4; k++) {
            const Point& at = points[face.points[k]];
            next[k] = {at.x, at.y, at.z, (own & (static_cast<uint32_t>(colour[k]) | 0xff000000u)) | shines, look.u + face.u[k], face.v[k] + down};
        }
    }
}

}  // namespace

void add_flying(const Shard& body, const FlyingShard::Place& place, const ShardLook& look, const Vector& eye, std::vector<Corner>& to) {
    const Placed placed(body, place);
    const Vector way = unit(eye - place.at), own{dot(way, placed.across), dot(way, placed.down), dot(way, placed.up)};  // to the eye, seen from the body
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
