#include "view/pot_cuts.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/chance.h"
#include "view/pot_paint.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kMostColumns = 16, kMostOfBelly = 4, kMostOfShoulder = 5, kBellyRows = 3, kMostLipRows = 6;

double mix(double from, double to, double part) { return from + (to - from) * part; }

// --- Where the cracks run --------------------------------------------------------------------------------------------

// One way to cut a pot. Columns stand all around it, and cracks begin at some of them: those between the large pieces of its belly, which end so many columns further on,
// and those through its shoulder and its lip. In between lie smaller pieces, from one column to another. The coarse one has the sides and the rows of the coarse pot
// (pots.cpp): there one would see it if its pieces were rounder or more angular than that.
struct Cut {
    struct Crack {
        int at = 0;
        double drifts = 0;
    };
    int columns, belly_count, shoulder_count, middle_count;
    Crack belly[kMostOfBelly], shoulder[kMostOfShoulder];  // No piece has more than about a quarter of the lip: half a gold ring looks like something to pick up.
    int middle[2][2];
    int lip_rows;
    const double* lip;             // these lie over its shoulder and its lip, down to where one still sees its inside. The first one is the lower edge of that.
    double belly_rows[2];          // Two lie between the edges of its belly. 0: anywhere, and so do the columns
    constexpr bool is_even() const { return belly_rows[0] > 0; }
};
constexpr double kFineLip[kMostLipRows] = {0, PotLine::kNeck, 12.4, 13.5, PotLine::kTop, 15.6}, kCoarseLip[] = {0, 11.4, 13.2, 15.2};
constexpr Cut kFine[] = {
    {16, 4, 5, 2, {{0, 0.9}, {4, -0.7}, {8, 0.8}, {12, 0.5}}, {{2, 0.6}, {6, -0.5}, {9, 0.6}, {12, -0.4}, {15, 0.5}}, {{3, 5}, {8, 11}}, 6, kFineLip, {0, 0}},
    {16, 4, 5, 2, {{0, -0.8}, {3, 0.9}, {8, -0.4}, {12, 0.9}}, {{1, 0.6}, {4, -0.4}, {7, 0.5}, {11, -0.6}, {14, 0.4}}, {{2, 4}, {12, 14}}, 6, kFineLip, {0, 0}},
    {16, 4, 5, 1, {{0, 0.6}, {5, 0.8}, {8, -0.9}, {13, -0.5}}, {{3, -0.4}, {6, 0.5}, {9, -0.5}, {12, 0.4}, {15, 0.3}}, {{4, 7}, {0, 0}}, 6, kFineLip, {0, 0}},
};
constexpr Cut kCoarse = {12, 4, 4, 0, {{0, 0.4}, {3, -0.4}, {6, 0.5}, {9, 0.3}}, {{1, 0.3}, {4, -0.2}, {7, 0.3}, {10, 0.1}}, {{0, 0}, {0, 0}}, 4, kCoarseLip, {3.84, 6.9}};

// A place of the wall, or so deep in it
struct Place {
    double angle = 0, way = 0, deep = 0;
};

// Every place that two pieces share, so both have the very same one there.
class Cracks {
public:
    Cracks(const PotForm& form, const Cut& cut) : cut_(cut), name_(form.name), floor_(form.floor), begins_(cut.is_even() ? std::floor(own(0, 0) * cut.columns) / cut.columns : own(0, 0)) {
        lay(1, 1);
        // Rarely two places next to each other are so far off that the wall between them would be folded. Then all of them come nearer to where they belong, and the rim
        // of the foot at last.
        double wild = 1, jagged = 1;
        for (int tries = 1; !is_flat() && tries <= 15; tries++) {
            wild *= 0.6;
            if (tries % 3 == 0) jagged *= 0.7;
            lay(wild, jagged);
        }
    }

    // The columns of a large piece go on past the last one of the pot.
    static int end_of(const Cut::Crack* cracks, int count, int number, int columns) { return number + 1 < count ? cracks[number + 1].at : cracks[0].at + columns; }
    int end_of(const Cut::Crack* cracks, int count, int number) const { return end_of(cracks, count, number, cut_.columns); }

