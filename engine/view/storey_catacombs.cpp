#include "view/storey_catacombs.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/corner_light.h"
#include "view/hall.h"
#include "view/paint_box.h"
#include "view/skull_form.h"
#include "view/solids.h"
#include "view/storey_mason.h"
#include "view/vector.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

constexpr double kFirst = 0.4 - UpperStorey::kBehind;  // the lowest shelf begins so far behind the crown of the wall below,
constexpr double kLift = 1.2;                          // and lies so much over it
constexpr double kDeep = 6, kTall = 11, kSmaller = 0.92, kDarker = 0.80;
constexpr double kPitch = 10.6, kHead = 4.1;           // from one head to the next, and half as wide as one is
constexpr double kPost = 4.7, kInCorner = 7;           // half as wide is a stone that carries the shelves, and so wide one in a corner,
constexpr double kFromPost = 76;                       // and about so far from one to the next
constexpr double kWornOff = 1.1;                       // so much of its edge is gone at most
constexpr double kUp = 0.54, kUpAside = 0.72;          // so far a head leans back and looks up, and one at a side, where the next one would hide its face
constexpr double kToSouth = 0.65;                      // which also turns so far to where one sees it from
constexpr double kBlock = 16;                          // of a shelf, as long as those of the wall below

constexpr double kPi = 3.14159265358979;

double mix(double a, double b, double part) { return a + (b - a) * part; }
// Whether a lamp hangs on this wall. Its place is that of its picture, so far from the line of the wall at most (lay_bays).
bool is_lamp_of(const UpperStorey::Run& run, const UpperStorey::Mark& mark) {
    constexpr double kHangs = 30;
    return mark.what == UpperStorey::Mark::kLamp && mark.side == run.side && std::fabs(mark.across - run.at) < kHangs && mark.at > run.from && mark.at < run.to;
}
double thickness(const CatacombRow& row) { return 3.4 * row.size + 0.7; }  // of its shelf
// An eye that goes around (AllAround) stands below the shelves. The dark behind their fronts ended at one height with these, and there it was a line thinner than a pixel, which came and went.
// So for that eye it goes on so far below them, further in the lighter qualities, which have fewer pixels for it.
constexpr double kBelow = 0.3, kBelowThere = 0.5;
// All rows step back along one slope, on which the face of a post lies: how far back that is at a height, and how large everything there is.
double back_at(double up) { return kFirst + (up - kLift) * (kDeep / kTall); }
double size_at(double up) { return 1 - (up - kLift) * ((1 - kSmaller) / kTall); }

enum Asks : int { kLuck = 31, kTurned = 77, kLeans = 57, kBig = 13, kNods = 51, kPale = 91, kRagged = 5, kTone = 9, kMoved = 63, kHewn = 101, kFull = 141, kPile = 142, kRolled = 143, kAlong = 144, kFurther = 145, kLarge = 146, kFallen = 147, kLighter = 148, kToWhere = 149, kReaches = 150 };

}  // namespace

// One piece of it
class Shelves {
public:
    using Paint = Modeller::Paint;
    using Run = UpperStorey::Run;

    Shelves(const Catacombs& all, size_t which, std::vector<Corner>& to)
        : all_(all), which_(which), site_(all.site_), part_(all.parts_[which]), run_(part_.run), crown_(site_.walls.base() + site_.walls.high()), number_(all.room_ * 7 + part_.number), last_(site_.fine ? CatacombRow::kRows : CatacombRow::kFewer), to_(to), stone_{paint(0), paint(2), paint(3), paint(4)}, hewn_{rough(2), rough(3)}, pale_(rough(4)), lit_(painted(PaintBox::kLinen, Matter::kStone)),
          bone_(painted(PaintBox::kPaper, Matter::kBone)), hollow_(painted(PaintBox::kBlack, Matter::kShade)),
          has_posts_(run_.side == WallFrame::kNorth), is_loose_(!site_.is_dark && run_.side != WallFrame::kNorth), starts_(part_.begins ? run_.begins > 0 || part_.is_pier : has_posts_), stops_(part_.ends && has_posts_ && (run_.ends > 0 || part_.is_pier)), goes_on_(!has_posts_ && !part_.ends) {}
    // The lowest shelf goes on below the posts. Of these the first one comes before all that it carries, and the last one after it: nobody sees behind them.
    void build() const {
        end_in_the_dark(CatacombRow::number(last_));
        shelf(CatacombRow::number(0), 0, 1);
        if (starts_) post(false);
        for (int which = last_; which >= 0; which--) build(which);
        if (stops_) post(true);
        if (is_loose_ && part_.ends) lose_the_light();
    }

private:
    Paint paint(int tone) const { return wall_paint(site_.kind, tone); }
    Paint rough(int tone) const { return painted(PaintBox::of_wall(site_.kind, tone), Matter::kStone); }

    // Along the wall as the room counts it, behind its face, and up from the crown
    Vector place(double along, double back, double up) const {
        const double z = crown_ + up;
        if (run_.side == WallFrame::kNorth) return {along, run_.at - back, z};
        return {run_.side == WallFrame::kWest ? run_.at - back : run_.at + back, along, z};
    }
    // The way of something that looks along the wall, out of it, and up
    Vector way(double along, double out, double up) const {
        if (run_.side == WallFrame::kNorth) return {along, out, up};
        return {run_.side == WallFrame::kWest ? out : -out, along, up};
    }
    double right() const { return run_.side == WallFrame::kWest ? -1 : 1; }  // which way that is for whoever stands before it
    // How near a lamp of the wall below is, from 0 to 1. A dark room shows less of all that is painted the higher it lies, and least of what looks out (shown_high). But the drawing
    // has its lightest strip right there, so beside a lamp the stones of the ledge are the palest, and even their worn edge looks up. Then they have the light of the course below.
    double beside_a_lamp(double along) const {
        constexpr double kNear = 22, kFar = 80;
        double most = 0;
        for (const UpperStorey::Mark& mark : site_.marks) {
            if (!is_lamp_of(run_, mark)) continue;
            most = std::max(most, 1 - eased(std::clamp((std::fabs(along - mark.at) - kNear) / (kFar - kNear), 0.0, 1.0)));
        }
        return most;
    }
    // From where to where a post stands along the wall, at this height: around the place where one part ends and the next one begins, or in a corner, up to the line in
    // which two walls meet. There it leans on that of the other wall.
    struct Stretch {
        double from, to;
    };
    Stretch post_at(double up, bool is_last) const {
        const double size = size_at(up), back = back_at(up);
        if (!(is_last ? part_.ends : part_.begins)) return is_last ? Stretch{part_.to - kPost * size, part_.to + kPost * size} : Stretch{part_.from - kPost * size, part_.from + kPost * size};
        return is_last ? Stretch{run_.to + run_.ends * back - kInCorner * size, run_.to + run_.ends * back} : Stretch{run_.from - run_.begins * back, run_.from - run_.begins * back + kInCorner * size};
    }
    // Where something begins and ends that lies so far back at this height: a little inside of the post, whose edge is worn, or in the line between two walls. What comes
    // before a post ends behind it.
    double begin(double back, double up) const { return starts_ && up > kLift ? post_at(up, false).to - kWornOff * size_at(up) : wall_begin(back); }
    double wall_begin(double back) const { return part_.begins ? run_.from - run_.begins * back : part_.from; }
    double end(double back) const { return part_.ends ? run_.to + run_.ends * back : part_.to; }

