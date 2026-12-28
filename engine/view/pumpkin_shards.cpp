#include "view/pumpkin_shards.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/pumpkin_form.h"

namespace beyond {

namespace {

using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

// As it stands there it leans back around its middle (lean_back in pumpkins.cpp).
Vector leaning(const PumpkinForm& form, const Vector& own) {
    const double low = std::sin(PumpkinForm::kLeansBack), high = std::cos(PumpkinForm::kLeansBack), middle = form.middle();
    return Vector{0, low * middle, middle - high * middle} + Vector{1, 0, 0} * own.x + Vector{0, high, low} * own.y + Vector{0, -low, high} * own.z;
}

double ease(double part) { return part <= 0 ? 0 : part >= 1 ? 1 : part * part * (3 - 2 * part); }

struct Paint {
    double u = 0, v = 0;
};
Paint paint_of(Box::Colour colour) {
    const Modeller::Paint paint = painted(colour, Matter::kBone);
    return {paint.column, paint.row + Modeller::kPlain};
}

// Its rind goes around it in strips, from one line to the next. A line runs from its foot to its top, through the edges of all holes that it meets.
class Rind {
public:
    Rind(int which, Shell& to) : form_(PumpkinForm::of(which)), turned_(PumpkinForm::turned_of(which)), to_(to) {
        find_lines(PumpkinForm::face_of(which, false));
        for (size_t i = 0; i < lines_.size(); i++) find_points(i);
        for (const bool of_ribs : {true, false}) {
            for (size_t i = 0; i < lines_.size(); i++) {
                if (lines_[i].is_of_rib == of_ribs) find_places(i);
            }
        }
        for (size_t i = 0; i < lines_.size(); i++) add_strip(i);
        close_foot();
        add_stalk();
    }

private:
    struct Gap {
        double foot[2], top[2];  // of a hole, where it goes through the line before a strip and through the one after it
    };
    struct Line {
        double at = 0;           // so far to the right of the middle of its face, in radians
        bool is_of_rib = true;   // or only of a hole
        std::vector<double> ats, ups;  // the points of it: so far to the right again, and so high, as angles
        std::vector<size_t> places;
        std::vector<Gap> gaps;   // the holes in the strip after it, from below
    };

    // In the middle and at both sides of every rib, and through every corner of a hole. Those of the holes end in the nearest rib as soon as they are out of the face.
    void find_lines(const std::vector<PumpkinForm::Hole>& face) {
        constexpr double kSame = 0.12, kNear = 0.40;  // pixels
        std::vector<double> all;
        for (const PumpkinForm::Hole& hole : face) {
            for (const PumpkinForm::Cut& cut : hole) all.push_back(cut.at / form_.wide);
        }
        std::sort(all.begin(), all.end());
        for (const double at : all) {
            if (!lines_.empty() && at - lines_.back().at <= kSame / form_.wide) continue;
            lines_.emplace_back().at = at;
            lines_.back().is_of_rib = false;
        }
        const size_t of_holes = lines_.size();
        for (int i = 1 - form_.ribs; i <= form_.ribs; i++) {
            const double at = kPi * i / form_.ribs;
            const auto last = lines_.begin() + static_cast<std::ptrdiff_t>(of_holes);
            const auto near = std::find_if(lines_.begin(), last, [&](const Line& line) { return std::fabs(line.at - at) < kNear / form_.wide; });
            if (near != last) near->is_of_rib = true;
            else lines_.emplace_back().at = at;
        }
        std::sort(lines_.begin(), lines_.end(), [](const Line& a, const Line& b) { return a.at < b.at; });
        for (const PumpkinForm::Hole& hole : face) {
            const auto line_of = [&](const PumpkinForm::Cut& cut) {
                size_t best = 0;
                for (size_t i = 0; i < lines_.size(); i++) best = std::fabs(lines_[i].at - cut.at / form_.wide) < std::fabs(lines_[best].at - cut.at / form_.wide) ? i : best;
                return best;
            };
            for (size_t i = 0; i + 1 < hole.size(); i++) {
                const size_t from = line_of(hole[i]), till = line_of(hole[i + 1]);
                for (size_t k = from; k < till; k++) {
                    Gap& gap = lines_[k].gaps.emplace_back();
                    for (size_t side = 0; side < 2; side++) {
                        const double part = (lines_[k + side].at - lines_[from].at) / (lines_[till].at - lines_[from].at);
                        gap.foot[side] = form_.up_of(hole[i].foot + (hole[i + 1].foot - hole[i].foot) * part);
                        gap.top[side] = form_.up_of(hole[i].top + (hole[i + 1].top - hole[i].top) * part);
                    }
                }
            }
        }
        for (Line& line : lines_) std::sort(line.gaps.begin(), line.gaps.end(), [](const Gap& a, const Gap& b) { return a.foot[0] + a.foot[1] < b.foot[0] + b.foot[1]; });
    }

