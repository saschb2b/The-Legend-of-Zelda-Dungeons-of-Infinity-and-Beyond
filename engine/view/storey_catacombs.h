// What rises over the walls of the catacombs (floor 4): the dead. From the ledge of the wall on, open shelves of its own rough blocks lie one above the other, each a little
// further back than the one below, and on them head stands beside head. Our eye looks down so steeply that a niche would hide them; on steps every face is seen.
// Here and there somebody has piled up long bones. Upright stones, one upon the other, carry the shelves in the north and in both corners there. The rows at the sides go
// on without any.
//
// Each row is smaller and darker than the one below, and over the last one there is nothing but the dark. Nothing here has a light of its own: they come out of the
// dark for the lamp of whoever walks past them, and go back into it.
//
// In a room with light of its own one sees both sides at once. There they are fewer and lie as somebody has left them, and the light dies off sooner.
//
// Where a head lies is worked out from the outline of the walls and from the number of the room, and from nothing else. Whoever looks for a hidden door learns
// nothing up here.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/upper_storey.h"

namespace beyond {

struct Hall;
const Hall& hall_of_the_catacombs();

struct CatacombRow {
    static constexpr int kRows = 5, kFewer = 4;  // the second is for the lighter qualities
    double front = 0;  // where its shelf ends, so far behind the face of the storey. The first one lies further out, on the ledge of the wall below
    double foot = 0;   // how high it lies over the crown of that,
    double size = 1;   // and how large everything on it is
    double deep() const;
    double tall() const;
    static CatacombRow number(int which);  // from 0 on. That after the last one is only a shelf
};

class Catacombs {
public:
    explicit Catacombs(const StoreySite& site);

    // What the shelves go along, those further back first and those at the sides last. The runs of a storey go on behind a nearer one for as far as one sees past something upright.
    // Shelves step back, and one sees more there: so they go around every corner that stands out, up to the wall behind it.
    struct Way {
        UpperStorey::Run run;
        bool is_pier = false;  // It stands into the room, and its rows go only along its front, from one upright stone to another. On a narrow one nothing rises.
    };
    static std::vector<Way> ways(const std::vector<UpperStorey::Run>& runs);
    UpperStorey::Stand stand() const;  // and which of its pieces belongs to which of these

    // From one of the stones that carry the shelves to the next, with all rows. What lies further back in the picture comes first.
    int pieces() const { return static_cast<int>(parts_.size()); }
    void build(int which, std::vector<Corner>& corners) const;  // four corners for each face, in the order in which the Modeller gives them, after those that are there

private:
    struct Part {
        UpperStorey::Run run;  // all of the wall that it belongs to
        int number = 0;        // of that
        double from = 0, to = 0;
        bool begins = false, ends = false;  // where the wall does. Otherwise it is in the middle of a stone
        bool is_pier = false;
    };
    const StoreySite& site_;
    const int room_;            // tells rooms apart
    std::vector<Part> parts_;
    friend class Shelves;
};

}  // namespace beyond
