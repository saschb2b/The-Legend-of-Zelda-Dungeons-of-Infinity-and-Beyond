#include "view/root_tree.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numeric>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/root_net.h"
#include "view/solids.h"
#include "view/wood_grain.h"

namespace beyond {

namespace {

using Bends = std::vector<RootBend>;
constexpr double kBarkAlong = 4.5, kBarkDown = 3.5;  // the place of the curtain's picture with the colour of their bark (wall_roots.cpp)
constexpr int kUpright = 128;                        // a flag: its bark runs up and down, and not from west to east (body_shaders.h)
constexpr double kEdge = 2.4;                        // The edge of the wall is worn: so far before it a root begins to turn, and so far below it it hangs.
constexpr double kBack = 12, kFlare = 8;             // so far behind the edge the trunk stands, and so slowly the ground goes up there
constexpr double kQuarter = 1.5708;                  // of a turn

double mix(double one, double other, double part) { return one + part * (other - one); }
Vector mix(const Vector& one, const Vector& other, double part) { return one + (other - one) * part; }
double softly(double part) { return part * part * (3 - 2 * part); }
Vector vector_of(const WallFrame::Place& place) { return {place.x, place.y, place.z}; }

// What its roots lie on: rows down the wall, and below 0 pixels back from its edge. Behind the foot of the trunk, or north of it, that goes up, as the middle of the trunk does.
class Ground {
public:
    enum Rises : uint8_t { kNowhere, kBehind, kNorth };
    Ground(const WallFrame& frame, Rises rises, double foot)
        : frame_(frame), rises_(rises), foot_(foot), face_(vector_of(frame.way(0, 0, 1))), back_(unit(Vector{-face_.x, -face_.y, 0})), north_(frame.way(1, 0, 0).y < 0 ? 1 : -1) {}
    struct Spot {
        Vector at, out;  // `out`: the way out of it
    };
    Spot at(double along, double down) const {
        const double up = rises_ == kBehind ? -down - kBack : rises_ == kNorth ? (along - foot_) * north_ : -kFlare;  // so far beyond the line where it goes up
        const double aside = std::fabs(rises_ == kBehind ? along - foot_ : down + kBack), rises = 1 - softly(std::clamp((aside - kAsWide) / kBeside, 0.0, 1.0));
        const Spot low = level(along, down);
        if (up <= -kFlare || rises <= 0) return low;
        const Spot here = rises_ == kBehind ? level(along, -kBack) : level(foot_, down), before = rises_ == kBehind ? level(along, -kBack + kFlare) : level(foot_ - north_ * kFlare, down);
        const Vector front = unit(before.at - here.at), above{0, 0, 1};
        const double part = std::min((up + kFlare) / (2 * kFlare), 1.0);
        const Spot high = up >= kFlare ? Spot{here.at + above * up, front} : Spot{around(before.at, here.at, here.at + above * kFlare, part), unit(mix(here.out, front, part))};
        return {mix(low.at, high.at, rises), unit(mix(low.out, high.out, rises))};
    }
    // The place that is so far to the right of the middle of the trunk, as one sees it from its front, and so far up it. Below 0 that is out on the ground before it.
    RootBend beside(double right, double up, double high, double wide) const { return rises_ == kNorth ? RootBend{foot_ + north_ * up, right - kBack, high, wide} : RootBend{foot_ + right, -kBack - up, high, wide}; }
    double north() const { return north_; }  // whether that is further along the wall, or less far
    bool is_mirrored() const { return rises_ == kNorth && north_ < 0; }
    void tell(RootNet& net) const {
        net.fold({-kEdge, kEdge, kQuarter});
        if (rises_ == kBehind) net.fold({-kBack - kFlare, -kBack + kFlare, kQuarter, false, foot_ - kAsWide - kBeside / 2, foot_ + kAsWide + kBeside / 2});
        if (rises_ == kNorth) net.fold({foot_ - kFlare, foot_ + kFlare, kQuarter, true, -kBack - kAsWide - kBeside / 2, -kBack + kAsWide + kBeside / 2});
    }

private:
    static constexpr double kAsWide = 8, kBeside = 6;  // so far to both sides of its middle that goes up, and so far from there it is level again
    static Vector around(const Vector& from, const Vector& corner, const Vector& to, double part) { return mix(mix(from, corner, part), mix(corner, to, part), part); }
    Spot level(double along, double down) const {
        if (down >= kEdge) return {vector_of(frame_.at(along, down, 0)), face_};
        const Vector up{0, 0, 1}, edge = vector_of(frame_.at(along, 0, 0));
        if (down <= -kEdge) return {edge + back_ * -down, up};
        const double part = (down + kEdge) / (2 * kEdge);
        return {around(edge + back_ * kEdge, edge, vector_of(frame_.at(along, kEdge, 0)), part), unit(mix(up, face_, part))};
    }
    const WallFrame& frame_;
    Rises rises_;
    double foot_;
    Vector face_, back_;
    double north_;
};

// Its skin in the room, face by face, until all of it is known
class Skin {
public:
    struct Spot {
        Vector at, out;  // and the way that it faces there
        WoodPlace bark;
        double light;
    };
    struct Face {
        Spot corners[4];  // two from the left to the right, and two on the next ring in the same order
        int on = RootNet::kNone;  // the one on whose side it ends
    };
    static Spot spot_of(const RootNet::Edge& edge, const Ground& ground, int root);
    int add(const RootNet& net, const Ground& ground);  // the number of its first face
    void add(const Face& face) { faces_.push_back(face); }
    Face& at(int number) { return faces_[static_cast<size_t>(number)]; }
    void draw(const WallFrame::Shown& colour, bool fine, std::vector<Corner>& to) const;

private:
    std::vector<Face> faces_;
};

constexpr double kYoung = 1.3;  // so much finer is their bark than that of an old trunk
WoodPlace on_bark(int root, double far, double around) { return {far * kYoung + root * 13, around * kYoung + root * 5 + 8}; }

Skin::Spot Skin::spot_of(const RootNet::Edge& edge, const Ground& ground, int root) {
    const Ground::Spot spot = ground.at(edge.along, edge.down);
    const Vector side = ground.at(edge.along + 0.1 * edge.across, edge.down + 0.1 * edge.below).at - spot.at;
    return {spot.at + spot.out * edge.out, unit(side * 12.0 + spot.out * (0.35 + edge.up * 0.65)), on_bark(root, edge.far, edge.around), (0.55 + 0.4 * edge.up) * (0.15 + 0.85 * edge.open)};
}

int Skin::add(const RootNet& net, const Ground& ground) {
    const int first = static_cast<int>(faces_.size());
    for (const RootNet::Face& face : net.faces()) {
        Face one;
        for (int i = 0; i < 4; i++) one.corners[i] = spot_of(face.edges[i], ground, face.root);
        if (face.on != RootNet::kNone) one.on = first + face.on;
        faces_.push_back(one);
    }
    return first;
}

// What is nearer to the eye comes later, and what ends on the side of another one comes after that.
void Skin::draw(const WallFrame::Shown& colour, bool fine, std::vector<Corner>& to) const {
    std::vector<double> near;
    for (const Face& face : faces_) near.push_back(dot(face.corners[0].at + face.corners[1].at + face.corners[2].at + face.corners[3].at, Modeller::kViewer));
    const std::vector<double> own = near;
    for (size_t i = 0; i < faces_.size(); i++) {
        if (faces_[i].on != RootNet::kNone) near[i] = std::max(own[i], own[static_cast<size_t>(faces_[i].on)] + 1e-4);
    }
    std::vector<size_t> order(faces_.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return near[a] < near[b]; });
    for (const size_t number : order) {
        const Spot(&spots)[4] = faces_[number].corners;
        if (!AllAround::is_on() && !Modeller::shows({spots[0].at, spots[1].at, spots[3].at, spots[2].at}, 0)) continue;
        // Its bark runs along it, as one sees that.
        const Vector run = spots[2].at + spots[3].at - spots[0].at - spots[1].at;
        const int flags = std::fabs(run.x) < std::fabs(run.y * Modeller::kViewer.z - run.z * Modeller::kViewer.y) ? kUpright : 0;
        for (const Spot& spot : spots) {
            to.push_back({static_cast<float>(spot.at.x), static_cast<float>(spot.at.y), static_cast<float>(spot.at.z), body_colour(spot.out.x, spot.out.y, 255 * spot.light, Matter::kRoots + flags), static_cast<float>(colour.u),
                          static_cast<float>(colour.v + Modeller::kPlain)});
        }
        const WoodPlace bark[4] = {spots[0].bark, spots[1].bark, spots[2].bark, spots[3].bark};
        if (fine) WoodGrain::tell(&to[to.size() - 4], bark, false, true);
    }
}

// Close to them there is less light on the ground: a corner of a soft shade, `side` from its middle to where it ends.
void shade(const Ground& ground, double along, double down, double side, double dark, std::vector<Corner>& to) {
    constexpr double kBefore = 0.1;  // pixels from the ground
    const Ground::Spot spot = ground.at(along, down);
    const Vector at = spot.at + spot.out * kBefore;
    to.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(side, 0, 255 * dark, Matter::kShade), 0, 0});
}
// Of a whole root, from one of its bends to the next. The thin ones have none.
void shade_along(const Ground& ground, const Bends& bends, double least, std::vector<Corner>& to) {
    constexpr double kDark = 0.5, kWider = 1.7;  // The outer two fifths of it are soft.
    const auto count = static_cast<int>(bends.size());
    if (std::max_element(bends.begin(), bends.end(), [](const RootBend& a, const RootBend& b) { return a.wide < b.wide; })->wide < least) return;
    for (int i = 0; i + 1 < count; i++) {
        for (const int k : {i, i + 1}) {
            const RootBend here = root_at(bends.data(), count, k), before = root_at(bends.data(), count, std::max(k - 0.1, 0.0)), after = root_at(bends.data(), count, std::min(k + 0.1, count - 1.0));
            const double along = after.along - before.along, down = after.down - before.down, wide = kWider * here.wide / std::max(std::hypot(along, down), 1e-6);
            for (const double side : {-1.0, 1.0}) shade(ground, here.along + down * side * wide, here.down - along * side * wide, side, kDark * std::min(here.high, 1.0), to);
        }
    }
}