    // What is nearly at the same height is one point: the end of a hole, and the edge of one beside a tooth where that is as high.
    void find_points(size_t number) {
        const double same = 0.17 / form_.high, near = 0.45 / form_.high;
        Line& line = lines_[number];
        std::vector<double> all;
        const auto take = [&](const std::vector<Gap>& gaps, size_t side) {
            for (const Gap& gap : gaps) all.push_back(gap.foot[side]), all.push_back(gap.top[side]);
        };
        take(lines_[(number + lines_.size() - 1) % lines_.size()].gaps, 1), take(line.gaps, 0);
        std::sort(all.begin(), all.end());
        for (const double up : all) {
            if (line.ups.empty() || up - line.ups.back() > same) line.ups.push_back(up);
        }
        const std::vector<double> of_holes = line.ups, rows = PumpkinForm::rows_of(false);
        for (const double row : rows) {
            const bool is_top = row == rows.front(), is_end = is_top || row == rows.back();
            const double up = is_top ? kPi / 2 : kPi * row;
            if (is_end || std::none_of(of_holes.begin(), of_holes.end(), [&](double other) { return std::fabs(other - up) < near; })) line.ups.push_back(up);
        }
        std::sort(line.ups.begin(), line.ups.end());
        line.ats.assign(line.ups.size(), line.at);
    }

    // Where its points are. Below its stalk all lines meet.
    void find_places(size_t number) {
        Line& line = lines_[number];
        const auto nearest = std::min_element(lines_.begin(), lines_.end(), [&](const Line& a, const Line& b) { return a.is_of_rib != b.is_of_rib ? a.is_of_rib : std::fabs(a.at - line.at) < std::fabs(b.at - line.at); });
        double least = 1e9, most = -1e9;  // No hole on its way there is higher or lower.
        const auto rib = static_cast<size_t>(nearest - lines_.begin());
        for (size_t i = std::max(std::min(number, rib), size_t{1}) - 1; i <= std::max(number, rib); i++) {
            for (const Gap& gap : lines_[i].gaps) least = std::min({least, gap.foot[0], gap.foot[1]}), most = std::max({most, gap.top[0], gap.top[1]});
        }
        for (size_t i = 0; i < line.ups.size(); i++) {
            const bool is_top = i + 1 == line.ups.size(), is_out = line.ups[i] < least - 0.01 || line.ups[i] > most + 0.01;
            const Line& whose = is_top ? lines_.front() : line.is_of_rib || !is_out ? line : *nearest;
            const auto there = std::find_if(whose.ups.begin(), whose.ups.end(), [&](double up) { return std::fabs(up - line.ups[i]) < 0.001; });
            const auto known = static_cast<size_t>(there - whose.ups.begin());
            if (known < whose.places.size() && &whose != &line) {
                line.places.push_back(whose.places[known]), line.ats[i] = whose.at;
                continue;
            }
            line.places.push_back(to_.places.size());
            to_.places.push_back(leaning(form_, on(line.at, line.ups[i])));
        }
    }

    Vector to_top(double way) const { return leaning(form_, {0, 0, way}) - leaning(form_, {}); }
    Vector on(double at, double up) const { return form_.on(kPi / 2 + turned_ - at, up, 0, turned_); }

    Shell::Point point_of(size_t line, size_t number) const {
        constexpr double kStep = 0.02, kFoot = 0.62, kGroove = 0.42;
        const Line& own = lines_[line];
        const double at = own.ats[number], up = own.ups[number];
        const Vector here = on(at, up), way = cross(on(at, up + kStep) - on(at, up - kStep), on(at + kStep, up) - on(at - kStep, up));
        Shell::Point point;
        point.place = own.places[number];
        point.faces = number + 1 == own.ups.size() ? to_top(1) : unit(leaning(form_, way) - leaning(form_, {}));
        const double rib = std::fabs(std::cos(at * form_.ribs / 2)), high = here.z / (form_.middle() + form_.high);
        const Paint skin = paint_of(form_.skin);
        point.u = skin.u, point.v = skin.v;
        point.light = std::min(form_.light, 1.0) * (kFoot + (1 - kFoot) * ease(high)) * (1 - kGroove * (1 - rib) * (1 - rib));
        return point;
    }

