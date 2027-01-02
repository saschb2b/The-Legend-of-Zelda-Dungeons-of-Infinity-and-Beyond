#include "view/crests.h"

#include <algorithm>
#include <cmath>
#if defined(__3DS__)
#include <memory>
#endif

#include "view/all_around.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/matter.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/prop_builder.h"
#include "view/solids.h"
#include "view/wall_courses.h"
#include "view/walls.h"

namespace beyond {

namespace {

// As in the drawing the large ones lie on the turf, and between them and the edge small ones. Over a wall that one sees from the front a few are
// enough, because that shows its own.
constexpr Crag::Row kRows[] = {{13, 14.5, 0.80, 5.6, 1, 4, false, 0.9, 0.05}, {8, 9.5, 0.70, 3.4, 1, 4, true, 1.2, 0.12}}, kLoose[] = {{10.5, 12.5, 0.74, 4.0, 1.8, 4, true, 1.3, 0.34}};
constexpr Crag::Pattern kBand{kRows, 2}, kFew{kLoose, 1};
constexpr double kDeep = 21, kNarrow = 11;  // of both bands

constexpr Vector kSun{-0.72, -0.28, 0.63};     // where the light comes from in the drawing. It is low, so the sides that look at it are lighter than the tops
constexpr Vector kToUs{0, 0.559, 0.829};       // and where we look from
constexpr Vector kOnWalls{-0.50, 0.42, 0.76};  // the light on the wall below them (wall_crags.cpp): along it, out of it, and up
constexpr double kJoint = 16;                  // pixels that the shader makes of what is from one joint to the next (stone_shaders.h)

uint32_t byte(double part) { return static_cast<uint32_t>(std::clamp(part, 0.0, 255.0) + 0.5); }

}  // namespace

// --- Where they lie --------------------------------------------------------------------------------------------------

void Crest::find_lines(const std::vector<GrassEdge>& edges) {
    for (const GrassEdge& edge : edges) {
        const bool turned = edge.out != 0;
        if (edge.x0 == edge.x1 && edge.y0 == edge.y1) continue;
        Line line;
        line.turned = turned;
        line.at = turned ? edge.x0 : edge.y0;
        line.from = turned ? edge.y0 : edge.x0;
        line.to = turned ? edge.y1 : edge.x1;
        line.z = edge.z;
        line.behind = turned ? (edge.out > 0 ? -1 : 1) : edge.north ? 1 : -1;
        const auto before = std::find_if(lines_.rbegin(), lines_.rend(), [&](const Line& other) {
            return other.turned == turned && other.at == line.at && other.to == line.from && other.z == line.z && other.behind == line.behind;
        });
        if (before != lines_.rend()) before->to = line.to;
        else lines_.push_back(line);
    }
}

// Where two of them meet, both bands end along the line between them.
void Crest::find_corners() {
    constexpr double kNear = 14;  // so far they end before each other in a corner of the room
    const std::vector<Line> all = lines_;
    for (Line& line : lines_) {
        const auto end_of = [&](bool last) {
            const double own = last ? line.to : line.from;
            for (const Line& other : all) {
                if (other.turned == line.turned || other.z != line.z || std::fabs(other.at - own) > kNear) continue;
                if (std::min(std::fabs(other.from - line.at), std::fabs(other.to - line.at)) > kNear) continue;
                // In a corner of the room the band goes on behind the end of its edge.
                const bool inner = (other.behind > 0) == last;
                return Crag::End{other.at, (last == inner) ? 1.0 : -1.0, inner ? Crag::kInner : Crag::kOuter};
            }
            return Crag::End{own, 0, Crag::kFlat};
        };
        line.first = end_of(false);
        line.last = end_of(true);
    }
}

Vector Crest::place(const Line& line, const Crag::Point& point) {
    const double back = line.at + line.behind * point.up;
    return {line.turned ? back : point.along, line.turned ? point.along : back, line.z + std::max(point.out, 0.0) + std::min(point.raised, 0.0)};
}

// The model of a room reaches past it, and so do those of the rooms beside it. While the camera goes from one to the other the turf of one ends on
// that of the other, and where an edge goes on there one would see half of a boulder.
bool Crest::is_cut(const Line& line, const Crag::Lump& lump, const Rectangle& room) {
    constexpr double kRises = 0.674, kReaches = kRim * kTile, kTiny = 1e-6;  // the way up in the picture for every pixel of its height
    double from = 1e9, to = -1e9;
    for (const Crag::Point& point : lump.points) {
        from = std::min(from, point.along - (line.turned ? kRises * std::max(point.out, 0.0) : 0));
        to = std::max(to, point.along);
    }
    const double first = line.turned ? room.top : room.left, last = line.turned ? room.bottom : room.right;
    for (const double end : {first - kReaches, first + kReaches, last - kReaches, last + kReaches}) {
        if (from < end + kTiny && to > end - kTiny) return true;
    }
    return false;
}

Crest::Crest(std::vector<GrassEdge>& edges, const Rectangle& room) {
    find_lines(edges);
    find_corners();
    for (size_t number = 0; number < lines_.size(); number++) {
        const Line& line = lines_[number];
        Crag::Wall wall;
        wall.first = line.first;
        wall.last = line.last;
        const bool in_front = !line.turned && line.behind < 0;
        wall.pattern = in_front ? &kFew : &kBand;
        wall.all = wall.tall = in_front ? kNarrow : kDeep;
        wall.sideways = 0;
        wall.lies = true;
        wall.closed = AllAround::is_on();
        wall.seed = static_cast<int>(line.at) * 4 + line.turned * 2 + (line.behind > 0);
        for (Crag::Lump& lump : Crag::build(wall, line.first.at - kDeep, line.last.at + kDeep)) {
            if (is_cut(line, lump, room)) continue;
            const Vector middle = place(line, {lump.along, lump.up});
            double reach = 0;
            for (const Crag::Point& point : lump.points) reach = std::max(reach, std::hypot(point.along - lump.along, point.up - lump.up));
            boulders_.push_back({number, std::move(lump), middle.x, middle.y, middle.z, reach});
        }
    }
    std::stable_sort(boulders_.begin(), boulders_.end(), [](const Boulder& a, const Boulder& b) { return a.y < b.y; });
    // Blades that grow right behind one would stand before it.
    constexpr double kFurthest = 12, kBehind = 2.5;
    const auto is_below = [&](double x, double y) {
        const auto first = std::lower_bound(boulders_.begin(), boulders_.end(), y - kFurthest, [](const Boulder& boulder, double at) { return boulder.y < at; });
        for (auto one = first; one != boulders_.end() && one->y < y + kFurthest + kBehind; ++one) {
            if (std::hypot(x - one->x, std::max(one->y - y - kBehind, y - one->y)) < one->reach) return true;
        }
        return false;
    };
    for (GrassEdge& edge : edges) edge.rocky = edge.x0 != edge.x1 || edge.y0 != edge.y1;
    edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const GrassEdge& edge) { return !edge.rocky && is_below(edge.x0, edge.y0); }), edges.end());
}

