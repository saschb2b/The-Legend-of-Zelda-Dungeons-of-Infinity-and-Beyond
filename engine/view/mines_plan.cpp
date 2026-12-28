#include "view/mines_plan.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/chance.h"

namespace beyond {

namespace {

using Bay = MinesPlan::Bay;
using Lot = MinesPlan::Lot;
using Mark = UpperStorey::Mark;
using Street = MinesPlan::Street;

enum Salt { kShare = 400, kKind, kWider, kGreat, kApart, kOrder, kLuck, kLantern, kPanes, kSide, kPart, kWhere, kWhich };  // what a number is thrown for

// A wide house has a window on both sides of its door, and a narrow one has nothing but a window.
std::vector<Bay> lay_bays(const Lot& lot, bool needs_door) {
    constexpr double kWide = 44, kLeast = 29, kDoor = 9.6, kPost = MinesPlan::kPost;
    const double order = chance(lot.dice, 0, kOrder);
    std::vector<Bay> bays{{Bay::kWindow}};
    if (lot.wide() > kWide) bays = {{Bay::kWindow}, {Bay::kDoor}, {Bay::kWindow}};
    else if (lot.wide() > kLeast && order > 0.75 && !needs_door) bays = {{Bay::kWindow}, {Bay::kWindow}};
    else if (lot.wide() > kLeast) bays = {{order < 0.4 ? Bay::kWindow : Bay::kDoor}, {order < 0.4 ? Bay::kDoor : Bay::kWindow}};
    const auto doors = static_cast<double>(std::count_if(bays.begin(), bays.end(), [](const Bay& bay) { return bay.what == Bay::kDoor; })), all = static_cast<double>(bays.size());
    const double window = (lot.wide() - kPost * (all + 1) - kDoor * doors) / (all - doors);
    double at = lot.left + kPost;
    for (Bay& bay : bays) {
        bay.left = at;
        bay.right = at + (bay.what == Bay::kDoor ? kDoor : window);
        at = bay.right + kPost;
    }
    return bays;
}

// Houses take about half of a street, and the rock takes the rest. It is not shared out evenly: a great one stands somewhere, and some houses have none between them. At a
// side there is one house at most, for one looks along those walls, and they have to stay calm.
class Row {
public:
    Row(const MinesPlan& plan, int street, int seed) : plan_(plan), street_(street), seed_(seed) {}

    Street lay() {
        // In a corner there is rock, and around one it ends at the fronts of the other wall. The streets further up reach further into a corner.
        const double higher = MinesPlan::kBack * street_;
        const auto less = [&](double how) { return how > 0 ? MinesPlan::kPier - higher : how < 0 ? -MinesPlan::front_of(!plan_.is_north, street_) : 0; };
        const double begins = plan_.begins + less(plan_.left), stops = plan_.stops - less(plan_.right);
        double at = begins;
        for (const MinesPlan::Stretch& piece : plan_.without_springs(street_, begins, stops)) {
            if (piece.left > begins) add(Lot::kSpring, at, piece.left);
            fill(piece.left, piece.right);
            at = piece.right;
        }
        Street street{street_, std::move(lots_), {}};
        // Its first house has a door, so there is always a place for a lantern.
        bool needs_door = street_ == 0;
        for (Lot& lot : street.lots) {
            if (lot.what != Lot::kHouse) continue;
            lot.bays = lay_bays(lot, needs_door);
            needs_door = needs_door && lot.bays.size() < 2;
        }
        for (const double pillar : plan_.pillars) {
            constexpr double kClear = MinesPlan::kProp / 2 + 1.5;
            const auto carries = [&](const Lot& lot) { return lot.what == Lot::kRock && pillar > lot.left + kClear && pillar < lot.right - kClear; };
            if (std::any_of(street.lots.begin(), street.lots.end(), carries)) street.props.push_back(pillar);
        }
        return street;
    }

private:
    static constexpr double kKinds[] = {24, 34, 50};  // how wide a house is: with a window, with a door beside it, and with two windows

    double roll(int which, int salt) const { return chance(seed_, which + 40 * static_cast<int>(lots_.size()), salt); }
    void add(Lot::What what, double left, double right) {
        if (right - left > 0.5) lots_.push_back({what, left, right, seed_ + 131 * static_cast<int>(lots_.size()), {}});
    }

    std::vector<double> choose_houses(double room) const {
        std::vector<double> houses;
        if (!plan_.is_north) {
            constexpr double kNeeds = 90;
            if (street_ < 2 && room > kNeeds) houses.push_back(roll(0, kKind) < 0.5 ? kKinds[0] : kKinds[1]);
            return houses;
        }
        const double takes = room * (0.46 + 0.16 * roll(0, kShare));
        double all = 0;
        for (int i = 0; i < 40; i++) {
            const double luck = roll(i, kKind), least = i == 0 && street_ == 0 ? 1 : 0;
            size_t kind = luck < 0.30 && least < 1 ? 0 : luck < 0.68 ? 1 : 2;
            while (kind > 0 && all + kKinds[kind] > takes + 12) kind--;
            if (all + kKinds[kind] > takes + 12) break;
            houses.push_back(kKinds[kind] + 3 * (roll(i, kWider) - 0.5));
            all += houses.back();
        }
        return houses;
    }