// --- The tree --------------------------------------------------------------------------------------------------------

class TreeMaker {
public:
    TreeMaker(const WallFrame& frame, const RootTree& tree)
        : frame_(frame), tree_(tree), is_aside_(frame.side() == WallFrame::kWest || frame.side() == WallFrame::kEast),
          ground_(frame, is_aside_ ? Ground::kNorth : Ground::kBehind, tree.trunk), level_(frame, Ground::kNowhere, tree.trunk), net_(tree.fine), behind_(tree.fine) {
        ground_.tell(net_), level_.tell(behind_);
    }
    void add(std::vector<Corner>& to);

private:
    static constexpr int kNone = RootNet::kNone;
    enum Goal : uint8_t { kSoil, kOverEdge, kCurtain, kStone };
    // One of those that leave the trunk at its foot, and are ridges on it further up
    struct Limb {
        int place;     // which of the five
        double turn;   // to which side of it, in quarters of a turn: 0 before it, 1 to its right
        double clings; // so slowly it is lost further up
        Goal goal = kSoil;
        const RootTree::Curtain* curtain = nullptr;
        int number = kNone;  // in the net
    };
    // Where the skin of two of them meets at the foot, on the ground
    struct Seam {
        double turn, right, up, clings;
    };
    double own(int which) const { return chance(which, tree_.seed, 911) - 0.5; }
    int put(RootNet& net, const Bends& bends, RootNet::End first, RootNet::End last, int from) {
        lying_.push_back({&net == &net_ ? &ground_ : &level_, bends});
        return net.add(bends.data(), static_cast<int>(bends.size()), {first, last, from, kNone, from * 1.7 + 0.4, false});
    }
    bool is_free(double along, double half) const {
        return std::none_of(tree_.kept.begin(), tree_.kept.end(), [&](const RootTree::Kept& one) { return along + half > one.from && along - half < one.to; });
    }
    void find_limbs();
    void find_seams();
    RootBend foot_of(size_t limb) const;
    RootBend stem(const RootTree::Curtain& curtain, double way, int far) const;
    void add_limb(size_t number);
    int add_arm(RootNet& net, Bends bends, RootNet::End first, const RootTree::Curtain& curtain);
    int add_holding(RootNet& net, Bends bends, RootNet::End first);
    void add_lost(RootNet& net, int from, const RootBend& arm, double way);
    void add_small(RootNet& net, int from, const RootBend& begins, double way_along, double way_down, double size);
    void add_trunk(Skin& skin, int first) const;
    void add_shade(std::vector<Corner>& to) const;

