#include "view/wall_niches.h"

#include <algorithm>
#include <cmath>

#include "view/cut_faces.h"

namespace beyond {

namespace {
constexpr float kLeast = 0.02f;  // so far in front of something is a wall that hides it,
constexpr float kBehind = 0.6f;  // so far behind it is one that would still flicker through it,
constexpr float kDeep = 14;      // and at most so far before it: what is further away stands in the room behind that wall
constexpr int kJoint = 2;        // pixels. So wide a crack between two stones or boards of a body is a dark line, whatever lies behind it.
constexpr int kMostWide = 128;   // pixels. Nothing in a house is as long
constexpr int kTall = 48;        // Higher up a wall leans back behind all that stands before it.

// The normal is in the colour of a corner. Only what looks to the south is seen from there.
bool looks_south(const Corner* quad) {
    int down = 0;
    for (int i = 0; i < 4; i++) down += static_cast<int>(quad[i].colour >> 8 & 0xff) - 128;
    return down > 4 * 2;
}
constexpr double kBack = static_cast<double>(kDeep) + 1;  // of a niche behind such a body

struct Span {
    double from, to;
};
// What of it none of the others covers
std::vector<Span> uncovered(Span rest, std::vector<Span> others) {
    constexpr double kLittle = 0.5;
    std::sort(others.begin(), others.end(), [](const Span& a, const Span& b) { return a.from < b.from; });
    others.push_back({rest.to, rest.to});
    std::vector<Span> open;
    for (const Span& other : others) {
        const double until = std::min(other.from, rest.to);
        if (until > rest.from + kLittle) open.push_back({rest.from, until});
        rest.from = std::max(rest.from, other.to);
    }
    return open;
}
}  // namespace

// --- What one sees from the south --------------------------------------------------------------------------------------

void WallNiches::Front::add(const Corner& a, const Corner& b, const Corner& c) {
    const float area = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);
    if (std::fabs(area) < 1e-4f) return;
    const auto [least_x, most_x] = std::minmax({a.x, b.x, c.x});
    const auto [least_z, most_z] = std::minmax({a.z, b.z, c.z});
    const float left = static_cast<float>(left_);
    const int from = std::max(static_cast<int>(std::ceil(least_x - left - 0.5f)), 0), to = std::min(static_cast<int>(std::floor(most_x - left - 0.5f)), width_ - 1);
    const int low = std::max(static_cast<int>(std::ceil(least_z - 0.5f)), 0), high = std::min(static_cast<int>(std::floor(most_z - 0.5f)), height_ - 1);
    for (int up = low; up <= high; up++) {
        for (int along = from; along <= to; along++) {
            const float x = left + static_cast<float>(along) + 0.5f, z = static_cast<float>(up) + 0.5f;
            const float of_b = ((x - a.x) * (c.z - a.z) - (c.x - a.x) * (z - a.z)) / area, of_c = ((b.x - a.x) * (z - a.z) - (x - a.x) * (b.z - a.z)) / area;
            if (of_b < 0 || of_c < 0 || of_b + of_c > 1) continue;
            float& nearest = seen_[static_cast<size_t>(up * width_ + along)];
            nearest = std::max(nearest, a.y + (b.y - a.y) * of_b + (c.y - a.y) * of_c);
        }
    }
}

void WallNiches::Front::add_body(const Corner* quad) {
    add(quad[0], quad[1], quad[2]);
    add(quad[2], quad[1], quad[3]);
}

void WallNiches::Front::add_wall(const Corner* quad) {
    add(quad[0], quad[1], quad[2]);
    add(quad[0], quad[2], quad[3]);
}

void WallNiches::Front::close_joints() {
    // Along a row, then up a column: what lies between two covered pixels that are this near is as deep as the deeper one of them. The floor counts as one.
    const auto close = [&](int along, int up, int right, int higher) {
        const bool on_floor = higher > 0 && up == 0;
        if (seen(along, up) != kNothing || (!on_floor && (along < right || up < higher))) return;
        const float before = on_floor ? 0 : seen(along - right, up - higher);
        if (before == kNothing) return;
        for (int wide = 1; wide <= kJoint && along + right * wide < width_ && up + higher * wide < height_; wide++) {
            const float behind = seen(along + right * wide, up + higher * wide);
            if (behind == kNothing) continue;
            for (int i = 0; i < wide; i++) seen_[static_cast<size_t>((up + higher * i) * width_ + along + right * i)] = on_floor ? behind : std::min(before, behind);
            return;
        }
    };
    for (int up = 0; up < height_; up++) {
        for (int along = 0; along < width_; along++) close(along, up, 1, 0);
    }
    for (int along = 0; along < width_; along++) {
        for (int up = 0; up < height_; up++) close(along, up, 0, 1);
    }
}

