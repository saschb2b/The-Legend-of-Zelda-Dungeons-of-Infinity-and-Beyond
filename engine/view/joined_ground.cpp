#include "view/joined_ground.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace beyond {

namespace {

constexpr float kOn = 1.0f / 64;  // pixels. What is no further from an edge lies on it

struct Place {
    float x = 0, y = 0, z = 0;
    bool operator==(const Place& other) const { return x == other.x && y == other.y && z == other.z; }
    bool operator<(const Place& other) const { return x != other.x ? x < other.x : y != other.y ? y < other.y : z < other.z; }
};
// How far along an edge one of them lies, from 0 to 1
struct OnEdge {
    float part = 0;
    Place place;
};

template <typename Do>
void each_level_face(const Relief& relief, Do&& use) {
    for (const Relief::Part& part : relief.parts) {
        if (part.layer != Relief::kLevel) continue;
        for (size_t at = part.first * size_t{4}; at < (part.first + part.count) * size_t{4}; at += 4) use(&relief.corners[at]);
    }
}

// The places of all corners of level faces, by fields of the ground
class Places {
public:
    explicit Places(const Relief& relief) {
        float right = -1e9f, bottom = -1e9f;
        each_level_face(relief, [&](const Corner* face) {
            for (int i = 0; i < 4; i++) {
                left_ = std::min(left_, face[i].x), top_ = std::min(top_, face[i].y);
                right = std::max(right, face[i].x), bottom = std::max(bottom, face[i].y);
            }
        });
        if (right < left_) return;
        columns_ = field(right, left_) + 1;
        rows_ = field(bottom, top_) + 1;
        fields_.resize(static_cast<size_t>(columns_ * rows_));
        each_level_face(relief, [&](const Corner* face) {
            for (int i = 0; i < 4; i++) fields_[static_cast<size_t>(field(face[i].y, top_) * columns_ + field(face[i].x, left_))].push_back({face[i].x, face[i].y, face[i].z});
        });
        for (std::vector<Place>& all : fields_) {
            std::sort(all.begin(), all.end());
            all.erase(std::unique(all.begin(), all.end()), all.end());
        }
    }

    // Those between two corners on the straight line from one to the other, in their order there
    void find_between(const Corner& from, const Corner& to, std::vector<OnEdge>& found) const {
        found.clear();
        const float x = to.x - from.x, y = to.y - from.y, z = to.z - from.z, square = x * x + y * y + z * z, length = std::sqrt(square);
        if (length < 2 * kOn) return;
        const int first = std::max(field(std::min(from.x, to.x) - kOn, left_), 0), last = std::min(field(std::max(from.x, to.x) + kOn, left_), columns_ - 1);
        for (int row = std::max(field(std::min(from.y, to.y) - kOn, top_), 0); row <= std::min(field(std::max(from.y, to.y) + kOn, top_), rows_ - 1); row++) {
            for (int column = first; column <= last; column++) {
                for (const Place& place : fields_[static_cast<size_t>(row * columns_ + column)]) {
                    const float across = place.x - from.x, down = place.y - from.y, up = place.z - from.z, part = (across * x + down * y + up * z) / square;
                    if (part * length <= kOn || (1 - part) * length <= kOn) continue;
                    if (std::hypot(across - part * x, down - part * y, up - part * z) < kOn) found.push_back({part, place});
                }
            }
        }
        std::sort(found.begin(), found.end(), [](const OnEdge& a, const OnEdge& b) { return a.part < b.part; });
        found.erase(std::unique(found.begin(), found.end(), [&](const OnEdge& a, const OnEdge& b) { return (b.part - a.part) * length < kOn; }), found.end());
    }

private:
    static int field(float at, float from) { return static_cast<int>(std::floor((at - from) / 16)); }

    float left_ = 1e9f, top_ = 1e9f;
    int columns_ = 0, rows_ = 0;
    std::vector<std::vector<Place>> fields_;
};

Corner between(const Corner& from, const Corner& to, const OnEdge& on) {
    Corner corner = from;
    corner.x = on.place.x, corner.y = on.place.y, corner.z = on.place.z;
    corner.u += (to.u - from.u) * on.part;
    corner.v += (to.v - from.v) * on.part;
    corner.colour = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const float one = static_cast<float>(from.colour >> shift & 255), other = static_cast<float>(to.colour >> shift & 255);
        corner.colour |= static_cast<uint32_t>(std::lrint(one + (other - one) * on.part)) << shift;
    }
    return corner;
}