    Place belly(int row, int column) const {
        const double low = foot_[wrapped(column)], high = lower_[wrapped(column)];
        const bool is_between = row > 0 && row < kBellyRows;
        if (is_between && cut_.is_even()) return {angle_of(at(row, column)), cut_.belly_rows[row - 1]};
        return {angle_of(at(row, column)), mix(low, high, static_cast<double>(row) / kBellyRows) + (is_between ? 0.30 * wild_ * (2 * own(30 + row, wrapped(column)) - 1) : 0)};
    }
    Place lower(int column) const { return {angle_of(at_line(column)), lower_[wrapped(column)]}; }
    Place upper(int column) const { return {angle_of(at_line(column)), upper_[wrapped(column)]}; }
    // Between two cracks of the shoulder, from its lower edge up to the lip and down again on its inner side
    int lip_rows() const { return cut_.lip_rows; }
    Place shoulder(int row, int column, int crack) const {
        const int from = cut_.shoulder[crack].at, to = end_of(cut_.shoulder, cut_.shoulder_count, crack);
        const Place lies = upper(column);
        if (row == 0) return lies;
        const double left = lip_[row][crack], right = crack + 1 < cut_.shoulder_count ? lip_[row][crack + 1] : lip_[row][0] + cut_.columns;
        return {angle_of(left + (right - left) * (column - from) / (to - from)), cut_.lip[row]};
    }
    double own(int which, int number) const { return chance(name_ & 0xffff, (name_ >> 16) * 16 + floor_, 3000 + 40 * which + number); }
    double angle_of(double column) const { return column / cut_.columns + begins_; }

private:
    void lay(double wild, double jagged) {
        wild_ = wild;
        const Cut& cut = cut_;
        const int count = cut.columns;
        for (int row = 0; row <= kBellyRows; row++) {
            for (int i = 0; i < cut.belly_count; i++) belly_[row][i] = border(cut.belly[i], i, row);
        }
        // The columns between two cracks share the room between them.
        for (int i = 0; i < cut.belly_count; i++) {
            const int from = cut.belly[i].at, to = end_of(cut.belly, cut.belly_count, i);
            for (int row = 0; row <= kBellyRows; row++) {
                const double left = belly_[row][i], right = i + 1 < cut.belly_count ? belly_[row][i + 1] : belly_[row][0] + count;
                for (int k = from; k < to; k++) {
                    if (cut.is_even() && k > from) {
                        column_[row][k % count] = k % count;
                        continue;
                    }
                    const bool is_line = row == 0 || row == kBellyRows;
                    const double bent = k > from && is_line ? 0.24 * wild * (2 * own(10 + row, k) - 1) : 0;
                    column_[row][k % count] = left + (right - left) * (k - from + bent) / (to - from) - (k >= count ? count : 0);
                }
            }
        }
        for (int k = 0; k < count; k++) upper_[k] = lower_[k] = 8.65 + 0.75 * wild * (2 * own(2, k) - 1);
        for (int i = 0; i < cut.middle_count; i++) {
            const int from = cut.middle[i][0], to = cut.middle[i][1];
            for (int k = from + 1; k < to; k++) {
                lower_[k % count] -= mix(1.5, 2.5, own(3, k));
                upper_[k % count] = std::min(upper_[k % count] + mix(0.6, 1.4, own(4, k)), 10.4);
            }
        }
        lay_foot(jagged);
        for (int i = 0; i < cut.shoulder_count; i++) {
            const Cut::Crack& crack = cut.shoulder[i];
            const double from = at_line(crack.at);
            for (int row = 0; row < cut.lip_rows; row++) lip_[row][i] = from + wild * (crack.drifts * row / (cut.lip_rows - 1) + (row > 0 ? 0.22 * (2 * own(20 + row, i) - 1) : 0));
        }
    }
    // A part of the wall stays on the foot, and next to that a corner of it is gone. With an even rim it would be a bowl that somebody can use.
    void lay_foot(double jagged) {
        constexpr double kStays = 2.2, kLeast = 1.25, kMost = 5, kEven = 3.4;  // half as wide, and no lower than its floor is thick, nor over the next row of the belly
        const double gone = cut_.is_even() ? 2.6 : 1.7;  // where there are fewer corners one would hardly see a narrow notch
        const int count = cut_.columns;
        const auto is_free = [&](int k) { return lower_[wrapped(k)] > 7.8; };  // no small piece lies over it
        int stays = static_cast<int>(own(5, 0) * count);
        for (int i = 0; i < count && !(is_free(stays - 1) && is_free(stays) && is_free(stays + 1)); i++) stays++;
        const double high = cut_.is_even() ? 1.3 : mix(2.0, 2.8, own(5, 1)), side = own(5, 2) < 0.5 ? -1 : 1;
        for (int k = 0; k < count; k++) {
            const double aside = side * std::remainder(static_cast<double>(k - stays), static_cast<double>(count)) * kMostColumns / count;
            const auto near = [&](double at, double half) { return std::max(1 - std::fabs(aside - at) / half, 0.0); };
            const double much = 2.15 + jagged * (0.65 * (2 * own(1, k) - 1) + high * near(0, kStays) - 1.2 * near(4, gone) + 0.8 * near(-6, gone));
            foot_[k] = std::clamp(much, kLeast, cut_.is_even() ? kEven : kMost);
        }
    }
    // Whether all faces of the belly and of the shoulder go the same way around, laid out on a table
    bool is_flat() const {
        const auto is_folded = [](const Place (&around)[4]) {
            constexpr double kRound = 2 * kPi * 5, kLeast = 0.15;  // pixels around it, and twice the size of the smallest half of a face
            for (int i = 0; i < 4; i++) {
                const Place &a = around[i], &b = around[(i + 1) % 4], &c = around[(i + 2) % 4];
                if (kRound * ((b.angle - a.angle) * (b.way - c.way) - (b.way - a.way) * (b.angle - c.angle)) < kLeast) return true;
            }
            return false;
        };
        for (int row = 0; row < kBellyRows; row++) {
            for (int k = 0; k < cut_.columns; k++) {
                if (is_folded({belly(row + 1, k), belly(row + 1, k + 1), belly(row, k + 1), belly(row, k)})) return false;
            }
        }
        for (int i = 0; i < cut_.shoulder_count; i++) {
            for (int row = 0; row + 1 < cut_.lip_rows; row++) {
                for (int k = cut_.shoulder[i].at; k < end_of(cut_.shoulder, cut_.shoulder_count, i); k++) {
                    if (is_folded({shoulder(row + 1, k, i), shoulder(row + 1, k + 1, i), shoulder(row, k + 1, i), shoulder(row, k, i)})) return false;
                }
            }
        }
        return true;
    }