    const WallFrame& frame_;
    const RootTree& tree_;
    const bool is_aside_;
    const Ground ground_, level_;
    RootNet net_, behind_;  // Those north of a trunk at the side begin behind it.
    std::vector<Limb> limbs_;  // from its left to its right
    std::vector<Seam> seams_;  // before the first one, between two of them and behind the last one
    struct Lying {
        const Ground* ground;
        Bends bends;
    };
    std::vector<Lying> lying_;  // all of them
};

// In the north one of five goes over the edge if there is room. At a side only three leave the trunk and only the ones that lead to a curtain or a stone go on.
void TreeMaker::find_limbs() {
    constexpr double kFive[] = {-0.96, -0.5, 0, 0.5, 0.96}, kFour[2][5] = {{-0.96, -0.38, 0, 0.38, 0.96}, {-0.96, -0.42, 0.12, 0.72, 0}};
    // The room is at the right of a trunk at the side, and the wall goes on before it.
    const int over = is_aside_ ? 4 : 2;
    const bool goes_over = !is_aside_ && is_free(tree_.trunk, 3);
    for (int i = 0; i < 5; i++) {
        if ((i == over && !goes_over) || (is_aside_ && i == 1)) continue;
        limbs_.push_back({i, (goes_over ? kFive : kFour[is_aside_])[i] + 0.12 * own(20 + i), 4.6 + 3.4 * own(30 + i), i == over ? kOverEdge : kSoil});
    }
    // Of two curtains on one side of it the nearer one has the root that lies nearer to the edge. The other two would lie across each other on all of their way.
    const auto are_two = [&](double way) {
        return std::count_if(tree_.curtains.begin(), tree_.curtains.end(), [&](const RootTree::Curtain& one) { return (one.along + 16 > tree_.trunk) == (way > 0); }) > 1;
    };
    const auto take = [&](double way, Goal goal, const RootTree::Curtain* curtain) {
        constexpr int kPlaces[3][3] = {{0, 1, 0}, {4, 3, 4}, {3, 2, 3}};  // to its left, to its right, and before one at a side
        const int* const places = kPlaces[is_aside_ ? 2 : way > 0] + (!is_aside_ && are_two(way));
        for (const int place : {places[0], places[1]}) {
            for (Limb& limb : limbs_) {
                if (limb.place != place || limb.goal != kSoil) continue;
                limb.goal = goal, limb.curtain = curtain;
                return;
            }
        }
    };
    const auto is_behind = [&](double way) { return is_aside_ && way * ground_.north() > 0; };
    for (const RootTree::Curtain& curtain : tree_.curtains) {
        const double way = curtain.along + 16 > tree_.trunk ? 1 : -1;
        const double behind = std::any_of(tree_.curtains.data(), &curtain, [&](const RootTree::Curtain& nearer) { return (nearer.along + 16 > tree_.trunk) == (way > 0); }) ? 4.4 : 0;
        if (is_behind(way)) add_arm(behind_, {{tree_.trunk + way * 1, -kBack + 3.4 - behind, 2.2, 2.4}, {tree_.trunk + way * 8, -7.4 - behind, 2.7, 2.5}}, RootNet::kWide, curtain);
        else take(way, kCurtain, &curtain);
    }
    if (std::fabs(tree_.holds) > 0) {
        const double way = tree_.holds > 0 ? 1 : -1;
        if (is_behind(way)) add_holding(behind_, {{tree_.trunk + way * 1, -kBack + 3.4, 2.2, 2.4}, {tree_.trunk + way * 8, -7.4, 2.7, 2.5}}, RootNet::kWide);
        else take(way, kStone, nullptr);
    }
}

