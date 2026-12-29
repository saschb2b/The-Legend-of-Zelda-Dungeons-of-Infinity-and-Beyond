#include "view/shell_cuts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <numeric>
#include <set>
#include <utility>

#include "view/chance.h"
#include "view/solids.h"

namespace beyond {

Shell::Shell(const std::vector<Corner>& wall) {
    faces.reserve(wall.size() / 4);
    for (size_t i = 0; i + 3 < wall.size(); i += 4) {
        Face& face = faces.emplace_back();
        face.is_narrow = is_polished(wall[i].colour >> 24) && (wall[i].colour >> 16 & 1);
        for (const size_t k : {size_t{0}, size_t{1}, size_t{3}, size_t{2}}) {
            const Point point = point_of(wall[i + k]);
            const bool is_known = (face.count > 0 && face.points[face.count - 1].place == point.place) || (face.count == 3 && face.points[0].place == point.place);
            if (!is_known) face.points[face.count++] = point;
        }
        const auto at = [&](size_t k) { return places[face.points[std::min(k, face.count - 1)].place]; };
        constexpr double kBent = 0.94;
        face.is_bent = face.count == 4 && dot(unit(cross(at(1) - at(0), at(2) - at(0))), unit(cross(at(2) - at(0), at(3) - at(0)))) < kBent;
        // Its corners do not say whether they face up or down, but the face itself does.
        if (cross(at(2) - at(0), at(3) - at(1)).z >= 0) continue;
        for (size_t k = 0; k < face.count; k++) face.points[k].faces.z *= -1;
    }
}

Shell::Point Shell::point_of(const Corner& corner) {
    constexpr double kSame = 0.01;
    const double across = ((corner.colour & 255) - 128.0) / 127, down = ((corner.colour >> 8 & 255) - 128.0) / 127;
    const Vector at{static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)};
    const auto known = std::find_if(places.begin(), places.end(), [&](const Vector& other) { return std::fabs(other.x - at.x) < kSame && std::fabs(other.y - at.y) < kSame && std::fabs(other.z - at.z) < kSame; });
    Point point;
    point.place = static_cast<size_t>(known - places.begin());
    if (known == places.end()) places.push_back(at);
    point.faces = {across, down, std::sqrt(std::max(1 - across * across - down * down, 0.0))};
    point.u = static_cast<double>(corner.u), point.v = static_cast<double>(corner.v);
    point.light = (corner.colour >> 16 & 255) / 255.0;
    return point;
}

namespace {

// One piece of it
class PieceOfShell {
public:
    PieceOfShell(const Shell& wall, const ShellCut& cut, size_t number) : wall_(wall), cut_(cut), own_(cut.seeds[number]), number_(number) {
        constexpr double kThrough = 0.45;  // A crack that would pass a place as near as that goes through it, so no piece gets a splinter of a face.
        far_.reserve(wall.places.size() * cut.seeds.size());
        for (size_t i = 0; i < wall.places.size(); i++) {
            const auto aside = [&](int way) { return cut.rough * (2 * chance(static_cast<int>(i), cut.dice, 5200 + way) - 1); };
            const Vector seen = wall.places[i] + Vector{aside(0), aside(1), aside(2)};  // A crack takes it to be there, a little beside where it is.
            const size_t first = far_.size();
            for (const ShellCut::Seed& seed : cut.seeds) far_.push_back(dot(seen - seed.at, seen - seed.at) + seed.small);
            const auto nearest = std::min_element(far_.begin() + static_cast<std::ptrdiff_t>(first), far_.end());
            const double least = *nearest;
            const Vector& middle = cut.seeds[static_cast<size_t>(nearest - far_.begin()) - first].at;
            for (size_t k = 0; k < cut.seeds.size(); k++) {
                if (far_[first + k] - least < 2 * length(cut.seeds[k].at - middle) * kThrough) far_[first + k] = least;
            }
        }
    }

