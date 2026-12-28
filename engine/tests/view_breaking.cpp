// Whether what is left of a pot or a golden skull lies where it may in the rooms of the game (view/broken_things.h).
//
//   test_view_breaking REFERENCE FOLDER [FLOOR[@MONTH-DAY] ...]
//
// REFERENCE is the folder that docs/TESTS.md describes, the game's saves go to FOLDER. The game goes through every room of these floors, of all that have pots or skulls if none
// is named, of two at the end of October, when pumpkins stand in their place, and of two on the 25th of December, when globes of glass do. In each of them all of these break at once or every second one, in each of the ways that there are, and nobody but the view gets to know that. After a second and a half
// all pieces lie still, and none of them in a wall, over a hole or in water, on a stair, in a door or in something that stands there. None is half hidden by a plate that
// it lies on. Hardly any reaches into a wall or a pot that still stands, lies in the crack between two plates or on what was in the pot: a few find no better place.
// Whoever stands in that room hears some of them land. It also says how long the longest step took.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

#include "draw_context.h"
#include "library_engine.h"
#include "script/native_code.h"
#include "system/real_files.h"
#include "view/body_cuts.h"
#include "view/broken_things.h"
#include "view/solid_things.h"

using namespace beyond;

namespace {

constexpr const char* kFloors[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "11", "3@10-28", "7@10-28", "3@12-25", "7@12-25"};  // Skulls are on 4, 7 and 11, and clay pots on the others.
constexpr int64_t kFirst = 400, kEach = 24, kSettled = 20;  // steps: where the way through the rooms begins, those in each, and after so many it looks
constexpr int kRooms = 40;                                  // of a floor at most
constexpr int kRests = Breakage::kLongest + 20, kLong = Breakage::kLongest + 70;  // Then all of them have come to rest, and what has to go aside once more has done that.

struct Findings {
    int rooms = 0, pots = 0, skulls = 0, pumpkins = 0, globes = 0, pieces = 0, restless = 0, near = 0;
    int sunk = 0, wettest = 0;  // pieces that fell into water or lava, and the most of one room
    std::string wettest_where;
    enum Wrong { kWall, kReaches, kHole, kStair, kDoor, kThing, kCrack, kCovered, kOnTreasure, kWrongs };
    int wrong[kWrongs] = {};
    std::string where[kWrongs], restless_where, near_where;
    int fewest = 1000, many = 0, wild = 0;  // So often one hears the pieces of a pot at least and at most, and so often one of them right after another, or as no sound at all.
    double longest = 0;        // microseconds of a step,
    int most = 0, which = 0;   // the pots that broke before it, and how many steps before
};

// Calls `act(at, way)` for all of its corners, a pixel nearer to its middle than they are, each with where it is from there.
template <typename Act> void each_corner(const FlyingShard& piece, Act&& act) {
    for (const Vector& own : piece.body.points) {
        const Vector way = turned(own, piece.turn);
        act(piece.at + way * std::max(1 - 1 / std::max(length(way), 0.01), 0.0), way);
    }
}

// The row where the plate below a pot ends that is at this place, or that of a globe. The map of heights knows nothing of them. 0: there is none
double plate_at(const RoomModel& room, bool is_low, double x, double y, bool whole) {
    constexpr double kAside = 0.6, kBack = 1.5, kFront = 0.5;  // So much of its tiles it leaves free.
    const double column = std::floor((x - room.props.x) / kTile), row = std::floor((y - room.props.y) / kTile);
    for (int i = 0; i < 4; i++) {
        const double left = room.props.x + (column - i % 2) * kTile, foot = room.props.y + (row + 1 + i / 2) * kTile;
        if (!whole && (x < left + kAside || x > left + 2 * kTile - kAside || y < foot - 2 * kTile + kBack || y > foot - kFront)) continue;
        for (const ThingShape shape : {ThingShape::kPlate, ThingShape::kGlobeStand}) {
            if (room.props.has_shape(shape, left, foot, is_low)) return foot;
        }
    }
    return 0;
}

// Where a pot stands there is none, whatever the room says.
bool has_wall(const RoomModels& rooms, const RoomModel& room, const FlyingShard& piece, double x, double y) { return rooms.is_wall(x, y) && plate_at(room, piece.is_low, x, y, true) == 0; }

bool breaks(const Stand& stand) {
    Breaks what = Breaks::kClayPot;
    int which = 0;
    return stand.breaks(what, which);
}

// Whether one of the pots that still stand has this place on the floor
bool has_pot(const std::vector<Stand>& others, bool is_low, double x, double y) {
    constexpr double kRound = 4.9, kBefore = 3.9;  // half of its width as low as a piece is, because it bulges over that, and so much its middle is before its foot
    return std::any_of(others.begin(), others.end(), [&](const Stand& stand) {
        return breaks(stand) && stand.low == is_low && std::hypot(x - stand.middle - stand.spot.aside, y - stand.spot.y + kBefore) < kRound;
    });
}

// With more than a pixel of it on one side, or into a pot that still stands. Between two of them that are near to each other it has no other place, and what is too high
// for it on that other side keeps it there as well.
bool reaches_into_wall(const RoomModels& rooms, const RoomModel& room, const std::vector<Stand>& others, const FlyingShard& piece) {
    constexpr double kNear = 2.5, kStep = 1.5;  // from the corners that are drawn in
    const HeightMap& heights = piece.is_low ? room.heights.lower : room.heights.upper;
    const double over = piece.at.z + kStep - (piece.is_low ? static_cast<double>(kLowerFloor) : 0);
    bool is_there[4] = {}, is_near[4] = {};
    each_corner(piece, [&](const Vector& at, const Vector& way) {
        const auto has = [&](double x, double y) { return has_wall(rooms, room, piece, x, y) || has_pot(others, piece.is_low, x, y); };
        const auto ends = [&](double x, double y) { return has(x, y) || static_cast<double>(heights.at(x, y)) > over; };
        is_near[way.x > 0] |= ends(at.x + (way.x > 0 ? kNear : -kNear), piece.at.y);
        is_near[2 + (way.y > 0)] |= ends(piece.at.x, at.y + (way.y > 0 ? kNear : -kNear));
        if (!has(at.x, at.y)) return;
        const bool is_across = has(at.x, piece.at.y), is_down = has(piece.at.x, at.y);
        if (is_across || !is_down) is_there[way.x > 0] = true;
        if (is_down || !is_across) is_there[2 + (way.y > 0)] = true;
    });
    const auto is_wrong = [&](int one, int other) { return is_there[one] && !is_there[other] && !is_near[other]; };
    return is_wrong(0, 1) || is_wrong(1, 0) || is_wrong(2, 3) || is_wrong(3, 2);
}

// It is lower than what is on both sides of it, so one sees only its edges. Between the stones of a heap it may lie so.
bool lies_in_crack(const RoomModel& room, const FlyingShard& piece) {
    constexpr double kAside = 2, kLower = 1, kPlate = 1.6;
    const HeightMap& heights = piece.is_low ? room.heights.lower : room.heights.upper;
    const double own = piece.floor - (piece.is_low ? static_cast<double>(kLowerFloor) : 0);
    if (own > kPlate + 1) return false;
    const auto is_over = [&](double x, double y) {
        const double high = std::max(static_cast<double>(heights.at(piece.at.x + x, piece.at.y + y)), plate_at(room, piece.is_low, piece.at.x + x, piece.at.y + y, false) > 0 ? kPlate : 0);
        return high > own + kLower && high < own + 4;
    };
    return !piece.body.is_chip && ((is_over(-kAside, 0) && is_over(kAside, 0)) || (is_over(0, -kAside) && is_over(0, kAside)));
}

// It lies over a plate that is drawn after it, so one sees only a part of it.
bool is_covered(const RoomModel& room, const FlyingShard& piece) {
    bool is_hidden = false;
    each_corner(piece, [&](const Vector& at, const Vector&) {
        const double foot = plate_at(room, piece.is_low, at.x, at.y, false);
        is_hidden = is_hidden || (foot > 0 && piece.order < foot);
    });
    return is_hidden;
}

// Processor time of this thread, in microseconds: others build rooms meanwhile.
double now() {
    timespec time;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time);
    return static_cast<double>(time.tv_sec) * 1e6 + static_cast<double>(time.tv_nsec) * 1e-3;
}

