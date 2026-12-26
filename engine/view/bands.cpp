#include "view/bands.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

using Point = ParticleDrawing::Piece::Point;

// Every band is a few strips side by side.
struct Line {
    float at, much;  // from one edge to the other
};
constexpr Line kAcrossBlade[] = {{0, 0}, {0.35f, 0.10f}, {0.62f, 0.34f}, {0.81f, 0.78f}, {0.91f, 1}, {0.98f, 0.62f}, {1.04f, 0}};
constexpr Line kAcrossTrail[] = {{0, 0}, {0.5f, 1}, {1, 0}};

// A node with what is seen of it: how strong it is, how wide, and how much of its colour is the hot one.
struct Cut {
    const Band::Node* node = nullptr;
    float much = 0, wide = 1, hot = 0;
};

// A trail runs into a point. The band of a blade begins as one, and it ends as one as soon as the blade does not go on.
Cut cut_at(const Band& band, const Band::Node& node, const Band::Node& last) {
    constexpr float kNarrow = 0.75f, kBegins = 12, kEnds = 7, kSoon = 4;  // pixels, and steps
    const float part = std::min(node.age / band.life, 1.0f);
    Cut cut{&node, std::pow(1 - part, 1.5f), 1 - part, std::max(1 - 2.2f * part, 0.0f)};
    if (band.kind != Band::kBlade) return cut;
    const float over = std::min(last.age / kSoon, 1.0f), end = std::min((last.way - node.way) / kEnds, 1.0f);
    const float there = std::min(node.way / kBegins, 1.0f) * (1 - over * (1 - end));
    cut.much *= there;
    cut.wide = (1 - kNarrow * part) * (0.3f + 0.7f * there);
    return cut;
}

Point point_of(const Band& band, const Cut& cut, const Line& line) {
    const Band::Node& node = *cut.node;
    const float to = band.kind == Band::kBlade ? 1.0f : 0.5f, at = to - (to - line.at) * cut.wide;  // what it narrows to
    Point point;
    point.x = node.x[0] + (node.x[1] - node.x[0]) * at;
    point.y = node.y[0] + (node.y[1] - node.y[0]) * at;
    point.z = node.z[0] + (node.z[1] - node.z[0]) * at;
    point.colour = band.colour * (1 - cut.hot) + band.hot * cut.hot;
    point.strength = band.strength * line.much * cut.much;
    return point;
}

template <size_t kCount>
void add_strips(const Band& band, const Cut& from, const Cut& to, const Line (&lines)[kCount], std::vector<ParticleDrawing::Piece>& pieces) {
    for (size_t strip = 0; strip + 1 < kCount; strip++) {
        ParticleDrawing::Piece& piece = pieces.emplace_back();
        piece.points[0] = point_of(band, from, lines[strip]);
        piece.points[1] = point_of(band, to, lines[strip]);
        piece.points[2] = point_of(band, to, lines[strip + 1]);
        piece.points[3] = point_of(band, from, lines[strip + 1]);
        piece.depth = band.depth;
        piece.depth.row = to.node->row;
        piece.covers = band.covers;
    }
}

// One without a break in it, from its first node to its last.
void add_part(const Band& band, size_t first, size_t last, std::vector<ParticleDrawing::Piece>& pieces) {
    const Band::Node& end = band.nodes[last];
    Cut from = cut_at(band, band.nodes[first], end);
    for (size_t i = first + 1; i <= last; i++) {
        const Cut to = cut_at(band, band.nodes[i], end);
        if (band.kind == Band::kBlade) add_strips(band, from, to, kAcrossBlade, pieces);
        else add_strips(band, from, to, kAcrossTrail, pieces);
        from = to;
    }
}

// As it was so many steps ago. What was added since then is not there yet, and it ends between the last node before that and the first one after it.
// The newest one has this age.
Band before(const Band& band, float steps, float newest) {
    Band past = band;
    past.nodes.clear();
    for (size_t i = 0; i < band.nodes.size(); i++) {
        Band::Node node = band.nodes[i];
        if (node.age < newest + steps) {
            if (node.first || i == 0 || band.nodes[i - 1].age < newest + steps) continue;
            const Band::Node& last = band.nodes[i - 1];
            const float part = (last.age - newest - steps) / (last.age - node.age);
            for (int edge = 0; edge < 2; edge++) {
                node.x[edge] = last.x[edge] + (node.x[edge] - last.x[edge]) * part;
                node.y[edge] = last.y[edge] + (node.y[edge] - last.y[edge]) * part;
                node.z[edge] = last.z[edge] + (node.z[edge] - last.z[edge]) * part;
            }
            node.way = last.way + (node.way - last.way) * part;
            node.age = newest + steps;
        }
        node.age -= steps;
        past.nodes.push_back(node);
    }
    return past;
}

}  // namespace

void Band::begin(const Particle& one, const Particle& other) {
    go_on(one, other, 0, 0);
    nodes.back().way = 0;
    nodes.back().first = true;
}

void Band::go_on(const Particle& one, const Particle& other, float further, float age) {
    const float way = nodes.empty() ? 0 : nodes.back().way + further;
    nodes.push_back({{one.x, other.x}, {one.y, other.y}, {one.z, other.z}, age, one.depth.row, way, false});
}

Band& Bands::find(int id, const Particle::Depth& depth) {
    const auto found = std::find_if(all_.begin(), all_.end(), [&](const Band& band) { return band.id == id; });
    if (found != all_.end()) return *found;
    Band& band = all_.emplace_back();
    band.id = id;
    band.depth = depth;
    return band;
}

void Bands::step(int steps) {
    steps_ = steps;
    for (Band& band : all_) {
        for (Band::Node& node : band.nodes) node.age += static_cast<float>(steps);
        // One that is too old is still the end of the part before it.
        const auto oldest = std::find_if(band.nodes.begin(), band.nodes.end(), [&](const Band::Node& node) { return node.age < band.life; });
        if (oldest == band.nodes.end()) band.nodes.clear();
        else if (oldest != band.nodes.begin()) band.nodes.erase(band.nodes.begin(), oldest - 1);
    }
    all_.erase(std::remove_if(all_.begin(), all_.end(), [](const Band& band) { return band.nodes.empty(); }), all_.end());
}

void Bands::cut(float early, std::vector<ParticleDrawing::Piece>& pieces) const {
    const bool goes_back = early > 0 && steps_ > 0;
    for (const Band& all : all_) {
        const Band band = goes_back ? before(all, early, static_cast<float>(steps_)) : all;
        for (size_t first = 0, next = 1; next <= band.nodes.size(); next++) {
            if (next < band.nodes.size() && !band.nodes[next].first) continue;
            add_part(band, first, next - 1, pieces);
            first = next;
        }
    }
}

}  // namespace beyond
