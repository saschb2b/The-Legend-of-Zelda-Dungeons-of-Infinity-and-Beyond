// The pieces of a broken pot (view/shards.h, pot_cuts.h, pot_shards.h, shard_faces.h) and those that lie in a room (kept_shards.h): each is closed, together they are the pot
// as long as nothing has moved, they lie still soon, never in a wall or over a hole, and only when there are too many of them some are gone. The golden skull breaks the same way
// into pieces of its own (skull_shards.h).
//
//   test_view_shards
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "tests/model_pack.h"
#include "view/all_around.h"
#include "view/bone_picture.h"
#include "view/height_map.h"
#include "view/kept_shards.h"
#include "view/matter.h"
#include "view/painted_shaders.h"
#include "view/pot_shards.h"
#include "view/pots.h"
#include "view/pumpkin_shards.h"
#include "view/pumpkins.h"
#include "view/skull.h"
#include "view/skull_shards.h"
#include "view/snow_globes.h"
#include "view/solids.h"

using namespace beyond;

namespace {

constexpr int kFloors[] = {1, 2, 3, 5, 6, 8, 9};  // where the game has pots
const Vector kGameEye{0, kTowardsY, kTowardsZ}, kLowEye = unit(Vector{0.2, 0.9, 0.42});

std::string say(double number) { return std::to_string(number).substr(0, 6); }

// One that breaks at this place. `number` makes it another one.
BrokenPot pot_that_breaks(PotBlow::Kind kind, int number, const Vector& foot = {100, 100, 0}) {
    BrokenPot pot;
    pot.form = PotForm::of(kFloors[number % 7], 16.0 * (number % 37) + 8, 16.0 * (number / 7) + 8);
    pot.blow.kind = kind;
    const double way = number * 0.7;
    pot.blow.way = {std::sin(way), std::cos(way), 0};
    pot.foot = foot;
    if (kind == PotBlow::kDropped || kind == PotBlow::kThrown) {
        pot.blow.went = pot.blow.way * 2.4 + Vector{0, 0, -1.2};
        pot.blow.axis = unit(cross(Vector{0, 0, 1}, pot.blow.way));
        pot.blow.whirls = 0.12;
        pot.turn = turn_around(pot.blow.axis, 0.4 + 0.5 * (number % 5));
        pot.foot.z += kind == PotBlow::kDropped ? 1 : 9;
    }
    return pot;
}

// Into these pieces
Breakage break_pot(const BrokenPot& pot, bool fine) { return break_pot(pot, cut_pot(pot.form, fine)); }

// A piece of clay so many steps later
ShardLook look_after(int old, double soot = 0) {
    FlyingShard piece;
    piece.matter = Matter::kClay;
    piece.old = old, piece.soot = soot;
    return look_of(piece);
}

const Breakage::Ground kEverywhere = [](const FlyingShard&, double, double) { return Breakage::Spot{}; };

double top_of(const FlyingShard& piece) {
    double top = -1e9;
    for (const Vector& point : piece.body.points) top = std::max(top, piece.at.z + turned(point, piece.turn).z);
    return top;
}

// --- What one sees along a line --------------------------------------------------------------------------------------

struct Hit {
    double nearest = -1e9, last = -1e9;  // the face that is nearest to the eye, and the one that is drawn last
    double u = 0, v = 0, light = 0;      // what the nearest one shows
    Vector faces;
    bool any() const { return nearest > -1e8; }
};

// The line through this point to the eye. `in_rows`: the last two corners of a face are the other way round, as ShapeMaker has them.
Hit look(const std::vector<Corner>& corners, bool in_rows, const Vector& from, const Vector& eye) {
    const Vector right = unit(std::fabs(eye.z) > 0.9 ? Vector{1, 0, 0} : cross({0, 0, 1}, eye)), up = cross(eye, right);
    Hit hit;
    for (size_t i = 0; i + 3 < corners.size(); i += 4) {
        const size_t kInRows[] = {0, 1, 3, 2};
        const auto corner = [&](size_t k) -> const Corner& { return corners[i + (in_rows ? kInRows[k] : k)]; };
        const auto at = [&](size_t k) { return Vector{static_cast<double>(corner(k).x), static_cast<double>(corner(k).y), static_cast<double>(corner(k).z)} - from; };
        for (const size_t second : {size_t{1}, size_t{2}}) {
            const size_t three[] = {0, second, second + 1};
            double x[3], y[3];
            for (size_t k = 0; k < 3; k++) x[k] = dot(at(three[k]), right), y[k] = dot(at(three[k]), up);
            const double whole = (x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]);
            if (std::fabs(whole) < 1e-9) continue;
            const double one = (-x[0] * (y[2] - y[0]) + y[0] * (x[2] - x[0])) / whole, two = (-(x[1] - x[0]) * y[0] + (y[1] - y[0]) * x[0]) / whole;
            if (one < 0 || two < 0 || one + two > 1) continue;
            const double shares[] = {1 - one - two, one, two};
            double near = 0, u = 0, v = 0, light = 0, across = 0, down = 0;
            for (size_t k = 0; k < 3; k++) {
                const Corner& there = corner(three[k]);
                near += shares[k] * dot(at(three[k]), eye);
                u += shares[k] * static_cast<double>(there.u), v += shares[k] * static_cast<double>(there.v);
                light += shares[k] * (there.colour >> 16 & 255) / 255.0;
                across += shares[k] * ((there.colour & 255) - 128.0) / 127, down += shares[k] * ((there.colour >> 8 & 255) - 128.0) / 127;
            }
            hit.last = near;
            if (near <= hit.nearest) continue;
            hit.nearest = near;
            hit.u = u, hit.v = v, hit.light = light;
            hit.faces = {across, down, std::sqrt(std::max(1 - across * across - down * down, 0.0))};
        }
    }
    return hit;
}

// Calls `act(point)` for places in a square across the way to the eye.
template <typename Act>
void each_line(const Vector& middle, const Vector& eye, double wide, double step, Act&& act) {
    const Vector right = unit(std::fabs(eye.z) > 0.9 ? Vector{1, 0, 0} : cross({0, 0, 1}, eye)), up = cross(eye, right);
    for (double a = -wide; a <= wide; a += step) {
        for (double b = -wide; b <= wide; b += step) act(middle + right * a + up * b);
    }
}

// --- The pieces of a pot ---------------------------------------------------------------------------------------------

constexpr double kPi = 3.14159265358979323846;

// So much of the lip belongs to a piece, in degrees around the pot
double part_of_lip(const Shard& piece) {
    constexpr double kLip = 9.5;  // so high
    std::vector<double> around;
    for (const Vector& point : piece.points) {
        const Vector at = point + piece.middle;
        if (at.z > kLip) around.push_back(std::atan2(at.x, at.y) * 180 / kPi);
    }
    if (around.empty()) return 0;
    std::sort(around.begin(), around.end());
    double gap = around.front() + 360 - around.back();
    for (size_t i = 1; i < around.size(); i++) gap = std::max(gap, around[i] - around[i - 1]);
    return 360 - gap;
}