struct Tour : TestEngine {
    std::string name;
    bool start(const std::string& reference, const std::string& folder, const std::string& commands);
    bool step(int64_t number);
    void walk(Findings& all);
    void finish();
    void break_all(Findings& all) const;
    static void find_restless(Findings& all, const BrokenThings& things, const std::string& there);
    void look(Findings& all, const BrokenThings& things, const std::vector<Stand>& others, const std::vector<Stand>& treasures, const std::string& there) const;
    void listen(Findings& all, const BrokenPot& pot, const std::vector<Stand>& others) const;
};

bool Tour::start([[maybe_unused]] const std::string& reference, [[maybe_unused]] const std::string& folder, const std::string& commands) {
#ifdef BEYOND_SCRIPTS
    if (!open(reference + "/game", folder, program_folder() + "stage/beyond.pack", game_scripts, reference + "/original/game.droid")) return false;
#else
    return printf("this program has no scripts\n"), false;
#endif
    std::string error;
    for (const char* const left : {"Users", "nova-menu.ini"}) files.remove(left, error);
    if (!files.write("nova-stage.txt", {reinterpret_cast<const uint8_t*>(commands.data()), commands.size()}, error) || !drawing.start(engine->game, test::find, error, true)) {
        return printf("%s\n", error.c_str()), false;
    }
    input.start(false);
    engine->picture.start(640, 480);
    window.show_game_in({0, 0, 640, 480});
    engine->world.start();
    return true;
}