    int wrapped(int column) const { return (column % cut_.columns + cut_.columns) % cut_.columns; }
    double at(int row, int column) const { return column_[row][wrapped(column)] + (column - wrapped(column)); }
    double at_line(int column) const { return at(kBellyRows, column); }
    double border(const Cut::Crack& crack, int number, int row) const {
        return crack.at + wild_ * (crack.drifts * (static_cast<double>(row) / kBellyRows - 0.5) + 0.25 * (2 * own(40 + row, number) - 1));
    }

    const Cut& cut_;
    const int name_, floor_;
    const double begins_;
    double wild_ = 1;
    double belly_[kBellyRows + 1][kMostOfBelly] = {}, column_[kBellyRows + 1][kMostColumns] = {}, lip_[kMostLipRows][kMostOfShoulder] = {};
    double foot_[kMostColumns] = {}, lower_[kMostColumns] = {}, upper_[kMostColumns] = {};
};

// --- Pieces ----------------------------------------------------------------------------------------------------------

// Makes one piece out of places of the wall. The four corners of a face go around it as one sees it: the two that come later on the way over the lip first, and of two
// that lie beside each other the one with the smaller angle, then back.
class PieceMaker {
public:
    static constexpr float kOpenLight = 0.92f, kEdgeLight = 0.96f;  // from above