    void corner(const Vector& at, const Vector& facing, double light, const Paint& paint) const {
        Vector way = facing;
        if (way.z < 0) way = unit({way.x, way.y, 0});  // no corner knows a way down (body_shaders.h)
        to_.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(way.x, way.y, 255 * std::clamp(light * paint.light, 0.0, 1.0), paint.matter | paint.flags),
                       static_cast<float>(paint.column), static_cast<float>(paint.row + Modeller::kPlain)});
    }
    struct Spot {
        double along, back, up, light;
    };
    struct Turned {
        Spot at;
        Vector way;
    };
    // Its upper two corners in the order in which the room counts them, and then the lower two. Where the end of a wall has cut off all of it there is none.
    void face(const Spot& a, const Spot& b, const Spot& c, const Spot& d, const Vector& facing, const Paint& paint) const { face(a, b, c, d, facing, facing, paint); }
    void face(const Spot& a, const Spot& b, const Spot& c, const Spot& d, const Vector& first, const Vector& second, const Paint& paint) const {  // whose two ends look different ways
        face({{a, first}, {b, second}, {c, first}, {d, second}}, paint);
    }
    void face(const Turned (&corners)[4], const Paint& paint) const {
        constexpr double kLeast = 1e-3;
        const auto at = [&](int i) { return place(corners[i].at.along, corners[i].at.back, corners[i].at.up); };
        if (length(cross(at(3) - at(0), at(2) - at(1))) < kLeast) return;
        for (int i = 0; i < 4; i++) corner(at(i), corners[i].way, corners[i].at.light, paint);
    }

    void build(int which) const;
    void fill(int which, bool only_last) const;
    void shelf(const CatacombRow& row, int which, double light) const;
    void end_in_the_dark(const CatacombRow& row) const;
    void lose_the_light() const;
    void back_wall(const CatacombRow& row, const CatacombRow& next, double light) const;
    void post(bool is_last) const;
    void lay(double middle, int place, const CatacombRow& row, int which, double light) const;
    SkullForm::Detail detail_of(int which) const;
    void lay_loosely(double middle, int which_of, bool is_last, const CatacombRow& row, int which, double light) const;
    // How one head differs from all the others
    struct Manner {
        double back = 0, lean = 0, size = 1, up = 0;
    };
    void head(double middle, int place, const CatacombRow& row, int which, double light, const Manner& manner) const;
    void bones(double middle, int place, const CatacombRow& row, int which, double light) const;
    int key(int which) const { return number_ * 16 + which; }
    static double light_of(int which) { return std::pow(kDarker, which); }

    const Catacombs& all_;
    const size_t which_;
    const StoreySite& site_;
    const Catacombs::Part& part_;
    const Run& run_;
    const double crown_;       // of the wall below
    const int number_, last_;  // over the last row there is only a shelf
    std::vector<Corner>& to_;
    const Paint stone_[4];  // from the dark of the joints to a worn edge, and the pale one of the ledge
    const Paint hewn_[2];   // as rough as stone is, however smooth the wall
    const Paint pale_;      // the same of the ledge in a room with light of its own. In the dark one sees no more of it than its edge
    const Paint lit_;       // and the palest one, beside a lamp in the dark
    const Paint bone_, hollow_;
    // Whether posts stand along this wall, and one where this piece begins and where it ends. At the sides one would see them from above and take them for planks that lie
    // across the shelves: there these go on without any, up to the corner.
    const bool has_posts_;
    const bool is_loose_;  // at the sides of a room with light of its own the heads do not stand in a row, but as somebody has left them
    const bool starts_, stops_;
    const bool goes_on_;  // at a side into the next piece
};