bool Tour::step(int64_t number) {
    input.begin_step(number);
    clock.begin_step(0);
    engine->scripts.globals().set("NovaHDView", number < 100 ? 0 : 1);  // not for the title and the menu
    engine->scripts.globals().set("NovaHDQuality", 1);                  // All qualities have the same rooms.
    if (!engine->world.step()) return false;
    engine->picture.draw(clock.microseconds());
    return engine->hd_view.on();
}

void Tour::walk(Findings& all) {
    int64_t last = kFirst + kRooms * kEach;
    for (int64_t number = 0; number < last; number++) {
        const bool is_there = step(number);
        if (number == kFirst) {
            const Value floor = engine->scripts.globals().get("Level");
            last = kFirst + std::min(floor.structure() ? static_cast<int>(floor.structure()->get("RoomCount").real()) : 0, kRooms) * kEach;
            check(last > kFirst, name + " has rooms");
        }
        if (is_there && number >= kFirst && (number - kFirst) % kEach == kSettled) break_all(all);
    }
}

void Tour::break_all(Findings& all) const {
    const HdView::Parts parts = engine->hd_view.parts();
    const RoomModel* const here = parts.rooms.current();
    std::vector<Stand> others, whole;  // whole: and every second pot
    std::vector<BrokenPot> pots, half;
    for (const Stand& stand : parts.stands) {
        Breaks what = Breaks::kClayPot;
        int which = 0;
        const bool is_whole = !stand.breaks(what, which);
        if (is_whole || pots.size() % 2) whole.push_back(stand);
        if (is_whole) {
            others.push_back(stand);
            continue;
        }
        BrokenPot& pot = pots.emplace_back();
        const Vector middle = turning_point(what, which);
        pot.what = what, pot.which = which, pot.middle = middle.z;
        if (what == Breaks::kClayPot) pot.form = *stand.pot;
        all.skulls += what == Breaks::kSkull, all.pumpkins += what == Breaks::kPumpkin, all.globes += what == Breaks::kGlobe;
        pot.foot = SolidThings::seen_at(stand, parts.scene.camera) + Vector{middle.x, middle.y, 0};
        pot.floor = stand.spot.z;
        pot.is_low = stand.low;
        pot.order = stand.spot.order;
    }
    if (pots.empty() || !here) return;
    listen(all, pots.front(), others);
    // What was in every second one
    static const ThingType kItem{};
    constexpr int kMakers = 5000000, kApart = 100;
    std::vector<Stand> treasures;
    for (size_t i = 0; i < pots.size(); i++) {
        pots[i].maker = kMakers + kApart * static_cast<int>(i);
        if (i % 2) continue;
        Stand& item = treasures.emplace_back();
        item.type = &kItem;
        item.instance = pots[i].maker + 1;
        item.start = {pots[i].foot.x, pots[i].foot.y};
        item.middle = pots[i].foot.x;
        item.spot.y = pots[i].foot.y + 3;
        item.spot.order = pots[i].order;
        item.low = pots[i].is_low;
    }
    std::vector<Stand> with_treasures = others;
    with_treasures.insert(with_treasures.end(), treasures.begin(), treasures.end());
    all.rooms++;
    all.pots += static_cast<int>(pots.size());
    const std::string there = name + ":" + std::to_string(here->index);
    int sunk = 0;
    for (const PotBlow::Kind kind : {PotBlow::kStruck, PotBlow::kDropped, PotBlow::kThrown, PotBlow::kBlown}) {
        for (size_t i = 0; i < pots.size(); i++) {
            const double way = 0.7 + 2.4 * static_cast<double>(i) + kind;
            PotBlow& blow = pots[i].blow;
            blow.kind = kind;
            blow.way = {std::sin(way), std::cos(way), 0};
            blow.went = blow.way * 2.4 + Vector{0, 0, -1};
        }
        half.clear();
        for (size_t i = 0; i < pots.size(); i += 2) half.push_back(pots[i]);
        for (const bool fine : {true, false}) {
            const bool is_all = fine == (kind == PotBlow::kStruck || kind == PotBlow::kThrown);
            const std::vector<Stand>& stands = is_all ? with_treasures : whole;
            // Others work on this processor as well, so what took long is done once more: it always goes the same way.
            constexpr double kSlow = 200;
            std::vector<double> took(kLong, 1e9);
            for (int again = 0; again < 4 && (again == 0 || (fine && *std::max_element(took.begin(), took.end()) > kSlow)); again++) {
                BrokenThings things(parts.rooms);
                things.open(fine);
                things.step(is_all ? pots : half, {}, {}, stands, 1);
                for (int i = 0; i < kLong; i++) {
                    const double before = now();
                    things.step({}, {}, {}, stands, 1);
                    took[static_cast<size_t>(i)] = std::min(took[static_cast<size_t>(i)], now() - before);
                    if (again == 0) sunk += static_cast<int>(things.sunk().size());
                    if (again == 0 && i == kRests) find_restless(all, things, there);
                }
                if (again == 0) look(all, things, is_all ? others : whole, is_all ? treasures : std::vector<Stand>{}, there);
            }
            const auto longest = std::max_element(took.begin(), took.end());
            if (fine && *longest > all.longest) all.longest = *longest, all.most = static_cast<int>(pots.size()), all.which = static_cast<int>(longest - took.begin()) + 1;
        }
    }
    all.sunk += sunk;
    if (sunk > all.wettest) all.wettest = sunk, all.wettest_where = there;
}

