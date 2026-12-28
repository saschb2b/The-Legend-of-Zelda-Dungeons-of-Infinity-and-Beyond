#include "view/room_threads.h"

#include <algorithm>
#include <cmath>

#include "view/camera.h"
#include "view/chance.h"
#include "view/figure_light.h"
#include "view/lighting.h"
#include "view/sand_cone.h"
#include "view/things.h"
#include "view/thread_drawing.h"
#include "view/wall_face.h"

namespace beyond {

namespace {

bool is_near(double x, double y, double other_x, double other_y, double near) { return std::hypot(other_x - x, other_y - y) < near; }

// Whether nothing is there that a thread would tell something about, that would be behind it, or on which it would land. Some cracks show where a bomb opens a wall, and
// sand beside one would seem to come out of it.
bool is_bare(const RoomModels& rooms, const RoomModel& room, const WallFace& wall, double fire) {
    constexpr double kDoor = 34, kAside = 4, kWall = 48, kBeside = 8, kCrack = 16;
    const double x = static_cast<double>(wall.foot.x), y = static_cast<double>(wall.foot.y);
    const std::vector<Door>& doors = rooms.doors();
    if (std::any_of(doors.begin(), doors.end(), [&](const Door& door) { return is_near(x, y, door.x + Door::kWide / 2, door.y + Door::kDeep / 2, kDoor); })) return false;
    if (std::any_of(room.fires.begin(), room.fires.end(), [&](const RoomFire& other) { return is_near(x, y, static_cast<double>(other.x), static_cast<double>(other.y), fire); })) return false;
    if (std::any_of(room.grid.cracks.begin(), room.grid.cracks.end(), [&](const WallCrack& crack) {
            return std::fabs(room.grid.x + (crack.column + 0.5) * kTile - x) < kCrack && std::fabs(room.grid.y + (crack.row + 0.5) * kTile - y) < kWall;
        })) return false;
    if (std::any_of(room.taken.begin(), room.taken.end(), [&](const RoomModel::Taken& place) {
            return is_near(x, y, static_cast<double>(place.x), static_cast<double>(place.y), static_cast<double>(place.half) + kBeside);
        })) return false;
    return std::none_of(room.hangings.begin(), room.hangings.end(), [&](const Hanging& hanging) {
        const double left = room.left + hanging.column * kTile, foot = room.top + hanging.row * kTile + hanging.tall;
        return hanging.side == WallFrame::kNorth && x > left - kAside && x < left + hanging.wide + kAside && std::fabs(foot - y) < kWall;
    });
}

// Whether the wall goes on to both sides of its foot, so that a heap has its place before it and does not lie in a corner or around one.
bool goes_on(const RoomModels& rooms, const Particle& foot) {
    constexpr float kWide = 9, kDeep = 6;
    for (const float aside : {-kWide, kWide}) {
        Particle beside = foot;
        beside.x += aside;
        if (!stand_on(rooms, beside)) return false;
        beside.y -= kDeep;
        if (stand_on(rooms, beside)) return false;
    }
    return true;
}

// Whether somebody is there, or something stands before the wall there, like a pot, a chest or a merchant. `lasting`: only the second. The eye looks from
// above, so what lands behind somebody seems to run onto his head unless he is farther away than he is high.
bool stands_at(const std::vector<Stand>& stands, double x, double y, bool lasting) {
    constexpr double kNear = 14, kBefore = 44, kAside = 8;
    return std::any_of(stands.begin(), stands.end(), [&](const Stand& stand) {
        const ThingType& type = *stand.type;
        if (type.kind != ThingType::kStanding || type.falls) return false;
        const bool has_place = (type.solid && (!type.stays || stand.form)) || type.breathes;  // Of enemies some are built into the room, like a cannon.
        if (has_place && !type.hero) return std::fabs(stand.middle - x) < stand.touch.half + kAside && std::fabs(stand.spot.y - y) < kBefore;
        return !lasting && is_near(x, y, stand.middle, stand.spot.y, kNear);
    });
}

// Whether scenery stands before the wall there, like a statue or a great vessel. It would hide where the thread lands, or seem to catch it.
bool is_behind(const RoomModel& room, const Particle& foot) {
    constexpr int kBefore = 44, kFrom = 3;
    constexpr double kAside = 6;
    // From above one sees over what is not so many times as high as it is far away. `kClear`: and so much of the floor has to be seen between both.
    constexpr float kSteep = 1.5f, kClear = 22, kLow = 4;
    const HeightMap& heights = foot.depth.low ? room.heights.lower : room.heights.upper;
    for (int far = kFrom; far <= kBefore; far++) {
        for (const double aside : {-kAside, 0.0, kAside}) {
            const double x = static_cast<double>(foot.x) + aside, y = static_cast<double>(foot.y) + far;
            if (heights.has_scenery(x, y) && heights.at(x, y) > std::max(kLow, kSteep * static_cast<float>(far) - kClear)) return true;
        }
    }
    return false;
}

}  // namespace

void RoomThreads::clear() {
    found_ = before_ = {};
    walls_.clear();
    column_ = -1;
    rare_ = {};
    next_ = -1;
}

void RoomThreads::enter(const RoomModel& room, const Habit& habit, bool is_lair) {
    before_ = std::move(found_);
    found_ = {};
    found_.room = room.index;
    walls_.clear();
    column_ = -1;
    place_ = rooms_.place();
    next_ = -1;
    if (habit.many <= 0 || !room.threads.empty() || is_lair) return;
    if (habit.where == Habit::kInLight) return find_in_light(room, habit);
    column_ = 0;
}

// The walls in the north: whoever goes north there and comes no further stands before one. That asks for the height of many places, so each step takes only some columns
// of the room, and all is found before the picture has come to rest.
void RoomThreads::look_for_walls(const RoomModel& room, const Habit& habit, const Now& now) {
    constexpr int kInStep = 2;
    constexpr double kApart = 6;    // pixels between two places
    constexpr float kLowest = 24;   // Down a lower wall one hardly sees it come.
    for (int i = 0; i < kInStep * std::clamp(now.steps, 1, 4); i++) {
        Particle place;
        place.x = static_cast<float>(room.left + (column_ + 0.5) * kApart);
        if (static_cast<double>(place.x) >= room.right) {
            column_ = -1;
            return choose(room, habit, now);
        }
        column_++;
        bool stood = false;
        for (double y = room.bottom - kApart / 2; y > room.top; y -= kApart) {
            place.y = static_cast<float>(y);
            const bool stands = stand_on(rooms_, place);
            if (stood && !stands) {
                Particle before = place;
                before.y += static_cast<float>(kApart);
                WallFace wall;
                if (WallFace::find(rooms_, before, 0, -1, wall) && wall.high >= kLowest && goes_on(rooms_, wall.foot) && is_bare(rooms_, room, wall, kFire) && !is_behind(room, wall.foot)) {
                    walls_.push_back(wall);
                }
            }
            stood = stands;
        }
    }
}

// Those that always run are always the same ones, and not close together. Of the others any may be next, in the order that the dice give them.
void RoomThreads::choose(const RoomModel& room, const Habit& habit, const Now& now) {
    constexpr double kApart = 44, kForOne = 200;  // pixels from one to the next, and of the room's width for one more
    const bool sand = habit.where == Habit::kOverWalls, dark = sand && now.lighting.is_dark(room.index);
    const int many = dark ? 1 : std::min(habit.many, 1 + static_cast<int>((room.right - room.left) / kForOne));
    // By where they are and not by their number: then all qualities have the same ones, although not the same tufts keep some away.
    const auto spot = [&](int number) { return static_cast<int>(walls_[static_cast<size_t>(number)].foot.x) + 1024 * static_cast<int>(walls_[static_cast<size_t>(number)].foot.y); };
    std::vector<std::pair<double, int>> order;
    for (int i = 0; i < static_cast<int>(walls_.size()); i++) order.emplace_back(chance(place_, spot(i), 311), i);
    std::sort(order.begin(), order.end());
    found_.when = now.time;
    for (const auto& [_, number] : order) {
        const WallFace& wall = walls_[static_cast<size_t>(number)];
        const double x = static_cast<double>(wall.foot.x), y = static_cast<double>(wall.foot.y);
        bool narrow = false;
        if (habit.when != ThreadPlace::kRarely) {
            if (static_cast<int>(found_.places.size()) >= many) break;
            if (sand) {
                // A cone reaches past the first tile. Let no blade disappear under its foot.
                const GroundForm& ground = room.relief.forms[!wall.foot.depth.low];
                const int column = static_cast<int>((x - room.left) / kTile), row = static_cast<int>((y - room.top) / kTile);
                narrow = ground.has_spikes(column, row + 1);
                if (ground.has_spikes(column, row) || (narrow && !dark)) continue;
            }
            if (burns(now.lighting, x, y) || stands_at(now.stands, x, y, true)) continue;
            if (std::any_of(found_.places.begin(), found_.places.end(), [&](const ThreadPlace& other) { return is_near(x, y, other.thread.to[0].x, other.thread.to[0].y, kApart); })) continue;
        }
        const Particle edge = wall.at(1);
        ThreadPlace place;
        place.when = habit.when;
        // What always runs has a small cone of its own there.
        const double cone = narrow ? 1.5 : sand ? 3.5 + chance(place_, spot(number), 312) : 0;
        place.thread = Thread::down(habit.of, {static_cast<double>(edge.x), static_cast<double>(edge.y), static_cast<double>(edge.z)},
                                    {x, y + (cone > 0 ? SandCone::kOut : 1), static_cast<double>(wall.foot.z) + cone}, static_cast<uint8_t>(spot(number) % 251));
        if (sand) place.thread.apart = 1.4;  // two strands, which come together at the tip
        place.thread.cone = cone;
        place.thread.brings_cone = cone > 0;
        place.thread.depth = wall.foot.depth;
        found_.places.push_back(place);
    }
    if (sand && !dark) add_falls(room, now);
    walls_.clear();
}

// The same bare stretches as for the thin threads. Never join across a missing sample, a corner or a change of level.
// The wave keeps its pace even through the places where nothing can fall.
void RoomThreads::add_falls(const RoomModel& room, const Now& now) {
    constexpr double kStep = 6;
    std::sort(walls_.begin(), walls_.end(), [](const WallFace& a, const WallFace& b) {
        return a.foot.y != b.foot.y ? a.foot.y < b.foot.y : a.foot.x < b.foot.x;
    });
    const size_t steady = found_.places.size();
    const WallFace *first = nullptr, *last = nullptr;
    const auto finish = [&] {
        if (!first || first == last) return;
        Thread line = Thread::down(Thread::kSand, {}, {}, static_cast<uint8_t>(static_cast<int>(first->foot.x) % 251));
        line.depth = first->foot.depth;
        for (int i = 0; i < 2; i++) {
            const WallFace& wall = i ? *last : *first;
            const Particle top = wall.at(1);
            const double x = wall.foot.x + (i ? 2 : -2);
            line.from[i] = {x, top.y, top.z};
            line.to[i] = {x, wall.foot.y + 1, wall.foot.z};
        }
        const double width = room.right - room.left;
        const auto falls = falls_along(line, (line.from[0].x - room.left) / width, (line.from[1].x - room.left) / width, {});
        found_.places.insert(found_.places.end(), falls.begin(), falls.end());
    };
    for (const WallFace& wall : walls_) {
        const double x = wall.foot.x, y = wall.foot.y;
        bool free = !burns(now.lighting, x, y) && !stands_at(now.stands, x, y, true);
        for (size_t i = 0; i < steady; i++) {
            const Vector& tip = found_.places[i].thread.to[0];
            if (is_near(x, y, tip.x, tip.y, 8)) free = false;
        }
        if (last && (!free || wall.foot.y != last->foot.y || x - last->foot.x > kStep || wall.high != last->high || wall.foot.z != last->foot.z)) {
            finish();
            first = last = nullptr;
        }
        if (!free) continue;
        if (!first) first = &wall;
        last = &wall;
    }
    finish();
}

// Whether a flame burns there. The lamps of a room are only known once one is in it.
bool RoomThreads::burns(const Lighting& lighting, double x, double y) {
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lighting.lamps().at(i);
        if (lamp.flame && lamp.fixed && lamp.sum() > 0 && is_near(x, y, static_cast<double>(lamp.x), static_cast<double>(lamp.y), kFire)) return true;
    }
    return false;
}

