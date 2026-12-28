// A search tree of boxes: which of them reach into an area? It answers in the order in which GameMaker's player gives its hits
// (docs/WORLD.md, "Which one is hit first").
//
//     SearchTree tree;
//     tree.insert(number, box);                                        numbers from 0 on
//     tree.visit(area, [&](int number) { …; return is_enough; });
//
// It is the R-tree of A. Guttman, "R-trees: a dynamic index structure for spatial searching" (1984). A node holds up to six
// boxes: a leaf those that were put in, a node above them the covers of the nodes below. The paper leaves many choices open, and
// the order hangs on every one of them. Those made here were found by trying which ones give the recorded order. So whoever
// changes anything here runs `probe/hits`, `language/instances`, all of `walk`, `tour` and `tour12` and the pictures of
// `screens/castle`, `curse` and `inventory` again.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "world/shapes.h"

namespace beyond {

class SearchTree {
public:
    SearchTree() { clear(); }

    void clear();
    // The tree only knows whole numbers and rounds the sides of the box, halves to even ones. A number that is in the tree has
    // to be taken out before it can go in with another box. A box with sides that are no numbers stays out, it touches nothing.
    void insert(int number, const Box& box) {
        if (box.left <= box.right && box.top <= box.bottom) enter({rounded(box), number}, 0);
    }
    // Does nothing for a number that is not in the tree.
    void remove(int number);
    bool holds(int number) const { return static_cast<size_t>(number) < leaves_.size() && leaves_[static_cast<size_t>(number)] >= 0; }

    // Calls `take` with the number of everything that shares at least an edge with the area, until it says true. Gives what it
    // said last. The area is rounded like the boxes. So nothing is missing, but some come that lie up to one pixel beside it.
    template <typename Take>
    bool visit(const Box& area, Take&& take) const {
        return visit(nodes_[static_cast<size_t>(root_)], rounded(area), take);
    }

    // How it is, for another tree that shall answer in the same order: every entry from the first to the last. One of a level
    // above 0 only says that a node begins there, whose entries come next.
    struct Told {
        int level, number;                 // -1 above level 0
        int32_t left, top, right, bottom;  // all 0 above level 0
    };
    std::vector<Told> told() const;
    // False, and an empty tree, if no tree can be like that.
    bool make_like(const std::vector<Told>& told);

private:
    static constexpr int kMost = 6, kLeast = 2;

    struct Cover {
        int32_t left, top, right, bottom;
    };
    struct Entry {
        Cover cover;
        int what;            // the number of a node, or in a leaf the number that was put in
    };
    struct Node {
        int above = -1;
        int16_t level = 0;   // 0 for a leaf
        int16_t count = 0;
        Entry entries[kMost];
    };

    // Endless sides end far outside of every room, so that no product below gets too large.
    static int32_t rounded(float side) { return static_cast<int32_t>(std::lrint(std::min(std::max(side, -1e9f), 1e9f))); }
    static Cover rounded(const Box& box) { return {rounded(box.left), rounded(box.top), rounded(box.right), rounded(box.bottom)}; }

    template <typename Take>
    bool visit(const Node& node, const Cover& area, Take& take) const {
        for (int n = 0; n < node.count; n++) {
            const Entry& entry = node.entries[n];
            const Cover& cover = entry.cover;
            if (cover.left > area.right || cover.right < area.left || cover.top > area.bottom || cover.bottom < area.top) continue;
            if (node.level > 0 ? visit(nodes_[static_cast<size_t>(entry.what)], area, take) : take(entry.what)) return true;
        }
        return false;
    }

    Node& node(int number) { return nodes_[static_cast<size_t>(number)]; }
    Entry& entry_of(int number);
    int make(int level);
    void put(int at, const Entry& entry);
    void take_out(int at, int what);
    void enter(Entry entry, int level);
    int split(int at, const Entry& extra);
    static void divide(const Entry* entries, int* group);
    static int best_for(const Cover& cover, const Node& node);
    static Cover join(const Cover& a, const Cover& b);
    static int64_t area(const Cover& cover);
    static int64_t growth(const Cover& cover, const Cover& more) { return area(join(cover, more)) - area(cover); }
    static Cover cover_of(const Node& node);
    void tell(int at, std::vector<Told>& into) const;
    int make_like(const std::vector<Told>& told, size_t& next, int level);

    std::vector<Node> nodes_;
    std::vector<int> free_;     // nodes that are not in use
    std::vector<int> leaves_;   // by what was put in: the leaf that has it, or -1
    std::vector<int> given_up_; // only inside of `remove`
    int root_ = 0;
};

}  // namespace beyond