bool WallNiches::Front::reaches(const Corner* quad) const {
    const auto [least, most] = std::minmax({quad[0].x, quad[1].x, quad[2].x, quad[3].x});
    return most > static_cast<float>(left_) && least < static_cast<float>(left_ + width_);
}

bool WallNiches::Front::is_hidden(const Front& wall, int along, int up, float least) const {
    if (seen(along, up) == kNothing || wall.seen(along, up) == kNothing) return false;
    const float before = wall.seen(along, up) - seen(along, up);
    return before > least && before < kDeep;
}

bool WallNiches::Front::covers(int from, int to, int up) const {
    while (from <= to && is_at(left_ + from, up)) from++;
    return from > to;
}

std::vector<WallNiches::Hole> WallNiches::Front::hidden_by(const Front& wall) const {
    int first = width_, last = -1;
    count([&](int x, int up) {
        const bool hidden = is_hidden(wall, x - left_, up, -kBehind);
        if (hidden) first = std::min(first, x - left_), last = std::max(last, x - left_);
        return hidden;
    });
    std::vector<Box> boxes;
    for (int up = 0; up < height_; up++) {
        // In every row it is as wide, or up to where there is nothing of this body. So few pieces are left of the wall.
        for (int along = first; along <= last; along++) {
            Box row{along, along - 1, up, up, is_at(left_ + along - 1, up), false};
            bool hides = false;
            for (; along <= last && seen(along, up) != kNothing; along++) hides = hides || is_hidden(wall, along, up, -kBehind), row.to = along;
            row.more_right = is_at(left_ + row.to + 1, up);
            if (!hides) continue;
            const auto below = std::find_if(boxes.begin(), boxes.end(), [&](const Box& box) {
                return box.high == up - 1 && box.from == row.from && box.to == row.to && box.more_left == row.more_left && box.more_right == row.more_right;
            });
            if (below != boxes.end()) below->high = up;
            else boxes.push_back(row);
        }
    }
    std::vector<Hole> holes;
    for (const Box& box : boxes) {
        // Behind what stands beside it the hole goes on a little, so that nothing of the wall is left in a corner. At the edge of the body it ends before that.
        const auto edge = [](bool goes_on) { return goes_on ? 0.4 : -0.4; };
        holes.push_back({left_ + box.from - edge(box.more_left), left_ + box.to + 1 + edge(box.more_right),
                         box.low == 0 ? -kDeep : box.low - edge(covers(box.from, box.to, box.low - 1)), box.high + 1 + edge(covers(box.from, box.to, box.high + 1))});
    }
    return holes;
}

int WallNiches::Front::count_before(const Front& wall) const {
    return count([&](int x, int up) { return is_hidden(wall, x - left_, up, kLeast) && is_at(x - 1, up) && is_at(x + 1, up) && is_at(x, up + 1); });
}

// --- The walls -----------------------------------------------------------------------------------------------------

void WallNiches::add(const std::vector<Corner>& body) {
    if (body.empty()) return;
    const auto [least, most] = std::minmax_element(body.begin(), body.end(), [](const Corner& a, const Corner& b) { return a.x < b.x; });
    const int left = static_cast<int>(std::floor(least->x)), width = static_cast<int>(std::ceil(most->x)) - left;
    if (width <= 0 || width > kMostWide) return;
    Front front(left, width, kTall);
    for (size_t quad = 0; quad + 4 <= body.size(); quad += 4) {
        if (looks_south(&body[quad])) front.add_body(&body[quad]);
    }
    front.close_joints();
    fronts_.push_back(std::move(front));
}

WallNiches::Front WallNiches::front_of(const Relief& relief, const Relief::Part& part, const Front& as) {
    Front wall = as.bare();
    for (size_t quad = size_t{part.first} * 4; quad < size_t{part.first + part.count} * 4; quad += 4) {
#if defined(__3DS__)
        const Corner* const face = relief.quad_at(quad);
#else
        const Corner* const face = &relief.corners[quad];
#endif
        if (wall.reaches(face)) wall.add_wall(face);
    }
    return wall;
}