// Blocks beside each other, in every second row over the joints of the one below. Somebody has cut them by hand, and no two are alike: what one could touch of them is worn round.
// The lowest ones are the ledge of the wall, the lightest strip of it in the game's drawing.
void Shelves::shelf(const CatacombRow& row, int which, double light) const {
    constexpr double kJoint = 0.16, kWorn = 0.9, kRound = 1.6, kFalls = 0.5;
    constexpr double kFaces = 0.2;  // so little the front of the ledge looks out beside a lamp
    constexpr int kSeenWell = 3;  // Of those further up nobody sees more than a level top and a front.
    // In the smallest picture nobody makes out single blocks over the ledge: there they are twice as long, and no dark lies between them.
    const bool is_plain = !site_.fine && which > 0;
    const double thick = thickness(row), back = row.front + row.deep() + 1.1, wide = kBlock * mix(1, row.size, 0.4) * (is_plain ? 2 : 1), moved = which % 2 ? wide / 2 : 0, joint = is_plain ? 0 : kJoint;
    const Vector front = way(0, which > 0 ? 1 : 0.8, which > 0 ? 0 : 0.6), up{0, 0, 1};
    const auto inside_of = [&](double along, double at) {  // this piece of the wall
        const double least = begin(at, row.foot);
        return std::clamp(along, least, std::max(least, end(at)));
    };
    constexpr double kAll = 1e6;
    // The dark of the joints. It lies further back, so beside the middle of the picture it would look out over the last block of the piece before: it begins a little later than
    // the blocks do, and that of the piece before goes on for as long.
    const auto dark = [&](double at, double height, double shade) {
        constexpr double kLater = 0.25;
        std::pair<Spot, Spot> ends{{inside_of(-kAll, at), at, height, shade}, {inside_of(kAll, at), at, height, shade}};
        if (!part_.begins && (!starts_ || which == 0)) ends.first.along += kLater;
        if (!part_.ends) ends.second.along += kLater;
        return ends;
    };
    const double below = which == 0 || !AllAround::is_on() ? 0 : site_.fine ? kBelow : kBelowThere;
    if (!is_plain || below > 0) {
        const double inside = row.front + 0.7;
        const auto [joint_west, joint_east] = dark(inside, row.foot - (is_plain ? thick - below : 0.6), 0.6 * light);
        const auto [deep_west, deep_east] = dark(inside, row.foot - thick - below, 0.4 * light);
        const auto [rear_west, rear_east] = dark(back, row.foot, 0.2 * light);  // at the foot of the wall behind it: nobody looks out between them
        if (!is_plain) face(rear_west, rear_east, joint_west, joint_east, up, stone_[0]);
        face(joint_west, joint_east, deep_west, deep_east, front, stone_[0]);
    }
    const double first = std::min(begin(row.front, row.foot), begin(back, row.foot)), last = std::max(end(row.front), end(back));
    const Paint &face_of_it = stone_[which > 0 ? 1 : 3], &edge_of_it = stone_[which > 0 ? 2 : 3];
    for (int i = static_cast<int>(std::floor((first - moved) / wide)); i * wide + moved < last; i++) {
        const double west = i * wide + moved + joint, east = (i + 1) * wide + moved - joint, middle = (west + east) / 2;
        const auto dice = [&](int about) { return chance(i, which, kRagged + number_ + about * 1000) - 0.5; };
        // Where heads are missing one sees all of a shelf: there its blocks are not equally deep, or the dark behind them would be a straight line, and they would be planks. Without
        // that dark they all reach the wall behind them.
        const double ragged = is_loose_ ? 1 : 0, out = row.front + dice(0) * (which > 0 ? 0.7 + 1.1 * ragged : 0.5), rear = back - (is_plain ? 0 : 0.6 * ragged * (dice(1) + 0.5)), turned = 0.6 * dice(2) / wide;
        if (std::min(east, last) - std::max(west, first) < (is_plain ? 0.05 : 0.4)) continue;  // The rest of one is left to the dark, where there is any.
        const double own = light * (0.84 + 0.20 * chance(i, which, kTone + number_));
        const bool is_ledge = which == 0 && has_posts_;
        const double by_lamp = is_ledge && site_.is_dark ? beside_a_lamp(middle) : 0;
        const Paint& top_of_it = by_lamp > 0.7 ? lit_ : by_lamp > 0.3 || (which == 0 && !site_.is_dark) ? pale_ : hewn_[dice(3) > 0 || by_lamp > 0.1];
        const Paint &edge_there = by_lamp > 0.7 ? lit_ : edge_of_it, &front_there = by_lamp > 0.7 ? lit_ : face_of_it;
        // Most of what is level lies in the shade of the heads and of the next shelf.
        enum Level { kRear, kNear, kEdge, kFoot };
        constexpr double kLight[] = {0.34, 0.92, 1.1, 0.66};
        const auto at = [&](double along, bool is_worn, int level) {
            const double gone = is_worn ? kFalls : 0, ahead = out + turned * (along - middle) + (level > kRear ? gone : 0);
            const double behind = level == kRear ? rear : level == kNear ? ahead + kWorn : ahead, height = row.foot - (level == kFoot ? thick : gone + (level == kEdge ? 0.8 * kWorn : 0));
            const double aside = is_worn ? (along < middle ? -0.6 : 0.6) : 0;
            constexpr double kOut[] = {0, 0.3, 0.8, 1}, kUpwards[] = {1, 1, 0.7, 0.15};
            constexpr double kOutThere[] = {0, 0.1, 0.2, kFaces};
            const double lit = by_lamp > 0 ? beside_a_lamp(along) : 0;
            return Turned{{inside_of(along, behind), behind, height, (is_worn ? 0.70 : 1) * kLight[level] * own}, unit(way(aside, mix(kOut[level], kOutThere[level], lit), mix(kUpwards[level], 1, lit)))};
        };
        if (!site_.fine || which >= kSeenWell) {
            const auto level = [&](double along, double behind, double height, double shade) { return Spot{inside_of(along, behind), behind, height, shade * own}; };
            const double near = out + (site_.fine ? 0.65 : 0), low = row.foot - (site_.fine ? 0.65 : 0);
            const Vector front_looks = by_lamp > 0 ? unit(way(0, mix(0.8, kFaces, by_lamp), mix(0.6, 1, by_lamp))) : front;
            face(level(west, rear, row.foot, 0.34), level(east, rear, row.foot, 0.34), level(west, near, row.foot, 0.92), level(east, near, row.foot, 0.92), up, top_of_it);
            if (site_.fine) face(level(west, near, row.foot, 1.1), level(east, near, row.foot, 1.1), level(west, out, low, 1), level(east, out, low, 1), way(0, 0.707, 0.707), edge_of_it);
            face(level(west, out, low, 1), level(east, out, low, 1), level(west, out, row.foot - thick, 0.66), level(east, out, row.foot - thick, 0.66), front_looks, front_there);
            continue;
        }
        const double places[] = {west, west + kRound, east - kRound, east};
        for (int level = kRear; level < kFoot; level++) {
            for (int k = 0; k < 3; k++) {
                const bool first_is_worn = k == 0, second_is_worn = k == 2;
                face({at(places[k], first_is_worn, level), at(places[k + 1], second_is_worn, level), at(places[k], first_is_worn, level + 1), at(places[k + 1], second_is_worn, level + 1)},
                     level == kRear ? top_of_it : level == kNear ? edge_there : front_there);
            }
        }
    }
}