void TreeMaker::find_seams() {
    const auto seam = [&](double turn, double clings, int which) {
        const double far = 7.9 + 1.3 * own(which), angle = turn * kQuarter;
        return Seam{turn, far * std::sin(angle), -far * std::cos(angle), clings};
    };
    seams_.push_back(seam(-1.2, 3.4, 40));
    for (size_t i = 1; i < limbs_.size(); i++) seams_.push_back(seam((limbs_[i - 1].turn + limbs_[i].turn) / 2, 2.6, 40 + static_cast<int>(i)));
    seams_.push_back(seam(1.2, 3.4, 49));
}

// Where one of them comes out of the trunk: the ring in which the skin of that ends, and its own begins
RootBend TreeMaker::foot_of(size_t limb) const {
    const Seam &one = seams_[limb], &other = seams_[limb + 1];
    const double wide = std::hypot(one.right - other.right, one.up - other.up) / 2, angle = limbs_[limb].turn * kQuarter;
    return ground_.beside((one.right + other.right) / 2 + 0.5 * wide * std::sin(angle), (one.up + other.up) / 2 - 0.5 * wide * std::cos(angle), 1.05 * wide + 0.5, wide);
}

// The thick stems of a curtain a little below the edge, in rows of its picture (wall_roots.cpp), counted from where the tree stands
RootBend TreeMaker::stem(const RootTree::Curtain& curtain, double way, int far) const {
    static constexpr RootBend kStems[] = {{3.9, 3.6, 1.55, 1.7}, {8.05, 3.6, 1.45, 1.8}, {12.2, 3.6, 1.55, 1.62}};
    constexpr double kFlat = 0.5, kBefore = 0.2;  // One at a side is flatter, and all of them are a little before the wall.
    const int number = (way > 0) != curtain.turned ? far : 5 - far;
    RootBend at = kStems[number % 3];
    at.along += number / 3 * 16;
    if (curtain.turned) at.along = 32 - at.along;
    at.along += curtain.along;
    at.high = at.high * (is_aside_ ? kFlat : 1) + kBefore;
    return at;
}

// A thin one that leaves another one and is soon gone in the soil
void TreeMaker::add_small(RootNet& net, int from, const RootBend& begins, double way_along, double way_down, double size) {
    const double bent = own(from * 5 + static_cast<int>(begins.along)) > 0 ? 0.8 : -0.8;
    const auto at = [&](double far, double aside, double high, double wide) { return RootBend{begins.along + size * (way_along * far - way_down * aside * bent), begins.down + size * (way_down * far + way_along * aside * bent), high, wide}; };
    put(net, {at(0, 0, begins.high * 0.7, 1.2), at(3.2, 1.6, 1.4, 1.15), at(6, 2, 1, 1), at(8.6, 0.4, 0.7, 0.8), at(11, -1.6, 0.4, 0.6), at(13.6, -1.4, 0.02, 0.25)}, RootNet::kPoint, RootNet::kPoint, from);
}