    Shard make() {
        for (size_t i = 0; i < wall_.faces.size(); i++) {
            const Shell::Face& face = wall_.faces[i];
            if (face.whole_of >= 0) continue;
            const int name = -2 - 2 * static_cast<int>(i);
            if (!face.is_bent || is_whole(face)) {
                add(face, part_of(face, name));
                continue;
            }
            // What is drawn as two triangles is cut as two.
            for (const size_t second : {size_t{1}, size_t{2}}) {
                const Shell::Face half{{face.points[0], face.points[second], face.points[second + 1], {}}, 3, false, -1};
                add(half, part_of(half, name - static_cast<int>(second) + 1));
            }
        }
        outer_ = shard_.faces.size();
        close();
        for (const Shell::Face& face : wall_.faces) {
            if (face.whole_of == static_cast<int>(number_)) add(face, all_of(face));
        }
        if (!shard_.breaks.empty()) shard_.breaks.resize(shard_.points.size());
        shard_.weigh();
        shard_.is_large = own_.is_large, shard_.is_chip = own_.is_chip;
        if (cut_.is_clear) shard_.glass = Shard::kWholly;
        return std::move(shard_);
    }

private:
    using Name = std::array<int, 3>;  // of a place: a corner of the wall, a crack through the line between two of them, or where three pieces meet
    // A corner of what is left of a face: how much it has of each of the four, and the line that goes on from it: one of the sides of the face, or a crack
    struct Part {
        std::array<double, 4> share{};
        size_t line = 0;
        Name name{};
        Vector at;
    };
    static constexpr size_t kSides = 4;

    // How much nearer a place is to another piece than to this one, and 0 where the crack between them goes through it. That changes evenly between two places.
    double nearer(size_t other, size_t place) const {
        const size_t first = place * cut_.seeds.size();
        return far_[first + number_] - far_[first + other];
    }
    bool is_whole(const Shell::Face& face) const {
        for (size_t other = 0; other < cut_.seeds.size(); other++) {
            for (size_t k = 0; k < face.count; k++) {
                if (nearer(other, face.points[k].place) > 0) return false;
            }
        }
        return true;
    }

    std::vector<Part> all_of(const Shell::Face& face) const {
        std::vector<Part> parts(face.count);
        for (size_t k = 0; k < face.count; k++) {
            const size_t place = face.points[k].place;
            parts[k].share[k] = 1;
            parts[k].line = k;
            parts[k].name = {static_cast<int>(place), -1, -1};
            parts[k].at = wall_.places[place];
        }
        return parts;
    }
    std::vector<Part> part_of(const Shell::Face& face, int name) const {
        std::vector<Part> parts = all_of(face);
        for (size_t other = 0; other < cut_.seeds.size() && !parts.empty(); other++) {
            if (other != number_) clip(face, name, other, parts);
        }
        return parts;
    }

    void clip(const Shell::Face& face, int name, size_t other, std::vector<Part>& parts) const {
        std::array<double, 4> at{};
        for (size_t k = 0; k < face.count; k++) at[k] = nearer(other, face.points[k].place);
        const auto of = [&](const Part& part) { return part.share[0] * at[0] + part.share[1] * at[1] + part.share[2] * at[2] + part.share[3] * at[3]; };
        const bool is_out = std::any_of(parts.begin(), parts.end(), [&](const Part& part) { return of(part) > 0; }), is_in_it = std::any_of(parts.begin(), parts.end(), [&](const Part& part) { return of(part) < 0; });
        if (!is_in_it && (is_out || other < number_)) return parts.clear();  // Of what lies between two of them the first one has all.
        if (!is_out) return;
        std::vector<Part> left;
        for (size_t k = 0; k < parts.size(); k++) {
            const Part &here = parts[k], &next = parts[(k + 1) % parts.size()];
            const double now = of(here), then = of(next);
            const bool is_in = now <= 0;
            if (is_in) left.push_back(here);
            if (is_in == (then <= 0)) continue;
            if (now == 0) left.back().line = kSides + other;
            if (now == 0 || then == 0) continue;
            Part& made = left.emplace_back();
            made.line = is_in ? kSides + other : here.line;
            if (here.line < kSides) {
                // Another face has this side as well, and both have to find the very same place.
                size_t a = here.line, b = (here.line + 1) % face.count;
                if (face.points[a].place > face.points[b].place) std::swap(a, b);
                const double far = at[a] / (at[a] - at[b]);
                const Vector &from = wall_.places[face.points[a].place], &to = wall_.places[face.points[b].place];
                made.share[a] = 1 - far, made.share[b] = far;
                made.at = from + (to - from) * far;
                made.name = {static_cast<int>(face.points[a].place), static_cast<int>(face.points[b].place), static_cast<int>(other)};
            } else {
                const double far = now / (now - then);
                for (size_t i = 0; i < made.share.size(); i++) made.share[i] = here.share[i] + (next.share[i] - here.share[i]) * far;
                made.at = here.at + (next.at - here.at) * far;
                const int one = static_cast<int>(here.line - kSides), two = static_cast<int>(other);
                made.name = {name, std::min(one, two), std::max(one, two)};
            }
        }
        parts = std::move(left);
    }