    void add(std::initializer_list<Shell::Point> points) {
        Shell::Face face;
        for (const Shell::Point& point : points) {
            if (face.count == 0 || (point.place != face.points[face.count - 1].place && point.place != face.points[0].place)) face.points[face.count++] = point;
        }
        if (face.count < 3) return;
        const auto at = [&](size_t k) { return to_.places[face.points[std::min(k, face.count - 1)].place]; };
        constexpr double kBent = 0.94;
        face.is_bent = face.count == 4 && dot(unit(cross(at(1) - at(0), at(2) - at(0))), unit(cross(at(2) - at(0), at(3) - at(0)))) < kBent;
        to_.faces.push_back(face);
    }

    // Between a line and the next one, and without what is cut out there
    void add_strip(size_t number) {
        const size_t next = (number + 1) % lines_.size();
        const Line &here = lines_[number], &there = lines_[next];
        const auto nearest = [](const Line& line, double up) {
            size_t best = 0;
            for (size_t i = 0; i < line.ups.size(); i++) best = std::fabs(line.ups[i] - up) < std::fabs(line.ups[best] - up) ? i : best;
            return best;
        };
        size_t a = 0, b = 0;
        const auto fill = [&](size_t till_a, size_t till_b) {
            while (a < till_a || b < till_b) {
                const bool is_row = a < till_a && b < till_b && std::fabs(here.ups[a + 1] - there.ups[b + 1]) < 0.02;
                const bool goes_here = is_row || b >= till_b || (a < till_a && here.ups[a + 1] < there.ups[b + 1]);
                const Shell::Point left = point_of(number, a), right = point_of(next, b);
                if (is_row) add({left, point_of(number, a + 1), point_of(next, b + 1), right}), a++, b++;
                else if (goes_here) add({left, point_of(number, a + 1), right}), a++;
                else add({left, point_of(next, b + 1), right}), b++;
            }
        };
        for (const Gap& gap : here.gaps) {
            fill(nearest(here, gap.foot[0]), nearest(there, gap.foot[1]));
            a = std::max(a, nearest(here, gap.top[0])), b = std::max(b, nearest(there, gap.top[1]));
        }
        fill(here.ups.size() - 1, there.ups.size() - 1);
    }

    // What it stands on
    void close_foot() {
        const size_t count = lines_.size();
        const auto edge = [&](size_t line) {
            Shell::Point point = point_of(line % count, 0);
            point.faces = to_top(-1);
            return point;
        };
        Shell::Point middle = edge(0);
        middle.place = to_.places.size();
        to_.places.push_back(leaning(form_, {0, 0, on(0, kPi * PumpkinForm::kLowest).z}));
        for (size_t i = 0; i < count; i += 2) add({middle, edge(i), edge(i + 1), edge(std::min(i + 2, count))});
    }

