// The front of a house (houses.h), as low as the game draws it: cream stone with corners that are cut off, of rubble or of cut blocks, a door
// between two rough posts, and windows below small woven roofs. That of the jeweller is in golden_shop.cpp.
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/gleams.h"
#include "view/house_door.h"
#include "view/household.h"
#include "view/houses.h"
#include "view/leaves.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846, kHigh = House::kWall;
constexpr double kIn = 2.4;                      // so far below the eaves the wall stands back
constexpr double kDoorWide = 16, kDoorHigh = 20.6, kInside = 13;
constexpr double kBoxOut = 3.65, kSoil = 9.52;  // the trough on the sill
constexpr double kCorner = 5.4;                  // so much of each corner is cut off

double mix(double a, double b, double part) { return a + (b - a) * part; }

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.7); }
// The same with its grain from below to above
Paint grown_up(Paint paint) {
    if (paint.matter == Matter::kWood) paint.flags |= kGrownUp;
    return paint;
}

// The light behind a window as one sees it from outside (House::Glow): how much of it lies around that, and on the ground before it.
struct Shine {
    double around, before;
};
constexpr Shine kShines[] = {{0.32, 0}, {0.44, 0.13}, {0.60, 0.22}};

class FrontMaker {
public:
    // Its front, or one of the sides that only somebody sees who can go around it. For these `space` and `house` are turned, so that they are its front.
    enum class Side : uint8_t { kFront, kBack, kAside };
    FrontMaker(const ModelSpace& space, const House& house, bool fine, std::vector<Corner>& corners, Side side)
        : space_(space), to_(space, fine, corners), house_(house), shades_(corners), side_(side), wide_(house.wide()), line_(house.deep() - kIn), wall_(to_.upright({0, line_, 0})) {}
    void make();

private:
    double roll(int across, int which) const { return chance(house_.seed + across * 7, across, which); }
    double left_jamb() const { return HouseDoor::left(house_.door, to_); }
    double right_jamb() const { return left_jamb() + HouseDoor::wide(to_); }
    bool in_door(double x) const { return house_.door >= 0 && x > left_jamb() - 1 && x < right_jamb() + 1; }
    bool in_window(double x, double high, double around) const;
    // A block that lies in the wall and stands out of it. All of these count from its foot upwards.
    void put(double left, double low, double right, double high, double out, const Paint& paint, double round = 0.4) {
        wall_.inlaid().block({left, -high, -0.6}, {right, -low, out}, round, high - low > right - left ? grown_up(paint) : paint);
    }
    void add_stone(double left, double low, double right, double high, double out, const Paint& paint);
    void make_other();
    void add_shell(const Paint& paint);
    void add_plaster_wall();
    void add_timber();
    void add_panels();
    void add_slabs();
    void add_corner(bool right);
    void add_posts();
    void add_courses(double low, double high, double long_by, double tall, bool rubble);
    void add_door();
    void add_windows();
    void add_window(double x, double sleeps);
    void add_awning(double x);
    void add_barred(double x, double sleeps);
    void add_shine(double x, double middle, double wide, double high, double sleeps);
    void add_jar(double x);
    void add_frame();
    bool plastered() const { return AllAround::is_on() && house_.front == House::Front::kPlaster; }
    void add_eaves();
    void add_board(double x, double half, double low, double high, double in, double out, const Paint& paint);
    void add_casement(double x, double sleeps);
    void add_lattice(double x);
    void add_herb_box(double x);
    void add_shawl(double x);
    void add_eaves_shade();

    // A shade has its place in the room.
    void add_shade_at(double x, double y, double z, uint32_t colour) {
        const Vector at = space_.place({x, y, z});
        shades_.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), colour, 0, 0});
    }

    const ModelSpace space_;
    Modeller to_;
    const House& house_;
    std::vector<Corner>& shades_;
    const Side side_;
    const double wide_, line_;
    Modeller wall_;
};

bool FrontMaker::in_window(double x, double high, double around) const {
    if (high < 8 || high > 22) return false;
    return std::any_of(house_.windows.begin(), house_.windows.end(), [&](int at) { return std::fabs(x - at) < around; });
}

// Worn round, with nothing behind its face.
void FrontMaker::add_stone(double left, double low, double right, double high, double out, const Paint& paint) {
    const double edge_x = std::min(0.9 / (right - left), 0.4), edge_z = std::min(0.8 / (high - low), 0.4);
    const auto part = [](int at, double edge) { return at == 0 ? 0 : at == 1 ? edge : at == 2 ? 1 - edge : 1; };
    // Even the narrow ends beside a window return to the wall.
    if (AllAround::is_on() && to_.is_fine() && house_.front == House::Front::kBlocks && right - left < 5) {
        wall_.mantle(3, 1, paint, [&](double along, double above) {
            const bool face = along > 0 && along < 1;
            const double inset = face ? edge_x * (right - left) * 0.48 : 0;
            return Vector{along < 0.5 ? left + inset : right - inset, -mix(low, high, above), face ? out : 0};
        });
        return;
    }
    const int pieces = to_.is_fine() ? 3 : 1;
    wall_.surface(pieces, pieces, paint, [&](double across, double below) {
        const int column = static_cast<int>(across * 3 + 0.5), row = static_cast<int>(below * 3 + 0.5);
        const bool inner = (column == 1 || column == 2) && (row == 1 || row == 2);
        const double x = left + (right - left) * part(column, edge_x), z = high - (high - low) * part(row, edge_z);
        return Vector{x, -z, pieces == 1 || inner ? out : 0};
    });
}

// The body of the wall, with the dark behind the door
void FrontMaker::add_shell(const Paint& paint) {
    const double back = AllAround::is_on() ? kIn : line_ - 12;
    if (house_.door < 0) {
        to_.block({kIn, back, 0}, {wide_ - kIn, line_, kHigh}, 0.2, paint);
        return;
    }
    const double left = left_jamb(), right = right_jamb(), width = HouseDoor::wide(to_);
    // The light ends after a few boards of its floor.
    to_.surface(1, 1, painted(Box::kHollow, Matter::kWood, 0.6, 1), [&](double across, double below) { return Vector{left + width * across, line_ - kInside, kDoorHigh * (1 - below)}; });
    constexpr int kBoards = 6;
    const double length = kInside + (AllAround::is_on() ? -1.6 : 1.6);
    for (int i = 0; i < kBoards; i++) {
        const double from = line_ - kInside + length * i / kBoards, deep = length / kBoards, light = 0.05 + 0.5 * i * i / ((kBoards - 1.0) * (kBoards - 1.0));
        to_.surface(1, 1, painted(Box::kBrown, Matter::kWood, light, 1), [&](double across, double below) { return Vector{left + width * across, from + deep * below, 0.3}; });
    }
    if (AllAround::is_on()) add_frame();
    const double in = house_.front == House::Front::kPlaster ? kCorner + 1 : 0;
    // Where a jamb lines the opening, leave its inner face clear of the masonry.
    const double inset = AllAround::is_on() ? 0.25 : 0;
    to_.block({kIn + in, back, 0}, {left - inset, line_, kHigh}, 0.2, paint);
    to_.block({right + inset, back, 0}, {wide_ - kIn - in, line_, kHigh}, 0.2, paint);
    // The short lintel already carries a continuous face of plaster up to the eaves.
    if (!AllAround::is_on() || house_.front != House::Front::kPlaster) to_.block({left - 1, back, kDoorHigh}, {right + 1, line_, kHigh}, 0.2, paint);
    // What closes the house behind the opening, and over a short lintel up to the roof
    if (AllAround::is_on()) to_.block({left - 1, back, 0}, {right + 1, line_ - kInside - 1, house_.front == House::Front::kPlaster ? kHigh : kDoorHigh}, 0.2, paint);
}