// He stands there, but on the other floor, so his feet do not meet them.
void Tour::listen(Findings& all, const BrokenPot& pot, const std::vector<Stand>& others) const {
    const RoomModels& rooms = engine->hd_view.parts().rooms;
    const RoomModel* const room = rooms.room_at(pot.foot.x, pot.foot.y);
    BrokenThings things(rooms);
    int count = 0, last = -kLong;
    const float high = pot.what == Breaks::kGlobe ? 1.55f : 1;  // Glass sounds higher.
    for (int i = 0; i < kLong; i++) {
        things.step(i == 0 ? std::vector<BrokenPot>{pot} : std::vector<BrokenPot>{}, {}, {{room ? room->index : -1, !pot.is_low, pot.foot.x, pot.foot.y}}, others, 1);
        BrokenThings::Clink clink;
        if (!things.hear(clink)) continue;
        all.wild += i - last < 2 || clink.which < 0 || clink.which > BrokenThings::Clink::kChip || clink.loud <= 0 || clink.loud > 1 || std::fabs(clink.pitch / high - 1) > 0.1f;
        count++, last = i;
    }
    // Nobody hears flesh.
    if (pot.what == Breaks::kPumpkin) all.wild += count;
    else all.fewest = std::min(all.fewest, count), all.many = std::max(all.many, count);
}

void Tour::find_restless(Findings& all, const BrokenThings& things, const std::string& there) {
    for (const BrokenThings::Room& room : things.rooms()) {
        for (const Breakage& broken : room.shards.flying()) {
            for (const FlyingShard& piece : broken.pieces) {
                if (piece.is_gone || piece.rests) continue;
                all.restless++;
                all.restless_where = there + " at " + std::to_string(static_cast<int>(piece.at.x)) + ", " + std::to_string(static_cast<int>(piece.at.y));
            }
        }
    }
}