// Over the last shelf the wall goes on up into the dark, and then nothing is to be seen any more.
void Shelves::end_in_the_dark(const CatacombRow& row) const {
    const double top = UpperStorey::kHigh - crown_, back = row.front + 0.7, fades = std::min(row.foot + (site_.fine ? 2.4 : 1.2) * row.tall(), top), light = 0.42 * light_of(last_);
    const auto from_to = [&](double low, double high, double below, double above) {
        face({wall_begin(back), back, high, above}, {end(back), back, high, above}, {wall_begin(back), back, low, below}, {end(back), back, low, below}, way(0, 1, 0), stone_[1]);
    };
    from_to(fades, top, 0, 0);
    from_to(row.foot, fades, light, 0);
}

// In a room with light of its own one sees both sides at once, and as many heads as a lamp finds in the dark one after the other would be a wallpaper there, louder than the room.
// So hardly any of its light gets up there. This lies over all rows of such a wall and swallows more of them from one to the next: the lowest two are seen, the third is a hint, and
// over that it still catches an edge or a socket here and there, for it does not reach equally high everywhere.
void Shelves::lose_the_light() const {
    constexpr double kLeft[] = {1, 0.75, 0.62, 0.34, 0.1, 0};  // so much is left at the foot of each row. All of the ledge below the lowest one has the light of the wall.
    constexpr double kWide = 22, kUneven = 0.9;
    constexpr double kGoesOn = 26;  // Where a wall ends in the south one sees the ends of its shelves like steps, and they reach over that line. So far behind it this has faded,
                                    // and so far before a corner that stands out it begins to: the heads around that are seen as in the north.
    constexpr Vector kAll{0, 0, 1}, kNothing{0, 1, 0};
    const int wide = std::max(static_cast<int>(std::lround((run_.to - run_.from) / kWide)), 1), count = run_.ends == 0 ? wide + 1 : wide;
    const auto spot = [&](int column, int which) {
        const bool is_top = which > last_;
        const CatacombRow row = CatacombRow::number(std::min(which, last_));
        const double from = run_.from - run_.begins * row.front, to = std::max(run_.to + run_.ends * row.front, from), at = std::clamp(which + kUneven * (chance(column, number_, kReaches) - 0.5), 0.0, 5.0);
        const double along = column > wide ? to + kGoesOn : mix(from, to, static_cast<double>(column) / wide), swallows = run_.ends < 0 ? std::min((to - along) / kGoesOn, 1.0) : 1;
        const int below = std::min(static_cast<int>(at), 4);
        const double left = which == 0 ? 1 : is_top ? 0 : mix(kLeft[below], kLeft[below + 1], at - below);
        return Spot{along, row.front, is_top ? UpperStorey::kHigh - crown_ : row.foot, swallows * (1 - left)};
    };
    for (int which = last_; which >= 0; which--) {
        for (int i = 0; i < count; i++) face(spot(i, which + 1), spot(i + 1, which + 1), spot(i, which), spot(i + 1, which), kAll, i < wide ? kAll : kNothing, hollow_);
    }
}

// Between a shelf and the one above it, behind the heads. At a side one looks into every one of these gaps from above, and with nothing but black in them the shelves would be boards.
void Shelves::back_wall(const CatacombRow& row, const CatacombRow& next, double light) const {
    const double back = next.front + 1.1, top = next.foot - thickness(next);
    const double from = starts_ ? post_at(row.foot, false).to : wall_begin(back);
    face({starts_ ? post_at(top, false).to : from, back, top, 0.12 * light}, {end(back), back, top, 0.12 * light}, {from, back, row.foot, 0.7 * light}, {end(back), back, row.foot, 0.7 * light}, way(0, 1, 0), stone_[has_posts_ ? 0 : 1]);
}