    // It has grown on the lid, and comes off with that.
    void add_stalk() {
        constexpr size_t kSides = 5;
        const double top = on(0, kPi / 2).z, side = form_.bends;
        const struct { Vector at; double wide; } kRings[] = {{{0, 0, top - 0.6}, 1.5}, {{side * 0.35, 0.15, top + 1.35}, 0.86}, {{side * 1.75, 0.75, top + 3.3}, 0.86}};
        const Paint green = paint_of(Box::kStalk), dry = paint_of(Box::kOlive);
        std::vector<std::vector<Shell::Point>> rings;
        for (const auto& ring : kRings) {
            std::vector<Shell::Point>& points = rings.emplace_back();
            for (size_t i = 0; i < kSides; i++) {
                const double way = 2 * kPi * static_cast<double>(i) / kSides;
                Shell::Point& point = points.emplace_back();
                point.place = to_.places.size();
                point.faces = leaning(form_, {std::cos(way), std::sin(way), 0}) - leaning(form_, {});
                point.u = green.u, point.v = green.v, point.light = 0.9;
                to_.places.push_back(leaning(form_, ring.at + Vector{std::cos(way), std::sin(way), 0} * ring.wide));
            }
        }
        const auto add_whole = [&](std::initializer_list<Shell::Point> points) {
            add(points);
            to_.faces.back().whole_of = kLid;
        };
        for (size_t row = 0; row + 1 < rings.size(); row++) {
            for (size_t i = 0; i < kSides; i++) add_whole({rings[row][i], rings[row][(i + 1) % kSides], rings[row + 1][(i + 1) % kSides], rings[row + 1][i]});
        }
        for (const bool is_top : {false, true}) {
            std::vector<Shell::Point> end = is_top ? rings.back() : rings.front();
            for (Shell::Point& point : end) {
                point.faces = to_top(is_top ? 1 : -1);
                if (is_top) point.u = dry.u, point.v = dry.v, point.light = 1;
            }
            if (is_top) add_whole({end[0], end[1], end[2], end[3]}), add_whole({end[0], end[3], end[4]});
            else add_whole({end[3], end[2], end[1], end[0]}), add_whole({end[4], end[3], end[0]});
        }
    }

public:
    static constexpr int kLid = 1;  // the number of its lid in the cut

private:
    const PumpkinForm& form_;
    const double turned_;
    Shell& to_;
    std::vector<Line> lines_;  // from the west over its face to the east, and on around its back
};

}  // namespace

Shell pumpkin_rind(int which) {
    Shell shell;
    Rind(which, shell);
    return shell;
}

ShellCut pumpkin_cut(int which, bool fine) {
    constexpr double kChip = 7;
    const PumpkinForm& form = PumpkinForm::of(which);
    // From the middle of its face, so far around it and so high over its widest part
    const double turned = PumpkinForm::turned_of(which), more = 0.12 * (which % PumpkinForm::kKinds) - 0.18;
    const auto at = [&](double aside, double up, double far = 1) {
        const double around = kPi / 2 + turned - aside - more;
        return leaning(form, Vector{std::cos(around) * form.wide * far, std::sin(around) * form.wide * far, form.middle() + form.high * up});
    };
    ShellCut cut;
    cut.dice = 11 + which;
    cut.rough = 0.35;
    cut.thick = 1.15;
    // Its foot stays where it is (break_pot), and the lid comes next (Rind::kLid).
    cut.seeds = {{at(2.6, -0.92, 0.32), 0, true, false, fine}, {at(0, 1.15, 0.1), 4, true, false, fine}};
    for (const Vector& place : {at(-0.85, 0.30), at(0.80, 0.42), at(0.05, -0.42), at(2.05, 0.05), at(-2.10, 0), at(3.1, 0.25)}) cut.seeds.push_back({place, 0, true, false, fine || cut.seeds.size() < 5});
    if (fine) {
        for (const Vector& place : {at(0.0, 0.62), at(-1.55, -0.45), at(1.45, -0.50), at(2.65, -0.55)}) cut.seeds.push_back({place, kChip, false, true, true});
    }
    const Paint inner = paint_of(form.skin == Box::kPalePumpkin ? Box::kPumpkin : Box::kPalePumpkin), edge = paint_of(Box::kFlesh);
    cut.inner_u = static_cast<float>(inner.u), cut.inner_v = static_cast<float>(inner.v);
    cut.edge_u = static_cast<float>(edge.u), cut.edge_v = static_cast<float>(edge.v);
    return cut;
}

// A stub of wax with its wick
Shard pumpkin_candle(int which) {
    constexpr size_t kSides = 6;
    constexpr double kWide = 1.05, kTall = 2.3, kWick = 0.16, kLong = 0.8;
    const PumpkinForm& form = PumpkinForm::of(which);
    const Paint wax = paint_of(Box::kWarmCream), wick = paint_of(Box::kBlack);
    Shard candle;
    const auto add = [&](std::array<size_t, 4> points, const Paint& paint, float light) {
        const auto place = [&](size_t k) { return candle.points[points[k]]; };
        const Vector faces = unit(cross(place(2) - place(0), place(3) - place(1)));
        Shard::Face& face = candle.faces.emplace_back();
        for (size_t k = 0; k < 4; k++) {
            face.points[k] = static_cast<uint16_t>(points[k]);
            face.x[k] = static_cast<float>(faces.x), face.y[k] = static_cast<float>(faces.y), face.z[k] = static_cast<float>(faces.z);
            face.light[k] = light, face.whole[k] = 0;
            face.u[k] = static_cast<float>(paint.u), face.v[k] = static_cast<float>(paint.v);
        }
    };
    const auto add_tube = [&](size_t sides, double wide, double from, double till, const Paint& paint, float light) {
        const size_t first = candle.points.size();
        for (const double high : {from, till}) {
            for (size_t i = 0; i < sides; i++) {
                const double way = 2 * kPi * static_cast<double>(i) / static_cast<double>(sides);
                candle.points.push_back(leaning(form, {std::cos(way) * wide, 0.6 + std::sin(way) * wide, high}));
            }
        }
        for (size_t i = 0; i < sides; i++) add({first + i, first + (i + 1) % sides, first + sides + (i + 1) % sides, first + sides + i}, paint, light);
        for (size_t i = 1; i + 1 < sides; i += 2) {
            const size_t last = std::min(i + 2, sides - 1);
            add({first + sides, first + sides + i, first + sides + i + 1, first + sides + last}, paint, light);
            add({first + last, first + i + 1, first + i, first}, paint, light);
        }
    };
    const double foot = form.on(0, kPi * PumpkinForm::kLowest, 0, 0).z + 1.3;
    add_tube(kSides, kWide, foot, foot + kTall, wax, 0.95f);
    add_tube(3, kWick, foot + kTall - 0.05, foot + kTall + kLong, wick, 0.9f);
    candle.weigh();
    candle.is_chip = true;
    return candle;
}

}  // namespace beyond