// How much higher the rim of its foot stands on one side than on another
double unevenness_of(const Shard& foot) {
    constexpr int kParts = 12;
    double highest[kParts] = {};
    for (const Vector& point : foot.points) {
        const Vector at = point + foot.middle;
        double& high = highest[static_cast<int>((std::atan2(at.x, at.y) / (2 * kPi) + 0.5) * kParts) % kParts];
        high = std::max(high, at.z);
    }
    const auto [low, high] = std::minmax_element(std::begin(highest), std::end(highest));
    return *high - *low;
}

// Every edge of it belongs to two of its faces.
void check_closed(const Shard& piece, const std::string& who) {
    std::map<std::pair<int, int>, int> edges;
    int against = 0;
    for (const Shard::Face& face : piece.faces) {
        const auto point = [&](size_t k) { return piece.points[face.points[k]]; };
        Vector faces_there;
        for (size_t k = 0; k < 4; k++) {
            faces_there = faces_there + Vector{static_cast<double>(face.x[k]), static_cast<double>(face.y[k]), static_cast<double>(face.z[k])};
            const int from = face.points[k], to = face.points[(k + 1) % 4];
            if (from != to) edges[{from, to}]++;
        }
        // Something so small that nobody can see it faces nowhere.
        const Vector out = cross(point(2) - point(0), point(3) - point(1));
        against += dot(faces_there, out) < 0 && length(out) > 0.1;
    }
    int open = 0;
    for (const auto& [edge, count] : edges) {
        const auto back = edges.find({edge.second, edge.first});
        open += back == edges.end() || back->second != count;  // Where a crack goes through the corner of a hole a piece may hold together at that corner alone: two each way.
    }
    check(open == 0, who + "a piece is closed, but " + std::to_string(open) + " edges are not");
    check(against == 0, who + "all of its faces look out of it, but for " + std::to_string(against));
}

void test_cuts() {
    double least = 1e9, most = 0;
    for (int number = 0; number < 70; number++) {
        for (const bool fine : {true, false}) {
            const PotForm form = PotForm::of(kFloors[number % 7], 16.0 * number + 8, 40);
            const double way = number * 0.9;
            std::vector<Shard> pieces = cut_pot(form, fine);
            for (Shard& piece : pieces) {
                if (number % 5) piece.break_edges(Vector{6.1 * std::sin(way), 6.1 * std::cos(way), 4.5} - piece.middle);
            }
            const std::string who = "pot " + std::to_string(number) + (fine ? ": " : ", coarse: ");
            double weight = 0;
            size_t faces = 0;
            int large = 0;
            check(unevenness_of(pieces.front()) > (fine ? 1.6 : 1.1), who + "its foot is broken all around and no bowl, but only by " + say(unevenness_of(pieces.front())));
            for (const Shard& piece : pieces) {
                check(part_of_lip(piece) < (fine ? 110 : 120), who + "no piece has much more than a quarter of its lip, but one has " + say(part_of_lip(piece)) + " degrees");
                check_closed(piece, who);
                check(piece.weight > 0.2 && piece.far < 7, who + "it weighs something, and fits into the pot");
                check(piece.faces.size() <= 80, who + "it has " + std::to_string(piece.faces.size()) + " faces");
                if (!piece.is_chip) weight += piece.weight;
                faces += piece.faces.size();
                large += piece.is_large;
            }
            check(large == 4, who + "four large ones come out of its belly");
            check(pieces.size() <= (fine ? 20 : 9) && 2 * faces <= (fine ? 900 : 520), who + std::to_string(pieces.size()) + " pieces, " + std::to_string(2 * faces) + " triangles");
            if (fine) least = std::min(least, weight), most = std::max(most, weight);
        }
    }
    check(most / least < 1.06, "however it is cut, all pieces are the whole pot: " + say(least) + " to " + say(most));
}

// Pots near him are cut before anybody breaks them, and that makes no difference to their pieces.
void test_cut_ahead() {
    for (const bool fine : {true, false}) {
        PotCuts cuts;
        cuts.open(fine);
        std::vector<PotForm> forms;
        for (int i = 0; i < PotCuts::kMost + 3; i++) forms.push_back(PotForm::of(1, 16.0 * i + 8, 40));
        const auto go_on = [&](int steps) {
            for (int step = 0; step < steps; step++) {
                for (size_t i = 0; i < forms.size(); i++) cuts.expect(forms[i], 10.0 * static_cast<double>(forms.size() - i));
                cuts.go_on();
            }
        };
        go_on(20);
        check(cuts.ready() >= 1, "after a third of a second one is ready");
        go_on(20 * PotCuts::kMost);
        check(cuts.ready() == PotCuts::kMost, "and then all that are near");
        const auto is_same = [&](const PotForm& form) {
            const std::vector<Shard> made = cut_pot(form, fine), taken = cuts.take(form);
            bool same = made.size() == taken.size();
            for (size_t i = 0; same && i < made.size(); i++) {
                same = made[i].weight == taken[i].weight && made[i].points.size() == taken[i].points.size() && made[i].faces.size() == taken[i].faces.size() && length(made[i].middle - taken[i].middle) == 0;
            }
            return same;
        };
        check(is_same(forms.back()) && cuts.ready() == PotCuts::kMost - 1, "whoever breaks the nearest one gets its pieces");
        check(is_same(forms.front()) && cuts.ready() == PotCuts::kMost - 1, "and those of one that nobody has expected as well");
        cuts.open(!fine);
        check(cuts.ready() == 0, "In another quality all of them are cut anew");
    }
}

// As long as nothing has moved, whoever looks at the pieces sees the pot.
void test_first_step() {
    int all = 0, others = 0;
    for (int number = 0; number < 14; number++) {
        for (const bool fine : {true, false}) {
            const PotBlow::Kind kind = number % 2 ? PotBlow::kThrown : PotBlow::kStruck;
            const BrokenPot pot = pot_that_breaks(kind, number, {0, 0, 0});
            const Breakage broken = break_pot(pot, fine);
            const Vector eye = number % 3 == 2 ? kLowEye : kGameEye, middle = pot.foot + Vector{0, 0, pot.middle};
            std::vector<Corner> pieces;
            for (const FlyingShard& piece : broken.pieces) {
                check(piece.seen(0.7).at.x == piece.at.x, "nothing has moved yet");
                add_flying(piece.body, piece.seen(0), look_of(piece), middle + eye * 400, pieces);
            }
            std::vector<Corner> whole = paint_pot({}, 0, fine);
            for (Corner& corner : whole) corner.x += static_cast<float>(pot.foot.x - kPotX), corner.y += static_cast<float>(pot.foot.y - kPotY), corner.z += static_cast<float>(pot.foot.z);
            // The pot stands, so instead of it the line is turned.
            const Turn undone{-pot.turn.x, -pot.turn.y, -pot.turn.z, pot.turn.w};
            const Vector right = cross({0, 0, 1}, eye), up = cross(eye, unit(right));
            // What the pot shows there. Near its outline a little further on lies quite another place, so what is beside it counts as well.
            const auto has = [&](const Vector& from, const Hit& now) {
                const Hit before = look(whole, true, middle + turned(from - middle, undone), turned(eye, undone));
                if (!now.any() || !before.any()) return now.any() == before.any();
                if (now.v > PotLine::kMouth && before.v > PotLine::kMouth) return true;  // It is dark in there, however deep.
                // The same field, and the same tooth: so many eighths around it, and so far on its line. Its foot has only one of those.
                const bool is_foot = now.v < 0.4 && before.v < 0.4;
                const double aside = is_foot ? 0 : std::remainder(now.u - (before.u - 8.0 * pot.form.turned / PotForm::kSides), 8);
                return std::fabs(now.nearest - before.nearest) < 0.5 && std::fabs(aside) < 0.16 && std::fabs(now.v - before.v) < 0.6;
            };
            int places = 0, wrong = 0;
            each_line(middle, eye, 7.5, 0.3, [&](const Vector& from) {
                const Hit now = look(pieces, false, from, eye);
                places += now.any();
                bool is_same = has(from, now);
                for (int i = 0; i < 8 && !is_same; i++) {
                    const double way = i * 0.7853981633974483;
                    is_same = has(from + right * (0.3 * std::cos(way)) + up * (0.3 * std::sin(way)), now);
                }
                wrong += !is_same;
            });
            check(wrong < places * (fine ? 0.08 : 0.10), "pot " + std::to_string(number) + (fine ? "" : ", coarse") + ": the pieces are the pot, but " + std::to_string(wrong) + " of " + std::to_string(places) + " places are not");
            all += places, others += wrong;
        }
    }
    check(others < all * 0.05, "What differs are the cracks: " + std::to_string(others) + " of " + std::to_string(all) + " places");
}