    PieceMaker(const PotForm& form, int dice) : form_(form), dice_(dice) {}

    // A place on its outside. Where the pot was hit the edge of a crack breaks off a little: to the side of `aside` and `up`, which are 1, 0 or -1.
    int outside(const Place& place, int aside = 0, int up = 0) {
        constexpr double kBroken = 0.21;
        const int number = add(place);
        if (aside == 0 && up == 0) return number;
        const Known& known = places_[static_cast<size_t>(number)];
        const double wide = std::max(std::hypot(known.spot.at.x, known.spot.at.y), 0.5);
        shard_.breaks.resize(shard_.points.size());
        shard_.breaks[static_cast<size_t>(number)] = form_.at(place.angle + kBroken * aside / (2 * kPi * wide), place.way + kBroken * up).at - known.spot.at;
        return number;
    }
    int inside(const Place& place) { return add({place.angle, PotLine::inside_of(place.way)}); }
    int add(const Place& place) {  // `deep` in the wall
        const auto known = std::find_if(places_.begin(), places_.end(), [&](const Known& other) { return other.place.angle == place.angle && other.place.way == place.way && other.place.deep == place.deep; });
        if (known != places_.end()) return static_cast<int>(known - places_.begin());
        const Known& made = places_.emplace_back(Known{place, form_.at(place.angle, place.way)});
        shard_.points.push_back(made.spot.at - made.spot.faces * place.deep);
        return static_cast<int>(places_.size()) - 1;
    }

    enum Side : uint8_t { kOuter, kInner };
    // `flat` is the way that all of it faces. Otherwise it is bent like the wall.
    void face(int a, int b, int c, int d, Side side = kOuter, const Vector* flat = nullptr) {
        const size_t all[] = {static_cast<size_t>(a), static_cast<size_t>(b), static_cast<size_t>(c), static_cast<size_t>(d)};
        const auto angle = [&](int point) { return places_[static_cast<size_t>(point)].place.angle; };
        const double round = std::floor(std::min({angle(a), angle(b), angle(c), angle(d)}) + 1e-9);
        // The widest ones show a little less of what lies across the seam of the picture.
        const double past = std::max(std::max({angle(a), angle(b), angle(c), angle(d)}) - round - 1 - PotPaint::kMostAround, 0.0);
        Shard::Face& made = shard_.faces.emplace_back();
        made.is_inner = side == kInner;
        for (size_t k = 0; k < 4; k++) {
            const auto& [place, spot] = places_[all[k]];
            const PotPaint::Place shows = PotPaint::wall(form_.number, place.angle - round - past, place.way, side == kInner);
            const Vector faces = flat ? *flat : place.deep > 0 && side == kInner ? spot.faces * -1 : spot.faces;
            const auto whole = static_cast<float>(spot.light);
            put(made, k, all[k], side == kInner ? kOpenLight : whole, whole, shows, faces);
        }
    }
    // Where it is broken: along its outside, and back along its inside
    void edge(int outer_a, int outer_b, int inner_b, int inner_a) {
        const size_t all[] = {static_cast<size_t>(outer_a), static_cast<size_t>(outer_b), static_cast<size_t>(inner_b), static_cast<size_t>(inner_a)};
        const auto at = [&](int k) { return shard_.points[all[k]]; };
        const Vector faces = unit(cross(at(2) - at(0), at(3) - at(1)));
        const double long_ = std::min(std::max(length(at(1) - at(0)), length(at(2) - at(3))), 8.0), from = chance(dice_, 4 * static_cast<int>(shard_.faces.size()), 3900) * (30 - long_);
        Shard::Face& made = shard_.faces.emplace_back();
        for (size_t k = 0; k < 4; k++) put(made, k, all[k], kEdgeLight, kEdgeLight, PotPaint::broken(form_.number, from + (k == 1 || k == 2 ? long_ : 0), k < 2 ? 0 : 1), faces);
    }
    // Something level with many corners
    void plate(const std::vector<int>& around, Side side) {
        const Vector way{0, 0, side == kInner ? 1.0 : -1.0};
        const size_t count = around.size();
        for (size_t i = 0; i + 1 < count / 2; i++) face(around[i], around[i + 1], around[count - 2 - i], around[count - 1 - i], side, &way);
    }
    Shard finish() {
        shard_.weigh();
        return std::move(shard_);
    }

private:
    struct Known {
        Place place;
        PotForm::Spot spot;
    };
    static void put(Shard::Face& face, size_t corner, size_t point, float light, float whole, const PotPaint::Place& shows, const Vector& faces) {
        face.points[corner] = static_cast<uint16_t>(point);
        face.x[corner] = static_cast<float>(faces.x), face.y[corner] = static_cast<float>(faces.y), face.z[corner] = static_cast<float>(faces.z);
        face.light[corner] = light, face.whole[corner] = whole;
        face.u[corner] = static_cast<float>(shows.u), face.v[corner] = static_cast<float>(shows.v);
    }