// One that has found nothing yet and hangs over the edge, where there is a place for it
void TreeMaker::add_lost(RootNet& net, int from, const RootBend& arm, double way) {
    constexpr double kHalf = 2.4, kFar = 9;
    for (double aside = 0; aside <= kFar; aside += 1.5) {
        for (const double along : {arm.along + way * aside, arm.along - way * aside}) {
            if (!is_free(along + way * 0.6, kHalf)) continue;
            const double low = kRootTreeHangs - 0.4 - 2.2 * (own(static_cast<int>(arm.along)) + 0.5);
            put(net, {{along - way * 2.6, arm.down + 0.4, 1.1, 1.05}, {along - way * 0.7, -2.6, 1.3, 1}, {along + way * 0.7, 0, 1.2, 0.9},
                      {along + way * 0.4, low * 0.4, 0.95, 0.75}, {along - way * 0.7, low * 0.72, 0.75, 0.55}, {along - way * 0.3, low, 0.1, 0.18}}, RootNet::kPoint, RootNet::kPoint, from);
            return;
        }
    }
}

// Along the crown into the stems of a curtain. `bends` are where it leaves the trunk.
int TreeMaker::add_arm(RootNet& net, Bends bends, RootNet::End first, const RootTree::Curtain& curtain) {
    constexpr double kBeside = 5, kBehind = -11.8;  // so far beside a nearer curtain it keeps so far behind the edge
    const RootBend begins = bends.back();
    const double way = curtain.along + 16 > begins.along ? 1 : -1;
    const RootBend near = stem(curtain, way, 0), middle = stem(curtain, way, 2), last = stem(curtain, way, 4);
    const double all = std::fabs(near.along - begins.along);
    // It lies half in the soil, and here and there more than that.
    const size_t left = bends.size();
    Bends goes{{begins.along + way * 0.22 * all, mix(begins.down, -6.4, 0.6) + own(5), 1.8, 2.3}, {begins.along + way * 0.46 * all, -6.6 - 1.4 * own(6), 2.4, 2.25},
               {begins.along + way * 0.74 * all, -4.7 + own(7), 1.7, 2.1}, {near.along + way * 4, -5.4, 2.3, 2.2}, {last.along - way * 7.4, -4.4 + 0.6 * own(9), 2, 2.05},
               {last.along - way * 2.4, -3, 2, 1.9}, {last.along - way * 0.3, -0.2, 1.8, 1.8}, last};
    // Past a nearer curtain it goes behind the one that goes down there, and nothing of it hangs over that.
    bool is_behind = false;
    for (const RootTree::Curtain& other : tree_.curtains) {
        if (way * (curtain.along - other.along) <= 0 || way * (other.along + 16 - begins.along) <= 0) continue;
        is_behind = is_behind || way * (begins.along + way * 0.55 * all - other.along - 16) < 16 + kBeside;
        for (size_t i = 0; i < 3; i++) {
            if (way * (goes[i].along - other.along - 16) < 16 + kBeside) goes[i].down = std::min(goes[i].down, kBehind + own(5 + static_cast<int>(i)));
        }
    }
    bends.insert(bends.end(), goes.begin(), goes.end());
    const int arm = put(net, bends, first, RootNet::kOpen, kNone);
    put(net, {{near.along - way * 5.2, -4.6, 1.5, 1.6}, {near.along - way * 2, -2.8, 2, 1.8}, {near.along - way * 0.2, 0, 1.8, 1.8}, near}, RootNet::kPoint, RootNet::kOpen, arm);
    put(net, {{middle.along - way * 4.6, -4.9, 1.4, 1.5}, {middle.along - way * 1.6, -2.7, 1.8, 1.7}, {middle.along - way * 0.1, 0, 1.7, 1.7}, middle}, RootNet::kPoint, RootNet::kOpen, arm);
    if (is_aside_) return arm;
    if (all > 14) add_small(net, arm, bends[left], way * 0.75, -0.66, 0.9 + 0.3 * own(13));
    if (all > 22 && !is_behind) add_lost(net, arm, root_at(bends.data(), static_cast<int>(bends.size()), static_cast<double>(left) + 1.3), way);
    if (all > 30) add_small(net, arm, bends[left + 2], way * 0.6, -0.8, 0.8 + 0.3 * own(14));
    return arm;
}