int WallNiches::count_hidden(const Relief& relief) const {
    int pixels = 0;
    for (const Relief::Part& part : relief.parts) {
        for (const Front& front : fronts_) pixels += is_northern(part) ? front.count_before(front_of(relief, part, front)) : 0;
    }
    return pixels;
}

int WallNiches::count_open(const Relief& before, const Relief& after) const {
    int pixels = 0;
    for (size_t part = 0; part < before.parts.size(); part++) {
        for (const Front& front : fronts_) {
            if (!is_northern(before.parts[part])) continue;
            const Front had = front_of(before, before.parts[part], front), has = front_of(after, after.parts[part], front);
            pixels += front.count([&](int x, int up) { return had.is_at(x, up) && !has.is_at(x, up) && std::none_of(fronts_.begin(), fronts_.end(), [&](const Front& any) { return any.is_at(x, up); }); });
        }
    }
    return pixels;
}

// Moves what lies within a hole from the wall to `inside`.
void WallNiches::cut(std::vector<Corner>& wall, const Hole& hole, std::vector<Corner>& inside) {
    std::vector<Corner> kept;
    kept.reserve(wall.size());
    for (size_t quad = 0; quad + 4 <= wall.size(); quad += 4) {
        const CutFace whole = CutFace::of(&wall[quad]), beside = whole.cut(&Corner::x, hole.from, true).cut(&Corner::x, hole.to, false), within = beside.cut(&Corner::z, hole.low, true).cut(&Corner::z, hole.high, false);
        if (within.count < 3) {
            kept.insert(kept.end(), wall.begin() + static_cast<std::ptrdiff_t>(quad), wall.begin() + static_cast<std::ptrdiff_t>(quad + 4));
            continue;
        }
        within.add(inside);
        whole.cut(&Corner::x, hole.from, false).add(kept);
        whole.cut(&Corner::x, hole.to, true).add(kept);
        beside.cut(&Corner::z, hole.low, false).add(kept);
        beside.cut(&Corner::z, hole.high, true).add(kept);
    }
    wall = std::move(kept);
}

// An eye over the wall looks into it from above. So it has sides there, too, wherever no other hole goes on.
void WallNiches::add_sides(const std::vector<Hole>& holes, size_t which, const Corner& stone, double face, double foot, std::vector<Corner>& sides) {
    constexpr double kPast = 0.5;
    const Hole& hole = holes[which];
    const auto add = [&](double x0, double z0, double x1, double z1, uint32_t looks) {
        const double places[][3] = {{x0, face, z0}, {x1, face, z1}, {x1, face - kBack, z1}, {x0, face - kBack, z0}};
        for (const auto& place : places) {
            Corner corner = stone;
            corner.x = static_cast<float>(place[0]), corner.y = static_cast<float>(place[1]), corner.z = static_cast<float>(place[2]);
            corner.colour = (corner.colour & 0xffff0000u) | looks;
            sides.push_back(corner);
        }
    };
    // The others that go on past a line, from which place on it to which
    const auto beyond = [&](double line, double Hole::*low, double Hole::*high, double Hole::*from, double Hole::*to) {
        std::vector<Span> spans;
        for (const Hole& other : holes) {
            if (&other != &hole && other.*low < line && other.*high > line) spans.push_back({other.*from, other.*to});
        }
        return spans;
    };
    const double low = std::max(hole.low, foot);
    for (const Span& open : uncovered({hole.from, hole.to}, beyond(low - kPast, &Hole::low, &Hole::high, &Hole::from, &Hole::to))) add(open.to, low, open.from, low, 0x8080u);
    for (const Span& open : uncovered({hole.from, hole.to}, beyond(hole.high + kPast, &Hole::low, &Hole::high, &Hole::from, &Hole::to))) add(open.from, hole.high, open.to, hole.high, 0x8080u);
    for (const Span& open : uncovered({low, hole.high}, beyond(hole.from - kPast, &Hole::from, &Hole::to, &Hole::low, &Hole::high))) add(hole.from, open.from, hole.from, open.to, 0x80ffu);
    for (const Span& open : uncovered({low, hole.high}, beyond(hole.to + kPast, &Hole::from, &Hole::to, &Hole::low, &Hole::high))) add(hole.to, open.to, hole.to, open.from, 0x8000u);
}