// On its outside a piece shows the fields that it had in the pot, in all of their light. Where it has broken, and on its inside, there is raw clay, and that was dark as long as the pot was whole.
void test_fields_of_pieces() {
    for (int number = 0; number < 14; number++) {
        const BrokenPot pot = pot_that_breaks(PotBlow::kStruck, number, {0, 0, 0});
        for (const bool fine : {true, false}) {
            const std::string who = "pot " + std::to_string(number) + (fine ? ": " : ", coarse: ");
            int raw = 0, wall = 0, dark = 0, away = 0;
            for (const Shard& piece : cut_pot(pot.form, fine)) {
                for (const Shard::Face& face : piece.faces) {
                    (face.is_raw ? raw : wall)++;
                    for (size_t k = 0; k < 4; k++) {
                        dark += !face.is_raw && (face.light[k] != 1 || face.whole[k] != 1);
                        away += face.v[k] < 0 || static_cast<double>(face.v[k]) > PotLine::kAll || std::fabs(face.u[k]) > 24;
                    }
                }
            }
            check(raw > 20 && wall > 20, who + "it has " + std::to_string(wall) + " faces of its wall and " + std::to_string(raw) + " of raw clay");
            check(dark == 0 && away == 0, who + std::to_string(dark) + " corners are darker than their field, and " + std::to_string(away) + " are not on its line");
        }
    }
}

// In the air each of them has a thin dark line around it, and none any more on the floor.
void test_line() {
    const auto count = [](const std::vector<Corner>& corners, int kind) {
        return std::count_if(corners.begin(), corners.end(), [&](const Corner& corner) { return static_cast<int>(corner.colour >> 24) % 4 == kind; });
    };
    for (int number = 0; number < 14; number++) {
        Breakage broken = break_pot(pot_that_breaks(PotBlow::kStruck, number), true);
        for (int i = 0; i < 6; i++) broken.step(kEverywhere);
        for (const FlyingShard& piece : broken.pieces) {
            std::vector<Corner> flies, lies;
            add_flying(piece.body, piece.seen(0), look_of(piece), piece.at + kGameEye * 400, flies);
            add_lying(piece, look_of(piece), lies);
            const auto line = count(flies, PaintedPart::kLine);
            check(line > 0 && static_cast<int>(flies.front().colour >> 24) % 4 == PaintedPart::kLine && static_cast<int>(flies.back().colour >> 24) % 4 != PaintedPart::kLine, "its line comes before all of it");
            check(line / 4 <= static_cast<long>(piece.body.faces.size()), "and has a face for each that looks away");
            check(count(lies, PaintedPart::kLine) == 0 && count(lies, PaintedPart::kWall) == 0, "what lies there has none, and no gleam");
        }
    }
}

void test_look() {
    check(look_after(0).open == 0 && look_after(0).light == 1, "at first nobody sees that it is open");
    for (int old = 1; old < 60; old++) {
        const ShardLook before = look_after(old - 1), now = look_after(old);
        check(now.open >= before.open && now.open <= 1 && now.light <= before.light && now.light > 0.7, "then light falls into it, and dust falls on it");
    }
    check(look_after(8).open == 1, "after some steps all of it is open");
    check(look_after(40, 1).light < look_after(40).light * 0.7 && look_after(0, 1).light == 1, "A bomb leaves soot on them, but nobody sees that before they fly");
}

// --- How they fly and fall -------------------------------------------------------------------------------------------

// A room with a wall around it, a hole, a stair on which nothing may lie, and the plate of the pot
struct Hall {
    static constexpr double kWide = 150;
    // `less`: without what is so near to its edge
    static bool is_wall(double x, double y, double less = 0) { return x < 16 - less || y < 16 - less || x > kWide - 16 + less || y > kWide - 16 + less; }
    static bool is_hole(double x, double y, double less = 0) { return std::hypot(x - 112, y - 50) < 13 - less; }
    static bool is_stair(double x, double y) { return x > 24 && x < 40 && y > 90 && y < 118; }
    static bool is_plate(double x, double y) { return std::fabs(x - 75) < 7 && std::fabs(y - 75) < 7; }
    static Breakage::Spot at(const FlyingShard&, double x, double y) {
        Breakage::Spot spot;
        spot.kind = is_wall(x, y) ? Breakage::Spot::kWall : is_hole(x, y) ? Breakage::Spot::kGone : Breakage::Spot::kFree;
        if (is_stair(x, y)) spot.push_y = 0.5;
        if (is_plate(x, y)) spot.floor = 1.65;
        return spot;
    }
};

// How far one of them reaches into the wall
double in_wall(const FlyingShard& piece) {
    double most = 0;
    for (const Vector& own : piece.body.points) {
        const Vector at = piece.at + turned(own, piece.turn);
        most = std::max({most, 16 - at.x, 16 - at.y, at.x - (Hall::kWide - 16), at.y - (Hall::kWide - 16)});
    }
    return most;
}

// Pots stand close to walls. Those in the north are half in it as the room has it, so some of their pieces begin there.
void test_walls() {
    for (const PotBlow::Kind kind : {PotBlow::kStruck, PotBlow::kDropped, PotBlow::kThrown, PotBlow::kBlown}) {
        int pieces = 0, late = 0, deep = 0;
        double most = 0;
        for (int number = 0; number < 96; number++) {
            const double along = 30 + number % 24 * 2;
            const Vector foot = number % 4 == 0 ? Vector{along, 20, 0} : number % 4 == 1 ? Vector{22, along, 0} : number % 4 == 2 ? Vector{Hall::kWide - 22, along + 30, 0} : Vector{along, Hall::kWide - 18, 0};
            Breakage broken = break_pot(pot_that_breaks(kind, number, foot), number % 5 != 0);
            for (int i = 0; i < Breakage::kLongest + Breakage::kPatient + 2; i++) broken.step(Hall::at);
            for (const FlyingShard& piece : broken.pieces) {
                if (piece.is_gone || Hall::is_stair(piece.at.x, piece.at.y)) continue;
                const double in = in_wall(piece);
                pieces++, late += !piece.rests, deep += in > 0.8;
                most = std::max(most, in);
            }
        }
        const std::string who = "at a wall, way " + std::to_string(kind) + ": ", of = " of " + std::to_string(pieces);
        check(late == 0, who + "all come to rest, but for " + std::to_string(late) + of);
        check(deep == 0, who + "none reaches into it, but for " + std::to_string(deep) + of + ", up to " + say(most));
    }
}