// Through what lets the light in, down to the floor that it falls on
void RoomThreads::find_in_light(const RoomModel& room, const Habit& habit) {
    constexpr double kHighest = 64, kWithin = 0.6;  // over the floor, and of the opening
    for (const RoomWindow& window : room.windows.all) {
        if (!window.sunny || static_cast<int>(found_.places.size()) >= habit.many) continue;
        const double half = static_cast<double>(shape_of(window.style).half) * kWithin;
        const auto lands = [&](double aside) {
            const RoomWindow::Way from = window.at(aside, 0, 1);
            return Vector{from.x + static_cast<double>(room.windows.across) * from.z, from.y + static_cast<double>(room.windows.down) * from.z, 0};
        };
        Particle foot;
        foot.x = static_cast<float>(lands(0).x);
        foot.y = static_cast<float>(lands(0).y);
        if (!stand_on(rooms_, foot) || rooms_.has_liquid(foot.x, foot.y)) continue;
        ThreadPlace place;
        place.when = habit.when;
        place.thread = Thread::down(habit.of, {}, {}, static_cast<uint8_t>(found_.places.size() * 7 + 1));
        for (int side = 0; side < 2; side++) {
            const double aside = (2 * side - 1) * half;
            const RoomWindow::Way from = window.at(aside, 0, 1);
            const Vector top{from.x, from.y, from.z}, below = lands(aside);
            place.thread.to[side] = {below.x, below.y, static_cast<double>(foot.z)};
            place.thread.from[side] = below + (top - below) * std::min(kHighest / std::max(top.z, 1.0), 1.0);
        }
        place.thread.depth = foot.depth;
        found_.places.push_back(place);
    }
}