    void fill(double from, double to) {
        const std::vector<double> houses = choose_houses(to - from);
        const size_t gaps = houses.size() + 1;
        double rest = to - from;
        for (const double house : houses) rest -= house;
        if (houses.empty() || rest < 0) return add(Lot::kRock, from, to);
        // One great rock for every hundred and sixty pixels, and none narrower than a boulder
        constexpr double kGreatest = 62, kFor = 160, kNarrow = 13;
        std::vector<double> rocks(gaps, 0);
        const int great = std::max(static_cast<int>(std::lround((to - from) / kFor)), 1);
        double left = rest;
        for (int i = 0; i < great; i++) {
            double& rock = rocks[std::min(static_cast<size_t>(roll(i, kGreat) * static_cast<double>(gaps)), gaps - 1)];
            const double takes = std::min({rest * (0.42 + 0.26 * roll(i + 20, kGreat)) / great, kGreatest, left});
            rock += takes;
            left -= takes;
        }
        std::vector<double> shares(gaps, 0);
        double all = 0;
        for (size_t i = 0; i < gaps; i++) {
            const double luck = roll(static_cast<int>(i), kApart);
            shares[i] = luck < 0.30 && i > 0 && i + 1 < gaps ? 0 : 0.35 + luck;
            all += shares[i];
        }
        for (size_t i = 0; i < gaps; i++) rocks[i] += left * shares[i] / all;
        for (size_t i = 0; i < gaps; i++) {
            double& most = *std::max_element(rocks.begin(), rocks.end());
            if (rocks[i] >= kNarrow || &rocks[i] == &most) continue;
            most += rocks[i];
            rocks[i] = 0;
        }
        double at = from;
        for (size_t i = 0; i < gaps; i++) {
            add(Lot::kRock, at, at + rocks[i]);
            at += rocks[i];
            if (i == houses.size()) break;
            add(Lot::kHouse, at, at + houses[i]);
            at += houses[i];
        }
    }