    size_t point_of(const Part& part) {
        const auto [found, is_new] = names_.try_emplace(part.name, shard_.points.size());
        if (is_new) shard_.points.push_back(part.at), faces_.resize(shard_.points.size());
        return found->second;
    }

    static void put(Shard::Face& made, size_t k, size_t point, const Vector& faces, float light, float u, float v) {
        made.points[k] = static_cast<uint16_t>(point);
        made.x[k] = static_cast<float>(faces.x), made.y[k] = static_cast<float>(faces.y), made.z[k] = static_cast<float>(faces.z);
        made.light[k] = made.whole[k] = light;
        made.u[k] = u, made.v[k] = v;
    }

    void add(const Shell::Face& face, const std::vector<Part>& parts) {
        const size_t count = parts.size();
        if (count < 3) return;
        std::array<size_t, 12> points{};
        for (size_t k = 0; k < count && k < points.size(); k++) points[k] = point_of(parts[k]);
        const auto put_corner = [&](Shard::Face& made, size_t k, size_t number) {
            Vector faces;
            double u = 0, v = 0, light = 0;
            for (size_t i = 0; i < face.count; i++) {
                const Shell::Point& point = face.points[i];
                const double share = parts[number].share[i];
                faces = faces + point.faces * share;
                u += point.u * share, v += point.v * share, light += point.light * share;
            }
            put(made, k, points[number], unit(faces), static_cast<float>(light), static_cast<float>(u), static_cast<float>(v));
            faces_[points[number]] = faces_[points[number]] + faces;
        };
        for (size_t i = 1; i + 1 < count; i += 2) {
            Shard::Face& made = shard_.faces.emplace_back();
            made.is_narrow = face.is_narrow && !own_.is_chip;  // On a crumb it would be a dot.
            made.matter = static_cast<int16_t>(cut_.matter);
            put_corner(made, 0, 0), put_corner(made, 1, i), put_corner(made, 2, i + 1), put_corner(made, 3, std::min(i + 2, count - 1));
        }
        for (size_t k = 0; k < count; k++) sides_.insert({points[k], points[(k + 1) % count]});
    }