// One of its corners, which is cut off. Its stones lie around it in courses, on one that is wider.
void FrontMaker::add_corner(bool right) {
    const double back = line_ - 12, at = right ? wide_ - kIn : kIn, way = right ? -1 : 1;
    struct Course { double low, high, out, along; PaintBox::Colour colour; double light; };
    constexpr Course kCourses[] = {{0, 1.7, 1.3, 3.4, Box::kRope, 0.96}, {1.6, 3.0, 0.8, 3.4, Box::kDark, 0.9}, {3.0, 9.6, 1.1, 4.4, Box::kRope, 0.95},
                                   {9.6, 15.8, 1.0, 3.0, Box::kRope, 0.95}, {15.8, kHigh, 1.1, 4.0, Box::kRope, 0.95}};
    const bool fine = to_.is_fine() && !plastered();  // the plinth below the plain plaster has a square edge
    for (const Course& course : kCourses) {
        const bool is_foot = course.high < 4;
        if (!is_foot && plastered()) {
            // The plaster wraps around the corner and meets the unbroken face beside the casement.
            to_.mantle(3, 1, painted(Box::kWarmCream, Matter::kSand, 1, 1), [&](double across, double above) {
                const Dot at_wall[] = {{kCorner + 1.2, 0}, {kCorner, 0}, {0, -kCorner}, {0, back - line_}};
                const Dot point = at_wall[static_cast<int>(std::lround((right ? across : 1 - across) * 3))];
                return Vector{at + way * point.x, line_ + point.y, mix(3, kHigh, above)};
            });
            break;
        }
        const double round = is_foot ? 0.2 : 0.35;
        to_.mantle(4, fine ? 3 : 1, painted(course.colour, Matter::kSand, course.light, 0.95), [&](double across, double above) {
            const bool is_edge = fine && (above < 0.1 || above > 0.9);
            const double part = right ? across : 1 - across, z = above < 0.1 ? course.low : above > 0.9 ? course.high : above < 0.5 ? course.low + round : course.high - round;
            const double out = course.out - (is_edge ? round : 0);
            switch (static_cast<int>(part * 4 + 0.5)) {  // from the front to the side
                case 0: return Vector{at + way * (kCorner + course.along), line_ + (is_foot ? out : 0.4), z};
                case 1: return Vector{at + way * (kCorner + course.along - 0.25), line_ + out, z};
                case 2: return Vector{at + way * (kCorner - 0.41 * out), line_ + out, z};
                case 3: return Vector{at - way * out, line_ - kCorner + 0.41 * out, z};
                default: return Vector{at - way * out, back, z};
            }
        });
    }
}

// The shader knows it by the quarter of a pixel that it shows (body_shaders.h).
Paint plaster() {
    Paint paint = painted(Box::kWarmCream, Matter::kSand, 1, 1);
    paint.row -= 0.25;
    return paint;
}

// Plaster above large blocks. Between them there is hardly a joint, and all have the same colour.
void FrontMaker::add_plaster_wall() {
    const double left = kIn + kCorner + 2.7, right = wide_ - kIn - kCorner - 2.7;
    const auto over = [&](double low, double high, double out, double step, const Paint& paint) {
        const auto one = [&](double from, double to) { if (to > from) put(from, low, to, high, out, paint, step); };
        if (house_.door < 0) return one(left, right);
        one(left, left_jamb() - 1.0);
        one(right_jamb() + 1.0, right);
    };
    double x = left;
    for (int i = 0; !plastered() && x < right - 0.5; i++) {
        double to = x + 8.5 + 5.5 * roll(i, 201);
        if (right - to < 5) to = right;
        if (!in_door(x + 0.5) && in_door(to)) to = left_jamb() - 1;
        const double high = 11.6 + 2.6 * (roll(i, 202) < 0.45) + 0.8 * roll(i, 203);
        if (!in_door((x + to) / 2) && to - x > 1.5) add_stone(x + 0.10, 2.9, to - 0.10, high, 0.75 + 0.25 * roll(i, 204), painted(Box::kRope, Matter::kSand, 0.92 + 0.08 * roll(i, 205), 0.9));
        x = in_door(to + 0.5) ? right_jamb() + 1 : to;
    }
    // Small stones in the plaster where nothing else is
    for (int i = 0; !plastered() && i * 16 + 8 < wide_ - 10; i++) {
        const double at = i * 16 + 9;
        if (at < left + 2 || in_door(at - 8) || in_door(at) || in_door(at + 8) || in_window(at, 16, 12)) continue;
        add_stone(at - 1.4, 17.2, at + 1.4, 20.6, 0.6, painted(Box::kDarkRope, Matter::kSand, 0.95));
    }
    over(1.6, 3.0, 0.8, 0.1, painted(Box::kDark, Matter::kSand, 0.9));
    over(0, 1.7, 1.3, 0.4, painted(Box::kRope, Matter::kSand, 0.96));
    if (plastered()) {
        // A little moss growing in the damp joint at either end of the course.
        for (const double edge : {left, right - 6}) {
            wall_.surface(6, 1, painted(Box::kMossStone, Matter::kLeaves, 0.79), [&](double along, double down) {
                const double high = (0.45 + roll(static_cast<int>(along * 6), 852)) * std::sin(kPi * along);
                return Vector{edge + along * 6, -0.07 - (1 - down) * high, 1.31 + 0.18 * down};
            });
        }
    }
    add_corner(false);
    add_corner(true);
}

// Plaster between beams, on the sides that the game never shows: a sill, a rail and a plate, posts between these, and a brace in the first and the last field.
void FrontMaker::add_timber() {
    constexpr double kField = 15, kThick = 1.0, kOut = 0.95, kSill = 3.0, kRail = 13.4, kPlate = 22.4;
    const double left = side_ == Side::kBack ? kIn + kCorner + 3.4 : kIn + kCorner - 0.6, right = wide_ - left;
    const Paint beam = wood(Box::kBark, 0.86), post = wood(Box::kDark, 0.92);
    put(kIn + 1, 0, wide_ - kIn - 1, 1.7, 1.3, painted(Box::kRope, Matter::kSand, 0.96), 0.4);
    put(kIn + 1, 1.6, wide_ - kIn - 1, kSill, 0.8, painted(Box::kDark, Matter::kSand, 0.9), 0.1);
    const int fields = std::max(static_cast<int>(std::lround((right - left) / kField)), 1);
    const auto line = [&](int at) { return left + (right - left) * at / fields; };
    for (int i = 0; i < fields; i++) {
        const double from = line(i), to = line(i + 1), middle = (from + to) / 2;
        const bool has_window = in_window(middle, 16, 7);
        if (!has_window) put(from, kRail - 0.8, to, kRail + 0.8, kOut - 0.1, beam, 0.3);
        // It goes up to the outer post.
        const bool is_first = i == 0, is_last = i == fields - 1;
        if (has_window || (!is_first && !is_last)) continue;
        const double foot = is_first ? to - kThick : from + kThick, head = is_first ? from + kThick : to - kThick, wide = is_first ? -1.7 : 1.7;
        const double low = -kSill - 1.6, high = -kRail + 0.7;
        Outline brace{{foot, low}, {foot + wide, low}, {head, high}, {head - wide, high}};
        if (wide > 0) std::reverse(brace.begin(), brace.end());
        wall_.inlaid().plate(brace, {(foot + head) / 2, (low + high) / 2}, -0.3, kOut - 0.3, 0.2, beam);
    }
    for (int i = 0; i <= fields; i++) put(line(i) - kThick, kSill, line(i) + kThick, kHigh - 0.6, kOut, post, 0.35);
    put(kIn + 2, kSill, wide_ - kIn - 2, kSill + 1.7, kOut + 0.1, beam, 0.35);
    put(kIn + 2, kPlate, wide_ - kIn - 2, kPlate + 2.0, kOut + 0.1, beam, 0.35);
}

