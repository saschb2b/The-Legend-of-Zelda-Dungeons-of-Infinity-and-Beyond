// The triangles of a body, and boxes in boxes around them, so that a question to all of them only goes to a few: what is in the way of an eye, and who is near
// another one.
//
// Plain data in and out. It needs neither a window nor the game.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <unordered_map>
#include <vector>

#include "catalogue/bodies.h"
#include "view/matter.h"

namespace beyond {

// A face as its builder has made it: 0 and 3 lie across from each other
struct Quad {
    std::array<Vector, 4> places;
    // What its skin shows at each corner, a place in the drawing or on the canvas of the view, and how much light gets there
    std::array<double, 4> columns, rows, lights;
    Matter::Kind matter = Matter::kStone;
    bool painted = false;  // on that canvas
    Vector way;            // out of the body
};
// Those of a body in its own order, without soft shadows, cards and plants, which have no form. `numbers` says which face of the body each of them is.
std::vector<Quad> quads_of(const Built& built, std::vector<size_t>* numbers = nullptr);

struct Triangle {
    Vector a, b, c;
    Vector way;
    double area = 0;
    int quad = 0;
    Vector middle() const { return (a + b + c) * (1 / 3.0); }
};
// Without those that have no area. `empty` counts them.
std::vector<Triangle> triangles_of(const std::vector<Quad>& quads, int& empty);

double distance(const Vector& from, const Triangle& to);

// Numbers for corners. Those that are as good as in one place have the same one.
class Places {
public:
    int of(const Vector& place);
    int count() const { return static_cast<int>(known_.size()); }

private:
    struct Place {
        Vector at;
        int next;  // of those in the same cell, or -1
    };
    std::vector<Place> known_;
    std::unordered_map<uint64_t, int> cells_;
};

// What belongs together, after everybody has said what he is joined with
class Groups {
public:
    explicit Groups(size_t count) : up_(count) { std::iota(up_.begin(), up_.end(), 0); }
    int of(int one) {
        while (up(one) != one) one = up(one) = up(up(one));
        return one;
    }
    void join(int one, int other) { up(of(one)) = of(other); }

private:
    int& up(int one) { return up_[static_cast<size_t>(one)]; }
    std::vector<int> up_;
};

// What an eye sees that looks at triangles from very far away: a picture that knows how near everything in it is
class Overlook {
public:
    // Four pixels for one of the game, or fewer if it would be larger than kMost
    explicit Overlook(const std::vector<Triangle>& all);
    // Takes those out of `asked` of which that eye sees something. What lies so close over them hides nothing.
    void look(const Vector& eye, double close, std::vector<int>& asked);
    // Square pixels of the game that all of them cover for that eye
    double covered(const Vector& eye);

private:
    static constexpr int kMost = 448, kTile = 8;
    struct Flat {  // a triangle in the picture, and the pixels whose middles may be in it
        const float* at;
        float least, most;
        int left, right, top, bottom;
    };
    void turn(const Vector& eye);
    Flat flat_of(int triangle) const;
    // Calls line(first pixel, count, nearness there, how much more it is in the next) for each row
    template <typename Line>
    void go_over(const Flat& one, Line&& line) const;
    void draw(const Flat& one);
    // Whether is_it(what lies behind there) is true for any tile that it touches
    template <typename Is>
    bool any_tile(const Flat& one, Is&& is_it);
    bool is_seen(int triangle, float close) const;
    size_t pixel(int column, int row) const { return static_cast<size_t>(row) * static_cast<size_t>(wide_) + static_cast<size_t>(column); }

    const size_t count_;
    float scale_ = 4;
    int wide_ = 0, tall_ = 0, tiles_wide_ = 0;
    std::vector<float> places_, turned_;  // of all corners: in the room, and in the picture with their nearness
    std::vector<float> near_;    // of each pixel,
    std::vector<float> behind_;  // and of each tile: what lies behind that hides nothing that is asked for
};

class Nest {
public:
    explicit Nest(const std::vector<Triangle>& all);
    // Whether anything `but` that triangle is in the way from there before it has gone so far
    bool is_blocked(const Vector& from, const Vector& way, double far, int but) const;
    // Calls found(one, other) for all pairs whose boxes come as near as that to each other
    template <typename Found>
    void pairs(double gap, Found&& found) const;

private:
    struct Box {
        Vector least{1e9, 1e9, 1e9}, most{-1e9, -1e9, -1e9};
        void add(const Vector& at);
        bool meets(const Box& other, double gap) const {
            return least.x <= other.most.x + gap && least.y <= other.most.y + gap && least.z <= other.most.z + gap && other.least.x <= most.x + gap && other.least.y <= most.y + gap &&
                   other.least.z <= most.z + gap;
        }
        bool is_passed(const Vector& from, const Vector& by, double far) const;
    };
    struct Node {
        Box box;
        int first = 0, count = 0;  // these triangles, or if there are none two more nodes, this one and the next
        int size = 0;              // of all in it
    };
    struct Plate {
        Vector at, across, along;
        int number = 0;
    };
    // How far it is to it, or something negative
    static double meet(const Plate& plate, const Vector& from, const Vector& way);
    void divide(int node, int first, int count);
    template <typename Found>
    void pairs_of(const Node& one, const Node& other, double gap, Found& found) const;

    std::vector<Plate> plates_;
    std::vector<Box> boxes_;  // of each plate
    std::vector<Node> nodes_;
};

template <typename Found>
void Nest::pairs(double gap, Found&& found) const {
    if (!nodes_.empty()) pairs_of(nodes_[0], nodes_[0], gap, found);
}

template <typename Found>
void Nest::pairs_of(const Node& one, const Node& other, double gap, Found& found) const {
    const auto node = [&](int number) -> const Node& { return nodes_[static_cast<size_t>(number)]; };
    if (&one == &other && !one.count) {
        pairs_of(node(one.first), node(one.first), gap, found), pairs_of(node(one.first + 1), node(one.first + 1), gap, found), pairs_of(node(one.first), node(one.first + 1), gap, found);
        return;
    }
    if (!one.box.meets(other.box, gap)) return;
    if (!one.count && (other.count || one.size >= other.size)) {
        pairs_of(node(one.first), other, gap, found), pairs_of(node(one.first + 1), other, gap, found);
        return;
    }
    if (!other.count) {
        pairs_of(one, node(other.first), gap, found), pairs_of(one, node(other.first + 1), gap, found);
        return;
    }
    for (int i = one.first; i < one.first + one.count; i++) {
        for (int k = &one == &other ? i + 1 : other.first; k < other.first + other.count; k++) {
            if (boxes_[static_cast<size_t>(i)].meets(boxes_[static_cast<size_t>(k)], gap)) found(plates_[static_cast<size_t>(i)].number, plates_[static_cast<size_t>(k)].number);
        }
    }
}

}  // namespace beyond