// Straight ahead there is only more of the wall for whatever has got into the corner of one. It comes out over that.
void test_corner() {
    const auto is_wall = [](double x, double y) { return x > 100 || y < 100; };
    const Breakage::Ground ground = [&](const FlyingShard&, double x, double y) {
        Breakage::Spot spot;
        spot.kind = is_wall(x, y) ? Breakage::Spot::kWall : Breakage::Spot::kFree;
        return spot;
    };
    for (int number = 0; number < 6; number++) {
        Breakage broken = break_pot(pot_that_breaks(PotBlow::kDropped, number), true);
        for (size_t i = 0; i < broken.pieces.size(); i++) {
            FlyingShard& piece = broken.pieces[i];
            const double deep = 0.6 + 0.2 * static_cast<double>(i % 20);
            piece.at = {100 + deep, 100 - deep, piece.at.z};
            piece.goes = {};
        }
        for (int i = 0; i < Breakage::kLongest + 40; i++) broken.step(ground);
        for (const FlyingShard& piece : broken.pieces) check(piece.is_gone || !is_wall(piece.at.x, piece.at.y), "what is in the corner of a wall comes out over it");
    }
}

void test_ways() {
    const double kStands = 0.78 * PotLine::profile().ball.across;  // higher than any piece is that lies flat
    for (const PotBlow::Kind kind : {PotBlow::kStruck, PotBlow::kDropped, PotBlow::kThrown, PotBlow::kBlown}) {
        const char* const kNames[] = {"struck: ", "dropped: ", "thrown: ", "blown: "};
        const std::string who = kNames[kind];
        int pieces = 0, gone = 0, late = 0, upright = 0, soon = 0, near = 0;
        double far = 0;
        for (int number = 0; number < 120; number++) {
            const Vector foot{24.0 + (number * 37) % 100, 24.0 + (number * 53) % 100, 0};
            if (Hall::is_hole(foot.x, foot.y)) continue;
            Breakage broken = break_pot(pot_that_breaks(kind, number, foot), number % 4 != 0);
            const bool has_treasure = number % 3 == 0;
            if (has_treasure) broken.treasures = {foot};
            for (int i = 0; i < Breakage::kLongest + 6; i++) {
                broken.step(Hall::at);
                if (i == 60) soon += static_cast<int>(std::count_if(broken.pieces.begin(), broken.pieces.end(), [](const FlyingShard& piece) { return piece.rests || piece.is_gone; }));
            }
            for (const FlyingShard& piece : broken.pieces) {
                pieces++;
                gone += piece.is_gone;
                if (piece.is_gone) continue;
                const bool is_on_stair = Hall::is_stair(piece.at.x, piece.at.y);
                late += !piece.rests && !is_on_stair;
                check(!piece.rests || !is_on_stair, who + "nothing lies on a stair");
                if (!piece.rests) continue;
                check(!Hall::is_wall(piece.at.x, piece.at.y, 0.5), who + "nothing lies in a wall, as at " + say(piece.at.x) + ", " + say(piece.at.y));
                check(!Hall::is_hole(piece.at.x, piece.at.y, 0.5), who + "nor over a hole");
                const double floor = Hall::is_plate(piece.at.x, piece.at.y) ? 1.65 : 0;
                check(std::fabs(piece.floor - floor) < 1.7 && piece.low == 0, who + "it lies on its floor");
                upright += top_of(piece) - piece.floor > kStands;
                near += has_treasure && std::hypot(piece.at.x - foot.x, piece.at.y - foot.y) <= Breakage::kFree;
                far = std::max(far, std::hypot(piece.at.x - foot.x, piece.at.y - foot.y));
            }
        }
        check(gone > 0 && gone < pieces / 4, who + "some fall into the hole, " + std::to_string(gone) + " of " + std::to_string(pieces));
        check(late <= pieces / 200, who + "all lie still after " + std::to_string(Breakage::kLongest) + " steps, but for " + std::to_string(late));
        check(near <= pieces / 500, who + "what came out of the pot lies free, but for " + std::to_string(near) + " of " + std::to_string(pieces) + " pieces");
        check(soon > pieces * (kind == PotBlow::kBlown ? 0.55 : 0.8), who + "most of them after a second, " + std::to_string(soon) + " of " + std::to_string(pieces));
        check(upright < pieces / 25, who + "few of them stand, " + std::to_string(upright) + " of " + std::to_string(pieces));
    }
}

// It is fired clay: it does not fly high, and what comes down bounces a little.
void test_weight() {
    for (const PotBlow::Kind kind : {PotBlow::kStruck, PotBlow::kDropped, PotBlow::kThrown}) {
        double highest = 0, bounces = 0, pieces = 0;
        for (int number = 0; number < 60; number++) {
            Breakage broken = break_pot(pot_that_breaks(kind, number), true);
            const double begins = broken.from.z;
            for (int i = 0; i < Breakage::kLongest; i++) {
                broken.step(kEverywhere);
                for (const FlyingShard& piece : broken.pieces) highest = std::max(highest, piece.low - begins);
            }
            for (const FlyingShard& piece : broken.pieces) bounces += piece.bounces, pieces++;
        }
        check(highest < 21, "nothing flies higher than over the pot itself, but " + say(highest));
        check(bounces / pieces > 1 && bounces / pieces < 5, "each bounces a few times, " + say(bounces / pieces));
    }
}

// --- What one sees of them -------------------------------------------------------------------------------------------

// Nothing is drawn over what is nearer to the eye.
void test_faces() {
    int all[2] = {}, wrong[2] = {};
    for (int number = 0; number < 24; number++) {
        Breakage broken = break_pot(pot_that_breaks(static_cast<PotBlow::Kind>(number % 3), number), number % 4 != 3);
        for (int i = 0; i < 14; i++) broken.step(kEverywhere);
        for (const bool lies : {false, true}) {
            for (int i = 0; lies && i < Breakage::kLongest; i++) broken.step(kEverywhere);
            for (const FlyingShard& piece : broken.pieces) {
                if (piece.body.is_chip) continue;
                const Vector eye = number % 2 ? kLowEye : kGameEye;
                std::vector<Corner> faces;
                if (lies) add_lying(piece, look_after(40), faces);
                else add_flying(piece.body, piece.seen(0), look_after(8), piece.at + eye * 400, faces);
                check(!faces.empty() && faces.size() / 4 <= piece.body.faces.size(), "one sees some of its faces");
                each_line(piece.at, eye, 6, 0.5, [&](const Vector& from) {
                    const Hit hit = look(faces, false, from, eye);
                    if (!hit.any()) return;
                    all[lies]++;
                    wrong[lies] += hit.last < hit.nearest - 0.7;
                });
            }
        }
    }
    check(wrong[0] < all[0] / 60, "what flies is drawn from the back to the front, but for " + std::to_string(wrong[0]) + " of " + std::to_string(all[0]) + " places");
    check(wrong[1] < all[1] / 60, "and so is what lies there, but for " + std::to_string(wrong[1]) + " of " + std::to_string(all[1]));
}