// --- Their faces -----------------------------------------------------------------------------------------------------

// On the top of a wall no picture of the room can be seen, so each says which tone of its rock it has (`rock` in relief_shaders.h).
void Crest::add_to(Relief& relief) const {
    constexpr size_t kAtOnce = 48;  // boulders in a part of the relief
    constexpr float kStone = WallCourses::kPlain + WallCourses::kRoof, kMatter = Relief::kMatter * static_cast<float>(Matter::kRough);
#if defined(__3DS__)
    // When relief uses CornerChunks, append directly in 96 KiB chunks with zero reallocation.
    // Otherwise stage in 96 KiB chunks in a single pass before growing contiguous relief.corners.
    constexpr size_t kChunk = 4096;
    const bool direct = relief.chunked;
    const size_t base = relief.corner_count();
    std::vector<std::unique_ptr<Corner[]>> added_chunks;
    size_t added = 0;
    const auto push_corner = [&](const Corner& corner) {
        if (direct) {
            relief.corner_chunks.push_back(corner);
            return;
        }
        const size_t block = added / kChunk, off = added % kChunk;
        if (block == added_chunks.size()) added_chunks.push_back(std::make_unique<Corner[]>(kChunk));
        added_chunks[block][off] = corner;
        ++added;
    };
#else
    const auto push_corner = [&](const Corner& corner) { relief.corners.push_back(corner); };
#endif
    for (size_t start = 0; start < boulders_.size(); start += kAtOnce) {
        const size_t stop = std::min(start + kAtOnce, boulders_.size());
#if defined(__3DS__)
        const uint32_t first = static_cast<uint32_t>((direct ? relief.corner_chunks.size() : base + added) / 4);
#else
        const uint32_t first = static_cast<uint32_t>(relief.corners.size() / 4);
#endif
        for (size_t i = start; i < stop; i++) {
            const Boulder& boulder = boulders_[i];
            const Line& line = lines_[boulder.line];
            const double lit = 0.985 - 0.19 * chance(boulder.lump.number, static_cast<int>(line.at), 99);
            const double outside = line.turned ? -line.behind : line.behind;  // the corners of its faces go against the clock, or with it in a mirror
            // From behind him one sees them from below on all four sides, and three would be black against the sky.
            const double out = -line.behind * kOnWalls.y;
            const Vector on_wall = line.turned ? Vector{out, kOnWalls.x, kOnWalls.z} : Vector{kOnWalls.x, out, kOnWalls.z};
            for (const Crag::Face& face : boulder.lump.faces) {
                const Crag::Point* const points = &boulder.lump.points[static_cast<size_t>(face.first)];
                Vector normal;
                for (int k = 0; k < face.count; k++) normal = normal + cross(place(line, points[k]), place(line, points[(k + 1) % face.count]));
                if (length(normal) < 1e-6) continue;
                normal = unit(normal) * outside;
                if (dot(normal, kToUs) < 0 && !AllAround::is_on()) continue;
                const double light = AllAround::is_on() ? (dot(normal, on_wall) - 0.10) / 0.72 : (dot(normal, kSun) - 0.40) / 0.46, dark = boulder.lump.row->dark;
                // A little light from the ground reaches the underside.
                const int tone = std::clamp(static_cast<int>(std::lround(dark + (boulder.lump.row->light - dark) * light)), normal.z < 0 ? 2 : 0, kTones - 1);
                const Vector told = WallCourses::told(normal);
                const uint32_t way = byte(128 + 127 * told.x) | byte(128 + 127 * told.y) << 8 | byte(255 * lit) << 24;
                const auto add = [&](const Crag::Point& point) {
                    const Vector at = place(line, point);
                    push_corner({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), way | byte(255 * point.open) << 16,
                                 static_cast<float>(tone + 0.04 + 0.92 * std::min(point.joint / kJoint, 0.5)) + kStone, 0.27f + kMatter});
                };
                for (int k = 1; k + 1 < face.count; k += 2) {
                    for (const int which : {0, k, k + 1, std::min(k + 2, face.count - 1)}) add(points[which]);
                }
            }
        }
#if defined(__3DS__)
        const uint32_t count = static_cast<uint32_t>((direct ? relief.corner_chunks.size() : base + added) / 4) - first;
#else
        const uint32_t count = static_cast<uint32_t>(relief.corners.size() / 4) - first;
#endif
        const float reach = static_cast<float>(kDeep);
        if (count) relief.parts.push_back({Relief::kRoof, Relief::kSteep, first, count, static_cast<float>(boulders_[start].y) - reach, static_cast<float>(boulders_[stop - 1].y) + reach});
    }