// Rows of stones, each half a stone further than the one below it
void FrontMaker::add_courses(double low, double high, double long_by, double tall, bool rubble) {
    const int rows = static_cast<int>(std::lround((high - low) / tall));
    for (int row = 0; row < rows; row++) {
        const double from = low + (high - low) * row / rows, to = low + (high - low) * (row + 1) / rows;
        double x = kIn - 0.3;
        for (int i = 0; x < wide_ - kIn - 0.5; i++) {
            const int own = row * 40 + i;
            double right = x + long_by * (0.75 + 0.5 * roll(own, 206)) * (i == 0 && row % 2 ? 0.5 : 1);
            if (wide_ - kIn - right < long_by * 0.4) right = wide_ - kIn + 0.3;
            if (!in_door(x + 0.5) && in_door(right)) right = left_jamb() - 0.6;
            const double middle = (x + right) / 2;
            const PaintBox::Colour colour = rubble ? (roll(own, 207) < 0.35 ? Box::kRed : Box::kDarkRed) : roll(own, 207) < 0.3 ? Box::kLightStone : Box::kStone;
            const double light = rubble ? 0.78 + 0.3 * roll(own, 208) : 0.66 + 0.2 * roll(own, 208);
            if (!in_door(middle) && right - x > 0.8) {
                // In the lane the stone stops at the reveal. Otherwise a proud block can run right through the bars.
                double start = x, end = right;
                if (!rubble && AllAround::is_on() && from < 21 && to > 9.4) {
                    for (const int window : house_.windows) {
                        if (middle < window) end = std::min(end, window - 5.3);
                        else start = std::max(start, window + 5.3);
                    }
                }
                if (end - start > 0.8) add_stone(start + 0.12, from + 0.12, end - 0.12, to - 0.12, 0.5 + 0.6 * roll(own, 209), painted(colour, Matter::kStone, light, 0.85));
            }
            x = in_door(right + 0.7) && !in_door(x) ? right_jamb() + 0.6 : right;
        }
    }
}

// In the lane the house is already taller. Only the horizontal measures of the frame need the same factor again.
void FrontMaker::add_frame() {
    const bool fine = to_.is_fine(), gold = house_.front == House::Front::kGolden, blocks = house_.front == House::Front::kBlocks;
    const bool plaster = house_.front == House::Front::kPlaster, arched = !plaster && !gold;
    const double left = left_jamb(), right = right_jamb(), middle = (left + right) / 2;
    const double width = plaster ? 1.6 : gold ? 1.1 : 2.9, out = gold ? 0.85 : 1.7;
    const Paint post = blocks ? painted(Box::kStone, Matter::kStone, 0.9) : gold ? painted(Box::kSlateViolet, Matter::kIron) : wood(Box::kBrown, 0.92);
    Paint head = blocks ? painted(Box::kLightStone, Matter::kStone, 0.86) : gold ? painted(Box::kDullGold, Matter::kGold, 0.79) : wood(Box::kBrown);
    if (head.matter == Matter::kWood) head.fibres = Modeller::kAlongFirst;
    const Paint reveal = plaster ? wood(Box::kDark, 0.45) : post;
    const Paint step = blocks ? post : painted(Box::kCream, Matter::kStone, 0.72);
    const int bends = HouseDoor::bends(fine), spans = gold ? HouseDoor::kGoldSpans : 2 * bends + 1;
    const auto crown = [&](int i, double edge = 0.0) {
        if (gold) {
            const double x = i * HouseDoor::kGoldStep - HouseDoor::kHalf;
            return Dot{middle + x * to_.space().out.z, HouseDoor::gold_top(x, HouseDoor::kHalf, HouseDoor::kGoldHigh) + HouseDoor::kGoldFoot};
        }
        const Dot at = HouseDoor::shoulder(static_cast<double>(std::min(i, spans - i)) / bends, -edge);
        return Dot{middle + (i <= bends ? -at.x : at.x) * to_.space().out.z, at.y};
    };
    const double spring = crown(0).y;
    // The jambs turn into the dark, right up to the innermost floorboard.
    for (const bool east : {false, true}) {
        const double inner = east ? right : left, way = east ? 1 : -1;
        const double outer = inner + way * width;
        // A stone foot steps forward from the jamb, with no second face beneath it.
        const auto jamb = [&](double low, double high, double from, double to, const Paint& paint) {
            const int faces = fine ? 4 : 3;
            wall_.mantle(faces, 1, paint, [&](double across, double above) {
                const double front = out + mix(from, to, above);
                const Dot path[] = {{inner, -kInside}, {inner, front - 0.42}, {inner + way * 0.42, front}, {outer, front}, {outer, 0}};
                const int i = static_cast<int>(std::lround(faces * (east ? across : 1 - across)));
                const Dot at = path[!fine && i > 1 ? i + 1 : i];
                return Vector{at.x, above == 0 ? -low : -high, at.y};
            });
        };
        if (arched && fine) {
            jamb(0, 2.4, 0.55, 0.55, step);
            jamb(2.4, 2.8, 0.55, 0, step);
        } else if (arched) jamb(0, 2.8, 0.55, 0, step);
        jamb(arched ? 2.8 : 0, spring, 0, 0, grown_up(reveal));
    }
    wall_.surface(spans, 1, reveal, [&](double across, double below) {
        const Dot at = crown(static_cast<int>(std::lround(across * spans)));
        return Vector{at.x, -at.y, mix(out - 0.42, -kInside, below)};
    });
    // On the plaster house the dark joint turns with the leaf, from one jamb to the other.
    const double lip = plaster ? 0.62 : 0;
    if (plaster) wall_.mantle(spans, 1, reveal, [&](double across, double above) {
        const Dot at = crown(static_cast<int>(std::lround(across * spans)), above * lip);
        return Vector{at.x, -at.y, out - 0.42};
    });
    // The outer arch has its own radius. Space the cuts along that curve so that even the middle and the two ends are round.
    const int last = spans + 2;
    const auto crest = [&](int i) {
        const double half = right + width - middle;
        const double turn = plaster ? 1.05 : 1.35;
        const double angle = (2.0 * i / last - 1) * turn;
        const double sag = (1 - std::cos(angle)) / (1 - std::cos(turn));
        return Dot{middle + half * std::sin(angle) / std::sin(turn), plaster ? 21.2 - 3.5 * sag : kHigh - 1.2 - 4.4 * sag};
    };
    const int rows = fine ? 3 : arched ? 2 : 1;
    const auto face = [&](int i, double above) {
        const Dot at = i == 0 ? Dot{left - width, spring} : i == last ? Dot{right + width, spring} : crown(i - 1, lip);
        const Dot high = gold ? Dot{at.x, kHigh - 1} : crest(i);
        const double proud = out + (gold ? 0.2 : 0.65);
        if (above == 0) return Vector{at.x, -at.y, out - 0.42};
        if (above == 1) return Vector{high.x, -high.y, gold ? out : plaster ? 0.25 : 0};
        return above < 0.5 ? Vector{at.x, -at.y - 0.55, proud} : Vector{high.x, -high.y + (fine ? 0.65 : 1.15), proud};
    };
    if (head.matter == Matter::kWood) {
        wall_.mantle(last, rows, head, [&](double across, double above) { return face(static_cast<int>(std::lround(across * last)), above); });
        // The saw has cut across the fibres at both feet of the beam.
        Paint end = head;
        end.fibres = Modeller::kCutEnd;
        for (const bool east : {false, true}) wall_.mantle(1, rows, end, [&](double across, double above) {
            Vector at = face(east ? last : 0, above);
            if (east == (across > 0)) at.z = -0.15;
            return at;
        });
    } else {
        wall_.mantle(last + 2, rows, head, [&](double across, double above) {
            const int i = static_cast<int>(std::lround(across * (last + 2))) - 1;
            Vector at = face(std::clamp(i, 0, last), above);
            if (i < 0 || i > last) at.z = -0.15;
            return at;
        });
    }
    // The plaster ends behind the lintel. Its two lower corners reach down to the posts.
    if (plaster) wall_.surface(3, 1, painted(Box::kWarmCream, Matter::kSand, 1, 1), [&](double across, double below) {
        const double edge = (2 * across - 1) * (right + width - middle);
        const double low = across == 0 || across == 1 ? 17.15 : 20.25;
        return Vector{middle + edge, below == 0 ? -kHigh : -low, 0.2};
    });
    if (arched && home_of(house_) != Home::kBilly) wall_.ball({middle, -22.3, out + 0.85}, {1.5, 1.35, 0.8}, head);
    // The sill runs into the path at ground level. There is no upright lip to cut the shadow of someone going in.
    to_.surface(1, 3, plaster || blocks || gold ? step : wood(Box::kBark), [&](double across, double below) {
        constexpr Dot kSill[] = {{-1.6, 0.3}, {-0.7, 0.35}, {1.4, 0.35}, {2.4, 0}};
        const Dot at = kSill[std::lround(3 * below)];
        return Vector{mix(left, right, across), line_ + at.x, at.y};
    });
}