// An eye behind the player is low and on any side of them. What lies there is as closed for that as in the air.
void test_all_around() {
    constexpr double kDegree = 0.017453292519943295;
    int all = 0, open[2] = {}, through = 0;
    for (int number = 0; number < 12; number++) {
        Breakage broken = break_pot(pot_that_breaks(static_cast<PotBlow::Kind>(number % 3), number), number % 4 != 3);
        for (int i = 0; i < Breakage::kLongest; i++) broken.step(kEverywhere);
        const double side = number * 77 * kDegree, high = (8 + number % 4 * 13) * kDegree;
        const Vector eye{std::sin(side) * std::cos(high), std::cos(side) * std::cos(high), std::sin(high)};
        for (const FlyingShard& piece : broken.pieces) {
            if (piece.body.is_chip) continue;
            std::vector<Corner> closed, lies[2];
            add_flying(piece.body, piece.seen(0), look_after(40), piece.at + eye * 4000, closed);
            for (const bool around : {false, true}) {
                AllAround::set(around);
                add_lying(piece, look_after(40), lies[around]);
            }
            AllAround::set(false);
            each_line(piece.at, eye, 6, 0.5, [&](const Vector& from) {
                const Hit there = look(closed, false, from, eye);
                if (!there.any()) return;
                all++;
                for (const bool around : {false, true}) open[around] += look(lies[around], false, from, eye).nearest < there.nearest - 0.02;
                through += look(lies[true], false, from, eye).nearest > there.nearest + 0.02;
            });
        }
    }
    check(open[1] == 0 && all > 2000, "nobody looks into a piece from behind the player: " + std::to_string(open[1]) + " of " + std::to_string(all) + " places");
    check(open[0] > 0, "and that is what the eye above leaves out");
    // Where a crack has made a wall very thin its far side comes through by less than a pixel.
    check(through <= all / 1000, "and nothing of its other side lies before it: " + std::to_string(through) + " of " + std::to_string(all));
    // Those that lie there already get their other sides once he is seen from behind.
    KeptShards shards;
    shards.add(break_pot(pot_that_breaks(PotBlow::kStruck, 5), true), true);
    for (int i = 0; i < 200; i++) shards.step(kEverywhere);
    const auto faces = [&] {
        size_t count = 0;
        for (const KeptShards::Lying& one : shards.lying()) count += one.corners.size() / 4;
        return count;
    };
    const size_t before = faces();
    const uint32_t version = shards.version();
    AllAround::set(true);
    shards.look_again();
    check(faces() > before && shards.version() != version, "what lies there gets its other sides");
    AllAround::set(false);
    shards.look_again();
    check(faces() == before, "and loses them again");
}

// What was up in the air was seen further away than it was. Its pieces come back to where it really was, whichever way the eye looks.
void test_leaning() {
    for (int number = 0; number < 8; number++) {
        const double side = number * 45 * 0.017453292519943295;
        BrokenPot pot = pot_that_breaks(PotBlow::kThrown, number, {100, 100, 14});
        const Breakage straight = break_pot(pot, true);
        pot.back = {std::sin(side), std::cos(side), 0};
        pot.slants = 0.6;
        pot.leans = 7;
        Breakage leaning = break_pot(pot, true), there = straight;
        for (int i = 0; i < Breakage::kLongest; i++) leaning.step(kEverywhere), there.step(kEverywhere);
        for (size_t i = 0; i < leaning.pieces.size(); i++) {
            const Vector far = leaning.pieces[i].at - there.pieces[i].at - pot.back * 7;
            check(length(far) < 1e-6 && leaning.pieces[i].leans == 0, "a piece comes down where it was, and not where one saw it: " + say(length(far)));
        }
    }
}

void test_shades() {
    for (int number = 0; number < 20; number++) {
        Breakage broken = break_pot(pot_that_breaks(PotBlow::kStruck, number), true);
        for (int i = 0; i < Breakage::kLongest; i++) {
            broken.step(kEverywhere);
            for (const FlyingShard& piece : broken.pieces) {
                const ShardShade shade = shade_of(piece, piece.seen(0));
                check(shade.dark >= 0 && shade.dark <= 1 && shade.wide < 9 && std::fabs(shade.y - piece.at.y) < 5, "the dark below it is there where it is");
                if (piece.rests) check(shade.dark > 0.98 && std::fabs(shade.x - piece.at.x) < 5, "and darkest when it lies");
            }
        }
    }
}

// --- The golden skull ------------------------------------------------------------------------------------------------

Breakage break_skull(PotBlow::Kind kind, int number, bool fine, const Vector& foot = {100, 100, 0}) {
    BrokenPot pot = pot_that_breaks(kind, number, foot);
    pot.what = Breaks::kSkull;
    pot.which = number;
    pot.middle = kSkullMiddle;
    BodyCuts cuts;
    cuts.open(fine);
    return break_pot(pot, cuts.take(pot.what, number));
}

// How large a face is, as the two triangles that are drawn for it
template <typename At>
double size_of(At&& at) { return (length(cross(at(1) - at(0), at(2) - at(0))) + length(cross(at(2) - at(0), at(3) - at(0)))) / 2; }

// How large the part of the wall is that this piece has, without its inner side and its edges. Glass has the same colour on both sides.
double part_of_wall(const Shard& piece, const ShellCut& cut) {
    double wall = 0;
    for (const Shard::Face& face : piece.faces) {
        const auto at = [&](size_t k) { return piece.points[face.points[k]]; };
        const bool is_wall = face.matter == cut.matter && (cut.matter == Shard::kOwn ? face.u[0] != cut.inner_u && face.u[0] != cut.edge_u : !face.is_raw);
        if (is_wall) wall += size_of(at);
    }
    return wall;
}

const char* name_of(Breaks what) { return what == Breaks::kSkull ? "skull " : what == Breaks::kPumpkin ? "pumpkin " : "globe "; }