#if defined(__3DS__)
    if (direct || !added) return;
    if (base + added > relief.corners.capacity() && relief.corners.capacity() * sizeof(Corner) >= 256 * 1024) {
        std::vector<std::unique_ptr<Corner[]>> old_chunks;
        old_chunks.reserve((base + kChunk - 1) / kChunk);
        for (size_t pos = 0; pos < base; pos += kChunk) {
            const size_t take = std::min(kChunk, base - pos);
            auto block = std::make_unique<Corner[]>(take);
            std::copy_n(relief.corners.data() + pos, take, block.get());
            old_chunks.push_back(std::move(block));
        }
        std::vector<Corner>().swap(relief.corners);
        relief.corners.reserve(base + added);
        for (size_t i = 0; i < old_chunks.size(); ++i) {
            const size_t take = std::min(kChunk, base - i * kChunk);
            relief.corners.insert(relief.corners.end(), old_chunks[i].get(), old_chunks[i].get() + take);
            old_chunks[i].reset();
        }
    } else {
        relief.corners.reserve(base + added);
    }
    for (size_t i = 0; i < added_chunks.size(); ++i) {
        const size_t take = std::min(kChunk, added - i * kChunk);
        relief.corners.insert(relief.corners.end(), added_chunks[i].get(), added_chunks[i].get() + take);
        added_chunks[i].reset();
    }
#endif
}

