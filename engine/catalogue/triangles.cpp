#include "catalogue/triangles.h"

#include <cmath>

#include "catalogue/portraits.h"

namespace beyond {

namespace {

constexpr double kNoArea = 0.002;

// Which way a face looks. Its corners say it by their light, as long as it does not look straight up or down. Then the list says it: what the camera of the
// game sees looks up.
Vector way_of(const Quad& quad, const Vector& says, bool behind) {
    const auto& [a, b, c, d] = quad.places;
    const Vector normal = cross(b - a, c - a) + cross(b - d, c - d) * -1;
    if (dot(normal, normal) < 1e-12) return {};
    const Vector way = unit(normal);
    const double agrees = way.x * says.x + way.y * says.y;
    return (std::fabs(agrees) > 0.05 ? agrees < 0 : (way.z < 0) != behind) ? way * -1 : way;
}

}  // namespace

std::vector<Quad> quads_of(const Built& built, std::vector<size_t>* numbers) {
    std::vector<Quad> all;
    size_t number = 0;
    for (const std::vector<Corner>* const corners : {&built.seen, &built.behind}) {
        for (size_t first = 0; first + 4 <= corners->size(); first += 4, number++) {
            const Corner* const from = &(*corners)[first];
            Quad quad;
            quad.matter = static_cast<Matter::Kind>(from->colour >> 24 & 31);
            if (quad.matter == Matter::kShade || from->colour >> 24 & kIsCard) continue;
            Vector says;
            for (size_t i = 0; i < 4; i++) {
                quad.places[i] = spot_of(from[i], false);
                quad.painted = Paints::place(from[i].u, from[i].v, quad.columns[i], quad.rows[i]);
                quad.lights[i] = (from[i].colour >> 16 & 255) / 255.0;
                says = says + Vector{(from[i].colour & 255) - 128.0, (from[i].colour >> 8 & 255) - 128.0, 0} * (1 / 127.0);
            }
            quad.way = way_of(quad, says, corners == &built.behind);
            all.push_back(quad);
            if (numbers) numbers->push_back(number);
        }
    }
    return all;
}

std::vector<Triangle> triangles_of(const std::vector<Quad>& quads, int& empty) {
    std::vector<Triangle> all;
    all.reserve(quads.size() * 2);
    for (size_t i = 0; i < quads.size(); i++) {
        const auto& [a, b, c, d] = quads[i].places;
        for (Triangle one : {Triangle{a, b, c, {}, 0, static_cast<int>(i)}, Triangle{b, d, c, {}, 0, static_cast<int>(i)}}) {
            const Vector normal = cross(one.b - one.a, one.c - one.a);
            one.area = length(normal) / 2;
            if (one.area < kNoArea) {
                empty++;
                continue;
            }
            one.way = unit(normal);
            if (dot(one.way, quads[i].way) < 0) std::swap(one.b, one.c), one.way = one.way * -1;
            all.push_back(one);
        }
    }
    return all;
}

int Places::of(const Vector& place) {
    constexpr double kSame = 0.042, kCell = 0.21;
    const auto cell = [](double value) { return static_cast<int64_t>(std::floor(value / kCell)); };
    const auto key = [](int64_t x, int64_t y, int64_t z) { return static_cast<uint64_t>((x & 0x1fffff) << 42 | (y & 0x1fffff) << 21 | (z & 0x1fffff)); };
    for (int64_t x = cell(place.x - kSame); x <= cell(place.x + kSame); x++) {
        for (int64_t y = cell(place.y - kSame); y <= cell(place.y + kSame); y++) {
            for (int64_t z = cell(place.z - kSame); z <= cell(place.z + kSame); z++) {
                const auto found = cells_.find(key(x, y, z));
                for (int one = found == cells_.end() ? -1 : found->second; one >= 0; one = known_[static_cast<size_t>(one)].next) {
                    const Vector off = known_[static_cast<size_t>(one)].at - place;
                    if (dot(off, off) < kSame * kSame) return one;
                }
            }
        }
    }
    int& first = cells_.emplace(key(cell(place.x), cell(place.y), cell(place.z)), -1).first->second;
    known_.push_back({place, first});
    return first = static_cast<int>(known_.size()) - 1;
}

double distance(const Vector& from, const Triangle& to) {
    const Vector* const corners[] = {&to.a, &to.b, &to.c};
    const double away = dot(from - to.a, to.way);
    double least = 1e9;
    bool inside = true;
    for (size_t i = 0; i < 3; i++) {
        const Vector &one = *corners[i], edge = *corners[(i + 1) % 3] - one, off = from - one;
        if (dot(cross(edge, off), to.way) >= 0) continue;
        inside = false;
        least = std::min(least, length(off - edge * std::clamp(dot(off, edge) / std::max(dot(edge, edge), 1e-12), 0.0, 1.0)));
    }
    return inside ? std::fabs(away) : least;
}

Overlook::Overlook(const std::vector<Triangle>& all) : count_(all.size()) {
    Vector least{1e9, 1e9, 1e9}, most{-1e9, -1e9, -1e9};
    for (const Triangle& one : all) {
        for (const Vector& at : {one.a, one.b, one.c}) {
            least = {std::min(least.x, at.x), std::min(least.y, at.y), std::min(least.z, at.z)};
            most = {std::max(most.x, at.x), std::max(most.y, at.y), std::max(most.z, at.z)};
        }
    }
    const Vector middle = (least + most) * 0.5;
    scale_ = std::min(scale_, static_cast<float>(kMost / std::max(length(most - least), 1.0)));
    for (const Triangle& one : all) {
        for (const Vector& at : {one.a, one.b, one.c}) {
            for (const double value : {at.x - middle.x, at.y - middle.y, at.z - middle.z}) places_.push_back(static_cast<float>(value) * scale_);
        }
    }
    turned_.resize(places_.size());
}

void Overlook::turn(const Vector& eye) {
    const Vector right = unit(cross({0, 0, 1}, eye)), up = cross(eye, right);
    float by[3][3];
    for (size_t i = 0; i < 3; i++) {
        const Vector& way = i == 0 ? right : i == 1 ? up : eye;
        by[i][0] = static_cast<float>(way.x), by[i][1] = static_cast<float>(way.y), by[i][2] = static_cast<float>(way.z);
    }
    float left = 1e9f, end = -1e9f, top = 1e9f, bottom = -1e9f;
    for (size_t i = 0; i < places_.size(); i += 3) {
        const float x = places_[i], y = places_[i + 1], z = places_[i + 2];
        const float across = x * by[0][0] + y * by[0][1] + z * by[0][2], along = x * by[1][0] + y * by[1][1] + z * by[1][2];
        turned_[i] = across, turned_[i + 1] = along, turned_[i + 2] = x * by[2][0] + y * by[2][1] + z * by[2][2];
        left = std::min(left, across), end = std::max(end, across), top = std::min(top, along), bottom = std::max(bottom, along);
    }
    for (size_t i = 0; i < turned_.size(); i += 3) turned_[i] -= left, turned_[i + 1] -= top;
    // Whole tiles
    wide_ = (static_cast<int>(end - left) / kTile + 1) * kTile, tall_ = (static_cast<int>(bottom - top) / kTile + 1) * kTile, tiles_wide_ = wide_ / kTile;
    near_.assign(static_cast<size_t>(wide_) * static_cast<size_t>(tall_), -1e9f);
}

Overlook::Flat Overlook::flat_of(int triangle) const {
    const float* const at = &turned_[static_cast<size_t>(triangle) * 9];
    const auto least = [&](size_t i) { return std::min({at[i], at[i + 3], at[i + 6]}); };
    const auto most = [&](size_t i) { return std::max({at[i], at[i + 3], at[i + 6]}); };
    return {at, least(2), most(2), static_cast<int>(least(0) + 0.5f), std::min(static_cast<int>(most(0) + 0.5f), wide_) - 1, static_cast<int>(least(1) + 0.5f), std::min(static_cast<int>(most(1) + 0.5f), tall_) - 1};
}

template <typename Line>
void Overlook::go_over(const Flat& one, Line&& line) const {
    if (one.left > one.right || one.top > one.bottom) return;
    // Its longest side goes through all rows, and one of the others through each of them.
    std::array<const float*, 3> corners{one.at, one.at + 3, one.at + 6};
    if (corners[1][1] < corners[0][1]) std::swap(corners[0], corners[1]);
    if (corners[2][1] < corners[1][1]) std::swap(corners[1], corners[2]);
    if (corners[1][1] < corners[0][1]) std::swap(corners[0], corners[1]);
    const auto& [a, b, c] = corners;
    const float all = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
    if (std::fabs(all) < 1e-6f) return;
    const float by_x = ((b[2] - a[2]) * (c[1] - a[1]) - (c[2] - a[2]) * (b[1] - a[1])) / all, by_y = ((c[2] - a[2]) * (b[0] - a[0]) - (b[2] - a[2]) * (c[0] - a[0])) / all;
    const float near = a[2] + (0.5f - a[0]) * by_x + (0.5f - a[1]) * by_y;
    const auto slope = [](const float* from, const float* to) { return (to[0] - from[0]) / std::max(to[1] - from[1], 1e-6f); };
    const float longest = slope(a, c), upper = slope(a, b), lower = slope(b, c);
    for (int row = one.top; row <= one.bottom; row++) {
        const float middle = static_cast<float>(row) + 0.5f;
        const float here = a[0] + (middle - a[1]) * longest, there = middle < b[1] ? a[0] + (middle - a[1]) * upper : b[0] + (middle - b[1]) * lower;
        const int first = static_cast<int>(std::min(here, there) + 0.5f), last = std::min(static_cast<int>(std::max(here, there) + 0.5f), wide_) - 1;
        if (first <= last) line(pixel(first, row), last - first + 1, near + static_cast<float>(first) * by_x + static_cast<float>(row) * by_y, by_x);
    }
}

void Overlook::draw(const Flat& one) {
    go_over(one, [&](size_t first, int count, float near, float more) {
        float* const to = &near_[first];
        for (int i = 0; i < count; i++) to[i] = std::max(to[i], near + static_cast<float>(i) * more);
    });
}

bool Overlook::is_seen(int triangle, float close) const {
    int pixels = 0;
    go_over(flat_of(triangle), [&](size_t first, int count, float near, float more) {
        for (int i = 0; i < count; i++) pixels += near + static_cast<float>(i) * more + close >= near_[first + static_cast<size_t>(i)];
    });
    if (pixels > 1) return true;
    // It may be smaller than a pixel.
    const float* const at = &turned_[static_cast<size_t>(triangle) * 9];
    for (size_t most = 0; most < 4; most++) {
        float place[3];
        for (size_t i = 0; i < 3; i++) place[i] = most == 3 ? (at[i] + at[i + 3] + at[i + 6]) / 3 : (at[i] + at[i + 3] + at[i + 6]) * 0.2f + at[most * 3 + i] * 0.4f;
        if (place[2] + close >= near_[pixel(static_cast<int>(place[0]), static_cast<int>(place[1]))]) return true;
    }
    return false;
}

template <typename Is>
bool Overlook::any_tile(const Flat& one, Is&& is_it) {
    for (int row = one.top / kTile; row <= one.bottom / kTile; row++) {
        for (int column = one.left / kTile; column <= one.right / kTile; column++) {
            if (is_it(behind_[static_cast<size_t>(row * tiles_wide_ + column)])) return true;
        }
    }
    return false;
}

void Overlook::look(const Vector& eye, double close, std::vector<int>& asked) {
    constexpr float kNobody = 1e9f;
    turn(eye);
    behind_.assign(static_cast<size_t>(tiles_wide_) * static_cast<size_t>(tall_ / kTile), kNobody);
    for (const int number : asked) {
        Flat one = flat_of(number);
        // The places that is_seen() asks for may be in pixels beside those.
        one.left = std::max(one.left - 1, 0), one.top = std::max(one.top - 1, 0), one.right = std::min(one.right + 1, wide_ - 1), one.bottom = std::min(one.bottom + 1, tall_ - 1);
        any_tile(one, [&](float& behind) { return behind = std::min(behind, one.least), false; });
    }
    for (size_t i = 0; i < count_; i++) {
        const Flat one = flat_of(static_cast<int>(i));
        if (any_tile(one, [&](float behind) { return one.most > behind; })) draw(one);
    }
    const float gap = static_cast<float>(close) * scale_;
    asked.erase(std::remove_if(asked.begin(), asked.end(), [&](int number) { return is_seen(number, gap); }), asked.end());
}

double Overlook::covered(const Vector& eye) {
    turn(eye);
    for (size_t i = 0; i < count_; i++) draw(flat_of(static_cast<int>(i)));
    return static_cast<double>(std::count_if(near_.begin(), near_.end(), [](float near) { return near > -1e8f; })) / static_cast<double>(scale_ * scale_);
}

void Nest::Box::add(const Vector& at) {
    least = {std::min(least.x, at.x), std::min(least.y, at.y), std::min(least.z, at.z)};
    most = {std::max(most.x, at.x), std::max(most.y, at.y), std::max(most.z, at.z)};
}

bool Nest::Box::is_passed(const Vector& from, const Vector& by, double far) const {
    const double x1 = (least.x - from.x) * by.x, x2 = (most.x - from.x) * by.x, y1 = (least.y - from.y) * by.y, y2 = (most.y - from.y) * by.y, z1 = (least.z - from.z) * by.z, z2 = (most.z - from.z) * by.z;
    const double in = std::max({std::min(x1, x2), std::min(y1, y2), std::min(z1, z2), 0.0}), out = std::min({std::max(x1, x2), std::max(y1, y2), std::max(z1, z2), far});
    return in <= out;
}

Nest::Nest(const std::vector<Triangle>& all) {
    plates_.reserve(all.size());
    for (size_t i = 0; i < all.size(); i++) plates_.push_back({all[i].a, all[i].b - all[i].a, all[i].c - all[i].a, static_cast<int>(i)});
    if (plates_.empty()) return;
    nodes_.reserve(plates_.size());
    nodes_.emplace_back();
    divide(0, 0, static_cast<int>(plates_.size()));
    for (const Plate& plate : plates_) {
        boxes_.emplace_back();
        for (const Vector& at : {plate.at, plate.at + plate.across, plate.at + plate.along}) boxes_.back().add(at);
    }
}

// Halves of them, by where their middles are along the longest side
void Nest::divide(int node, int first, int count) {
    constexpr int kFew = 4;
    const auto middle = [](const Plate& plate) { return plate.at + (plate.across + plate.along) * (1 / 3.0); };
    Box box, middles;
    for (int i = first; i < first + count; i++) {
        const Plate& plate = plates_[static_cast<size_t>(i)];
        for (const Vector& at : {plate.at, plate.at + plate.across, plate.at + plate.along}) box.add(at);
        middles.add(middle(plate));
    }
    nodes_[static_cast<size_t>(node)].box = box, nodes_[static_cast<size_t>(node)].size = count;
    if (count <= kFew) {
        nodes_[static_cast<size_t>(node)].first = first, nodes_[static_cast<size_t>(node)].count = count;
        return;
    }
    const Vector size = middles.most - middles.least;
    double Vector::*const side = size.x >= size.y && size.x >= size.z ? &Vector::x : size.y >= size.z ? &Vector::y : &Vector::z;
    const auto from = plates_.begin() + first;
    std::nth_element(from, from + count / 2, from + count, [&](const Plate& one, const Plate& other) {
        const double here = middle(one).*side, there = middle(other).*side;
        return here < there || (here == there && one.number < other.number);
    });
    const int next = static_cast<int>(nodes_.size());
    nodes_[static_cast<size_t>(node)].first = next;
    nodes_.emplace_back(), nodes_.emplace_back();
    divide(next, first, count / 2);
    divide(next + 1, first + count / 2, count - count / 2);
}

double Nest::meet(const Plate& plate, const Vector& from, const Vector& way) {
    const Vector aside = cross(way, plate.along);
    const double turn = dot(plate.across, aside);
    if (std::fabs(turn) < 1e-9) return -1;
    const Vector off = from - plate.at;
    const double across = dot(off, aside) / turn;
    if (across < 0 || across > 1) return -1;
    const Vector other = cross(off, plate.across);
    const double along = dot(way, other) / turn;
    return along < 0 || across + along > 1 ? -1 : dot(plate.along, other) / turn;
}

bool Nest::is_blocked(const Vector& from, const Vector& way, double far, int but) const {
    if (plates_.empty()) return false;
    const auto over = [](double value) { return 1 / (std::fabs(value) < 1e-9 ? 1e-9 : value); };
    const Vector by{over(way.x), over(way.y), over(way.z)};
    std::array<int, 64> open;
    size_t count = 0;
    open[count++] = 0;
    while (count) {
        const Node& node = nodes_[static_cast<size_t>(open[--count])];
        if (!node.box.is_passed(from, by, far)) continue;
        if (!node.count) {
            open[count++] = node.first, open[count++] = node.first + 1;
            continue;
        }
        for (int i = node.first; i < node.first + node.count; i++) {
            const Plate& plate = plates_[static_cast<size_t>(i)];
            const double there = plate.number == but ? -1 : meet(plate, from, way);
            if (there >= 0 && there < far) return true;
        }
    }
    return false;
}

}  // namespace beyond
