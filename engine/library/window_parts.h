// How several pictures share one window: how large each of them is and where, and how they open and close when somebody goes his own way or comes back.
//
// There is a picture for each group of heroes who are together. Of all ways to lay so many of them out the window takes the one with the largest rooms: beside each other,
// below each other, or two by two. With three pictures one of the four parts is left over then, for the map of the floor.
//
// When the groups change all that was seen goes on from where it was, without a cut. On its way there is a part of the window for everybody who has been together and stays so:
//
//   - Those who part begin as pieces of the same picture. Each piece shows its own share of that, so together they look like one, and then each slides to its own place
//   - Those who come together end like that, and the seams between them are gone as soon as the way is over
//   - Whoever has no place beside that of his friends opens out of the nearest corner, or closes into it
//   - Where somebody slides away from a picture that grows, that one lies below him in its full size from the beginning, so nothing is ever left open
//   - Whoever walks into what another picture shows, while his own goes on without him, is in that one from then on. Nothing moves for it
//
// Everybody has a corner in a picture for all, and as far as that goes his own picture opens there. But nobody's picture jumps across that of somebody else for it.
//
// Plain numbers in and out, so it can be tested by itself (tests/library_window_parts.cpp).
#pragma once

#include <cstdint>
#include <vector>

#include "view/fitting.h"

namespace beyond {

struct Pane {  // in pixels of the window
    int left = 0, top = 0, right = 0, bottom = 0;
    int width() const { return right - left; }
    int height() const { return bottom - top; }
    bool empty() const { return right <= left || bottom <= top; }
    bool operator==(const Pane& other) const { return left == other.left && top == other.top && right == other.right && bottom == other.bottom; }
    bool operator!=(const Pane& other) const { return !(*this == other); }
};
Pane mix(const Pane& from, const Pane& to, double part);

struct WindowPart {
    uint32_t heroes = 1;     // whose picture it is, a bit for each
    int lead = 0;            // the one in whose moment it is drawn
    uint32_t before = 1, then = 1;  // who has been in one picture with them before this way, and who is it after that
    Pane from, to;          // the part of the window at the beginning of its way and at the end. Without a way they are the same
    Pane stage_from, stage_to;  // where the game's picture lies then, also in pixels of the whole window
    Pane below;              // if it isn't empty: the part that it has all the way, below those who slide over it
    bool has(int hero) const { return (heroes >> hero & 1) != 0; }
};

// A line between two pictures
struct WindowSeam {
    Pane line;               // without any width, or without any height
    bool begins, ends;       // these two have been one picture until now, or are going to be one
};

class WindowParts {
public:
    static constexpr int kMost = 4;

    // So many pictures in a window of this size: from left to right and from the top to the bottom. There can be one part more than pictures.
    static std::vector<Pane> cells(const Size& window, int pictures);

    // The window has this size, and in each of the cells the game's picture lies there: [pictures - 1][cell], from the corner of that cell. Whatever is on its way is there at once
    void fit(const Size& window, std::vector<std::vector<Pane>> stages);
    // From now on these are together, and the first of `leads` that is in a group is the one in whose moment that is drawn. True if somebody has to go somewhere for it.
    // `over`: a bit for each of those who have gone over into another picture that is there already
    bool divide(const std::vector<uint32_t>& groups, const std::vector<int>& leads, uint32_t over = 0);
    void go(double done);    // so much of the way is behind them, from 0 to 1. At the end each group is one part
    void clear();            // there is one picture, and nobody remembers another one

    const Size& window() const { return window_; }
    const std::vector<WindowPart>& all() const { return parts_; }
    const WindowPart* part_of(int hero) const;
    bool moves() const { return moves_; }
    int changes() const { return changes_; }  // goes up when a way begins or ends. From then on pictures have another size
    // Where a part and its picture are now. Of parts that lie on each other the later one is seen
    Pane now(const WindowPart& part) const { return part.below.empty() ? mix(part.from, part.to, done_) : part.below; }
    Placing placing(const WindowPart& part) const { return placed(now(part), mix(part.stage_from, part.stage_to, done_)); }
    Placing at_begin(const WindowPart& part) const { return placed(part.from, part.stage_from); }
    Placing at_end(const WindowPart& part) const { return placed(part.to, part.stage_to); }
    Size kept(const WindowPart& part) const;   // so many pixels its picture has as long as it is on its way: those of the smaller one
    // What is left over for the map, below all pictures: where it was before this way, and where it is then
    const std::vector<Pane>& left_over() const { return left_over_; }
    // Where each picture is at the end of this way, in the order of divide()
    const std::vector<uint32_t>& groups() const { return groups_; }
    Pane goal(size_t group) const { return group < goals_.size() ? goals_[group].frame : Pane{0, 0, window_.width, window_.height}; }
    std::vector<WindowSeam> seams() const;     // between all that is seen now
    // What would become of this one if he went his own way now, as his part at the beginning and at the end of it. False if he is alone in his picture already
    bool ahead(int hero, WindowPart& part) const;
    // The most that any picture with so many heroes in this window shows beside the game's, in pixels of the game
    TiltedCamera::Sides most_beside(int heroes) const;

private:
    struct Cell {            // of a group
        Pane frame, stage;
    };
    void arrive();
    void go_over(uint32_t over, const std::vector<uint32_t>& groups);
    std::vector<Cell> places_for(const std::vector<uint32_t>& groups, std::vector<Pane>& left_over) const;
    std::vector<WindowPart> ways_to(const std::vector<uint32_t>& groups, const std::vector<int>& leads, const std::vector<Cell>& cells) const;
    static Placing placed(const Pane& part, const Pane& stage);

    Size window_;
    std::vector<std::vector<Pane>> stages_;
    std::vector<uint32_t> groups_ = {1};
    std::vector<int> leads_ = {0};
    std::vector<WindowPart> parts_ = {WindowPart()};
    std::vector<Pane> left_over_;
    std::vector<Cell> goals_;        // of the groups, at the end of the way
    std::vector<Pane> left_then_;   // and what is left over there
    double done_ = 1;
    bool moves_ = false;
    int changes_ = 0;
};

}  // namespace beyond
