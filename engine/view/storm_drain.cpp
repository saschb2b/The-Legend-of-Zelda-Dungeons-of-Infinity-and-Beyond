#include "view/storm_drain.h"

#include <algorithm>
#include <cmath>

#include "view/corner_light.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;

// Along a wall of the storey, out of it and over its crown
class Along {
public:
    Along(const Run& run, double crown, std::vector<Corner>& to) : run_(run), crown_(crown), to_(to) {}
    // `faces`: how much it looks out of the wall and not up
    void add(double along, double out, double up, double faces, double half, StormDrain::Part part, double u, double v) const {
        const bool north = run_.side == WallFrame::kNorth;
        const double way = run_.side == WallFrame::kEast ? -1 : 1, x = north ? along : run_.at + way * out, y = north ? run_.at + out : along;
        const uint32_t faces_that = body_colour(north ? 0 : way * faces, north ? faces : 0, std::min(half * StormDrain::kWidth, 255.0), 0);
        to_.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(crown_ + up), (faces_that & 0xffffff) | static_cast<uint32_t>(part) << 24, static_cast<float>(u), static_cast<float>(v)});
    }
    // From one of these places to the next, in pieces: light is only known in their corners.
    void channel(const std::vector<SewerBay>& bays) const {
        constexpr double kPiece = 11, kDay = 13;
        const double from = run_.from + run_.begins * SewerChannel::kFree, to = run_.ends == 0 ? run_.to : run_.to - run_.ends * SewerChannel::kFree;
        const int pieces = std::max(static_cast<int>(std::ceil((to - from) / kPiece)), 1);
        const double outs[] = {SewerChannel::kFree, SewerChannel::kFront};
        for (int i = 0; i < pieces; i++) {
            // Where two walls meet, both end in the line between them.
            const auto corner = [&](int column, double out) {
                double along = from + (to - from) * column / pieces;
                if (column == 0) along = run_.from + run_.begins * out;
                if (column == pieces && run_.ends != 0) along = run_.to - run_.ends * out;
                double day = 0;
                for (const SewerBay& bay : bays) {
                    if (bay.has_day) day = std::max(day, std::exp(-std::max(std::fabs(along - bay.middle) - (bay.to - bay.from) / 2 + 5, 0.0) / kDay));
                }
                add(along, out, SewerChannel::kWater, 0, day * 255 / StormDrain::kWidth, StormDrain::kChannel, along, out);
            };
            corner(i, outs[0]), corner(i + 1, outs[0]), corner(i + 1, outs[1]), corner(i, outs[1]);
        }
    }
    // In the front of its arch: what is behind that is worked out for every pixel. It is known how far each place is from the line where the arch begins, in parts of how
    // much that rises.
    void veil(const SewerBay& bay) const {
        constexpr int kColumns = 4;
        const double half = (bay.to - bay.from) / 2 - SewerArch::kPier, foot = SewerArch::kSill, top = SewerArch::kSprings + SewerArch::kRise;
        for (int i = 0; i < kColumns; i++) {
            const double left = -half + 2 * half * i / kColumns, right = left + 2 * half / kColumns;
            for (const auto& [aside, up] : {std::pair{left, top}, std::pair{right, top}, std::pair{right, foot}, std::pair{left, foot}}) {
                add(bay.middle + aside, SewerArch::kFace + 1, up, 1, half, StormDrain::kVeil, aside, (up - SewerArch::kSprings) / SewerArch::kRise);
            }
        }
    }
    // On the piers, on the rings of the arches and on the wall beside them. In the arches there is nothing that could take it.
    void net(const std::vector<SewerBay>& bays) const {
        constexpr double kBefore = 0.6, kPi = 3.14159265358979, out = SewerArch::kFace + 1 + kBefore;
        constexpr int kPieces = 10;
        const auto place = [&](double along, double up) { add(along, out, up, 1, 0, StormDrain::kNet, along, up); };
        const auto wall = [&](double from, double to, double high) {
            for (int row = 0; row < 3; row++) {
                const double low = SewerChannel::kWater + (high - SewerChannel::kWater) * row / 3, top = SewerChannel::kWater + (high - SewerChannel::kWater) * (row + 1) / 3;
                place(from, top), place(to, top), place(to, low), place(from, low);
            }
        };
        if (bays.empty()) return;
        const double begin = run_.from + run_.begins * out, end = run_.ends == 0 ? run_.to : run_.to - run_.ends * out;
        if (bays.front().from - SewerArch::kPier > begin + 1) wall(begin, bays.front().from - SewerArch::kPier, StormDrain::kReaches);
        if (bays.back().to + SewerArch::kPier < end - 1) wall(bays.back().to + SewerArch::kPier, end, StormDrain::kReaches);
        for (const SewerBay& bay : bays) wall(bay.from - SewerArch::kPier, bay.from + SewerArch::kPier, SewerArch::kSprings);
        wall(bays.back().to - SewerArch::kPier, bays.back().to + SewerArch::kPier, SewerArch::kSprings);
        for (const SewerBay& bay : bays) {
            const double middle = (bay.from + bay.to) / 2, half = (bay.to - bay.from) / 2 - SewerArch::kPier;
            const auto ring = [&](int piece, double far) {
                const double angle = kPi * (1 - static_cast<double>(piece) / kPieces);
                place(middle + (half + far) * std::cos(angle), SewerArch::kSprings + (SewerArch::kRise + far) * std::sin(angle));
            };
            for (int i = 0; i < kPieces; i++) ring(i, SewerArch::kRing), ring(i + 1, SewerArch::kRing), ring(i + 1, 0), ring(i, 0);
        }
    }
    void fall(const SewerPour& pour) const {
        constexpr int kColumns = 4, kRows = 7;
        constexpr double kThick = 0.7;  // in its middle
        const double middle = (pour.from + pour.to) / 2, half = (pour.to - pour.from) / 2, drop = pour.top - pour.foot;
        const auto lit = [&](StormDrain::Part part) { return static_cast<StormDrain::Part>(part + (pour.has_day ? StormDrain::kDaylit : 0)); };
        // The foam, which nothing of it reaches over the kerb
        const double near = std::min(pour.lands + StormDrain::kSpreads, SewerChannel::kFront), behind = std::max(pour.lands - StormDrain::kSpreads, SewerChannel::kFree), wide = half + StormDrain::kSpreads;
        for (int i = 0; i < 4; i++) {
            const double left = middle - wide + wide * i / 2, right = left + wide / 2;
            for (const auto& [along, out] : {std::pair{left, behind}, std::pair{right, behind}, std::pair{right, near}, std::pair{left, near}}) {
                add(along, out, SewerChannel::kWater + 0.05, 0, half, lit(StormDrain::kFoam), along - middle, out - pour.lands);
            }
        }
        struct Row {
            double out, up, way, faces;
        };
        std::vector<Row> rows{{pour.out - pour.runs, pour.top + 0.5, -pour.runs, 0.1}};
        for (int i = 0; i <= kRows; i++) {
            const double part = static_cast<double>(i) / kRows;
            rows.push_back({pour.out + (pour.lands - pour.out) * part, pour.top + 0.7 - (drop + 0.7) * part * part, drop * part * part, 0.2 + 0.7 * std::min(part * 3, 1.0)});
        }
        for (size_t row = 0; row + 1 < rows.size(); row++) {
            for (int column = 0; column < kColumns; column++) {
                const auto corner = [&](int number, const Row& at) {
                    // Out of a pipe it comes together, and gets wider on its way down.
                    const double aside = 2.0 * number / kColumns - 1, this_wide = half * (pour.is_inlet ? 1 : 0.74 + 0.26 * std::clamp(at.way / drop, 0.0, 1.0));
                    add(middle + this_wide * aside, at.out + kThick * (1 - aside * aside), at.up, at.faces, this_wide, lit(StormDrain::kFalls), this_wide * aside, at.way);
                };
                corner(column, rows[row]), corner(column + 1, rows[row]), corner(column + 1, rows[row + 1]), corner(column, rows[row + 1]);
            }
        }
    }

private:
    const Run& run_;
    const double crown_;
    std::vector<Corner>& to_;
};

}  // namespace

void StormDrain::build(const StoreySite& site, std::vector<Corner>& to) {
    const double crown = site.walls.base() + site.walls.high();
    for (const Run& run : site.runs) {
        if (stands_alone(run)) continue;
        const Along along(run, crown, to);
        const std::vector<SewerBay> bays = lay_sewer_bays(site, run);
        for (const SewerBay& bay : bays) {
            if (bay.has_day) along.veil(bay);
        }
        along.channel(bays);
        if (site.fine) along.net(bays);
    }
    for (const SewerPour& pour : find_sewer_pours(site)) Along(pour.run, crown, to).fall(pour);
}

float StormDrain::surge(double since) {
    const double age = since - kWaits;
    if (age <= 0) return 0;
    if (age < kSwells) return static_cast<float>(eased(age / kSwells));
    return static_cast<float>(1 - eased((age - kSwells - kStays) / kCalms));
}

}  // namespace beyond