// Stones upon each other that lean back as the rows do, one for each, from the lowest shelf up into the dark. Somebody has hewn them by hand: each is broad in front and falls away
// to both sides, and none is quite as wide as the next or lies right over it. Where two meet they are worn away, and one sees that it is dark behind them.
void Shelves::post(bool is_last) const {
    constexpr double kJoint = 0.18, kWorn = 1.1, kFallsBack = 0.8, kMoves = 0.9;
    const bool in_corner = is_last ? part_.ends : part_.begins, is_free = in_corner && part_.is_pier;
    const int own = static_cast<int>(std::lround(is_last ? part_.to : part_.from));
    const Vector front = way(0, kTall / std::hypot(kTall, kDeep), kDeep / std::hypot(kTall, kDeep));
    // Whether one sees its side there: not in the line between two walls
    const bool shows[] = {!in_corner || is_last || is_free, !in_corner || !is_last || is_free};
    struct Level {
        Spot edge[2], face[2];
    };
    // Of the stone with this number, `less` smaller all around than it is. In a corner it leans on that of the other wall, in the line between both.
    const auto level = [&](double up, int number, double light, double less) {
        const Stretch wide = post_at(up, is_last);
        const double size = size_at(up), stands = in_corner ? 0 : kMoves * (chance(own, number_ * 16 + number, kMoved + 3) - 0.5), back = back_at(up) + size * (stands + less);
        Level at;
        for (int i = 0; i < 2; i++) {
            if (!shows[i]) {
                at.edge[i] = at.face[i] = {i ? run_.to + run_.ends * back : run_.from - run_.begins * back, back, up, light};
                continue;
            }
            const auto dice = [&](int about) { return size * chance(own * 2 + i, number_ * 16 + number, kHewn + about); };
            const double end = i ? wide.to : wide.from, inward = i ? -1 : 1, chipped = kWornOff * dice(0) + less * size, falls = 1.3 * size + 1.5 * dice(1);
            at.edge[i] = {end + inward * chipped, back + 0.75 * falls, up, 0.8 * light}, at.face[i] = {end + inward * (chipped + falls), back + 0.5 * dice(2), up, light};
        }
        return at;
    };
    // Its front from one height to another, with both edges
    const auto across = [&](const Level& over, const Level& below, double tilts_over, double tilts_below, const Paint& paint) {
        const auto turned = [&](const Spot& at, double aside, double tilts) { return Turned{at, unit(front + way(aside, 0, std::max(tilts, -front.z)))}; };
        for (int i = 0; i < 2; i++) {
            const double side = i ? 0.9 : -0.9;
            if (shows[i]) face({turned(over.edge[i], side, tilts_over), turned(over.face[i], side / 3, tilts_over), turned(below.edge[i], side, tilts_below), turned(below.face[i], side / 3, tilts_below)}, paint);
        }
        const double aside[] = {shows[0] ? -0.3 : 0, shows[1] ? 0.3 : 0};
        face({turned(over.face[0], aside[0], tilts_over), turned(over.face[1], aside[1], tilts_over), turned(below.face[0], aside[0], tilts_below), turned(below.face[1], aside[1], tilts_below)}, paint);
    };
    // Behind all of them, and further in than any edge of one however much of that is gone: there the dark lies that one sees in the joints, and both sides begin.
    struct Ends {
        Spot west, east;
    };
    const auto behind_them = [&](double up, double light) {
        constexpr double kFurther = kFallsBack + 0.1;
        const Stretch wide = post_at(up, is_last);
        const double size = size_at(up), back = back_at(up) + size * (kMoves / 2 + kFurther), in = size * (kWornOff + kFurther);
        return Ends{{shows[0] ? wide.from + in : run_.from - run_.begins * back, back, up, light}, {shows[1] ? wide.to - in : run_.to + run_.ends * back, back, up, light}};
    };
    const CatacombRow last = CatacombRow::number(last_);
    const Ends highest = behind_them(last.foot + 0.7 * last.tall(), 0), lowest = behind_them(CatacombRow::number(0).foot, 0.3);
    face(highest.west, highest.east, lowest.west, lowest.east, front, stone_[0]);
    // From the top down, and first of all its sides, which go back to where the shelves begin
    for (const bool is_front : {false, true}) {
        for (int which = last_; which >= 0; which--) {
            const CatacombRow row = CatacombRow::number(which), next = CatacombRow::number(which + 1);
            const bool is_top = which == last_;
            const double light = light_of(which) * (0.70 + 0.24 * chance(own, number_ * 16 + which, kMoved + 1)), above = is_top ? 0 : light, head = is_top ? row.foot + 0.7 * row.tall() : next.foot;
            if (!is_front) {
                const Ends below = behind_them(row.foot, 0.3 * light), over = behind_them(head, 0.3 * above);
                for (int i = 0; i < 2; i++) {
                    if (!shows[i]) continue;
                    const double rear = is_free && i == is_last ? last.front + last.deep() : next.front + 1.1;
                    const auto side = [&](const Ends& ends) { return i ? ends.east : ends.west; };
                    const auto behind = [&](const Spot& edge) { return Spot{i ? post_at(edge.up, is_last).to : post_at(edge.up, is_last).from, rear, edge.up, edge.light}; };
                    face(behind(side(over)), side(over), behind(side(below)), side(below), way(i ? 1 : -1, 0, 0), stone_[1]);
                    // The next one goes further back than this. What lies between them is closed, or one would look down there.
                    const Spot& meets = side(over);
                    const Spot nearer = behind(meets), further{nearer.along, CatacombRow::number(which + 2).front + 1.1, meets.up, meets.light};
                    if (!is_top && !(is_free && i == is_last)) face(further, further, nearer, meets, {0, 0, 1}, stone_[1]);
                }
                continue;
            }
            const Paint& paint = hewn_[chance(own, number_ * 16 + which, kMoved + 4) > 0.5];
            const double foot = row.foot + (which > 0 ? kJoint : 0), top = is_top ? head : head - kJoint, worn = kWorn * row.size;
            if (!site_.fine) {
                across(level(top, which, above, 0), level(foot, which, 0.7 * light, 0), 0, 0, paint);
                continue;
            }
            const Level low = level(foot + worn, which, 0.86 * light, 0), high = is_top ? level(top, which, 0, 0) : level(top - worn, which, light, 0);
            if (!is_top) across(level(top, which, 0.8 * light, kFallsBack), high, 0.9, 0.2, paint);
            across(high, low, 0.2, -0.1, paint);
            across(low, level(foot, which, 0.4 * light, which > 0 ? kFallsBack : 0.3), -0.1, -0.6, paint);
        }
    }
}

// The higher up, the smaller and darker it is, and the fewer faces it needs. In the two lowest rows each one has a nose.
SkullForm::Detail Shelves::detail_of(int which) const {
    using Form = SkullForm;
    constexpr Form::Detail kFine[] = {Form::kNear, Form::kMiddle, Form::kFar, Form::kFar, Form::kLeast};
    return site_.fine ? kFine[which] : which == 0 && run_.side == WallFrame::kNorth ? Form::kFar : Form::kBare;
}