    // Along every crack around it an edge, and its inner side. There the sides of its faces have no neighbour.
    void close() {
        std::multimap<size_t, size_t> rim;
        for (const auto& [from, to] : sides_) {
            if (sides_.count({to, from}) == 0) rim.emplace(from, to);
        }
        while (!rim.empty()) {
            std::vector<size_t> loop;
            for (auto side = rim.begin(); side != rim.end();) {
                loop.push_back(side->first);
                const size_t to = side->second;
                rim.erase(side);
                side = rim.find(to);
            }
            if (loop.size() < 3) continue;
            if (own_.is_deep) add_edge(loop, inside());
            else close(loop);
        }
    }
    // Its wall once more, as thick as that further in and seen from the other side. The number of the first of its corners, which come in the same order.
    size_t inside() {
        if (inside_ != kNone) return inside_;
        inside_ = shard_.points.size();
        for (size_t i = 0; i < inside_; i++) shard_.points.push_back(shard_.points[i] - unit(faces_[i]) * cut_.thick);
        for (size_t i = 0; i < outer_; i++) {
            const Shard::Face& wall = shard_.faces[i];
            std::array<size_t, 4> points{};
            std::array<Vector, 4> faces;
            for (size_t k = 0; k < 4; k++) {
                const size_t from = (4 - k) % 4;
                points[k] = inside_ + wall.points[from];
                faces[k] = Vector{static_cast<double>(wall.x[from]), static_cast<double>(wall.y[from]), static_cast<double>(wall.z[from])} * -1;
            }
            add_inner(points, faces);
        }
        return inside_;
    }
    void add_inner(const std::array<size_t, 4>& points, const std::array<Vector, 4>& faces) {
        constexpr double kLeast = 0.2;       // More than so far aside no corner faces, however much the wall bends there.
        const auto at = [&](size_t k) { return shard_.points[points[k]]; };
        const Vector own = unit(cross(at(2) - at(0), at(3) - at(1)));
        Shard::Face& made = shard_.faces.emplace_back();
        made.is_raw = true;
        made.matter = static_cast<int16_t>(cut_.inner_matter);
        for (size_t k = 0; k < 4; k++) {
            put(made, k, points[k], unit(faces[k] + own * std::max(kLeast - dot(faces[k], own), 0.0)), cut_.inner_light, cut_.inner_u, cut_.inner_v);
            made.whole[k] = cut_.is_clear ? cut_.inner_light : 0;
        }
    }
    // From a crack to the corners of the inner side, of which the first one has this number
    void add_edge(const std::vector<size_t>& loop, size_t first) {
        const size_t count = loop.size();
        Vector middle;
        for (const size_t point : loop) middle = middle + shard_.points[point] * (1.0 / static_cast<double>(count));
        shard_.breaks.resize(shard_.points.size());
        for (size_t i = 0; i < count; i++) add_edge(loop[i], loop[(i + 1) % count], first + loop[i], first + loop[(i + 1) % count], middle);
    }
    void add_edge(size_t here, size_t next, size_t below, size_t below_next, const Vector& middle) {
        constexpr double kBroken = 0.21;
        const auto at = [&](size_t point) { return shard_.points[point]; };
        const Vector faces = unit(faces_[here]), to = middle - at(here);
        shard_.breaks[here] = unit(to - faces * dot(to, faces)) * kBroken;
        const size_t around[] = {next, here, below, below_next};
        const Vector way = unit(cross(at(around[2]) - at(around[0]), at(around[3]) - at(around[1])));
        Shard::Face& made = shard_.faces.emplace_back();
        made.is_raw = true;
        made.matter = static_cast<int16_t>(cut_.edge_matter);
        for (size_t k = 0; k < 4; k++) put(made, k, around[k], way, cut_.edge_light, cut_.edge_u, cut_.edge_v);
    }
    // A plain shell
    void close(const std::vector<size_t>& loop) {
        const size_t count = loop.size(), first = shard_.points.size();
        const auto at = [&](size_t point) { return shard_.points[point]; };
        Vector middle, out;
        for (const size_t point : loop) middle = middle + at(point) * (1.0 / static_cast<double>(count));
        for (size_t i = 0; i < outer_; i++) {
            const Shard::Face& face = shard_.faces[i];
            out = out + cross(at(face.points[2]) - at(face.points[0]), at(face.points[3]) - at(face.points[1]));
        }
        out = unit(out);
        double wide = 0;
        for (const size_t point : loop) wide = std::max(wide, length(at(point) - middle));
        // In its middle the inner side is deeper than whatever of the wall is there.
        double deep = 1e9;
        for (size_t i = 0; i < outer_; i++) {
            const Shard::Face& face = shard_.faces[i];
            const Vector there = (at(face.points[0]) + at(face.points[1]) + at(face.points[2]) + at(face.points[3])) * 0.25 - middle;
            const double high = dot(there, out);
            if (length(there - out * high) < wide * 0.6) deep = std::min(deep, high);
        }
        if (deep > 1e8) deep = 0;
        for (const size_t point : loop) shard_.points.push_back(at(point) - unit(faces_[point]) * cut_.thick);
        shard_.points.push_back(middle + out * (deep - cut_.thick));
        shard_.breaks.resize(shard_.points.size());
        for (size_t i = 0; i < count; i++) add_edge(loop[i], loop[(i + 1) % count], first + i, first + (i + 1) % count, middle);
        const auto add = [&](std::array<size_t, 4> around) {  // the numbers of its corners in the loop, and `count` for its middle
            std::array<Vector, 4> faces;
            for (size_t k = 0; k < 4; k++) {
                faces[k] = (around[k] == count ? out : unit(faces_[loop[around[k]]])) * -1;
                around[k] += first;
            }
            add_inner(around, faces);
        };
        std::vector<size_t> left(count);
        std::iota(left.begin(), left.end(), size_t{0});
        const Flat flat(out);
        std::vector<Flat::Spot> spots;
        for (size_t i = 0; i <= count; i++) spots.push_back(flat.of(at(first + i)));
        // What cannot be seen from its middle is cut off first.
        while (left.size() > 3) {
            const size_t ear = next_ear(left, spots);
            if (ear == kNone) break;
            const size_t size = left.size();
            add({left[(ear + 1) % size], left[ear], left[(ear + size - 1) % size], left[(ear + size - 1) % size]});
            left.erase(left.begin() + static_cast<std::ptrdiff_t>(ear));
        }
        for (size_t i = 0; i < left.size(); i += 2) {
            // Two sides of it and the middle, or the last one alone
            const size_t size = left.size(), here = left[i], next = left[(i + 1) % size], last = left[(i + 2) % size];
            if (i + 1 < size) add({last, next, here, count});
            else add({next, here, count, count});
        }
    }