// It goes around the last stone at a breach.
int TreeMaker::add_holding(RootNet& net, Bends bends, RootNet::End first) {
    const RootBend begins = bends.back();
    const double stone = tree_.trunk + tree_.holds, way = stone > begins.along ? 1 : -1, all = std::fabs(stone - begins.along);
    const size_t left = bends.size();
    const Bends goes{{begins.along + way * 0.3 * all, mix(begins.down, -6, 0.6) + own(5), 1.7, 2.2}, {begins.along + way * 0.62 * all, -6.2 - own(6), 2.3, 2.1}, {stone - way * 5, -4.8, 2.1, 2}};
    const Bends over{{stone - way * 1.6, -2.8, 2, 1.7}, {stone + way * 0.1, 0.2, 1.7, 1.4}, {stone + way * 0.2, 3.2, 1.2, 1.1}, {stone - way * 0.7, 5.8, 0.8, 0.8}, {stone - way * 0.2, kRootTreeHangs - 0.3, 0.1, 0.25}};
    const Bends stays{{stone + way * 0.6, -3.9, 1.9, 1.7}, {stone + way * 5, -4.4, 1.3, 1.2}, {stone + way * 9, -5.4, 0.1, 0.4}}, &ends = is_free(stone, 2.4) ? over : stays;
    bends.insert(bends.end(), goes.begin(), goes.end());
    bends.insert(bends.end(), ends.begin(), ends.end());
    const int arm = put(net, bends, first, RootNet::kPoint, kNone);
    if (all > 14) add_small(net, arm, bends[left], way * 0.75, -0.66, 0.9 + 0.3 * own(13));
    if (all > 16) add_lost(net, arm, {begins.along + way * 0.5 * all, -5.4, 2, 2}, way);
    return arm;
}

// Where each of the five goes that has no curtain and no stone: so far to the right of the middle of the trunk and up from there, first those of a trunk in the north, which
// has the edge of the wall 12 before it, then those of one at a side, with that edge 12 to its right. The one that goes over it has a way of its own.
constexpr struct {
    double right, up;
} kWays[2][5][3] = {{{{-13.4, -1.6}, {-18, -0.4}, {-23, -2.4}}, {{-9.8, -7.4}, {-13.4, -8}, {-17.6, -7.2}}, {}, {{9.6, -7.6}, {13.8, -7.8}, {17, -8.4}}, {{13, -1.4}, {17.6, -2.6}, {22.4, -1}}},
                    {{{-13.4, -1}, {-18.4, -2.6}, {-23, -1.4}}, {{-9.8, -9.6}, {-11.8, -14.4}, {-15.6, -18}}, {{-1.4, -13}, {-3.6, -17.6}, {-2.6, -22.6}}, {{6.4, -11}, {5.6, -15.6}, {6.8, -20}}, {}}};

void TreeMaker::add_limb(size_t number) {
    Limb& limb = limbs_[number];
    const RootBend foot = foot_of(number);
    const auto& ways = kWays[is_aside_][limb.place];
    const double wide = foot.wide;
    const auto at = [&](int i, double high, double much) {
        const int which = 70 + limb.place * 8 + i * 2;
        return ground_.beside(ways[i].right + 1.4 * i * own(which), ways[i].up + 1.4 * i * own(which + 1), high * wide, much * wide);
    };
    RootBend leaves = at(0, 0.8, 0.88);
    leaves.high = std::min(leaves.high, 2.8), leaves.wide = std::min(leaves.wide, 3.1);  // or it would be a bulb
    if (limb.goal == kCurtain) {
        limb.number = add_arm(net_, {foot, leaves}, RootNet::kOpen, *limb.curtain);
    } else if (limb.goal == kStone) {
        limb.number = add_holding(net_, {foot, leaves}, RootNet::kOpen);
    } else if (limb.goal == kOverEdge) {
        // It forks there, or it would be a claw.
        const RootBend edge = ground_.beside(is_aside_ ? kBack : 0, is_aside_ ? -1 : -kBack, 0, 0);
        const double way = own(18) > 0 ? 1 : -1, low = kRootTreeHangs - 0.4;
        limb.number = put(net_, {foot, {mix(foot.along, edge.along, 0.7) + way * 0.5, 0, 0.62 * wide, 0.7 * wide}, {edge.along + way * 1.5, 2.4, 0.46 * wide, 0.48 * wide},
                                 {edge.along + way * 1.8, 4.6, 0.3 * wide, 0.32 * wide}, {edge.along + way * 1.1, low - 1, 0.1, 0.25}}, RootNet::kOpen, RootNet::kPoint, kNone);
        put(net_, {{edge.along + way * 1.2, 1.2, 0.36 * wide, 0.34 * wide}, {edge.along - way * 0.8, 2.9, 0.34 * wide, 0.32 * wide}, {edge.along - way * 1.9, 5, 0.26 * wide, 0.26 * wide},
                   {edge.along - way * 1.5, low, 0.1, 0.2}}, RootNet::kPoint, RootNet::kPoint, limb.number);
    } else if (is_aside_) {
        // Only the arms that feed the curtain run along the ledge. The rest disappear in the earth right at the foot.
        const RootBend near = at(0, 0.32, 0.74), end = at(1, 0.01, 0.24);
        limb.number = put(net_, {foot, near, {mix(near.along, end.along, 0.26), mix(near.down, end.down, 0.26), end.high, end.wide}}, RootNet::kOpen, RootNet::kPoint, kNone);
    } else {
        limb.number = put(net_, {foot, at(0, 0.7, 0.8), at(1, 0.36, 0.6), at(2, 0.02, 0.3)}, RootNet::kOpen, RootNet::kPoint, kNone);
    }
}