// It looks up a little, to whoever stands below it, and none exactly as the next.
void Shelves::head(double middle, int place_of, const CatacombRow& row, int which, double light, const Manner& manner) const {
    const auto dice = [&](int about) { return chance(place_of, key(which), about); };
    const double turn = (dice(kTurned) - 0.5) * 0.62 + (run_.side == WallFrame::kNorth ? 0 : right() * kToSouth), nod = (run_.side == WallFrame::kNorth ? kUp : kUpAside) + 0.22 * (dice(kNods) - 0.5), lean = (dice(kLeans) - 0.5) * 0.24 + manner.lean, size = kHead * row.size * (0.94 + 0.12 * dice(kBig)) * manner.size;
    const double cos_turn = std::cos(turn), sin_turn = std::sin(turn), cos_nod = std::cos(nod), sin_nod = std::sin(nod), cos_lean = std::cos(lean), sin_lean = std::sin(lean);
    // To its right, out of the wall, and up
    const auto turned = [&](const Vector& at) {
        const double x = at.x * cos_lean - at.y * sin_lean, y = at.y * cos_lean + at.x * sin_lean, out = at.z * cos_nod + y * sin_nod, up = at.z * sin_nod - y * cos_nod;
        return Vector{x * cos_turn + out * sin_turn, out * cos_turn - x * sin_turn, up};
    };
    constexpr double kStands = 0.86;  // so far over its shelf is its middle
    const double back = row.front + (0.86 * cos_nod + 1.40 * sin_nod + 0.10) * size + manner.back;  // Its chin is over the edge.
    light *= 0.78 + 0.22 * dice(kPale);
    const bool all_around = AllAround::is_on();
    if (site_.fine && which < 2) {  // Around its foot there is hardly any light on the shelf.
        constexpr int kAround = 8;
        constexpr double kWide = 1.75, kDeepThere = 1.25, kDark = 0.80;
        const auto spot = [&](int i) {
            const double turns = 2 * kPi * i / kAround;
            return place(middle + kWide * size * std::cos(turns), std::max(back - (0.25 + kDeepThere * std::sin(turns)) * size, row.front + 0.9), row.foot + 0.05);
        };
        const Vector heart = place(middle, back - 0.25 * size, row.foot + 0.05);
        for (int i = 0; i < kAround; i += 2) corner(heart, {0, 0, 1}, kDark, hollow_), corner(spot(i), {0, 0, 1}, 0, hollow_), corner(spot(i + 2), {0, 0, 1}, 0, hollow_), corner(spot(i + 1), {0, 0, 1}, 0, hollow_);
    }
    constexpr Vector kViewer{0, 0.559, 0.829};
    constexpr double kBeside = 0.30;  // the picture shows things from a little to the left or the right, too
    for (const SkullForm::Face& net : SkullForm::of(detail_of(which), all_around).faces) {
        Vector at[4], facing[4], sum;
        for (int k = 0; k < 4; k++) {
            const SkullForm::Point& point = net.around[k];
            const Vector here = turned(point.at), looks = turned(point.way);
            at[k] = place(middle + right() * here.x * size, back - here.y * size, row.foot + (here.z + kStands + manner.up) * size);
            facing[k] = way(right() * looks.x, looks.y, looks.z);
            sum = sum + facing[k];
        }
        // What nobody sees from there is left out.
        const Vector flat = cross(at[2] - at[0], at[3] - at[1]), own = dot(flat, sum) < 0 ? flat * -1 : flat;
        if (!all_around && dot(own, kViewer) + std::fabs(own.x) * kBeside <= 0) continue;
        for (const int k : {0, 1, 3, 2}) {
            if (net.is_hollow) corner(at[k], {0, 0, 1}, net.around[k].open, hollow_);
            else corner(at[k], facing[k], light * net.around[k].open, bone_);
        }
    }
}

// Long bones, piled up as in every ossuary: one sees their round ends, each with a notch in its middle, and behind those of the upper ones the shaft.
void Shelves::bones(double middle, int place_of, const CatacombRow& row, int which, double light) const {
    constexpr double kWide = 2.95, kRound = 1.3, kLong = 4.6, kOver = 1.95;  // of an end, how far back one sees a bone, and from one layer to the next
    const bool is_simple = !site_.fine || which > 1;
    const int layers = which > (site_.fine ? 2 : 0) ? 2 : 3;
    const size_t first = to_.size();
    const double size = row.size, turn = (run_.side == WallFrame::kNorth ? 0 : right() * kToSouth) + (chance(place_of, key(which), kTurned) - 0.5) * 0.36, cos_turn = std::cos(turn), sin_turn = std::sin(turn);
    // To the right as one sees them, towards whoever stands before them, and up
    const auto ahead = [&](double x, double out) { return std::pair{x * cos_turn + out * sin_turn, out * cos_turn - x * sin_turn}; };
    const auto point = [&](double x, double out, double up, const Vector& looks, double shade) {
        const auto [along, towards] = ahead(x, out);
        const auto [aside, before] = ahead(looks.x, looks.y);
        corner(place(middle + right() * along * size, row.front + (3.7 - towards) * size, row.foot + up * size), unit(way(right() * aside, before, looks.z)), light * shade, bone_);
    };
    for (int layer = 0; layer < layers; layer++) {
        const int count = layers - layer;
        const double up = kRound + kOver * layer, front = 2.1 - 0.35 * layer;
        if (count > 1) {  // the dark between them
            const double beside = 0.5 * kWide * (count - 1);
            for (const double height : {up + kRound, up - kRound}) point(-beside, front - 1, height, {0, 1, 0}, 0.06), point(beside, front - 1, height, {0, 1, 0}, 0.06);
        }
        for (int i = 0; i < count; i++) {
            const auto dice = [&](int about) { return chance(place_of * 16 + layer * 4 + i, key(which), about) - 0.5; };
            const double x = (i - 0.5 * (count - 1)) * kWide + 0.5 * dice(kAlong), out = front + 1.1 * dice(kFurther), here = up + 0.3 * dice(kLeans), own = 0.86 + 0.28 * dice(kPale), points = 0.9 * dice(kMoved);
            // Its shaft is round, much thinner than its end, and does not point quite where the next one does.
            constexpr double kRib[] = {-0.62, -0.1, 0.62};
            for (int k = is_simple ? 1 : 0; k < 2; k++) {
                const double from = is_simple ? kRib[0] : kRib[k], to = kRib[k + 1];
                for (const double back : {kLong, 0.0}) {
                    const double shade = own * (back > 0 ? 0.35 : 0.85), moved = x + points * back / kLong;
                    for (const double rib : {from, to}) point(moved + rib, out - back, here + 0.35 * kRound - 0.35 * std::fabs(rib), {rib, 0, 0.8}, shade * (rib > 0 ? 0.55 : 1));
                }
            }
            // Its end is two knobs beside each other, from their top over the front to below.
            constexpr double kAcross[] = {-1, -0.5, 0, 0.5, 1}, kThick[] = {0.35, 1, 0.62, 1, 0.35}, kTilts[] = {1.5, 0.5, -0.7}, kSimple[] = {1.3, -0.6};
            constexpr double kSmall[] = {0.85, 0, 0.62, 0, 0.85};  // so thick far up in the smallest picture, where it has half as many faces
            const bool is_small = !site_.fine && which > 1;
            for (int level = 0; level < (is_simple ? 1 : 2); level++) {
                for (int k = 0; k < 4; k += is_small ? 2 : 1) {
                    for (const int below : {0, 1}) {
                        const double angle = is_simple ? kSimple[below] : kTilts[level + below];
                        for (const int next : {0, is_small ? 2 : 1}) {
                            const double thick = (is_small ? kSmall : kThick)[k + next] * kRound, side = kAcross[k + next];
                            point(x + side * 0.5 * kWide, out + thick * std::cos(angle), here + thick * std::sin(angle), {0.8 * side, std::cos(angle), std::max(std::sin(angle), 0.0)}, own * (angle < 0 ? 0.35 : 1) * (k + next == 2 ? 0.6 : 1));
                        }
                    }
                }
            }
        }
    }
    // At a side they lie across, and no end of one stands out over the edge of the shelf.
    double over = 0;
    for (size_t i = first; i < to_.size(); i++) {
        const double x = static_cast<double>(to_[i].x), y = static_cast<double>(to_[i].y), back = run_.side == WallFrame::kNorth ? run_.at - y : run_.side == WallFrame::kWest ? run_.at - x : x - run_.at;
        over = std::max(over, row.front - back);
    }
    const Vector moved = way(0, -over, 0);
    for (size_t i = first; i < to_.size(); i++) to_[i].x += static_cast<float>(moved.x), to_[i].y += static_cast<float>(moved.y);
}