// A face that is divided. Its two triangles meet on the line between its first corner and its third (Graphics::add_mesh), and each of them is divided for itself, so what
// changes from corner to corner over it changes as before.
class Divided {
public:
    void begin(const Corner* face) {
        corners_.assign(face, face + 4);
        for (std::vector<int>& edge : edges_) edge.clear();
    }
    // Along the edge from this corner to the next one
    void add(int edge, const std::vector<OnEdge>& found) {
        for (const OnEdge& on : found) {
            edges_[edge].push_back(static_cast<int>(corners_.size()));
            corners_.push_back(between(corners_[static_cast<size_t>(edge)], corners_[static_cast<size_t>((edge + 1) % 4)], on));
        }
    }
    bool is_whole() const { return corners_.size() == 4; }
    void finish(std::vector<Corner>& to) {
        triangles_.clear();
        divide_half(0);
        const size_t half = triangles_.size();
        divide_half(2);
        std::reverse(triangles_.begin() + static_cast<ptrdiff_t>(half), triangles_.end());
        // Each has an edge in common with the next one, so two of them are a face.
        for (size_t at = 0; at < triangles_.size(); at += 2) {
            const Triangle& one = triangles_[at];
            if (at + 1 == triangles_.size()) {
                put({one[0], one[1], one[2], one[2]}, to);
                break;
            }
            const Triangle& next = triangles_[at + 1];
            const size_t own = only_in(one, next), other = only_in(next, one);
            put({one[(own + 2) % 3], one[own], one[(own + 1) % 3], next[other]}, to);
        }
    }

private:
    using Triangle = std::array<int, 3>;

    // The half around the corner after this one, from there on along both of its edges at once
    void divide_half(int first) {
        const int middle = first + 1;
        std::vector<int> back(edges_[first].rbegin(), edges_[first].rend()), ahead = edges_[middle];
        back.push_back(first);
        ahead.push_back((middle + 1) % 4);
        triangles_.push_back({back[0], middle, ahead[0]});
        for (size_t i = 0, j = 0; i + 1 < back.size() || j + 1 < ahead.size();) {
            const bool goes_back = j + 1 == ahead.size() || (i + 1 < back.size() && (i + 1) * ahead.size() <= (j + 1) * back.size());
            if (goes_back) triangles_.push_back({back[i + 1], back[i], ahead[j]}), i++;
            else triangles_.push_back({back[i], ahead[j], ahead[j + 1]}), j++;
        }
    }
    static size_t only_in(const Triangle& one, const Triangle& other) {
        size_t at = 0;
        while (at < 2 && std::find(other.begin(), other.end(), one[at]) != other.end()) at++;
        return at;
    }
    void put(const std::array<int, 4>& face, std::vector<Corner>& to) const {
        for (const int corner : face) to.push_back(corners_[static_cast<size_t>(corner)]);
    }

    std::vector<Corner> corners_;
    std::vector<int> edges_[4];
    std::vector<Triangle> triangles_;
};

}  // namespace

void join_ground(Relief& relief) {
    const Places places(relief);
    std::vector<Corner> joined;
    joined.reserve(relief.corners.size() + relief.corners.size() / 8);
    std::vector<OnEdge> found;
    Divided divided;
    for (Relief::Part& part : relief.parts) {
        const size_t first = joined.size() / 4;
        for (size_t at = part.first * size_t{4}; at < (part.first + part.count) * size_t{4}; at += 4) {
            const Corner* const face = &relief.corners[at];
            divided.begin(face);
            for (int edge = 0; edge < 4 && part.layer == Relief::kLevel; edge++) {
                places.find_between(face[edge], face[(edge + 1) % 4], found);
                divided.add(edge, found);
            }
            if (divided.is_whole()) joined.insert(joined.end(), face, face + 4);
            else divided.finish(joined);
        }
        part.first = static_cast<uint32_t>(first);
        part.count = static_cast<uint32_t>(joined.size() / 4 - first);
    }
    relief.corners = std::move(joined);
}

int count_open_corners(const Relief& relief) {
    const Places places(relief);
    std::vector<OnEdge> found;
    size_t open = 0;
    each_level_face(relief, [&](const Corner* face) {
        // Of three corners a face may have the last one twice.
        for (int edge = 0; edge < 4; edge++) {
            places.find_between(face[edge], face[(edge + 1) % 4], found);
            open += found.size();
        }
    });
    return static_cast<int>(open);
}

}  // namespace beyond