void FrontMaker::add_door() {
    if (house_.door < 0 || AllAround::is_on()) return;
    const double left = house_.door, right = left + kDoorWide, middle = left + kDoorWide / 2;
    const bool cut = house_.front == House::Front::kBlocks;
    const Paint post = cut ? painted(Box::kStone, Matter::kStone, 0.9) : wood(Box::kBrown, 0.92);
    const Paint head = cut ? painted(Box::kLightStone, Matter::kStone, 0.86) : wood(Box::kBrown);
    for (const double x : {left - 1.4, right + 1.4}) {
        put(x - 1.9, 0, x + 1.9, 2.8, 2.4, painted(cut ? Box::kStone : Box::kCream, Matter::kStone, 0.66), 0.6);
        put(x - 1.45, 2.4, x + 1.45, kDoorHigh + 0.4, 1.7, post, 0.6);
    }
    // Its head is bent a little, and has a stone or a carved flower in its middle.
    Outline arch;
    const int steps = to_.is_fine() ? 8 : 4;
    const auto rise = [&](double part) { return 1.9 * std::sin(kPi * part); };
    for (int i = 0; i <= steps; i++) arch.push_back({left - 3.4 + (kDoorWide + 6.8) * i / steps, -(kDoorHigh + 2.6 + rise(static_cast<double>(i) / steps))});
    for (int i = steps; i >= 0; i--) arch.push_back({left - 3.4 + (kDoorWide + 6.8) * i / steps, -(kDoorHigh - 0.6 + rise(static_cast<double>(i) / steps) * 0.6)});
    wall_.plate(arch, {middle, -(kDoorHigh + 1.9)}, -0.4, 2.3, 0.5, head);
    wall_.ball({middle, -(kDoorHigh + 2.6), 2.2}, {1.5, 1.5, 0.8}, head);
    to_.block({left - 0.4, line_ - 1.5, 0}, {right + 0.4, line_ + 1.8, 0.9}, 0.4, cut ? post : wood(Box::kBark));
}

// Boards against the wall end under a beam or sill.
void FrontMaker::add_board(double x, double half, double low, double high, double in, double out, const Paint& paint) {
    const bool fine = to_.is_fine();
    const double edge = std::min({(out - in) * 0.55, half * 0.4, 0.24});
    const int steps = fine ? 5 : 3;
    wall_.mantle(steps, 1, paint, [&](double along, double above) {
        const Dot path[] = {{-half, in}, {-half, out - edge}, {-half + edge, out}, {half - edge, out}, {half, out - edge}, {half, in}};
        const int i = static_cast<int>(std::lround(steps * along));
        constexpr int kCoarse[] = {0, 2, 3, 5};
        const Dot at = path[fine ? i : kCoarse[i]];
        return Vector{x + at.x, above == 1 ? -high : -low, at.y};
    });
    if (low == 0 || !fine) return;
    to_.surface(1, 1, paint, [&](double across, double below) {
        return Vector{x + (1 - 2 * across) * (half - below * edge), line_ + mix(in, out, below), low};
    });
}

// The narrow ledge under the rim rests on the posts. The joist ends come forward under it.
void FrontMaker::add_eaves() {
    const double left = kIn + 3.6, right = wide_ - left;
    Paint beam = wood(Box::kDark, 0.88);
    beam.fibres = Modeller::kAlongFirst;
    const double middle = (left_jamb() + right_jamb()) / 2;
    const double half = right_jamb() - middle;
    for (const double side : {-1.0, 1.0}) {
        const double end = middle + side * (half + 6.7), edge = side < 0 ? left : right;
        add_board((end + edge) / 2, std::fabs(edge - end) / 2, 24.24, 25.45, 0.04, 1.65, beam);
    }
    add_board(middle, half + 1.32, 23.82, 25.45, 0.21, 1.65, beam);
    if (!to_.is_fine()) return;
    const int count = std::max(1, static_cast<int>(std::lround((right - left) / 7.7)));
    const double span = (right - left) / count;
    for (int i = 0; i < count; i++) {
        const double x = left + span * (i + 0.5);
        if (in_window(x, 16, 9.65) || std::fabs(std::fabs(x - middle) - half - 4) < 4.8) continue;
        add_board(x, 1.28, 23.72, 25.29, 1.65, 2.95, wood(Box::kDark, 0.88 + 0.17 * roll(i, 821)));
    }
}

// The strips cross in two layers. The little ring in the middle sits on top of them.
void FrontMaker::add_lattice(double x) {
    const Paint oak = wood(Box::kBark, 0.91);
    const auto strip = [&](double from, double low, double to, double high, double out) {
        wall_.surface(1, 1, oak, [&](double along, double below) {
            return Vector{x + mix(from, to, along), -mix(low, high, along) + below - 0.5, out};
        });
    };
    constexpr double kHalf = 4.65;
    for (const double side : {-1.0, 1.0}) {
        const double out = 1.71 + side * 0.11;
        strip(-kHalf, 13 - side * 3, kHalf, 13 + side * 3, out);
        strip(-kHalf, 13 + side * 3, 0, 13 + side * 6, out);
        strip(0, 13 - side * 6, kHalf, 13 - side * 3, out);
    }
    const int bends = to_.is_fine() ? 12 : 6;
    wall_.surface(bends, to_.is_fine() ? 2 : 1, oak, [&](double around, double across) {
        const double angle = -2 * kPi * around, r = 1.36 + 0.67 * across;
        return Vector{x + std::cos(angle) * r, -13 + std::sin(angle) * r * 0.91, across == 0.5 ? 2.32 : 1.99};
    });
}