// Its plate is free again soon, but for its face or the foot of a pumpkin: most of the others come to rest beside that. In the open they fly on past it, and in a row of them beside a wall they come back
// from that and from the next plates to where the floor is free.
void test_spread(Breaks what) {
    constexpr double kPlate = 7.4, kHigh = 1.65, kWall = 91;  // half its width, how high it is, and the wall in the west
    const Vector foot{100, 100, kHigh};
    BodyCuts cuts;
    cuts.open(true);
    for (int which = 0; which < 6; which++) {
        const auto kind = static_cast<PotBlow::Kind>(which % 3);
        const bool is_row = which >= 3;
        int all = 0, away = 0, faces = 0;
        std::vector<double> ways;
        for (int number = 0; number < 36; number++) {
            BrokenPot pot = pot_that_breaks(kind, number, foot);
            pot.what = what, pot.which = number, pot.middle = turning_point(what, number).z;
            if (is_row) {
                pot.blow.way = {-1, 0, 0}, pot.blow.went = Vector{-length(pot.blow.went), 0, 0};
                pot.free = 0b10000011, pot.blocked = 0b01111100;  // the east and what is beside it, and the rest
            }
            Breakage broken = break_pot(pot, cuts.take(what, number));
            const auto is_plate = [&](double x, double y) { return std::fabs(x - foot.x) < kPlate && (is_row || std::fabs(y - foot.y) < kPlate); };
            for (int i = 0; i < Breakage::kLongest; i++) {
                broken.step([&](const FlyingShard&, double x, double y) {
                    Breakage::Spot spot;
                    if (is_row && x < kWall) spot.kind = Breakage::Spot::kWall;
                    if (is_plate(x, y)) spot.floor = kHigh;
                    return spot;
                });
            }
            for (size_t i = 0; i < broken.pieces.size(); i++) {
                const FlyingShard& piece = broken.pieces[i];
                if (!piece.body.is_large) continue;
                const double far = std::hypot(piece.at.x - foot.x, piece.at.y - foot.y);
                const bool is_out = !is_plate(piece.at.x, piece.at.y);
                if (i == 0) faces += !is_out;
                else all++, away += is_out, ways.push_back(far);
            }
        }
        std::sort(ways.begin(), ways.end());
        const std::string who = std::string(name_of(what)) + (is_row ? "in a row, " : "in the open, ") + (kind == PotBlow::kStruck ? "struck: " : kind == PotBlow::kDropped ? "dropped: " : "thrown: ");
        printf("%s%d of %d large pieces leave the plate, half of them come %.1f far and one in ten %.1f, and %d of 36 first ones stay\n", who.c_str(), away, all, ways[ways.size() / 2], ways[ways.size() * 9 / 10], faces);
        // What was thrown against a wall has lost most of its speed there.
        check(away * 100 >= all * (!is_row ? 60 : kind == PotBlow::kThrown ? 35 : what == Breaks::kSkull ? 65 : 50), who + "most of the large pieces leave its plate");
        check(kind != PotBlow::kStruck || faces >= 30, who + "its face or its foot stays there");
    }
}

// A button below it is free after that.
void test_button() {
    BodyCuts bodies;
    PotCuts pots;
    for (int number = 0; number < 80; number++) {
        const Vector foot{100, 100, 1.65};
        BrokenPot pot = pot_that_breaks(PotBlow::kStruck, number, foot);
        pot.what = std::array{Breaks::kClayPot, Breaks::kSkull, Breaks::kPumpkin, Breaks::kGlobe}[static_cast<size_t>(number % 4)];
        pot.which = number / 4, pot.on_button = true;
        const bool is_clay = pot.what == Breaks::kClayPot;
        Breakage broken = break_pot(pot, is_clay ? pots.take(pot.form) : bodies.take(pot.what, pot.which));
        broken.treasures = {foot};
        for (int i = 0; i < Breakage::kLongest; i++) broken.step([](const FlyingShard&, double, double) { return Breakage::Spot{}; });
        for (const FlyingShard& piece : broken.pieces) {
            const double far = std::hypot(piece.at.x - foot.x, piece.at.y - foot.y);
            check(far > Breakage::reach_of(piece) - 0.6, (is_clay ? "pot " : name_of(pot.what)) + std::to_string(number) + ": a piece that reaches " + say(piece.body.far) + " lies " + say(far) + " beside the button");
        }
    }
}

// Two of them side by side below a wall, and what was in each lies free after that.
void test_two_treasures() {
    BodyCuts bodies;
    PotCuts pots;
    const auto ground = [](const FlyingShard&, double, double y) {
        Breakage::Spot spot;
        if (y < 92) spot.kind = Breakage::Spot::kWall;
        return spot;
    };
    int all = 0, near = 0;
    for (int number = 0; number < 120; number++) {
        const Vector foot{100, 100, 0}, beside{116, 100, 0};
        BrokenPot pot = pot_that_breaks(number % 8 < 4 ? PotBlow::kStruck : PotBlow::kDropped, number, foot);
        pot.what = std::array{Breaks::kClayPot, Breaks::kSkull, Breaks::kPumpkin, Breaks::kGlobe}[static_cast<size_t>(number % 4)];
        pot.which = number / 4;
        Breakage broken = break_pot(pot, pot.what == Breaks::kClayPot ? pots.take(pot.form) : bodies.take(pot.what, pot.which));
        broken.treasures = {foot, beside};
        for (int i = 0; i < Breakage::kLongest + 40; i++) broken.step(ground);
        for (const FlyingShard& piece : broken.pieces) {
            const double far = std::min(std::hypot(piece.at.x - foot.x, piece.at.y - foot.y), std::hypot(piece.at.x - beside.x, piece.at.y - beside.y));
            all++, near += far < Breakage::kFree;
        }
    }
    check(near * 200 <= all, std::to_string(near) + " of " + std::to_string(all) + " pieces lie too near to what was in two that stood side by side");
}

void test_body_cuts(Breaks what) {
    const bool is_skull = what == Breaks::kSkull;
    for (const bool fine : {true, false}) {
        BodyCuts cuts, at_once;
        cuts.open(fine), at_once.open(fine);
        check(!cuts.go_on(), "nobody cuts what is not there");
        int steps = 0;
        for (bool goes_on = true; goes_on && steps < 200; steps++) {
            for (int which = 0; which < BodyCuts::count_of(what); which++) cuts.expect(what, which);
            goes_on = cuts.go_on();
        }
        check(steps < 65, "a second after all of them came into sight their pieces are ready, but it took " + std::to_string(steps) + " steps");
        double least = 1e9, most = 0;
        for (int which = 0; which < BodyCuts::count_of(what); which++) {
            const std::vector<Shard> pieces = cuts.take(what, which), others = at_once.take(what, which);
            const std::string who = name_of(what) + std::to_string(which) + (fine ? ": " : ", coarse: ");
            // What falls out of it is whole: a candle, a snowman in two pieces, or a tree.
            const int whole_ones = what == Breaks::kPumpkin ? 1 : what == Breaks::kGlobe ? 2 - which % 2 : 0;
            const size_t wanted = static_cast<size_t>(whole_ones + (is_skull ? (fine ? 9 : 5) + (which > 0) : what == Breaks::kGlobe ? (fine ? 11 : 7) : fine ? 12 : 8));
            check(pieces.size() == wanted && others.size() == pieces.size(), who + std::to_string(pieces.size()) + " pieces");
            const ShellCut how = cut_of(what, which, fine);
            double wall = 0, whole = 0;
            const Shell shell = wall_of(what, which);
            for (const Shell::Face& face : shell.faces) {
                const auto at = [&](size_t k) { return shell.places[face.points[std::min(k, face.count - 1)].place]; };
                whole += size_of(at);
            }
            size_t faces = 0;
            for (size_t i = 0; i < pieces.size(); i++) {
                const Shard& piece = pieces[i];
                check_closed(piece, who + std::to_string(i) + ": ");
                check(piece.weight > 0.2 && piece.far < 7.5, who + "it weighs something, and fits into it: " + say(piece.weight) + ", " + say(piece.far));
                check(piece.points.size() <= 224 && piece.faces.size() <= 224, who + "it has " + std::to_string(piece.faces.size()) + " faces and " + std::to_string(piece.points.size()) + " corners");
                check(i < others.size() && piece.weight == others[i].weight && piece.points.size() == others[i].points.size(), who + "whoever breaks it at once gets the same pieces");
                const bool is_whole = i + static_cast<size_t>(whole_ones) >= pieces.size();
                wall += is_whole ? 0 : part_of_wall(piece, how), faces += piece.faces.size();
            }
            check(2 * faces < 1700, who + std::to_string(2 * faces) + " triangles");
            check(std::fabs(wall / whole - 1) < 0.01, who + "all pieces are the whole of it: " + say(wall) + " of " + say(whole));
            least = std::min(least, wall), most = std::max(most, wall);
        }
        check(!is_skull || most / least < 1.01, "however it is cut, all pieces are the whole skull: " + say(least) + " to " + say(most));
    }
}