// The trunk itself: from its top down to the foot of each of them, where its own skin begins. `first` is the number of the first face of those.
void TreeMaker::add_trunk(Skin& skin, int first) const {
    constexpr double kLeans = 7, kRound = 6.4, kThinner = 0.8, kSides = 1.2;  // The last seams are so far to its sides.
    std::vector<double> ups = tree_.fine ? std::vector<double>{17, 10.6, 6.2, 3, 0} : std::vector<double>{13, 4.6, 0};
    for (const double step = tree_.fine ? 15 : 50; ups.front() < tree_.high - 0.1;) ups.insert(ups.begin(), std::min(ups.front() + step, tree_.high));
    const std::vector<double> sides = tree_.fine ? std::vector<double>{-1, -0.6, 0, 0.6, 1} : std::vector<double>{-1, 0, 1};
    const double mirrored = ground_.is_mirrored() ? -1 : 1;
    // Its back is like its front.
    const Vector middle = level_.at(tree_.trunk, -kBack).at, north = unit(level_.at(tree_.trunk + ground_.north(), -kBack).at - middle);
    const auto behind = [&](Skin::Spot spot) {
        spot.at = spot.at + north * (2 * std::max(dot(middle - spot.at, north), 0.0)), spot.out = spot.out - north * (2 * dot(spot.out, north));
        return spot;
    };
    for (size_t number = 0; number < limbs_.size(); number++) {
        const Limb& limb = limbs_[number];
        const Seam &one = seams_[mirrored > 0 ? number : number + 1], &other = seams_[mirrored > 0 ? number + 1 : number];
        const RootBend foot = foot_of(number);
        std::vector<Ground::Spot> spots;
        const auto columns = sides.size();
        for (const double up : ups) {
            const double far = up / tree_.high, round = kRound * mix(1, kThinner, far) * (1 + 0.05 * std::sin(up * 0.21 + 6 * own(2)));
            const double leans = (is_aside_ ? 2.4 : kLeans) * own(0) * std::sin(far * 2.4), twist = 0.5 * own(1) * far;
            for (const double side : sides) {
                const double ridge = 1 - std::pow(std::fabs(side), 1.5), here_turned = mix(one.turn, other.turn, (side + 1) / 2) / kSides, turn = here_turned + twist * (1 - here_turned * here_turned);
                const double radius = round * mix(mix(0.86, 0.95, far), mix(1.12, 1.04, far), ridge), angle = turn * kQuarter;
                const double clings = side < 0 ? mix(limb.clings, one.clings, -side) : mix(limb.clings, other.clings, side), low = std::exp(-up / clings);
                // Its foot is the first ring of that root: from one seam over its back to the other one.
                const RootBend seam = ground_.beside(side < 0 ? one.right : other.right, side < 0 ? one.up : other.up, 0, 0);
                const RootBend here = ground_.beside(radius * std::sin(angle) + leans, up, 0, 0);
                const double part = std::fabs(side), high = part <= 0.6 ? mix(1, 0.8, part / 0.6) : 2 * (1 - part);
                const double along = mix(here.along, mix(foot.along, seam.along, part), low), down = mix(here.down, mix(foot.down, seam.down, part), low);
                const double out = mix(std::max(radius * std::cos(angle), 0.0), foot.high * (tree_.fine ? high : 1 - part), low);
                const Ground::Spot on = ground_.at(along, down);
                spots.push_back({on.at + on.out * out, on.out});
            }
        }
        const auto at = [&](size_t row, size_t column) -> const Ground::Spot& { return spots[row * columns + column]; };
        std::vector<Skin::Spot> skins;
        double run = 0;
        for (size_t row = 0; row < ups.size(); row++) {
            if (row > 0) run += length(at(row, columns / 2).at - at(row - 1, columns / 2).at);
            double around = 0;
            for (size_t column = 1; column <= columns / 2; column++) around -= length(at(row, column).at - at(row, column - 1).at);
            for (size_t column = 0; column < columns; column++) {
                if (column > 0) around += length(at(row, column).at - at(row, column - 1).at);
                const Vector across = at(row, std::min(column + 1, columns - 1)).at - at(row, column > 0 ? column - 1 : 0).at;
                const Vector down = at(std::min(row + 1, ups.size() - 1), column).at - at(row > 0 ? row - 1 : 0, column).at;
                Vector out = unit(cross(down, across));
                if (dot(out, at(row, column).out) < 0) out = out * -1.0;
                const double side = sides[column], up = std::sqrt(1 - side * side);
                skins.push_back({at(row, column).at, out, on_bark(limb.number, run, around), 0.5 + 0.45 * up});
            }
        }
        // The bark of the root goes on with that of the trunk.
        for (Skin::Spot& spot : skins) spot.bark.along += 64 * 4 - run * kYoung;
        const size_t foot_row = (ups.size() - 1) * columns;
        const std::vector<RootNet::Face>& faces = net_.faces();
        for (size_t i = 0; i < faces.size(); i++) {
            if (faces[i].root != limb.number) continue;
            for (int k = 0; k < 4; k++) {
                const RootNet::Edge& edge = faces[i].edges[k];
                Skin::Spot& corner = skin.at(first + static_cast<int>(i)).corners[k];
                corner.bark.along += 64 * 4;
                if (edge.far > 1e-6) continue;
                const double side = std::copysign(std::hypot(edge.across, edge.below), edge.around);
                size_t column = 0;
                while (column + 1 < columns && std::fabs(sides[column + 1] - side) < std::fabs(sides[column] - side)) column++;
                corner = skins[foot_row + column];
            }
        }
        for (size_t row = 0; row + 1 < ups.size(); row++) {
            for (size_t column = 0; column + 1 < columns; column++) {
                const size_t from = row * columns + column;
                skin.add({{skins[from], skins[from + 1], skins[from + columns], skins[from + columns + 1]}});
                if (is_aside_ && AllAround::is_on()) skin.add({{behind(skins[from + 1]), behind(skins[from]), behind(skins[from + columns + 1]), behind(skins[from + columns])}});
            }
        }
    }
}