void FrontMaker::add_casement(double x, double sleeps) {
    const Paint frame = wood(Box::kDark, 0.94), stone = painted(Box::kWarmCream, Matter::kSand);
    const Home home = home_of(house_);
    const bool box = home == Home::kMarket || (home == Home::kDoris && x > right_jamb());
    const bool deep = box || (home == Home::kPotter && x > right_jamb()) || (home == Home::kPub && x < left_jamb());
    Modeller inset = wall_.mounted();
    const auto light = of_window(painted(Box::kDimGlow, Matter::kFire), sleeps);
    wall_.surface(1, 1, light, [&](double across, double below) { return Vector{x - 4.65 + 9.3 * across, -19 + 12 * below, 1.2}; });
    add_shine(x, 13, 4.6, 5.8, sleeps);
    add_lattice(x);
    for (const double side : {-1.0, 1.0}) {
        const double at = x + side * 6.05;
        add_board(at, 1.5, 7.15, 18.85, 0.75, 2.65, grown_up(frame));
        if (to_.is_fine()) add_board(at, 0.85, 7.15, 18.85, 2.65, 3, grown_up(wood(Box::kBrown)));
        const double foot = x + side * 5.4;
        add_board(foot, 0.91, 3.4, 5.75, 0.8, deep ? 4.1 : 2.85, frame);
    }
    add_board(x, 7.55, 18.85, 20.1, 0, 3, frame);
    inset.block({x - 8.15, -7.15, 0.4}, {x + 8.15, -5.75, deep ? 5.45 : 3.85}, 0.33, stone);
    add_board(x, 4.5, 4.4, 5.75, 0.66, 1.65, wood(Box::kDarkRope));
    add_awning(x);
    if (box) add_herb_box(x);
    else if (home == Home::kDoris) add_shawl(x);
}

void FrontMaker::add_herb_box(double x) {
    const double y = line_ + kBoxOut;
    const Paint clay = painted(Box::kSpice, Matter::kClay, 0.69, 0.66);
    const auto course = [&](double low, double high, double half, double deep, double rim, double out, const Paint& paint) {
        to_.mantle(4, 1, paint, [&](double across, double above) {
            const double side = across < 0.5 || across == 1 ? -1 : 1, front = across == 0.25 || across == 0.5 ? 1 : -1;
            return Vector{x + side * mix(half, rim, above), y + front * mix(deep, out, above), mix(low, high, above)};
        });
    };
    course(7.15, 8.94, 5.94, 1.13, 6.52, 1.33, clay);
    course(8.94, 9.16, 6.52, 1.33, 7, 1.68, painted(Box::kOldCopper, Matter::kClay, 0.68));
    course(9.16, 9.77, 7, 1.68, 7, 1.68, painted(Box::kWornCopper, Matter::kClay, 0.85));
    if (house_.snows) {
        to_.surface(5, 2, painted(Box::kSnow, Matter::kRough), [&](double along, double below) {
            const double thick = std::sin(kPi * along) * (below == 0.5 ? 1.25 : 0.21);
            return Vector{x + 14 * along - 7, y + 3.36 * below - 1.68, 9.77 + thick};
        });
        return;
    }
    to_.surface(4, 1, clay, [&](double around, double inside) {
        const double side = around == 0.25 || around == 0.5 ? 1 : -1;
        return Vector{x + side * (7 - 0.51 * inside), y + (around < 0.5 || around == 1 ? -1 : 1) * (1.68 - 0.38 * inside), 9.77 - 0.05 * inside};
    });
    course(kSoil, 9.72, 6.49, 1.3, 6.49, 1.3, clay);
    to_.surface(1, 1, painted(Box::kUmber, Matter::kEarth, 0.58), [&](double across, double below) {
        return Vector{x + 13 * across - 6.5, y + 2.6 * below - 1.3, kSoil};
    });
}

}  // namespace

// The same little round leaves as the hedge, then rosemary and flowering chives. Only the tips of the chives hang over the rim.
std::vector<Corner> herbs_on_sill(const ModelSpace& space, const House& house, bool fine) {
    Leaves leaves;
    const Home home = home_of(house);
    if (home == Home::kMerv || home == Home::kGardener) {
        add_flowers(leaves, space, house, house.deep() - kIn, fine);
        return leaves.take();
    }
    if (house.snows || (home != Home::kDoris && home != Home::kMarket)) return {};
    for (const int x : house.windows) {
        if (home == Home::kDoris && x <= house.door + HouseDoor::kMiddle) continue;
        const Vector soil = space.place({static_cast<double>(x), house.deep() - kIn + kBoxOut, kSoil});
        const auto own = [&](int i, int which) { return chance(house.seed, i, 860 + which); };
        const auto blade = [&](const Vector& root, const Vector& tip, double width, PlantColours colours, double tone, LeafForm form = LeafForm::kPointed) {
            PlantCorner leaf;
            leaf.colours = colours;
            leaf.form = form;
            leaf.light = 0.62 + 0.35 * tone;
            leaf.own = tone;
            const double size = length(tip - root);
            const Vector way = (tip - root) * (1 / size);
            leaves.add({leaf, soil + root, way, unit(kPlantEye - way * dot(way, kPlantEye)), size, width / size, 0.09});
        };
        for (int i = 0; i < (fine ? 28 : 15); i++) {
            const double turn = i * 2.4, radius = std::sqrt(own(i, 0));
            const Vector along{std::cos(turn) * radius, std::sin(turn) * radius, 0};
            const Vector root = Vector{-4.56, 0, 0} + along * 0.73;
            blade(root, root + along * 1.65 + Vector{0, 0, 2.65 - radius * radius * 1.57}, 1.75, kHedgeColours, own(i, 1), LeafForm::kSprig);
        }
        for (int i = 0; i < (fine ? 13 : 7); i++) {
            const double side = 2 * own(i, 2) - 1;
            const Vector root{0.6 * side, own(i, 3) - 0.5, 0}, stem{1.18 * side, own(i, 4) - 0.3, 5.85 - 2 * std::fabs(side) - own(i, 5)};
            blade(root, root + stem, 0.25, kNeedleColours, own(i, 6));
            for (int j = 0; j < (fine ? 8 : 4); j++) {
                const Vector from = root + stem * (0.13 + j * (fine ? 0.098 : 0.19));
                blade(from, from + Vector{(j % 2 ? 0.58 : -0.58) + 0.23 * side, 0.32 * std::cos(j + i), 1.09}, 0.23, kNeedleColours, own(i, 7 + j));
            }
        }
        for (int i = 0; i < (fine ? 22 : 12); i++) {
            const double side = 2 * own(i, 16) - 1;
            const Vector root{4.4 + side * 0.78, own(i, 17) - 0.28, 0};
            if (i < 2) {
                const Vector tip{i ? 5.28 : 3.64, 0.38, i ? 4.26 : 5.17};
                blade(root, tip, 0.23, kBushColours, 0.66);
                PlantCorner flower;
                flower.shape = PlantShape::kBlossom;
                flower.colours = kVioletColours;
                leaves.add_blossom(flower, soil + tip, unit({0.36 * side, 1, 0.35}), 0.68);
            } else if (i % 3 == 0) {
                blade(root, root + Vector{1.6 * side, -0.25, 2.9 + own(i, 18)}, 0.31, kBushColours, own(i, 19));
            } else {
                const Vector bend{4.4 + 1.95 * side, 1.82, 1.15 + own(i, 20)};
                const Vector tip{4.4 + 2.47 * side, 2.17 + own(i, 21) * 0.32, -2.74 + own(i, 22) * 3.58};
                blade(root, bend, 0.35, kBushColours, own(i, 23));
                blade(bend, tip, 0.28, kBushColours, own(i, 23));
            }
        }
    }
    return leaves.take();
}