    const PotForm& form_;
    const int dice_;
    Shard shard_;
    std::vector<Known> places_;
};

// A flat bowl
Shard cut_foot(const Cracks& cracks, int columns, PieceMaker make) {
    constexpr double kBottom = 27.2;
    std::vector<int> ring, inner, below, bottom;
    for (int k = 0; k <= columns; k++) {
        const Place edge = cracks.belly(0, k % columns);
        ring.push_back(make.outside(edge, 0, -1));
        inner.push_back(make.inside(edge));
        below.push_back(make.add({edge.angle, 0}));
        bottom.push_back(make.add({edge.angle, kBottom}));
    }
    for (size_t i = 0; i < static_cast<size_t>(columns); i++) {
        make.face(ring[i], ring[i + 1], below[i + 1], below[i]);
        make.face(bottom[i], bottom[i + 1], inner[i + 1], inner[i], PieceMaker::kInner);
        make.edge(ring[i + 1], ring[i], inner[i], inner[i + 1]);
    }
    make.plate({below.begin(), below.end() - 1}, PieceMaker::kOuter);
    make.plate({bottom.rbegin(), bottom.rend() - 1}, PieceMaker::kInner);
    return make.finish();
}

// A large one between two cracks of the belly
Shard cut_belly(const Cracks& cracks, int from, int to, PieceMaker make) {
    const size_t wide = static_cast<size_t>(to - from);
    std::vector<int> outer[kBellyRows + 1], inner[kBellyRows + 1];
    for (int row = 0; row <= kBellyRows; row++) {
        for (int k = from; k <= to; k++) {
            const Place place = cracks.belly(row, k);
            outer[row].push_back(make.outside(place, (k == from) - (k == to), (row == 0) - (row == kBellyRows)));
            inner[row].push_back(make.inside(place));
        }
    }
    for (int row = 0; row < kBellyRows; row++) {
        const std::vector<int>(&o)[kBellyRows + 1] = outer, (&n)[kBellyRows + 1] = inner;
        for (size_t i = 0; i < wide; i++) {
            make.face(o[row + 1][i], o[row + 1][i + 1], o[row][i + 1], o[row][i]);
            make.face(n[row][i], n[row][i + 1], n[row + 1][i + 1], n[row + 1][i], PieceMaker::kInner);
        }
        make.edge(o[row + 1][0], o[row][0], n[row][0], n[row + 1][0]);
        make.edge(o[row][wide], o[row + 1][wide], n[row + 1][wide], n[row][wide]);
    }
    for (size_t i = 0; i < wide; i++) {
        make.edge(outer[0][i], outer[0][i + 1], inner[0][i + 1], inner[0][i]);
        make.edge(outer[kBellyRows][i + 1], outer[kBellyRows][i], inner[kBellyRows][i], inner[kBellyRows][i + 1]);
    }
    Shard made = make.finish();
    made.is_large = true;
    return made;
}