// One that is thrown turns around the middle of what is not flat of it (SolidThings::hull_of), so the pieces have to begin around the same place.
void test_middle(Breaks what, int which) {
    constexpr float kLow = 1.2f;
    ShapeFaces shape;
    if (what == Breaks::kPumpkin) {
        add_pumpkin(which, {}, true, shape);
    } else if (what == Breaks::kGlobe) {
        AllAround::set(which >= 2);
        add_snow_globe(which % 2 ? ThingShape::kTreeGlobe : ThingShape::kSnowmanGlobe, {}, true, shape);
        AllAround::set(false);
    } else {
        ShapeMaker make(SolidPlace{}, kFineShapes, shape);
        add_skull(make);
        make.finish();
    }
    HeightMap heights({-32, -32, 64, 48}, 0);
    heights.add(shape.seen.data(), shape.seen.size() / 4, HeightMap::kBodies);
    heights.add(shape.behind.data(), shape.behind.size() / 4, HeightMap::kBodies);
    int left = heights.width, right = 0, top = heights.height, bottom = 0;
    std::vector<float> all;
    for (int row = 0; row < heights.height; row++) {
        for (int column = 0; column < heights.width; column++) {
            const float high = heights.at(static_cast<double>(heights.x) + column, static_cast<double>(heights.y) + row);
            if (high < kLow) continue;
            all.push_back(high);
            left = std::min(left, column), right = std::max(right, column + 1), top = std::min(top, row), bottom = std::max(bottom, row + 1);
        }
    }
    std::sort(all.begin(), all.end());
    const double x = static_cast<double>(heights.x) + (left + right) / 2.0, y = static_cast<double>(heights.y) + (top + bottom) / 2.0;
    const double middle = all.empty() ? 0 : static_cast<double>(all[all.size() * 4 / 5]) / 2;
    const Vector there = turning_point(what, which);
    check(std::fabs(x - there.x) < 0.6 && std::fabs(y - there.y) < 0.6 && std::fabs(middle - there.z) < 0.6,
          name_of(what) + std::to_string(which) + " is thrown around the place where it breaks: " + say(x) + ", " + say(y) + ", " + say(middle));
}

void test_skull_first_step() {
    int all = 0, others = 0;
    for (int number = 0; number < 12; number++) {
        const Vector eye = number % 2 ? kLowEye : kGameEye, foot{0, 0, 0}, middle = foot + Vector{0, 0, kSkullMiddle};
        const Breakage broken = break_skull(PotBlow::kStruck, number, number % 4 < 2, foot);
        std::vector<Corner> pieces;
        for (const FlyingShard& piece : broken.pieces) add_flying(piece.body, piece.seen(0), look_of(piece), middle + eye * 400, pieces);
        ShapeFaces shape;
        SolidPlace where;
        where.x = -kSkullX, where.y = -kSkullY;
        ShapeMaker make(where, kCoarseShapes, shape);
        add_skull(make);
        make.finish();
        shape.seen.insert(shape.seen.end(), shape.behind.begin(), shape.behind.end());
        constexpr float kDarkRow = 5;
        int places = 0, wrong = 0;
        each_line(middle, eye, 7.5, 0.3, [&](const Vector& from) {
            const Hit now = look(pieces, false, from, eye), before = look(shape.seen, true, from, eye);
            places += now.any();
            const bool is_same = now.any() == before.any() && (!now.any() || (std::fabs(now.nearest - before.nearest) < 0.5 && (now.u < BonePicture::kField + Props::kOnCanvas) == (before.v < static_cast<double>(kDarkRow))));
            wrong += !is_same;
        });
        all += places, others += wrong;
    }
    check(others < all * 0.08, "The pieces are the skull: " + std::to_string(others) + " of " + std::to_string(all) + " places differ");
}

void test_skull_ways() {
    int pieces = 0, late = 0, seen = 0, wrong = 0;
    double highest = 0;
    for (int number = 0; number < 48; number++) {
        Breakage broken = break_skull(static_cast<PotBlow::Kind>(number % 4), number, number % 5 != 0);
        for (int i = 0; i < Breakage::kLongest + 6; i++) broken.step(kEverywhere);
        for (const FlyingShard& piece : broken.pieces) {
            pieces++, late += !piece.rests;
            check(piece.matter == Matter::kBone, "each of them is of bone");
            highest = std::max(highest, top_of(piece) - piece.floor);
            const Vector eye = number % 2 ? kLowEye : kGameEye;
            std::vector<Corner> faces;
            add_lying(piece, look_of(piece), faces);
            each_line(piece.at, eye, 6, 0.5, [&](const Vector& from) {
                const Hit hit = look(faces, false, from, eye);
                seen += hit.any(), wrong += hit.any() && hit.last < hit.nearest - 0.7;
            });
        }
    }
    check(late <= pieces / 200, "all pieces of a skull lie still soon, but for " + std::to_string(late) + " of " + std::to_string(pieces));
    check(highest < 7.5, "none of them stands, but one is as high as " + say(highest));
    check(wrong < seen / 40, "What lies there is drawn from the back to the front, but for " + std::to_string(wrong) + " of " + std::to_string(seen) + " places");
}

// --- What lies in a room ---------------------------------------------------------------------------------------------

int until_quiet(KeptShards& shards, const Breakage::Ground& ground = kEverywhere) {
    int steps = 0;
    while (shards.is_busy() && steps < 400) shards.step(ground), steps++;
    return steps;
}

// Whatever falls into water makes a splash there, once, and nothing does over a hole.
void test_water() {
    for (const bool is_wet : {true, false}) {
        size_t splashes = 0, gone = 0;
        int beside = 0;
        for (int number = 0; number < 24; number++) {
            KeptShards shards;
            Breakage broken = break_pot(pot_that_breaks(PotBlow::kStruck, number, {112.0 + number % 5 * 6 - 12, 66, 0}), true);
            const size_t all = broken.pieces.size();
            shards.add(std::move(broken), true);
            const auto pool = [is_wet](const FlyingShard& piece, double x, double y) {
                Breakage::Spot spot = Hall::at(piece, x, y);
                spot.is_wet = is_wet && spot.kind == Breakage::Spot::kGone;
                return spot;
            };
            for (int i = 0; i < 400 && shards.is_busy(); i++) {
                shards.step(pool);
                splashes += shards.sunk().size();
                for (const KeptShards::Sunk& one : shards.sunk()) beside += !Hall::is_hole(one.at.x, one.at.y) || one.at.z != 0 || one.weight <= 0;
            }
            gone += all - static_cast<size_t>(shards.count());
        }
        check(gone > 20, "of pots beside a pool some pieces fall into that: " + std::to_string(gone));
        check(splashes == (is_wet ? gone : 0) && beside == 0, std::to_string(splashes) + " of " + std::to_string(gone) + " make a splash" + (is_wet ? "" : " in a hole") + ", " + std::to_string(beside) + " beside it");
    }
}