namespace {

// The shawl gathers on a peg. Its rose stripe follows the two fringed sides down to the point.
void FrontMaker::add_shawl(double x) {
    const double peg = x - 9.96;
    const bool fine = to_.is_fine();
    const Paint oak = wood(Box::kBark);
    wall_.rod({{{peg, -16.6, -0.1}, 0.39}, {{peg, -17.2, 2.9}, 0.49}}, oak);
    wall_.ball({peg, -17.2, 2.94}, {0.64, 0.51, 0.45}, wood(Box::kBrown));
    const auto cloth = [&](double along, double down) {
        const double side = 2 * along - 1, fold = std::sin(19 * along + 0.5 * down);
        const double high = 17.45 - down * (12.57 - 3.84 * std::fabs(side) + 0.47 * side + 0.21 * fold);
        return Vector{peg + side * (0.46 + 2.68 * down) - down * 0.08, -high, 2.25 + down * (1.16 + 0.49 * fold) + 0.23 * fold};
    };
    constexpr int kFolds = 12;
    const auto band = [&](double from, double to, Box::Colour colour) {
        wall_.surface(fine ? kFolds : kFolds / 2, 1, painted(colour, Matter::kCloth, 0.86), [&](double along, double down) { return cloth(along, mix(from, to, down)); });
    };
    band(0, 0.82, Box::kGreyLinen);
    band(0.82, 0.92, Box::kRose);
    band(0.92, 1, Box::kGreyLinen);
    if (!fine) return;
    constexpr int kFringe = 17;
    for (int i = 0; i < kFringe; i++) {
        const double at = (i + 0.5) / kFringe;
        const double from = std::floor(at * kFolds) / kFolds;
        const Vector knot = cloth(from, 1) + (cloth(from + 1.0 / kFolds, 1) - cloth(from, 1)) * ((at - from) * kFolds);
        wall_.surface(1, 1, painted(Box::kGreyLinen, Matter::kCloth, 0.83), [&](double along, double down) {
            return knot + Vector{(along - 0.5) * 0.21 - 0.08 * down, down * (0.83 + roll(i, 838) * 0.43) - 0.09, down * 0.12};
        });
    }
}

// Somebody has lit a lamp behind an ornament of wood. It has a short shutter on both sides, a light sill, and a small woven roof.
void FrontMaker::add_window(double x, double sleeps) {
    if (plastered()) return add_casement(x, sleeps);
    const double low = 7.2, high = 19, half = 4.4;
    const Paint dark = wood(Box::kBark, 0.62), frame = wood(Box::kDark), bar = wood(Box::kDarkRope), ornament = wood(Box::kBark, 0.9);
    put(x - 7.9, 3.0, x + 7.9, high + 1.2, 1.1, dark, 0.4);
    put(x - half, low, x + half, high, 1.25, of_window(painted(Box::kDimGlow, Matter::kFire), sleeps), 0.05);
    add_shine(x, 10.8, 4.6, 4.8, sleeps);
    for (const double side : {-1.0, 1.0}) {
        const double middle = x + side * 5.9;
        put(middle - 1.4, low, middle + 1.4, high, 1.6, frame, 0.4);
        put(middle - 0.85, low + 1, middle + 0.85, high - 1, 2.0, bar, 0.3);
    }
    // A ring in a cross, in the middle of what the woven roof leaves free
    const double z = -11.3;
    for (const double side : {-1.0, 1.0}) wall_.rod({{{x - half, z - side * 3.4, 1.6}, 0.34}, {{x + half, z + side * 3.4, 1.6}, 0.34}}, ornament);
    wall_.cord(oval({x, z}, 1.9, 2.5, to_.is_fine() ? 12 : 8), 1.8, 0.4, ornament);
    put(x - 7.0, 6.2, x + 7.0, 7.4, 1.9, painted(Box::kWarmCream, Matter::kSand), 0.3);
    put(x - 7.0, 4.2, x + 7.0, 6.0, 1.4, wood(Box::kDarkRope), 0.3);
    add_awning(x);
}

void FrontMaker::add_shine(double x, double middle, double wide, double high, double sleeps) {
    const Shine& shine = kShines[house_.glow];
    const bool only_at_night = house_.glow == House::kFaint && house_.front == House::Front::kBlocks;  // behind bars it is seen in summer only then
    const auto much = [&](double strong) { return of_window(painted(Box::kHoney, Matter::kShade, strong), sleeps, only_at_night); };
    add_gleam(shades_, space_.place({x, line_ + 1.3, middle}), space_.right * wide, space_.out * high, much(shine.around));
    if (shine.before > 0) add_gleam(shades_, space_.place({x, line_ + 9, 0.3}), space_.right * (wide * 3.2), space_.down * -14, much(shine.before));
}

// Woven of light reed, one strip over the other and below the next one. It ends in a cord. A dark board closes it from below.
void FrontMaker::add_awning(double x) {
    constexpr double kWide = 8.8, kAbove = 24.2, kBelow = 18.7;
    const double out = plastered() ? 4.65 : 2.2;
    const int columns = to_.is_fine() ? 8 : 4;
    const auto on = [&](double across, double below, double over) {
        return Vector{x - kWide + 2 * kWide * across, line_ + 0.4 + (out - 0.4) * below + over * 0.75, mix(kAbove, kBelow, below) + over * 0.66};
    };
    if (plastered()) {
        for (const double side : {-1.0, 1.0}) {
            const double at = x + side * (kWide - 0.42);
            to_.grounded().mounted().rod({{{at, line_, kAbove - 0.18}, 0.45}, {{at, line_ + out, kBelow}, 0.48}}, wood(Box::kDark));
        }
        // Snow gathers against the wall, then thins to the wooden frame and the cord along the foot.
        if (house_.snows) to_.surface(columns, 4, painted(Box::kSnow, Matter::kSand), [&](double across, double below) {
            const double crown = std::sqrt(std::sin(kPi * across) * std::sin(kPi * below));
            const double drift = 1.65 + 0.19 * std::sin(across * 11 + x) + 0.6 * (1 - below);
            return on(across, below, -0.31 + crown * drift);
        });
    }
    to_.surface(1, 1, wood(Box::kDark, 0.7), [&](double across, double below) { return on(across, below, -0.5); });
    const int rows = plastered() && house_.snows ? 0 : 3;
    for (int row = 0; row < rows; row++) {
        for (int i = 0; i < columns; i++) {
            const bool before = (row + i) % 2;
            to_.surface(to_.is_fine() ? 3 : 1, plastered() && !to_.is_fine() ? 1 : 2, painted(before ? Box::kWarmCream : Box::kRope, Matter::kSand), [&](double across, double below) {
                const double a = across * 2 - 1, b = below * 2 - 1;
                return on((i + across) / columns, (row + below) / rows, (before ? 0.55 : 0.2) * (1 - a * a) * (1 - 0.5 * b * b));
            });
        }
    }
    to_.rod({{{x - kWide - 0.2, line_ + out, kBelow}, 0.75}, {{x + kWide + 0.2, line_ + out, kBelow}, 0.75}}, painted(Box::kWarmCream, Matter::kSand));
}

// Two trunks that somebody has only cut roughly, with a handle of iron on each
void FrontMaker::add_posts() {
    if (house_.door < 0) return;
    for (const bool east : {false, true}) {
        const double x = east ? right_jamb() + 4 : left_jamb() - 4, own = roll(0, 230 + east);
        to_.mantle(to_.is_fine() ? 10 : 5, to_.is_fine() ? 9 : 2, grown_up(wood(Box::kDarkRope, 0.86)), [&](double across, double above) {
            const double angle = kPi * across, thick = 3.0 + 0.5 * (1 - above) * (1 - above) + 0.16 * std::sin(angle * 5 + above * 7 + own * 9) + 0.22 * std::sin(above * 13 + own * 20 + angle);
            const double aside = std::cos(angle), out = std::sin(angle);
            return Vector{x - std::copysign(std::pow(std::fabs(aside), 0.7), aside) * thick, line_ + 0.2 + std::pow(out, 0.7) * (thick + 0.3), above * (AllAround::is_on() ? kHigh - 1.1 : 31)};
        });
        if (!to_.is_fine()) continue;
        const double at = x + (east ? 1.7 : -1.7), out = line_ + 4.0;
        to_.rod({{{at, out - 1, 10.2}, 0.45}, {{at, out + 0.8, 9.8}, 0.5}, {{at, out + 0.9, 6.4}, 0.5}, {{at, out + 0.8, 3.2}, 0.5}, {{at, out - 0.6, 2.8}, 0.45}}, painted(Box::kSoot, Matter::kIron, 1.3));
    }
}

// An opening between blocks, with bars and a light behind them
void FrontMaker::add_barred(double x, double sleeps) {
    const double low = 9.4, high = 20.6, half = 5;
    const Paint pale = painted(Box::kLightStone, Matter::kStone, 0.84), iron = painted(Box::kSoot, Matter::kIron);
    const Paint light = of_window(painted(Box::kDullGold, Matter::kFire, 1), sleeps);
    if (AllAround::is_on()) {
        wall_.surface(1, 1, light, [&](double across, double below) { return Vector{x - half + 2 * half * across, -high + (high - low) * below, 0.15}; });
        for (const double at : {-2.4, 0.0, 2.4}) add_board(x + at, 0.47, low, high - 0.3, 0.15, 0.85, iron);
    } else {
        put(x - half, low, x + half, high, 0.15, light, 0.05);
        for (const double at : {-2.4, 0.0, 2.4}) put(x + at - 0.45, low, x + at + 0.45, high, 0.8, iron, 0.3);
    }
    put(x - half - 1.8, high - 0.3, x + half + 1.8, high + 2.2, 1.7, pale, 0.7);
    for (const double at : {-half - 0.8, half + 0.8}) put(x + at - 0.9, low, x + at + 0.9, high, 1.3, pale, 0.5);
    put(x - half - 2, low - 1.9, x + half + 2, low + 0.1, 2.2, pale, 0.7);
    add_shine(x, 15, 5.2, 5.8, sleeps);
}

// Bottles of clay hang there to dry.
void FrontMaker::add_jar(double x) {
    const double y = line_ + (AllAround::is_on() ? 3.45 : 2.2), low = 6.5 + 1.2 * roll(static_cast<int>(x), 210);
    if (AllAround::is_on()) {
        // The cord bears on the underside of the lip. Its two ends meet behind the head of the peg.
        const Paint twine = painted(Box::kStraw, Matter::kCloth, 0.93);
        const double peg = low + 13;
        wall_.rod({{{x, -peg, 0}, 0.4}, {{x, -peg - 0.23, 4.1}, 0.54}}, wood(Box::kDark));
        for (const double side : {-1.0, 1.0}) {
            to_.surface(1, 1, twine, [&](double along, double down) {
                return Vector{x + side * mix(0.13, 0.97, down) + (along - 0.5) * 0.35, y + 0.14, mix(peg + 0.45, low + 8.44, down)};
            });
        }
        to_.mantle(to_.is_fine() ? 9 : 6, 1, twine, [&](double around, double above) {
            const double turn = 2 * kPi * around;
            return Vector{x + 1.01 * std::sin(turn), y + 1.01 * std::cos(turn), low + 8.28 + 0.46 * above};
        });
        // The lip rests on the cord. Keep the three pots as pale and large as in the drawing.
        const Paint clay = painted(roll(static_cast<int>(x), 211) < 0.5 ? Box::kCopper : Box::kTan, Matter::kClay, 0.94, 0.54);
        const Paint rim = painted(Box::kTan, Matter::kClay, 1.0, 0.8);
        const int sides = to_.is_fine() ? 8 : 6;
        const auto shape = [&](const Paint& paint, std::initializer_list<Modeller::Ring> rings) {
            const int rows = static_cast<int>(rings.size()) - 1;
            to_.surface(sides, rows, paint, [&](double around, double down) {
                const auto ring = rings.begin()[std::lround(down * rows)];
                const double turn = 2 * kPi * around;
                return Vector{x + ring.radius * std::sin(turn), y + ring.radius * std::cos(turn), low + ring.z};
            });
        };
        shape(clay, {{0.82, 8.7}, {0.88, 7.2}, {1.88, 5.2}, {2.1, 3.2}, {1.88, 1.45}, {1.06, 0}});
        shape(rim, {{0.64, 9.3}, {1.16, 9.2}, {1.13, 8.78}, {0.82, 8.7}});
        shape(painted(Box::kDark, Matter::kClay, 0.5), {{0.01, 8.75}, {0.64, 9.3}});
        shape(clay, {{1.06, 0}, {0.01, 0}});
        for (int i = 0; i < 12; i++) {
            for (int k = 0; k < 4; k++) {
                const double angle = (i + k % 2) * (2 * kPi / 12);
                const double far = k / 2;
                add_shade_at(x + 0.85 + 2.75 * std::cos(angle) * far, line_ + 1.24, low + 2.6 + 4.55 * std::sin(angle) * far, body_colour(0, far, 130, Matter::kShade));
            }
        }
        return;
    }
    to_.rod({{{x, y, low + 9}, 0.22}, {{x, line_, low + 13}, 0.22}}, wood(Box::kStraw));
    to_.turned(x, y, {{0.9, low}, {1.9, low + 1.6}, {2.1, low + 4}, {1.5, low + 6.4}, {0.8, low + 7.4}, {0.8, low + 8.6}, {1.2, low + 9.2}, {0.6, low + 9.3}},
               painted(roll(static_cast<int>(x), 211) < 0.5 ? Box::kCopper : Box::kTan, Matter::kClay, 0.85));
}

// The rim of the roof keeps the light from the upper end of the wall: a dark line as the game draws it, and hardly any shade below that. It hangs
// before the wall, and begins behind the rim: from the south of a room one sees further below it.
void FrontMaker::add_eaves_shade() {
    constexpr double kBefore = 2.0, kHigher = kBefore * kTowardsZ / kTowardsY, kBelowRim = 21.8, kBehind = 2.4, kAside = 1.2;
    const bool is_around = AllAround::is_on();
    const double aside = is_around ? 0 : kAside, left = kIn - aside, right = wide_ - kIn + aside, y = line_ + (is_around ? 1.5 : kBefore);
    // Who stands in the street sees all of it.
    for (const auto& [much, far] : {is_around ? std::pair{0.50, 7.0} : std::pair{0.80, 5.0}, {0.20, 12.0}}) {
        const double high = is_around ? kHigh : kBelowRim + kBehind + kHigher, low = high - far;
        const uint32_t dark = body_colour(0, 0, 255 * much, Matter::kShade), none = body_colour(0, 1, 255 * much, Matter::kShade);
        add_shade_at(left, y, high, dark);
        add_shade_at(right, y, high, dark);
        add_shade_at(left, y, low, none);
        add_shade_at(right, y, low, none);
    }
}

// The sides of the jeweller's: dark panels between columns of old gold
void FrontMaker::add_panels() {
    const Paint gold = painted(Box::kDullGold, Matter::kGold, 0.72, 0.85), dark = painted(Box::kIron, Matter::kStone, 0.7, 0.9), panel = painted(Box::kSlateViolet, Matter::kWood, 0.62, 0.8);
    const double left = kIn, right = wide_ - kIn;
    const int fields = std::max(static_cast<int>(std::lround((right - left) / 13)), 1);
    const double field = (right - left) / fields;
    put(left, 0, right, 2.6, 1.4, dark);
    put(left, kHigh - 3.4, right, kHigh - 1.2, 1.5, gold);
    for (int i = 0; i <= fields; i++) {
        const double middle = std::clamp(left + field * i, left + 1.3, right - 1.3);
        put(middle - 1.3, 2.6, middle + 1.3, kHigh - 3.4, 1.7, gold);
        put(middle - 1.9, 2.6, middle + 1.9, 4.2, 2.1, gold);
        put(middle - 1.9, kHigh - 5.2, middle + 1.9, kHigh - 3.4, 2.1, gold);
        if (i == fields) continue;
        put(left + field * i + 3, 5, left + field * (i + 1) - 3, kHigh - 6, 0.7, panel);
        put(left + field * i + 3.8, 9.5, left + field * (i + 1) - 3.8, 10.4, 1.0, gold);
    }
}

// Behind it lies what the game has below its roof. These cover that.
void FrontMaker::add_slabs() {
    constexpr double kLong = 13, kDeep = 8.6, kThick = 0.35, kGap = 0.5;
    const int across = std::max(static_cast<int>(std::lround(wide_ / kLong)), 1);
    for (int row = 0; row < 2; row++) {
        for (int at = -row; at < across; at++) {
            const double left = wide_ * (at + 0.5 * row) / across, right = wide_ * (at + 1 + 0.5 * row) / across, top = line_ + kDeep * row, tone = 0.62 + 0.16 * chance(house_.seed + at, row, 71);
            to_.block({std::max(left, 0.0) + kGap, top + kGap, 0}, {std::min(right, wide_) - kGap, top + kDeep - kGap, kThick}, 0.15, painted(Box::kDarkStone, Matter::kStone, tone, 1, kLies));
        }
    }
}

void FrontMaker::make_other() {
    const bool fine = to_.is_fine();
    switch (house_.front) {
        case House::Front::kPlaster:
            add_timber();
            if (side_ == Side::kBack) add_corner(false), add_corner(true);
            break;
        case House::Front::kRubble: add_courses(0, kHigh - 1.6, fine ? 6.4 : 12, fine ? 3.1 : 5, true); break;
        case House::Front::kBlocks: add_courses(0, kHigh - 1, 11, 5.1, false); break;
        case House::Front::kGolden:
            add_panels();
            if (side_ == Side::kBack) add_slabs();
            add_eaves_shade();
            return;
    }
    add_windows();
    add_eaves_shade();
}

void FrontMaker::add_windows() {
    for (size_t i = 0; i < house_.windows.size(); i++) {
        const double x = house_.windows[i], sleeps = house_.sleeps(i);
        house_.front == House::Front::kBlocks ? add_barred(x, sleeps) : add_window(x, sleeps);
    }
}

void FrontMaker::make() {
    if (side_ != Side::kFront) return make_other();
    const bool fine = to_.is_fine();
    switch (house_.front) {
        case House::Front::kPlaster:
            add_shell(plaster());
            add_plaster_wall();
            break;
        case House::Front::kRubble:
            add_shell(painted(Box::kDarkRed, Matter::kStone, 0.6, 1));
            add_courses(0, kHigh - 1.6, fine ? 6.4 : 12, fine ? 3.1 : 5, true);
            break;
        case House::Front::kBlocks:
            add_shell(painted(Box::kDarkStone, Matter::kStone, 0.6, 1));
            add_courses(0, kHigh - 1, 11, 5.1, false);
            break;
        case House::Front::kGolden:
            add_shell(painted(Box::kBlack, Matter::kVarnish, 0.8, 1));
            add_golden_front(to_, house_);
            for (size_t i = 0; i < house_.windows.size(); i++) {
                if (house_.glow == House::kBright) add_shine(house_.windows[i], 13.4, 5.6, 7.4, house_.sleeps(i));
            }
            break;
    }
    if (house_.front != House::Front::kGolden) add_windows();
    for (const int x : house_.jars) add_jar(x);
    if (house_.front == House::Front::kRubble) put(kIn - 0.5, 22.6, wide_ - kIn + 0.5, 25, 1.2, wood(Box::kDark));
    if (plastered() && house_.door >= 0) add_eaves();
    if (house_.front == House::Front::kPlaster) add_posts();
    else if (house_.front != House::Front::kGolden) add_door();
    if (AllAround::is_on() && house_.door >= 0) {
        add_household(to_, house_, line_);
        // The dark inside of the vine where the shoots part over the lintel.
        if (house_.overgrown()) {
            to_.surface(1, 1, painted(Box::kDarkLeafGreen, Matter::kLeaves, 0.19), [&](double along, double down) {
                const double across = house_.door + HouseDoor::kMiddle + (along - 0.5) * 38;
                return Vector{across, line_ - 19 + 10 * down, kHigh + 12.5 * (1 - down)};
            });
        }
    }
    add_eaves_shade();
}

}  // namespace

