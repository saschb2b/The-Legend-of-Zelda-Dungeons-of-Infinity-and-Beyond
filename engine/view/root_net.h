// Roots that have grown over a wall and over each other, as one skin. A root is a strip from its left edge over its back to its right edge, and both edges lie
// on the wall. Where another one lies over it, it ends on that one's side and goes on beyond it. So nothing runs through anything, and nothing is built that
// lies inside of something else.
//
// Its places are pixels along the wall, down it and out of it (wall_frame.h). Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

namespace beyond {

// Where a root is, how high its back stands out of the wall, and half of its width there
struct RootBend {
    double along, down, high, wide;
};
// The place on a curve through some of them, so many after the first one
RootBend root_at(const RootBend* bends, int count, double at);

class RootNet {
public:
    static constexpr int kNone = -1;
    // It ends in a point, as round as a finger (far away what is round is wide), it comes out of the wall as wide as it is, or something else goes on there.
    enum End : uint8_t { kPoint, kRound, kWide, kOpen };
    struct Ends {
        End first = kPoint, last = kPoint;
        int from = kNone, into = kNone;  // the number of the root that it grows out of, and of the one that it goes into. That may be itself
        double turn = 0;                 // no two of them are thicker at the same places
        bool is_small = false;           // two sides are enough for it, however thick it is
    };

    // One corner of a face
    struct Edge {
        double along, down, out;
        double across, below;  // the way from the middle of its root to this side, as long as it is far from there: 1 at its edge
        double up;             // how much it looks out of the wall, 1 on its back
        double far, around;    // where it is on its bark: along its root, and around it from the middle
        double open;           // 1, or 0 where it goes into the wall or under another root
    };
    struct Face {
        Edge edges[4];  // two from the left to the right, and two on the next ring in the same order
        int root;
        int on = kNone;  // the face on whose side it ends
    };

    // The ground may have folds, like the edge of a wall that roots come over: from here to there down it, or along it, it turns by so much. What goes over one has
    // more rings there. Where that is in space is up to whoever draws the faces.
    struct Fold {
        double from, to, turn;
        bool is_along = false;
        double least = -1e9, most = 1e9;  // the part of the other way on which there is one
    };

    // `fine` for the better qualities. The others have the same form from fewer faces. Those may be so many pixels off it, far away and close by.
    explicit RootNet(bool fine, double far_off = 0.35, double off = 0.09) : fine_(fine), off_(fine ? off : far_off) {}
    void fold(const Fold& fold) { folds_.push_back(fold); }  // before the roots
    // Those that come later lie over those before. Returns its number.
    int add(const RootBend* bends, int count, const Ends& ends);
    // Makes the faces of all of them. Without `woven` each is whole, and only what comes later covers what came before.
    void build(bool woven = true);
    const std::vector<Face>& faces() const { return faces_; }
    // The numbers of the faces in the order in which they have to be drawn for an eye that stands in this direction as seen on the wall.
    std::vector<int> order(double along, double down) const;
    int lost() const { return lost_; }  // how many ends have not found the one that they lie under. The tests look at it

private:
    static constexpr int kMostStrips = 4;
    struct Spot {
        double along, down, high, wide;
        double across, below;  // the way to its right side, 1 long
        double sides[2];       // how far away its left and its right edge are. Inside of a narrow bend that is less than its half width
        double far;            // from its beginning
    };
    struct Root {
        std::vector<RootBend> bends;
        Ends ends;
        std::vector<Spot> spots;    // all along it, kSamples of them from one bend to the next
        std::vector<double> needs;  // so many rings its form needs from its beginning to each of those
        std::vector<double> rings;  // where its rings are, so many bends after the first one,
        std::vector<Edge> skin;     // and all of their edges
        int strips = 2;
        double last() const { return static_cast<double>(bends.size() - 1); }
    };
    // Where a root is under another one, seen from there to one side: the first place where nothing of it is, and its end on the other one
    struct Side {
        bool is_there = false;
        double at = 0, on_at = 0;
        int on = kNone;
        Edge edges[kMostStrips + 1] = {};
        // Where the upper one bends between two of them there are up to two more places, so that the line stays on the surface of that one.
        int bent[kMostStrips] = {};
        Edge bends[kMostStrips][2] = {};
    };
    struct Gap {
        Side before, after;
    };
    // The middle of a root at each of its rings, and how far they reach
    struct Course {
        struct Place {
            double along, down;
        };
        std::vector<Place> places;
        Place least{1e9, 1e9}, most{-1e9, -1e9};
        bool meets(const Course& other) const { return least.along <= other.most.along && other.least.along <= most.along && least.down <= other.most.down && other.least.down <= most.down; }
    };
    // One triangle of a root, ready to be asked how high it is over a place on the wall
    struct Flat {
        double along, down, out;                 // one of its corners, and from there
        double b_along, b_down, c_along, c_down;  // how far a pixel leads to the other two,
        double b_out, c_out;                     // and how much higher those are
    };
    struct Flats {
        std::vector<Flat> all;
        Course::Place least{1e9, 1e9}, most{-1e9, -1e9};  // and how far they reach
    };
    // A place on the faces of a root: the first of the four edges around it, and how far it is from there to its right side and along it
    struct Between {
        const Edge* first;
        size_t edges;  // of each ring
        double part, along;
        double of(double Edge::* what) const;
    };
    struct Ring {
        int count = 0;  // 1 for a point, otherwise one more than it has strips
        Edge edges[kMostStrips + 1] = {};
        const Side* ends_on = nullptr;
    };
    // The faces of one ring of the skin, to find the one that another root ends on
    struct Row {
        int root, first, count;
        double from, till;
    };

    static Spot curve(const Root& root, double at);
    static void round_off(Root& root);
    static void narrow(Root& root);
    static Spot spot(const Root& root, double at);
    static double step_of(const Root& root, double at);  // so many bends are one pixel there
    double shortest(const Root& root, double at) const;  // so many pixels a face has to be long there
    void find_needs(Root& root) const;
    void add_rings(Root& root, double from, double till) const;
    void find_rings(Root& root, const std::vector<Gap>& gaps) const;
    void find_skin(Root& root) const;
    static double profile(const Root& root, double side);
    static Edge edge(const Root& root, double at, double side);
    static Between between(const Root& root, double at, double side);
    static Edge on_skin(const Root& root, double at, double side);
    static double side_of(const Root& root, int i);
    static Flats flats(const Root& root, double near);
    static double height(const Flats& flats, double along, double down);
    Side trim(int lower, int upper, double at, double upper_at, int way, bool is_exact);
    static Course course(const Root& root);
    std::vector<Gap> find_gaps(int number, const std::vector<Course>& courses, bool is_exact);
    bool is_crossed_at_its_end(int one, double at, int other) const;
    void add_piece(int number, double from, double till, const Side* before, const Side* after);
    void find_upper_faces();

    bool fine_, woven_ = true;
    double off_;  // a straight piece may be so many pixels away from its curve
    std::vector<Fold> folds_;
    std::vector<Root> roots_;
    std::vector<Face> faces_;
    std::vector<Row> rows_;
    std::vector<double> on_at_;  // for each face that ends on another root: where on that
    int lost_ = 0;
};

}  // namespace beyond