// Between belly and shoulder, with a point at both ends
Shard cut_middle(const Cracks& cracks, int from, int to, PieceMaker make) {
    std::vector<int> low, high, low_inside, high_inside;
    for (int k = from; k <= to; k++) {
        const int aside = (k == from) - (k == to);
        const Place below = cracks.lower(k), above = cracks.upper(k);
        low.push_back(make.outside(below, aside, aside == 0));
        high.push_back(make.outside(above, aside, -(aside == 0)));
        low_inside.push_back(make.inside(below));
        high_inside.push_back(make.inside(above));
    }
    for (size_t i = 0; i + 1 < low.size(); i++) {
        make.face(high[i], high[i + 1], low[i + 1], low[i]);
        make.face(low_inside[i], low_inside[i + 1], high_inside[i + 1], high_inside[i], PieceMaker::kInner);
        make.edge(low[i], low[i + 1], low_inside[i + 1], low_inside[i]);
        make.edge(high[i + 1], high[i], high_inside[i], high_inside[i + 1]);
    }
    return make.finish();
}

// With a part of the lip
Shard cut_shoulder(const Cracks& cracks, int crack, int from, int to, PieceMaker make) {
    // Its last rows are on its inside, and each lies behind one of the first.
    const int inner_from = cracks.lip_rows(), count = inner_from + 2;
    const size_t wide = static_cast<size_t>(to - from);
    std::vector<int> rows[kMostLipRows + 2];
    for (int k = from; k <= to; k++) {
        const int aside = (k == from) - (k == to);
        for (int row = 0; row < inner_from; row++) {
            const Place place = cracks.shoulder(row, k, crack);
            rows[row].push_back(row < count / 2 ? make.outside(place, aside, row == 0) : make.add(place));
        }
        rows[inner_from].push_back(make.add({cracks.shoulder(inner_from - 1, k, crack).angle, PotPaint::kOutsideEnds}));
        rows[inner_from + 1].push_back(make.inside(cracks.shoulder(0, k, crack)));
    }
    for (int row = 0; row + 1 < count; row++) {
        for (size_t i = 0; i < wide; i++) make.face(rows[row + 1][i], rows[row + 1][i + 1], rows[row][i + 1], rows[row][i], row >= inner_from ? PieceMaker::kInner : PieceMaker::kOuter);
    }
    for (size_t i = 0; i < wide; i++) make.edge(rows[0][i], rows[0][i + 1], rows[count - 1][i + 1], rows[count - 1][i]);
    for (int row = 0; row < count / 2 - 1; row++) {
        const int other = count - 1 - row;
        make.edge(rows[row + 1][0], rows[row][0], rows[other][0], rows[other - 1][0]);
        make.edge(rows[row][wide], rows[row + 1][wide], rows[other - 1][wide], rows[other][wide]);
    }
    return make.finish();
}

// A small one out of the wall itself, where two others meet. Nobody sees it before they part. None shows the dark groove below the lip: it would be a black spot.
Shard cut_chip(const Cracks& cracks, const Place& at, int number, PieceMaker make) {
    constexpr double kUnder = 0.20, kThick = 0.36, kHighest = 7.6;
    const double around = 2 * kPi * PotLine::at(at.way).wide, middle = std::min(at.way, kHighest);
    int outer[4], inner[4];
    for (int k = 0; k < 4; k++) {
        const double aside = (k == 1 || k == 2 ? 1 : -1) * mix(0.35, 1.10, cracks.own(50 + k, number)), up = (k < 2 ? 1 : -1) * mix(0.25, 0.95, cracks.own(54 + k, number));
        const Place place{at.angle + aside / around, middle + up, kUnder};
        outer[k] = make.add(place);
        inner[k] = make.add({place.angle, place.way, kUnder + kThick});
    }
    make.face(outer[0], outer[1], outer[2], outer[3]);
    make.face(inner[1], inner[0], inner[3], inner[2], PieceMaker::kInner);
    for (int k = 0; k < 4; k++) make.edge(outer[(k + 1) % 4], outer[k], inner[k], inner[(k + 1) % 4]);
    Shard made = make.finish();
    made.is_chip = true;
    return made;
}

}  // namespace