// What it stands on, flat stones on trodden earth. One sees them with the shadow of their house when that has gone for an eye behind it (thinning.h).
void add_ground(Modeller& to, const House& house) {
    constexpr double kEarth = 0.1, kHighest = 0.3, kLong = 18, kShort = 12, kGap = 0.3;
    // The lighter qualities have no map of the shade that stands still, so there it is in the colours.
    const double shade = to.is_fine() ? 1 : 0.75, deeper = to.is_fine() ? 1 : 0.42;
    const double right = house.wide() - kIn, bottom = house.deep() - kIn;
    to.block({kIn, kIn, 0}, {right, bottom, kEarth}, 0, painted(Box::kDark, Matter::kEarth, 0.72 * shade, 1));
    const int rows = std::max(static_cast<int>(std::lround((bottom - kIn) / kShort)), 1);
    const double deep = (bottom - kIn) / rows;
    for (int row = 0; row < rows; row++) {
        const double from = kIn + row * deep;
        double left = kIn;
        for (int number = 0; left < right; number++) {
            const double wide = kLong * (number || row % 2 == 0 ? 0.85 + 0.3 * chance(house.seed + number, row, 231) : 0.5), rest = right - left - wide;
            const double to_right = rest < kLong / 3 ? right : left + wide;
            to.block({left + kGap, from + kGap, 0}, {to_right - kGap, from + deep - kGap, kHighest}, 0.12,
                     painted(Box::kStone, Matter::kStone, deeper * (0.74 + 0.24 * chance(house.seed + number, row, 232)), 0.95));
            left = to_right;
        }
    }
}