    // A piece as seen from outside, laid flat
    struct Flat {
        struct Spot { double x = 0, y = 0; };
        explicit Flat(const Vector& out) : across(unit(std::fabs(out.z) < 0.9 ? Vector{-out.y, out.x, 0} : Vector{0, -out.z, out.y})), down(cross(out, across)) {}
        Spot of(const Vector& at) const { return {dot(at, across), dot(at, down)}; }
        // twice as large as the triangle between them, and more than 0 if they go around it like the crack around the piece
        static double turns(const Spot& a, const Spot& b, const Spot& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
        Vector across, down;
    };

    // The corner that is cut off next, so that all others see the middle in the end. kNone if they do already
    static size_t next_ear(const std::vector<size_t>& left, const std::vector<Flat::Spot>& spots) {
        constexpr double kFlat = 0.02;
        const Flat::Spot& middle = spots.back();
        const size_t size = left.size();
        const auto spot = [&](size_t i) -> const Flat::Spot& { return spots[left[i % size]]; };
        bool sees_all = true;
        for (size_t i = 0; i < size && sees_all; i++) sees_all = Flat::turns(spot(i), spot(i + 1), middle) > kFlat;
        if (sees_all) return kNone;
        size_t best = kNone;
        double furthest = 0;
        for (size_t i = 0; i < size; i++) {
            const Flat::Spot &before = spot(i + size - 1), &here = spot(i), &after = spot(i + 1);
            if (Flat::turns(before, here, after) <= kFlat) continue;
            bool is_free = true;
            for (size_t k = 0; k < size && is_free; k++) {
                const Flat::Spot& other = spot(k);
                if (k == i || k == (i + 1) % size || k == (i + size - 1) % size) continue;
                is_free = Flat::turns(before, here, other) < 0 || Flat::turns(here, after, other) < 0 || Flat::turns(after, before, other) < 0;
            }
            const double far = std::hypot(here.x - middle.x, here.y - middle.y);
            if (is_free && far > furthest) furthest = far, best = i;
        }
        return best;
    }

    static constexpr size_t kNone = static_cast<size_t>(-1);
    const Shell& wall_;
    const ShellCut& cut_;
    const ShellCut::Seed& own_;
    const size_t number_;
    std::vector<double> far_;      // of each place of the wall, how far it is from each of them
    Shard shard_;
    size_t outer_ = 0;             // so many of its faces are of the wall
    size_t inside_ = kNone;        // the first corner of an inner side that follows it
    std::map<Name, size_t> names_;
    std::vector<Vector> faces_;    // of each place, the way that the wall faces there
    std::set<std::pair<size_t, size_t>> sides_;  // of all its faces of the wall
};

}  // namespace

Shard cut_shell(const Shell& wall, const ShellCut& cut, size_t number) { return PieceOfShell(wall, cut, number).make(); }

}  // namespace beyond