// Whether one may come down there now, so that he looks up: near him and in the picture, where there is light, and over nobody.
bool RoomThreads::fits(const ThreadPlace& place, const Now& now) {
    constexpr double kFar = 110, kEdge = 8;
    constexpr float kLeastLight = 0.22f;  // what his lamp alone gives a wall beside him
    const Thread& thread = place.thread;
    const Vector foot = (thread.to[0] + thread.to[1]) * 0.5, half = (thread.from[0] + thread.from[1] + thread.to[0] + thread.to[1]) * 0.25;
    if (place.when != ThreadPlace::kRarely || !now.heroes.is_near(foot.x, foot.y, kFar)) return false;
    const TiltedCamera::Point at = now.camera.project(half.x, half.y, half.z);
    if (at.x < kEdge || at.y < kEdge || at.x > now.camera.width() - kEdge || at.y > now.camera.height() - kEdge) return false;
    if (burns(now.lighting, foot.x, foot.y) || stands_at(now.stands, foot.x, foot.y, false)) return false;
    const Colour light = light_on(now.lighting, now.camera, half.x, half.y, half.z, 0.25f).on_all_sides() * now.lighting.shown_at(static_cast<float>(half.x), static_cast<float>(half.y));
    return light.red * 0.30f + light.green * 0.59f + light.blue * 0.11f >= kLeastLight;
}