void TreeMaker::add_shade(std::vector<Corner>& to) const {
    // A ring around the trunk, as far as the crown goes. What would be inside of that lies below it.
    constexpr int kAround = 8;
    const RootBend foot = ground_.beside(0, 0, 0, 0);
    for (int i = 0; i < kAround; i++) {
        for (const auto& [far, part] : {std::pair{4.0, i}, {4.0, i + 1}, {16.0, i}, {16.0, i + 1}}) {
            const double turn = 4 * kQuarter * part / kAround;
            shade(level_, foot.along + far * std::cos(turn), std::min(foot.down + far * std::sin(turn), -kEdge), far > 4 ? 1 : 0.2, 0.55, to);
        }
    }
    for (const Lying& lying : lying_) shade_along(*lying.ground, lying.bends, tree_.fine ? 0.9 : 1.8, to);
}

void TreeMaker::add(std::vector<Corner>& to) {
    find_limbs();
    find_seams();
    for (size_t i = 0; i < limbs_.size(); i++) add_limb(i);
    net_.build(), behind_.build();
    add_shade(to);
    Skin skin;
    skin.add(behind_, level_);
    add_trunk(skin, skin.add(net_, ground_));
    skin.draw(tree_.curtains.empty() ? frame_.shown(kBarkAlong, kBarkDown) : frame_.shown(tree_.curtains[0].along + kBarkAlong, kBarkDown), tree_.fine, to);
}

}  // namespace

void add_root_tree(const WallFrame& frame, const RootTree& tree, std::vector<Corner>& to) { TreeMaker(frame, tree).add(to); }

void add_joint_root(const WallFrame& frame, const JointRoot& root, std::vector<Corner>& to) {
    const double along = root.to_along - root.along, down = root.to_down - root.down, size = std::max(std::hypot(along, down), 1.0);
    const auto own = [&](int which) { return chance(which, root.seed, 913) - 0.5; };
    // So far on its way, and so far to the side of it
    const auto at = [&](double far, double aside, double high, double wide) { return RootBend{root.along + along * far - down / size * aside, root.down + down * far + along / size * aside, high, wide}; };
    const double winds = 0.075 * size * (own(0) > 0 ? 1 : -1);
    const Bends bends{at(0, 0, 0.2, 0.9), at(0.2, -winds * (0.8 + own(1)), 1.5, 1.45), at(0.52, winds * (1 + own(2)), 1.7, 1.55), at(0.82, -winds * (0.5 + own(3)), 1.3, 1.25), at(1, 0, 0.2, 0.8)};
    const Ground ground(frame, Ground::kNowhere, 0);
    RootNet net(root.fine);
    const int main = net.add(bends.data(), static_cast<int>(bends.size()), {RootNet::kWide, RootNet::kWide, RootNet::kNone, RootNet::kNone, own(4) * 6, true});
    // A thin one leaves it and hangs down.
    const RootBend begins = root_at(bends.data(), static_cast<int>(bends.size()), 1.7 + 0.6 * own(5));
    const double way = along < 0 ? -1 : 1;
    const Bends thin{{begins.along, begins.down, 0.8, 0.75}, {begins.along + way * 1.8, begins.down + 3, 1, 0.75}, {begins.along + way * 1.1, begins.down + 5.8, 0.7, 0.6},
                     {begins.along + way * 2, begins.down + 8.4, 0.05, 0.2}};
    net.add(thin.data(), static_cast<int>(thin.size()), {RootNet::kPoint, RootNet::kPoint, main, RootNet::kNone, 1, false});
    shade_along(ground, bends, 0, to);
    net.build();
    Skin skin;
    skin.add(net, ground);
    skin.draw(frame.shown(kBarkAlong, kBarkDown), root.fine, to);
}

}  // namespace beyond