void Tour::look(Findings& all, const BrokenThings& things, const std::vector<Stand>& others, const std::vector<Stand>& treasures, const std::string& there) const {
    const RoomModels& rooms = engine->hd_view.parts().rooms;
    for (const BrokenThings::Room& room : things.rooms()) {
        const RoomModel* const model = rooms.find_ready(room.index);
        if (!model) continue;
        for (const KeptShards::Lying& one : room.shards.lying()) {
            const FlyingShard& piece = one.piece;
            const double x = piece.at.x, y = piece.at.y;
            all.pieces++;
            const auto tell = [&](Findings::Wrong what, bool is_so) {
                if (is_so) all.wrong[what]++, all.where[what] = there + " at " + std::to_string(static_cast<int>(x)) + ", " + std::to_string(static_cast<int>(y));
            };
            double deep = 0;
            tell(Findings::kWall, has_wall(rooms, *model, piece, x, y));
            tell(Findings::kReaches, reaches_into_wall(rooms, *model, others, piece));
            tell(Findings::kCrack, lies_in_crack(*model, piece));
            tell(Findings::kCovered, is_covered(*model, piece));
            constexpr double kTurn = 5;                // So much later than its row says a thing is drawn,
            constexpr double kHalf = 6, kUpright = 14;  // and that is what one sees of it at least, to each side and up from its foot.
            for (const Stand& item : treasures) {
                const double up = item.spot.y - y;
                const bool is_near = std::hypot(x - item.middle, up) < Breakage::kFree, is_behind = std::fabs(x - item.middle) < kHalf && up > 0 && up < kUpright;
                if (is_near) all.near++, all.near_where = there + " at " + std::to_string(static_cast<int>(x)) + ", " + std::to_string(static_cast<int>(y));
                if (is_near || is_behind) tell(Findings::kOnTreasure, piece.order >= item.spot.order + kTurn);
            }
            tell(Findings::kHole, !rooms.has_floor(x, y) || rooms.has_liquid(x, y));
            tell(Findings::kStair, rooms.is_on_stairs(x, y));
            tell(Findings::kDoor, rooms.find_way(x, y, deep) != nullptr);
            tell(Findings::kThing, std::any_of(others.begin(), others.end(), [&](const Stand& stand) {
                     const bool counts = stand.form && !stand.flat && stand.whom() < 0 && stand.touch.air <= 1 && !stand.is_up() && stand.low == piece.is_low && stand.touch.half > 3;
                     return counts && std::fabs(x - stand.middle - stand.spot.aside) < stand.touch.half - 2 && y < stand.spot.y - 1 && y > stand.spot.y - 5 && piece.floor < 4;
                 }));
        }
    }
}

void Tour::finish() {
    engine->world.stop();
    engine->picture.stop();
    engine.reset();
    drawing.stop();
    input.stop();
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) return printf("test_view_breaking REFERENCE FOLDER [FLOOR[@MONTH-DAY] ...]\n"), 0;
    if (!test::open_context(640, 480, false, false)) return 1;
    std::vector<std::string> floors(arguments + 3, arguments + count);
    if (floors.empty()) floors.assign(std::begin(kFloors), std::end(kFloors));
    Findings all;
    for (const std::string& floor : floors) {
        const size_t at = floor.find('@');
        std::string day = at == floor.npos ? "5 10" : floor.substr(at + 1);
        std::replace(day.begin(), day.end(), '-', ' ');
        std::string commands = "1 day " + day + "\n2 play 0\n16 floor " + floor.substr(0, at) + "\n300 safe\n";
        for (int room = 0; room < kRooms; room++) commands += std::to_string(kFirst + room * kEach) + " room " + std::to_string(room) + "\n";
        Tour tour;
        tour.name = floor;
        if (!tour.start(arguments[1], arguments[2], commands)) return 1;
        tour.walk(all);
        tour.finish();
    }
    const char* const kWhere[] = {"in a wall", "with a side in one or in a pot that still stands", "over a hole or in water", "on a stair", "in a door", "in something that stands there", "in the crack between two plates", "half below one", "on what was in the pot"};
    for (int i = 0; i < Findings::kWrongs; i++) {
        const bool is_small = i == Findings::kReaches || i == Findings::kCrack || i == Findings::kOnTreasure;
        check(all.wrong[i] <= (is_small ? all.pieces / 1000 : 0), std::to_string(all.wrong[i]) + " of " + std::to_string(all.pieces) + " pieces lie " + kWhere[i] + ", the last one on " + all.where[i]);
    }
    // One sees what was in them all the same. The pieces of a skull or a pumpkin are larger, and where seven in a row break at once some of them have no other place.
    check(all.near <= all.pieces / (all.pots > all.skulls + all.pumpkins + all.globes ? 500 : 300), std::to_string(all.near) + " lie nearer to that than they may, the last one on " + all.near_where);
    check(all.restless == 0, std::to_string(all.restless) + " have not come to rest, the last one on " + all.restless_where);
    check(all.pots > 0, "there are pots");
    check(all.fewest > 1 && all.many < 20 && all.wild == 0, "one hears a pot's pieces land " + std::to_string(all.fewest) + " to " + std::to_string(all.many) + " times, " + std::to_string(all.wild) + " of them wrong");
    printf("%d pots, %d skulls, %d pumpkins and %d globes in %d rooms, %d pieces. The longest step took %.0f us, the %dth after %d of them broke. %d sank, most of them (%d) on %s.\n", all.pots - all.skulls - all.pumpkins - all.globes, all.skulls, all.pumpkins, all.globes,
           all.rooms, all.pieces, all.longest, all.which, all.most, all.sunk, all.wettest, all.wettest_where.c_str());
    test::close_context();
    return result();
}