void add_front(const ModelSpace& ground, const House& house, bool fine, std::vector<Corner>& wall) {
    using Side = FrontMaker::Side;
    if (AllAround::is_on()) {
        const double wide = house.wide(), deep = house.deep();
        const auto build = [&](Side side, const Vector& corner, const Vector& right, const Vector& down, int columns, int rows) {
            House turned = house;
            turned.columns = columns;
            turned.rows = rows;
            turned.door = -1;
            turned.jars.clear();
            turned.seed += 31 * static_cast<int>(side) + 7 * static_cast<int>(right.y);
            // In a field between two beams
            const int middle = columns * kTile / 2, aside = columns * kTile / 4;
            turned.windows = columns >= 13 ? std::vector<int>{middle - aside, middle + aside} : columns >= 6 ? std::vector<int>{middle} : std::vector<int>{};
            ModelSpace space = ground;
            space.corner = ground.place(corner);
            space.right = right;
            space.down = down;
            FrontMaker(space, turned, fine, wall, side).make();
        };
        build(Side::kBack, {wide, deep, 0}, {-1, 0, 0}, {0, -1, 0}, house.columns, house.rows);
        build(Side::kAside, {wide, 0, 0}, {0, 1, 0}, {-1, 0, 0}, house.rows, house.columns);
        build(Side::kAside, {0, deep, 0}, {0, -1, 0}, {1, 0, 0}, house.rows, house.columns);
    }
    FrontMaker(ground, house, fine, wall, Side::kFront).make();
}

}  // namespace beyond