void WallNiches::push_back(std::vector<Corner>& wall, const std::vector<Hole>& holes) {
    constexpr uint32_t kShade = 42;  // percent of its light are left in there
    std::vector<Corner> inside, sides;
    double turns = 0;  // which way the corners of a face go around it
    for (size_t which = 0; which < holes.size(); which++) {
        const size_t first = inside.size();
        cut(wall, holes[which], inside);
        if (inside.size() == first) continue;
        float face = inside[first].y, foot = inside[first].z;  // where its stones stand out furthest, and the lowest place
        for (size_t i = first; i < inside.size(); i++) face = std::max(face, inside[i].y), foot = std::min(foot, inside[i].z);
        add_sides(holes, which, inside[first], static_cast<double>(face), static_cast<double>(foot), sides);
        for (size_t quad = first; quad < inside.size(); quad += 4) {
            const Corner* const at = &inside[quad];
            turns += static_cast<double>((at[1].z - at[0].z) * (at[2].x - at[0].x) - (at[1].x - at[0].x) * (at[2].z - at[0].z));
        }
    }
    for (Corner& corner : inside) corner.y -= static_cast<float>(kBack);
    // All of them go around the same way, seen from the room.
    for (size_t quad = 0; turns < 0 && quad < sides.size(); quad += 4) std::swap(sides[quad + 1], sides[quad + 3]);
    for (const std::vector<Corner>* const more : {&inside, &sides}) {
        for (Corner corner : *more) {
            corner.colour = (corner.colour & 0xff00ffffu) | (corner.colour >> 16 & 0xff) * kShade / 100 << 16;
            wall.push_back(corner);
        }
    }
}

void WallNiches::open(Relief& relief) const {
#if defined(__3DS__)
    if (relief.chunked) {
        Relief::CornerChunks all;
        size_t done = 0;
        const auto keep = [&](size_t until) {
            for (size_t q = done; q < until; q += 4) all.append(relief.quad_at(q), 4);
            done = until;
        };
        for (Relief::Part& part : relief.parts) {
            const size_t first = size_t{part.first} * 4, end = first + size_t{part.count} * 4;
            keep(first);
            const uint32_t begins = static_cast<uint32_t>(all.size() / 4);
            if (is_northern(part)) {
                std::vector<Corner> wall;
                wall.reserve(end - first);
                for (size_t q = first; q < end; q += 4) {
                    const Corner* const face = relief.quad_at(q);
                    wall.insert(wall.end(), face, face + 4);
                }
                std::vector<Hole> holes;
                for (const Front& front : fronts_) {
                    const std::vector<Hole> more = front.hidden_by(front_of(relief, part, front));
                    holes.insert(holes.end(), more.begin(), more.end());
                }
                push_back(wall, holes);
                all.append(wall.data(), wall.size());
                part.count = static_cast<uint32_t>(wall.size() / 4);
                done = end;
            } else {
                keep(end);
            }
            part.first = begins;
        }
        keep(relief.corner_chunks.size());
        relief.corner_chunks = std::move(all);
        return;
    }
#endif
    std::vector<Corner> all;
    all.reserve(relief.corners.size());
    size_t done = 0;  // corners of the relief
    const auto keep = [&](size_t until) {
        all.insert(all.end(), relief.corners.begin() + static_cast<std::ptrdiff_t>(done), relief.corners.begin() + static_cast<std::ptrdiff_t>(until));
        done = until;
    };
    for (Relief::Part& part : relief.parts) {
        const size_t first = size_t{part.first} * 4, end = first + size_t{part.count} * 4;
        keep(first);
        const uint32_t begins = static_cast<uint32_t>(all.size() / 4);
        if (is_northern(part)) {
            std::vector<Corner> wall(relief.corners.begin() + static_cast<std::ptrdiff_t>(first), relief.corners.begin() + static_cast<std::ptrdiff_t>(end));
            std::vector<Hole> holes;
            for (const Front& front : fronts_) {
                const std::vector<Hole> more = front.hidden_by(front_of(relief, part, front));
                holes.insert(holes.end(), more.begin(), more.end());
            }
            push_back(wall, holes);
            all.insert(all.end(), wall.begin(), wall.end());
            part.count = static_cast<uint32_t>(wall.size() / 4);
            done = end;
        } else {
            keep(end);
        }
        part.first = begins;
    }
    keep(relief.corners.size());
    relief.corners = std::move(all);
}

}  // namespace beyond