std::vector<Vector> places_of(const KeptShards& shards) {
    std::vector<Vector> places;
    for (const KeptShards::Lying& one : shards.lying()) places.push_back(one.piece.at);
    std::sort(places.begin(), places.end(), [](const Vector& a, const Vector& b) { return a.x < b.x; });
    return places;
}

void test_kept() {
    KeptShards shards;
    check(!shards.is_busy() && shards.count() == 0, "at first a room is clean");
    shards.add(break_pot(pot_that_breaks(PotBlow::kStruck, 3), true), true);
    const int count = shards.count();
    int changes = 0;
    for (int i = 0; i < 200; i++) {
        const uint32_t before = shards.version();
        shards.step(kEverywhere);
        changes += shards.version() != before;
        check(shards.lying().empty() == shards.is_busy(), "all of them lie down together");
    }
    check(changes == 1 && shards.count() == count, "so it changes once, and none is gone");
    for (const KeptShards::Lying& one : shards.lying()) check(!one.corners.empty() && one.shade.dark > 0.9, "whoever draws them has all that he needs");
    // Somebody walks through them.
    const std::vector<Vector> before = places_of(shards);
    shards.push(100, 100, true);
    check(!shards.is_busy(), "nobody moves them who is on another floor");
    shards.push(300, 100, false);
    check(!shards.is_busy(), "or somewhere else");
    int touched = 0;
    for (double x = 40; x < 160; x += 1.25) {
        shards.push(x, 100, false);
        touched += shards.is_busy();
        shards.step(kEverywhere);
    }
    check(touched > 0, "his feet push them");
    until_quiet(shards);
    int in_the_way = 0;
    for (const KeptShards::Lying& one : shards.lying()) in_the_way += std::fabs(one.piece.at.y - 100) < 3 && one.piece.at.x > 45 && one.piece.at.x < 155;
    check(in_the_way == 0, "out of his way, but " + std::to_string(in_the_way) + " are still there");
    check(shards.count() == count, "and none is gone");
    double furthest = 0;
    const std::vector<Vector> after = places_of(shards);
    for (size_t i = 0; i < after.size(); i++) furthest = std::max(furthest, std::fabs(after[i].y - 100));
    check(furthest < 60, "nor far away, " + say(furthest));
    // Something to pick up falls where one of them lies.
    const Vector heart = shards.lying().front().piece.at;
    shards.keep_free({heart});
    check(shards.is_busy(), "what lies there goes aside");
    until_quiet(shards);
    double nearest = 1e9;
    for (const KeptShards::Lying& one : shards.lying()) nearest = std::min(nearest, std::hypot(one.piece.at.x - heart.x, one.piece.at.y - heart.y));
    check(nearest > Breakage::kFree && shards.count() == count, "so that it lies free, but one is as near as " + say(nearest));
    shards.keep_free({heart});
    check(!shards.is_busy(), "and once is enough");
    shards.keep_free({});
    // Something blows up.
    shards.blow(100, 100, 1);
    check(shards.is_busy(), "a blast throws them about");
    until_quiet(shards);
    check(shards.count() == count && before.size() == after.size(), "and they come down again");
}

// One hears them come down, large ones and small ones, and nothing more of what lies still.
void test_landing() {
    for (const PotBlow::Kind kind : {PotBlow::kStruck, PotBlow::kDropped, PotBlow::kThrown, PotBlow::kBlown}) {
        KeptShards shards;
        shards.add(break_pot(pot_that_breaks(kind, 5), true), true);
        double hardest = 0, late = 0, largest = 0, smallest = 1e9;
        for (int i = 0; i < Breakage::kLongest + 20; i++) {
            shards.step(kEverywhere);
            const KeptShards::Landing& one = shards.landing();
            check((one.hard > 0) == (one.large > 0), "who meets the floor has a size");
            if (one.hard <= 0) continue;
            hardest = std::max(hardest, one.hard), largest = std::max(largest, one.large), smallest = std::min(smallest, one.large);
            if (!shards.is_busy()) late = std::max(late, one.hard);
        }
        shards.step(kEverywhere);
        check(hardest > 1.5 && hardest < 12, "the hardest of them comes down with " + say(hardest));
        check(largest > 30 && smallest < 20, "large ones and small ones are among them, " + say(largest) + " and " + say(smallest));
        check(late < 0.42 && shards.landing().hard == 0, "and then it is quiet, but " + say(late));
    }
}

void test_many() {
    for (const bool fine : {true, false}) {
        KeptShards shards;
        const std::string who = fine ? "" : "coarse: ";
        for (int number = 0; number < 24; number++) {
            const Vector foot{100.0 + 24 * (number % 6), 100.0 + 24 * (number / 6 % 3), 0};
            shards.add(break_pot(pot_that_breaks(PotBlow::kStruck, number, foot), fine), fine);
            for (int i = 0; i < 20; i++) shards.step(kEverywhere);
        }
        check(shards.count() > KeptShards::most_of(fine) / 2, who + "many of them stay");
        until_quiet(shards);
        check(shards.count() <= KeptShards::most_of(fine) + 60, who + "but not all, " + std::to_string(shards.count()));
        shards.add(break_pot(pot_that_breaks(PotBlow::kStruck, 30, {150, 130, 0}), fine), fine);
        until_quiet(shards);
        check(shards.count() <= KeptShards::most_of(fine), who + "no more than " + std::to_string(KeptShards::most_of(fine)) + " in the end, not " + std::to_string(shards.count()));
        int large = 0, chips = 0, upon = 0;
        for (size_t i = 0; i < shards.lying().size(); i++) {
            const FlyingShard& one = shards.lying()[i].piece;
            large += one.body.is_large, chips += one.body.is_chip;
            for (size_t k = i + 1; k < shards.lying().size(); k++) {
                const FlyingShard& other = shards.lying()[k].piece;
                upon += std::hypot(one.at.x - other.at.x, one.at.y - other.at.y) < 0.3 * (one.body.far + other.body.far);
            }
        }
        check(large > chips, who + "small ones go first, " + std::to_string(large) + " large ones and " + std::to_string(chips) + " chips are left");
        check(upon <= shards.count() / 12, who + "hardly any lies on another, but " + std::to_string(upon));
    }
}

}  // namespace

int main() {
    open_models();
    test_cuts();
    test_cut_ahead();
    test_first_step();
    test_fields_of_pieces();
    test_line();
    test_look();
    test_ways();
    test_walls();
    test_corner();
    test_weight();
    test_faces();
    test_all_around();
    test_leaning();
    test_shades();
    for (const Breaks what : {Breaks::kSkull, Breaks::kPumpkin, Breaks::kGlobe}) test_body_cuts(what), test_spread(what);
    test_middle(Breaks::kSkull, 0);
    for (int which = 0; which < BodyCuts::kPumpkins; which++) test_middle(Breaks::kPumpkin, which);
    for (int which = 0; which < BodyCuts::kGlobes; which++) test_middle(Breaks::kGlobe, which);
    test_button();
    test_two_treasures();
    test_skull_first_step();
    test_skull_ways();
    test_kept();
    test_landing();
    test_water();
    test_many();
    return result();
}