    const MinesPlan& plan_;
    const int street_, seed_;
    std::vector<Lot> lots_;
};

// A few of all panes, for it is late. In the north there are one to three on the first street for every hundred and sixty pixels, one or two on the second, and one on each
// above them. At a side a pane shines only on the first street, where one sees the walk before it and the rock around it, and never at both sides of a room.
void light_panes(const MinesPlan& plan, Street& street, int seed, bool is_lit_side) {
    std::vector<std::pair<double, Bay*>> panes;
    for (Lot& lot : street.lots) {
        for (Bay& bay : lot.bays) {
            if (bay.what == Bay::kWindow) panes.push_back({chance(lot.dice, static_cast<int>(bay.left), kLuck), &bay});
        }
    }
    const double luck = chance(seed, 0, kPanes), wide = (plan.stops - plan.begins) / 160;
    const int first = static_cast<int>(std::lround((luck < 0.25 ? 1 : luck < 0.70 ? 2 : 3) * std::max(wide, 1.0)));
    const size_t most = static_cast<size_t>(!plan.is_north ? street.number == 0 && is_lit_side : street.number == 0 ? first : street.number == 1 ? 1 + (luck < 0.5) : 1);
    std::sort(panes.begin(), panes.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<double> lit;
    for (const auto& [order, bay] : panes) {
        const double here = bay->middle();
        if (lit.size() == most || std::any_of(lit.begin(), lit.end(), [&](double other) { return std::fabs(other - here) < MinesPlan::kEyes; })) continue;
        bay->is_lit = true;
        lit.push_back(here);
    }
}

bool is_over_a_way(const MinesPlan& plan, const Street& street) {
    constexpr double kHalf = 11;  // of a way with its frame
    return std::any_of(street.lots.begin(), street.lots.end(), [&](const Lot& lot) {
        return lot.what == Lot::kHouse && std::any_of(plan.ways.begin(), plan.ways.end(), [&](double way) { return way + kHalf > lot.left && way - kHalf < lot.right; });
    });
}

// It is thrown again until nothing of it is over a way. Further up nobody looks for one.
Street lay_street(const MinesPlan& plan, int number, int seed) {
    constexpr int kTries = 60;
    Street street = Row(plan, number, seed).lay();
    for (int i = 1; i < kTries && number == 0 && is_over_a_way(plan, street); i++) street = Row(plan, number, seed + 977 * i).lay();
    return street;
}

bool has_door(const Lot& lot) {
    return std::any_of(lot.bays.begin(), lot.bays.end(), [](const Bay& bay) { return bay.what == Bay::kDoor; });
}

// On a prop of its own before the rock, and beside that whatever stands there
void hang_before_rock(Street& street, Lot& lot, Lot::Holds holds, int seed) {
    constexpr double kBeside = 9, kThing = 10.6, kReaches = 19;  // from the middle of the prop: the end of the rock, the middle of such a thing, and its end
    const bool is_right = chance(seed, 0, kWhich) < 0.5;
    const double left = lot.left + (holds && !is_right ? kReaches : kBeside), right = lot.right - (holds && is_right ? kReaches : kBeside);
    lot.lantern = left + std::max(right - left, 0.0) * chance(lot.dice, 1, kWhere);
    lot.holds = holds;
    lot.thing = lot.lantern + (is_right ? kThing : -kThing);
    auto& props = street.props;
    props.erase(std::remove_if(props.begin(), props.end(), [&](double prop) { return prop > lot.left && prop < lot.right; }), props.end());
    props.push_back(lot.lantern);
    std::sort(props.begin(), props.end());
}

// One on the first street for every two hundred pixels of it, in the left, the middle or the right part of those. It shows a door, bare rock, or a cask or logs in
// that. So there are twelve kinds of dark rooms, before one looks at the panes.
void hang_lanterns(const MinesPlan& plan, Street& street, int seed) {
    constexpr double kFor = 200, kGreat = 24, kNeeds = 30;  // for so much of a street, and how wide a rock is that has one, or something in it, too
    enum Shows { kDoor, kRock, kCask, kLogs };
    constexpr int kAll = kLogs + 1;
    const double all = plan.stops - plan.begins;
    const int many = std::max(static_cast<int>(std::lround(all / kFor)), 1), first = static_cast<int>(chance(seed, 0, kLantern) * kAll);
    for (int i = 0; i < many; i++) {
        const double wanted = plan.begins + all * (i + (std::floor(3 * chance(seed, i, kPart)) + 0.5) / 3) / many;
        const auto find = [&](Shows shows) {
            Lot* best = nullptr;
            for (Lot& lot : street.lots) {
                const bool suits = shows == kDoor ? has_door(lot) : lot.what == Lot::kRock && lot.wide() > (shows == kRock ? kGreat : kNeeds);
                if (suits && !lot.has_lantern && (!best || std::fabs(lot.middle() - wanted) < std::fabs(best->middle() - wanted))) best = &lot;
            }
            return best;
        };
        Shows shows = static_cast<Shows>((first + i) % kAll);
        Lot* lot = find(shows);
        if (!lot) lot = find(shows = kRock);
        if (!lot) lot = find(shows = kDoor);
        if (!lot) return;
        lot->has_lantern = true;
        if (shows != kDoor) hang_before_rock(street, *lot, static_cast<Lot::Holds>(shows - kRock), seed + i);
    }
}

}  // namespace

std::vector<MinesPlan::Stretch> MinesPlan::without_springs(int street, double from, double to) const {
    std::vector<Stretch> pieces{{from, to}};
    for (const Stretch& spring : springs) {
        Stretch& last = pieces.back();
        if (street > 0 || spring.left <= last.left || spring.right >= last.right) continue;
        const double until = last.right;
        last.right = spring.left;
        pieces.push_back({spring.right, until});
    }
    return pieces;
}

MinesPlan plan_mines(const StoreySite& site, const UpperStorey::Run& run) {
    MinesPlan plan;
    const bool west = run.side == WallFrame::kWest;  // From the room its north is at the right.
    plan.is_north = run.side == WallFrame::kNorth;
    plan.left = west ? run.ends : run.begins;
    plan.right = west ? run.begins : run.ends;
    plan.begins = west ? -run.to : run.from;
    plan.stops = west ? -run.from : run.to;
    for (const Mark& mark : site.marks) {
        constexpr double kNear = 30, kAbove = 72;  // The upper end of a fall is at the edge of its room, and so further north than the wall.
        const double behind = run.at - mark.across;
        if (mark.side != run.side || behind < -kNear || behind > (mark.what == Mark::kFall ? kAbove : kNear) || mark.at < run.from || mark.at > run.to) continue;
        const double at = west ? -mark.at : mark.at, half = mark.wide / 2 + MinesPlan::kBank;
        if (mark.what == Mark::kPillar) plan.pillars.push_back(at);
        if (mark.what == Mark::kFall) plan.springs.push_back({at - half, at + half});
        if (mark.what == Mark::kOpening) plan.ways.push_back(at);
    }
    std::sort(plan.pillars.begin(), plan.pillars.end());
    std::sort(plan.springs.begin(), plan.springs.end(), [](const MinesPlan::Stretch& a, const MinesPlan::Stretch& b) { return a.left < b.left; });
    const int room = static_cast<int>(site.dice % 1000003), seed = room + 17 * static_cast<int>(run.side) + 41 * static_cast<int>(run.from);
    const bool is_lit_side = west == (chance(room, 0, kSide) < 0.5);
    for (int number = 0; number < MinesPlan::kMost; number++) {
        Street street = lay_street(plan, number, seed + 2903 * number);
        light_panes(plan, street, seed + 2903 * number, is_lit_side);
        if (plan.is_north && number == 0) hang_lanterns(plan, street, seed);
        plan.streets.push_back(std::move(street));
    }
    return plan;
}

}  // namespace beyond