// Whoever lies at one place of a shelf. None is empty: in a row of faces one would see the one that is missing. And there are never two piles of bones beside each other.
void Shelves::lay(double middle, int place_of, const CatacombRow& row, int which, double light) const {
    const auto is_pile = [&](int place) {
        const double luck = chance(place, key(which), kLuck);
        return luck < 0.125 || luck > 0.9375;
    };
    if (is_pile(place_of) && !is_pile(place_of - 1)) bones(middle, place_of, row, which, light);
    else head(middle, place_of, row, which, light, {});
}

// Here they are full and there nearly empty, over all rows. Two have rolled together, one has fallen on its side, and none is as large as the next.
void Shelves::lay_loosely(double middle, int which_of, bool is_last, const CatacombRow& row, int which, double light) const {
    constexpr double kFewest = 0.25, kMost = 1.1, kStretch = 34, kPairs = 0.3, kOnSide = 0.08, kPiles = 0.16;
    constexpr int kSeen = 4;  // Of what lies higher up hardly anything would be left (lose_the_light).
    if (which >= kSeen) return;
    const int place_of = static_cast<int>(std::lround(part_.from)) * 3 + which_of;
    const auto dice = [&](int about) { return chance(place_of, key(which), about); };
    const double at = (middle + 9 * which) / kStretch, cell = std::floor(at);
    const double full = mix(chance(static_cast<int>(cell), number_, kFull), chance(static_cast<int>(cell) + 1, number_, kFull), eased(at - cell));
    if (dice(kLuck) > mix(kFewest, kMost, full)) return;
    constexpr double kNearest = 0.88;  // Nobody up there is lighter than the ledge below.
    light *= (0.80 + 0.28 * dice(kLighter)) * (which == 0 ? kNearest : 1);
    const auto is_pile = [&](int place) { return chance(place, key(which), kPile) < kPiles; };
    if (is_pile(place_of) && !is_pile(place_of - 1)) return bones(middle, place_of, row, which, light);
    const int to_next = which_of % 2 ? -1 : 1;
    Manner manner{1.4 * row.size * dice(kFurther), 0, 0.86 + 0.26 * dice(kLarge), 0};
    double along = (dice(kAlong) - (is_last ? 1 : 0.5)) * 0.24 * kPitch * row.size;  // What reaches over the end of a piece would stick in the shelves of the next one, which come later.
    if (!is_last && chance(place_of - which_of % 2, key(which), kRolled) < kPairs) along = to_next * 0.13 * kPitch * row.size, manner.lean = to_next * right() * 0.34;
    else if (!is_last && dice(kFallen) < kOnSide) manner.lean = dice(kToWhere) < 0.5 ? 1.2 : -1.2, manner.up = 0.1;
    head(middle + along, place_of, row, which, light, manner);
}

void Shelves::build(int which) const {
    const CatacombRow row = CatacombRow::number(which);
    const double light = light_of(which);
    if (which == last_) return shelf(row, which, light * 0.5);
    back_wall(row, CatacombRow::number(which + 1), light);
    if (which > 0) shelf(row, which, light);
    if (!has_posts_ && !part_.begins) Shelves(all_, which_ - 1, to_).fill(which, true);
    fill(which, false);
}

// What stands in a row. At a side the last one of a piece comes with the next piece, after the shelves of that: seen from above and from the south these lie over all that stands
// below them and a little further north, and would cut it off.
void Shelves::fill(int which, bool only_last) const {
    const CatacombRow row = CatacombRow::number(which);
    const double light = light_of(which);
    // From one post to the next, or to where another wall begins. Around a corner that stands out nothing reaches into the shelf on the other side. Without a post the heads
    // go on where those of the piece before end, in every row elsewhere.
    constexpr double kAround = 1.6, kBesidePost = 0.4;
    const double middle = row.front + 3.9 * row.size, half = row.foot + row.tall() / 2, pitch = kPitch * row.size;
    const auto free_at = [&](double turns) { return turns != 0 ? kAround * row.size : 0.0; };
    const auto goes_on = [&](double along) { return along - pitch * chance(static_cast<int>(std::lround(along)), key(which), kMoved + 2); };
    const double from = starts_ ? post_at(half, false).to + kBesidePost : part_.begins ? wall_begin(middle) + free_at(run_.begins) : goes_on(part_.from);
    const double to = stops_ || (!part_.ends && has_posts_) ? post_at(half, true).from - kBesidePost : part_.ends ? end(middle) - free_at(run_.ends) : goes_on(part_.to);
    const int count = static_cast<int>(std::floor((to - from) / pitch + 0.15));
    for (int i = only_last ? std::max(count - 1, 0) : 0; i < count - (goes_on_ && !only_last); i++) {
        const double there = from + (to - from) * (i + 0.5) / count;
        if (is_loose_) lay_loosely(there, i, i + 1 == count && !part_.ends, row, which, light);
        else lay(there, static_cast<int>(std::lround(part_.from)) * 3 + i, row, which, light);
    }
}

double CatacombRow::deep() const { return kDeep * size; }
double CatacombRow::tall() const { return kTall * size; }

CatacombRow CatacombRow::number(int which) {
    CatacombRow row{kFirst, kLift, 1};
    for (int i = 0; i < which; i++) row = {row.front + row.deep(), row.foot + row.tall(), row.size * kSmaller};
    return row;
}