// Where wind has left snow on the lip of the cliff and on the stones above it.
void Crest::add_snow(PropBuilder& builder, bool fine, const Walls& walls) const {
    const auto snow = painted(PaintBox::kSnow, Matter::kSand);
    std::vector<Corner> corners;
    Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
    const auto keep = [&](double x, double y) {
        builder.add_body({Props::kOnWalls, builder.row_of(y), PropBuilder::kRoofTurn, y, x}, corners);
        corners.clear();
    };
    const auto bank = [&](const Line& line) {
        const double inset = walls.is_around() ? std::min(7.5, (line.to - line.from) * 0.30) : 1;
        const double long_side = line.to - line.from - 2 * inset;
        const int steps = std::max(3, static_cast<int>(std::ceil(long_side / (fine ? 2 : 3.5))));
        to.surface(steps, 6, snow, [&](double along, double across) {
            const double at = line.from + inset + long_side * (line.turned ? 1 - along : along);
            const double in = (across - 0.5) * 2;
            const double drift = 0.7 * std::sin(at * 0.39) + 0.3 * std::sin(at * 0.81 + line.at);
            const double end = std::min({long_side * along / 5, long_side * (1 - along) / 5, 1.0});
            const double side = line.at + line.behind * (1.7 + 0.85 * drift) + in * (3.3 + 0.6 * std::sin(at * 0.47)) * (0.25 + 0.75 * end);
            // Turn the exposed rim back into the cliff. Its lower edge follows the same drift as the top.
            const double rim = 1.05 - 0.65 * std::sin(at * 0.56 + line.at) - 0.35 * drift;
            const double z = line.z - rim + end * (2.1 + 0.9 * drift + rim) * std::sqrt(1 - in * in);
            const double tucked = side + line.behind * (line.behind * in < -0.99 ? 1.3 : 0);
            return line.turned ? Vector{tucked, at, z} : Vector{at, tucked, z};
        });
        keep(line.turned ? line.at : line.from, line.turned ? line.to : line.at);
    };
    for (const Line& line : lines_) bank(line);
    // Behind the player the low walls become tall. Their northern edges have no grass (ClosedWalls::find).
    if (walls.is_around()) {
        for (int row = 1; row < walls.height(); row++) {
            const auto edge = [&](int x) { return walls.tile(x, row).firm && walls.tile(x, row).inner && !walls.tile(x, row - 1).firm; };
            for (int x = 0; x < walls.width(); x++) {
                if (!edge(x)) continue;
                const int start = x;
                while (x + 1 < walls.width() && edge(x + 1)) x++;
                bank({false, walls.y() + row * kTile + Walls::kCut, walls.x() + start * kTile, walls.x() + (x + 1) * kTile, kWallHeight, 1, {}, {}});
            }
        }
    }
    for (const Boulder& boulder : boulders_) {
        const Line& line = lines_[boulder.line];
        const auto& points = boulder.lump.points;
        if (points.empty()) continue;
        const auto& peak = *std::max_element(points.begin(), points.end(), [](const Crag::Point& a, const Crag::Point& b) { return a.out < b.out; });
        if (peak.out < 1) continue;
        const Vector at = place(line, peak);
        double left = at.x, right = at.x, back = at.y, front = at.y;
        for (const Crag::Point& point : points) {
            const Vector edge = place(line, point);
            left = std::min(left, edge.x), right = std::max(right, edge.x);
            back = std::min(back, edge.y), front = std::max(front, edge.y);
        }
        // Follow the summit to a little below the shoulders of this stone.
        const int steps = fine ? 6 : 4;
        to.surface(steps, steps, snow, [&](double across, double down) {
            const double u = across * 2 - 1, v = down * 2 - 1;
            const double x = u * std::sqrt(1 - 0.5 * v * v), y = v * std::sqrt(1 - 0.5 * u * u);
            const double high = std::sqrt(std::max(0.0, 1 - x * x - y * y));
            const double spread = 0.71 + 0.07 * std::sin(5 * x + 3 * y + at.x) + 0.06 * std::sin(3 * x - 5 * y + at.y);
            return Vector{at.x + x * spread * (u < 0 ? at.x - left : right - at.x),
                          at.y + y * spread * (v < 0 ? at.y - back : front - at.y), line.z + peak.out * 0.29 + (peak.out * 0.71 + 1.65) * high};
        });
        keep(at.x, at.y);
    }
}

}  // namespace beyond