bool cut_next(const PotForm& form, bool fine, std::vector<Shard>& pieces) {
    const Cut& cut = fine ? kFine[form.name % static_cast<int>(std::size(kFine))] : kCoarse;
    const Cracks cracks(form, cut);
    const int number = static_cast<int>(pieces.size());
    PieceMaker make(form, form.name + 97 * number);
    const auto add = [&](Shard piece) { return pieces.push_back(std::move(piece)), true; };
    // First its foot, then those of its belly, of its shoulder and of what is between them, and in the end the chips
    int i = number - 1;
    if (i < 0) return add(cut_foot(cracks, cut.columns, std::move(make)));
    if (i < cut.belly_count) return add(cut_belly(cracks, cut.belly[i].at, cracks.end_of(cut.belly, cut.belly_count, i), std::move(make)));
    i -= cut.belly_count;
    if (i < cut.shoulder_count) return add(cut_shoulder(cracks, i, cut.shoulder[i].at, cracks.end_of(cut.shoulder, cut.shoulder_count, i), std::move(make)));
    i -= cut.shoulder_count;
    if (i < cut.middle_count) return add(cut_middle(cracks, cut.middle[i][0], cut.middle[i][1], std::move(make)));
    i -= cut.middle_count;
    if (!fine || i >= 5 + std::min(static_cast<int>(cracks.own(60, 0) * 4), 3)) return false;
    const int column = cut.belly[i % cut.belly_count].at;
    const Place at = i < cut.belly_count ? cracks.belly(1 + i % 2, column) : cracks.lower(cut.shoulder[(i - cut.belly_count) % cut.shoulder_count].at + i / 7);
    return add(cut_chip(cracks, at, i, std::move(make)));
}

std::vector<Shard> cut_pot(const PotForm& form, bool fine) {
    std::vector<Shard> pieces;
    while (cut_next(form, fine, pieces)) {}
    return pieces;
}

// --- Before it breaks ------------------------------------------------------------------------------------------------

void PotCuts::open(bool fine) {
    if (fine != fine_) clear();
    fine_ = fine;
}

PotCuts::Cut* PotCuts::find(const PotForm& form) {
    const auto known = std::find_if(cuts_.begin(), cuts_.end(), [&](const Cut& cut) { return cut.form.name == form.name && cut.form.floor == form.floor; });
    return known == cuts_.end() ? nullptr : &*known;
}

void PotCuts::go_on() {
    std::sort(expected_.begin(), expected_.end(), [](const Expected& a, const Expected& b) { return a.far < b.far; });
    if (expected_.size() > static_cast<size_t>(kMost)) expected_.resize(static_cast<size_t>(kMost));
    for (const Expected& one : expected_) {
        Cut* cut = find(*one.form);
        if (!cut && cuts_.size() >= static_cast<size_t>(kMost)) {
            // It takes the place of one that nobody expects any more.
            const auto old = std::find_if(cuts_.begin(), cuts_.end(), [&](const Cut& other) {
                return std::none_of(expected_.begin(), expected_.end(), [&](const Expected& next) { return next.form->name == other.form.name && next.form->floor == other.form.floor; });
            });
            if (old != cuts_.end()) cuts_.erase(old);
        }
        if (!cut) cut = &cuts_.emplace_back(Cut{*one.form, false, {}});
        if (cut->is_done) continue;
        cut->is_done = !cut_next(cut->form, fine_, cut->pieces);
        break;
    }
    expected_.clear();
}

std::vector<Shard> PotCuts::take(const PotForm& form) {
    std::vector<Shard> pieces;
    if (Cut* const known = find(form)) {
        pieces = std::move(known->pieces);
        cuts_.erase(cuts_.begin() + (known - cuts_.data()));
    }
    while (cut_next(form, fine_, pieces)) {}
    return pieces;
}

}  // namespace beyond