// Only at some of them in each step: a hall has hundreds, and it is hardly ever time for the next one.
void RoomThreads::look_for_next(const std::vector<ThreadPlace>& places, const Now& now) {
    constexpr int kInStep = 6;
    const int many = static_cast<int>(places.size());
    if (next_ >= many || (next_ >= 0 && !fits(places[static_cast<size_t>(next_)], now))) next_ = -1;
    for (int i = 0; i < std::min(kInStep, many) && next_ < 0; i++) {
        looked_ = (looked_ + 1) % many;
        if (fits(places[static_cast<size_t>(looked_)], now)) next_ = looked_;
    }
}

void RoomThreads::show(const RoomModel& room, const Habit& habit, const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) {
    if (column_ >= 0) look_for_walls(room, habit, now);
    const ThreadsNow here{now.camera, now.lighting, now.time, now.quality};
    const std::vector<ThreadPlace>& places = room.threads.empty() ? found_.places : room.threads;
    constexpr int kStill = 40;
    const auto stays = [&](const Heroes::Place& hero) {
        const Heroes::Place* const before = were_.find(hero.hero);
        return before && before->x == hero.x && before->y == hero.y;
    };
    stands_ = std::all_of(now.heroes.begin(), now.heroes.end(), stays) ? std::min(stands_ + now.steps, kStill) : 0;
    were_ = now.heroes;
    // Where nothing may come now, or where nobody would see it, it waits for a better place. What has begun goes on, unless somebody wakes up.
    const bool runs = rare_.age() >= 0;
    if (!runs) {
        is_wave_ = std::any_of(places.begin(), places.end(), [](const ThreadPlace& place) { return place.when == ThreadPlace::kInWave; });
        if (is_wave_ || now.heroes.empty() || !now.is_quiet || stands_ >= kStill) next_ = -1;
        else look_for_next(places, now);
        lasts_ = is_wave_ ? SandWave::kLasts : next_ >= 0 ? static_cast<int>(places[static_cast<size_t>(next_)].thread.ends()) : 0;
    }
    rare_.update({lasts_, habit.apart, habit.more}, rooms_.floor(), room.index, now.is_quiet && (runs || is_wave_ || next_ >= 0) ? Rare::kBest : Rare::kNowhere, now.steps);
    if (rare_.age() < 0) found_.runs = before_.runs = -1;
    else if (!runs) found_.runs = next_;
    // What has begun in the room from which he has come goes on there.
    rooms_.each([&](const RoomModel& model) {
        const bool is_here = &model == &room, is_given = !model.threads.empty();
        const Found& found = is_here ? found_ : before_;
        const bool is_known = found.room == model.index;
        if (!is_given && !is_known) return;
        const double age = is_known && rare_.where() == model.index ? rare_.age() : -1;
        const std::vector<ThreadPlace>& all = is_given ? model.threads : found.places;
        for (size_t i = 0; i < all.size(); i++) {
            Thread thread = all[i].thread;
            const ThreadPlace::When when = all[i].when;
            if (when == ThreadPlace::kAlways) {
                if (!is_given) thread.since[0] = thread.since[1] = now.time - found.when;
            } else {
                if (age < 0 || (when == ThreadPlace::kRarely && static_cast<int>(i) != found.runs)) continue;
                thread.much *= static_cast<double>(rare_.shown());
                for (int side = 0; side < 2; side++) thread.since[side] = when == ThreadPlace::kInWave ? SandWave::since(SandWave::part(age), all[i].along[side]) : age;
                if (when == ThreadPlace::kInWave) thread.lasts = SandWave::kRuns;
            }
            add_thread(thread, here, shown, pieces);
        }
    });
}

}  // namespace beyond