std::vector<Catacombs::Way> Catacombs::ways(const std::vector<UpperStorey::Run>& runs) {
    using Run = UpperStorey::Run;
    constexpr double kSame = 0.5, kBeside = 1, kWide = 72;
    const CatacombRow last = CatacombRow::number(CatacombRow::kRows);
    const double past = last.front + last.deep() + 1;  // So far one sees behind the end of all rows.
    std::vector<Way> all;
    std::vector<Run> north;
    std::copy_if(runs.begin(), runs.end(), std::back_inserter(north), [](const Run& run) { return run.side == WallFrame::kNorth; });
    std::stable_sort(north.begin(), north.end(), [](const Run& a, const Run& b) { return a.at < b.at; });
    // The nearest of those behind it beside this end, or as many as there are
    const auto beside = [&](const Run& run, bool west) {
        const double along = west ? run.from - kBeside : run.to + kBeside;
        size_t found = north.size();
        for (size_t i = 0; i < north.size() && north[i].at < run.at - kSame; i++) {
            if ((west ? run.begins : run.ends) < 0 && north[i].from < along && north[i].to > along) found = i;
        }
        return found;
    };
    const auto erase = [&](size_t which) { north.erase(north.begin() + static_cast<std::ptrdiff_t>(which)); };
    // One that stands out at both ends is a pier.
    for (size_t i = 0; i < north.size();) {
        const Run pier = north[i];
        const size_t west = beside(pier, true), east = beside(pier, false);
        if (west == north.size() || east == north.size()) {
            i++;
            continue;
        }
        erase(i);  // It is nearer than both of them, so they stay where they are.
        i = 0;
        if (pier.to - pier.from >= kWide) {
            // Its rows end at an upright stone at both sides, and those of the wall behind it a little further on, where nobody sees past that any more.
            all.push_back({{pier.side, pier.at, pier.from, pier.to, 0, 0}, true});
            Run beyond = north[east];
            north[west].to = west == east ? pier.from + past : std::max(north[west].to, pier.from + past), north[west].ends = 0;
            beyond.from = west == east ? pier.to - past : std::min(beyond.from, pier.to - past), beyond.begins = 0;
            if (west == east) north.insert(north.begin() + static_cast<std::ptrdiff_t>(east) + 1, beyond);
            else north[east] = beyond;
        } else if (std::fabs(north[west].at - north[east].at) < kSame) {  // Nothing rises on a narrow one, and the wall behind it goes on as if it were not there.
            north[west].to = north[east].to, north[west].ends = north[east].ends;
            if (west != east) erase(east);
        } else if (west > east) {
            north[west].to = pier.to, north[west].ends = -1;
        } else {
            north[east].from = pier.from, north[east].begins = -1;
        }
    }
    for (size_t i = 0; i < north.size(); i++) {
        for (const bool is_west : {true, false}) {
            const size_t other = beside(north[i], is_west);
            if (other == north.size()) continue;
            all.push_back({{is_west ? WallFrame::kEast : WallFrame::kWest, is_west ? north[i].from : north[i].to, north[other].at, north[i].at, 1, -1}});
            // From the other side nobody sees that, but how the wall behind it goes on: over the ends of all rows.
            Run& back = north[other];
            if (is_west && back.ends >= 0) back.to = std::max(back.to, north[i].from + past), back.ends = 0;
            if (!is_west && back.begins >= 0) back.from = std::min(back.from, north[i].to - past), back.begins = 0;
        }
    }
    for (const Run& run : north) all.push_back({run, false});
    // What goes back comes before that which it goes back from.
    const auto place = [](const Way& way) { return way.run.side == WallFrame::kNorth ? way.run.at : way.run.to - kSame; };
    std::stable_sort(all.begin(), all.end(), [&](const Way& a, const Way& b) { return place(a) < place(b); });
    const size_t inside = all.size();
    for (const Run& run : runs) {
        const bool is_there = std::any_of(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(inside), [&](const Way& other) { return other.run.side == run.side && std::fabs(other.run.at - run.at) < kSame && std::fabs(other.run.to - run.to) < kSame; });
        if (run.side != WallFrame::kNorth && !is_there) all.push_back({run, false});
    }
    return all;
}

Catacombs::Catacombs(const StoreySite& site) : site_(site), room_(static_cast<int>(site.dice % 4096)) {
    int number = 0;
    for (const Way& way : ways(site.runs)) {
        const UpperStorey::Run& run = way.run;
        const double wide = run.to - run.from;
        const int bays = std::max(static_cast<int>(std::lround(wide / kFromPost)), 1);
        std::vector<double> places{run.from};
        for (int i = 1; i < bays; i++) places.push_back(run.from + wide * i / bays + (chance(room_ * 7 + number, i, kMoved) - 0.5) * 9);
        places.push_back(run.to);
        for (size_t i = 0; i + 1 < places.size(); i++) parts_.push_back({run, number, places[i], places[i + 1], i == 0, i + 2 == places.size(), way.is_pier});
        number++;
    }
}

UpperStorey::Stand Catacombs::stand() const {
    UpperStorey::Stand stand;
    for (const Part& part : parts_) {
        if (static_cast<size_t>(part.number) == stand.runs.size()) stand.runs.push_back(part.run);
        stand.of_part.push_back(static_cast<size_t>(part.number));
    }
    return stand;
}

void Catacombs::build(int which, std::vector<Corner>& corners) const { Shelves(*this, static_cast<size_t>(which), corners).build(); }

namespace {

// From one post to the next
bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const Catacombs catacombs(site);
    if (part >= catacombs.pieces()) return false;
    const UpperStorey::Stand stand = catacombs.stand();
    const size_t which = static_cast<size_t>(part), run = stand.of_part[which];
    if (part == 0 || stand.of_part[which - 1] != run) StoreyMason(site, stand.runs[run], to, {}).finish();  // The end of a wall at a side lies behind its rows.
    catacombs.build(part, to);
    return part + 1 < catacombs.pieces();
}

UpperStorey::Stand stands(const StoreySite& site) { return Catacombs(site).stand(); }

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_slabs;
    hall.raise = raise;
    hall.stands = stands;
    return hall;
}

}  // namespace

const Hall& hall_of_the_catacombs() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

}  // namespace beyond
