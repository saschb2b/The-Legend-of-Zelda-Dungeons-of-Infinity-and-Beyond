#include "view/workshop.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "core/stopwatch.h"
#include "view/ground_work.h"

namespace beyond {

namespace {
// In a test: a portion for a room that somebody sees, and for others, in thousandths of a millisecond on a PC. The devices with the lighter
// qualities are ten to fifteen times as slow, and have half as much to paint.
constexpr float kNow = 3000, kAhead = 3300, kLightNow = 1800, kLightAhead = 900;
// In the same measure: a step of the plan of a floor, the picture of one plant, and a part of the bed of water. Some take a tenth of that, some three times as
// long.
constexpr float kPlans = 300, kPlantTakes = 200, kBeds = 90;
constexpr double kMilliseconds = 1000;
// For a player the time is cut into parts that should take so long, in seconds. After each of them `WorkPace` knows better what the next one takes: some
// drawings of a skin need three times as long as others.
constexpr double kPart = 0.004;
}  // namespace

void Workshop::begin(double x, double y, Sight sight, const Lighting& lighting, int passed) {
    using Sure = RoomModels::Sure;
    if (measures_) begun_picture_ = Stopwatch::now();
    const Sure sure = sight == Sight::kElsewhere ? Sure::kNoRoom : !measures_ ? Sure::kComplete : sight == Sight::kNothing ? Sure::kNoRoom : Sure::kPresent;
    rooms_.update(x, y, sure, passed);
    lighting_ = &lighting;
    shades_.look_at_rooms(lighting, passed);
    returned_.look_at_rooms();
    skins_.look_at_rooms();
    if (measures_) spent_ += Stopwatch::now() - begun_picture_;
}

void Workshop::go_with(const Workshop& first, double taken) {
    spare_ = first.spare_;
    steps_ = first.steps_;
    most_ = first.most_;
    views_ = first.views_;
    shares_ = first.shares_;
    taken_ = taken;
    waits_ = taken > 0 && !first.is_done_;
}

void Workshop::add(Workshop& other) {
    spent_ += std::exchange(other.spent_, 0);
    for (const std::string& line : other.news_) news_.push_back("For another hero. " + line);
    other.news_.clear();
}

// --- What there is to do ---------------------------------------------------------------------------------------------

Workshop::Need Workshop::need_of(const Wanted& wanted) const {
    const RoomModel* const room = rooms_.find_ready(wanted.index);
    if (!has_model(wanted.index) || room->is_old) return kModel;
    if (plants_.lacks(room->props.plants)) return kPlants;
    if (shades_.needs(*room)) return kShade;
    if (room->work) return room->work->paints() ? kFloor : kPlan;
    if (shaders_.lacks_beds() && (room->liquids[0] != Liquid::kNone || room->liquids[1] != Liquid::kNone)) return kBed;
    if (returned_.needs(*room)) return kReturned;
    const Skins::Need need = skins_.need_of(*room, wanted.is_near);
    return need == Skins::Need::kSkin ? kSkin : need == Skins::Need::kBetter ? kBetterSkin : kNothing;
}

// The rooms in the picture, and then those that the player can come to. While nothing changes that is enough from time to time: he does not run fast.
void Workshop::look_ahead() {
    constexpr int kPace = 16;  // pictures
    constexpr size_t kNear = 4;  // rooms
    const Level& level = rooms_.level();
    const int floor = level.floor(), here = level.here(), next = level.next();
    const bool is_other_room = floor != floor_ || here != here_;
    const bool is_changed = rooms_.changes() != changes_ || rooms_.version() != version_ || rooms_.olds() != olds_ || shades_.falls() != falls_;
    if (!is_other_room && next == next_ && !is_changed && (is_done_ || ++pictures_ < kPace)) return;
    // One who comes through a door has seen the room before.
    if (is_other_room && (floor != floor_ || here != next_)) arrives_ = true;
    if (floor != floor_ && floor_ >= 0) tell_floor();
    if (is_other_room || !(rooms_.doors() == doors_)) ways_ = level.ways(), doors_ = rooms_.doors();
    floor_ = floor, here_ = here, next_ = next, changes_ = rooms_.changes(), version_ = rooms_.version(), olds_ = rooms_.olds(), falls_ = shades_.falls();
    pictures_ = 0;
    is_done_ = false;

    wanted_.clear();
    const auto add = [&](int index, bool is_seen, double far) {
        const bool is_known = std::any_of(wanted_.begin(), wanted_.end(), [&](const Wanted& one) { return one.index == index; });
        if (index >= 0 && !is_known) wanted_.push_back({index, is_seen, far});
    };
    add(next, true, 0);
    add(here, true, 0);
    for (int index = 0; index < level.rooms(); index++) {
        if (rooms_.is_in_picture(index)) add(index, true, 0);
    }
    const size_t seen = wanted_.size();
    double x = 0, y = 0;
    if (!stays_ && level.find_player(x, y)) {
        for (const Reached& room : rooms_by_way(ways_, here, x, y, measures_ ? kFarthest : 1)) add(room.room, false, room.far);
    }
    keep_what_fits(seen);
    std::vector<int> order;
    for (Wanted& room : wanted_) {
        room.is_near = order.size() < seen + kNear;
        room.need = need_of(room);
        order.push_back(room.index);
    }
    skins_.set_order(std::move(order));
}

size_t Workshop::bytes_of(const RoomModel& room) const { return room.bytes() + shades_.bytes_of(room) + returned_.bytes_of(room) + skins_.bytes_of(room); }

Workshop::Kept Workshop::kept() const {
    Kept all = {static_cast<int>(rooms_.waiting().size()), 0};
    for (const std::unique_ptr<RoomModel>& room : rooms_.waiting()) all.bytes += bytes_of(*room);
    return all;
}

// Of the rooms that nobody sees only the nearest ones that take three quarters of the memory: the rest is for those that he has left. If all of them take
// too much, the one goes that was left first.
void Workshop::keep_what_fits(size_t seen) {
    const Kept present = kept();
    size_t all = present.bytes, bytes = 0, count = seen;
    const size_t each = all / static_cast<size_t>(std::max(present.rooms, 1)), most = most_ * 2 / static_cast<size_t>(std::max(views_, 2));
    for (; count < wanted_.size(); count++) {
        const RoomModel* const room = rooms_.find_ready(wanted_[count].index);
        bytes += room ? bytes_of(*room) : each;
        if (static_cast<int>(count - seen) >= kAlways && bytes > most / 4 * 3) break;
    }
    wanted_.resize(count);
    std::vector<int> indices;
    for (const Wanted& one : wanted_) indices.push_back(one.index);
    rooms_.give_up(indices);

    const auto is_wanted = [&](const RoomModel& room) { return room.floor == floor_ && std::find(indices.begin(), indices.end(), room.index) != indices.end(); };
    while (all > most) {
        const auto& waiting = rooms_.waiting();
        const auto gone = std::find_if(waiting.begin(), waiting.end(), [&](const std::unique_ptr<RoomModel>& room) { return !is_wanted(*room); });
        if (gone == waiting.end()) return;
        const RoomModel& room = **gone;
        all -= std::min(bytes_of(room), all);
        skins_.let_go(room);
        rooms_.let_go(room);
    }
}

int Workshop::rank_of(const Wanted& room) {
    if (room.need == kNothing) return kRanks;
    if (room.need == kBetterSkin) return room.is_seen ? 4 : 5;
    return (room.need <= kShade ? 0 : 1) + (room.is_seen ? 0 : 2);
}

Workshop::Wanted* Workshop::choose() {
    Wanted* first = nullptr;
    for (Wanted& room : wanted_) {
        if (rank_of(room) < (first ? rank_of(*first) : kRanks)) first = &room;
    }
    return first;
}

// --- When ------------------------------------------------------------------------------------------------------------

// So many seconds before this picture
double Workshop::time_for(const Wanted& next, Sight sight) const {
    constexpr double kDoor = 0.040, kArrival = 0.250;    // no picture takes longer than 50 milliseconds, but the first one of a room that he did not walk to
    constexpr double kPlenty = 0.005, kEnough = 0.008;
    constexpr double kClose = 64;                        // pixels, about a second
    if (sight == Sight::kElsewhere) return std::min(spare_.left(SpareTime::kPicture), kEnough);
    if (sight == Sight::kNothing) return spare_.left(kDoor);
    if (is_missing(next) && arrives_ && next.need <= kFloor && sight == Sight::kRooms) return kArrival - steps_ - (Stopwatch::now() - begun_picture_);
    if (is_missing(next) && (!has_model(next.index) || (next.need == kShade && !shades_.has(*rooms_.find_ready(next.index))))) return spare_.left(kDoor);
    const double left = spare_.left(SpareTime::kPicture);
    const bool is_urgent = is_missing(next) || sight == Sight::kPage || (next.need != kBetterSkin && next.far < kClose);
    return is_urgent && left < kPlenty ? spare_.left(2 * SpareTime::kPicture) : std::min(left, kEnough);
}

void Workshop::work(const Rectangle& seen, Sight sight) {
    look_ahead();
    count_what_is_late(sight);
    const auto now = [&] { return measures_ ? Stopwatch::now() : 0; };
    const double begun = now();
    Wanted* next = choose();
    is_done_ = !next;
    const bool is_watched = sight == Sight::kRooms, is_elsewhere = sight == Sight::kElsewhere;
    if (!waits_ && is_here_done() && look_closer(spare_.left(SpareTime::kPicture) - taken_)) next = nullptr;
    else if (shares_ && measures_ && (is_watched || is_elsewhere)) next = next && is_watched && is_missing(*next) ? next : nullptr;  // the rest is for work_ahead()
    else if (!next && !waits_) look_further(spare_.left(SpareTime::kPicture) - taken_);
    const double time = next && measures_ ? time_for(*next, sight) - taken_ : 0;
    const bool urgent = next && is_missing(*next), leaves = rooms_.has_leaves(), has_to = !waits_ || (urgent && is_watched);
    float left = urgent ? leaves ? kNow : kLightNow : leaves ? kAhead : kLightAhead;
    for (bool is_first = true; next; next = choose(), is_first = false) {
        if (measures_) left = paces_[next->need].work_in(time - (now() - begun));
        // At least one step before every picture, whatever it takes. And when nothing is missing any more, the rest has as much time as always.
        if (!(is_first && has_to) && (left < least_of(*next) || (urgent && is_watched && !is_missing(*next)))) break;
        left -= advance(*next, seen, left, measures_ && next->is_seen && is_watched && !arrives_);
    }
    if (sight == Sight::kRooms && (!measures_ || !next || !is_missing(*next))) follow_the_light();
    spent_ += now() - begun;
    longest_ = std::max(longest_, spent_);
    if (is_watched || is_elsewhere) arrives_ = false;
}

void Workshop::work_ahead(const Rectangle& seen, double seconds) {
    if (!shares_ || !measures_) return;
    const double begun = Stopwatch::now();
    double spent = 0;
    for (Wanted* next = choose(); next; next = choose()) {
        const float left = paces_[next->need].work_in(seconds - spent);
        if (spent > 0 && left < least_of(*next)) break;
        advance(*next, seen, left, next->is_seen);
        spent = Stopwatch::now() - begun;
    }
    if (is_done_) look_further(seconds);
    longest_ = std::max(longest_, spent);
}

// In the village it turns all the time, so this never ends there. It is so little that nobody notices it beside a picture.
void Workshop::follow_the_light() {
    constexpr double kLeast = 0.0005;  // seconds
    if (!measures_) {
        shades_.follow(0, true);
        return;
    }
    const double begun = Stopwatch::now();
    turning_.add(shades_.follow(turning_.work_in(kLeast), false), Stopwatch::now() - begun);
}

// Whether the room that the player is in has everything that he should see
bool Workshop::is_here_done() const {
    return std::none_of(wanted_.begin(), wanted_.end(), [&](const Wanted& one) { return one.index == here_ && is_missing(one); });
}

// What an eye close to the ground sees of it is missed sooner than any other room. False if nothing of that was left to do.
bool Workshop::look_closer(double left) {
    constexpr double kMost = 0.003;  // seconds
    bool sands = false;
    rooms_.each_model([&](const RoomModel& room) {
        for (const GroundModel& floor : room.ground) sands = sands || (floor.cast && floor.cast->has_sand);
    });
    shaders_.show_close(rooms_.level().snows(), sands);
    const double begun = measures_ ? Stopwatch::now() : 0;
    if (near_.lacks()) {
        while (near_.step() && (!measures_ || Stopwatch::now() - begun < std::min(left, kMost))) {}
        return true;
    }
    if (!shaders_.lacks_close()) return false;
    const float took = shaders_.paint_close(measures_ ? paces_[kBed].work_in(std::min(left, kMost)) : kAhead);
    if (measures_) paces_[kBed].add(took, Stopwatch::now() - begun);
    return true;
}

// No room here has water, but another floor may.
void Workshop::look_further(double left) {
    constexpr double kMost = 0.002;  // seconds
    if (!shaders_.lacks_beds()) return;
    const double begun = measures_ ? Stopwatch::now() : 0;
    const float took = shaders_.paint_beds(measures_ ? paces_[kBed].work_in(std::clamp(left, 0.0, kMost)) : rooms_.has_leaves() ? kAhead : kLightAhead);
    if (measures_) paces_[kBed].add(took, Stopwatch::now() - begun);
}

void Workshop::start(double steps) {
    steps_ = steps;
    taken_ = 0;
    waits_ = false;
    spare_.begin(steps);
}

void Workshop::pass(double seconds) { spare_.pass(std::max(seconds - steps_ - std::exchange(spent_, 0), 0.0)); }

// What the next step for a room takes at least
float Workshop::least_of(const Wanted& room) {
    switch (room.need) {
        case kModel: return rooms_.building_takes(room.index);
        case kPlants: return kPlantTakes;
        case kShade: return ShadeMaps::next_takes(*rooms_.find_ready(room.index));
        case kPlan: return kPlans;
        case kFloor: return GroundWork::takes(kFewestTexels);
        case kBed: return kBeds;
        case kReturned: return ReturnedLight::kStep;
        default: return skins_.next_takes(*rooms_.find_ready(room.index));
    }
}

// A portion for a room, and how long such a one takes here. Gives what that took.
float Workshop::advance(Wanted& room, const Rectangle& seen, float left, bool softly) {
    const Need need = room.need;
    const bool is_new = !has_model(room.index);
    const double before = measures_ ? Stopwatch::now() : 0;
    const float took = do_some(room, seen, measures_ ? std::min(left / 2, paces_[need].work_in(kPart)) : left, softly);
    room.need = need_of(room);
    if (!measures_) return took;
    const double seconds = Stopwatch::now() - before;
    paces_[need].add(took, seconds);
    note(room, need, is_new, seconds);
    return took;
}

// Gives what that took.
float Workshop::do_some(const Wanted& room, const Rectangle& seen, float time, bool softly) {
    const float least = least_of(room);
    if (room.is_seen && (room.need == kPlan || room.need == kFloor)) rooms_.begin_with(room.index, seen);
    switch (room.need) {
        case kModel: rooms_.build(room.index); return least;
        case kPlants: plants_.prepare(rooms_.find_ready(room.index)->props.plants); return least;
        case kShade: return shades_.work_on(*rooms_.find_ready(room.index), time);
        case kPlan: rooms_.paint(room.index, kFewestTexels, softly); return least;
        case kFloor: return GroundWork::takes(rooms_.paint(room.index, std::max(GroundWork::texels_in(time), kFewestTexels), softly));
        case kBed: return shaders_.paint_beds(time);
        case kReturned: return returned_.work_on(*rooms_.find_ready(room.index), *lighting_, time);
        default: return skins_.work_on(*rooms_.find_ready(room.index), seen, time);
    }
}

// --- What the log says -----------------------------------------------------------------------------------------------

// Before every picture: which rooms does the player see that are not ready?
void Workshop::count_what_is_late(Sight sight) {
    constexpr double kLongest = 0.5;  // between two pictures
    if (!measures_) return;
    const double now = Stopwatch::now(), passed = std::min(now - std::exchange(last_picture_, now), kLongest);
    if (sight != Sight::kRooms) return;
    for (Begun& one : begun_) {
        const auto wanted = std::find_if(wanted_.begin(), wanted_.end(), [&](const Wanted& room) { return room.index == one.index; });
        if (wanted != wanted_.end() && wanted->is_seen) one.seen += passed;
    }
}

// `is_new`: there was none before that was done.
void Workshop::note(const Wanted& room, Need done, bool is_new, double seconds) {
    if (done == kBetterSkin) return;
    const double now = Stopwatch::now();
    auto at = std::find_if(begun_.begin(), begun_.end(), [&](const Begun& one) { return one.index == room.index && one.floor == floor_; });
    if (at == begun_.end()) at = begun_.insert(at, {floor_, room.index, is_new, now - seconds});
    at->work[done] += seconds;
    if (room.need < kBetterSkin) return;
    const Begun ready = *at;
    begun_.erase(at);
    if (!ready.is_new) {
        count_.changed += ready.seen > 0;
        count_.longest_change = std::max(count_.longest_change, ready.seen);
        return;
    }
    const double model = ready.work[kModel] + ready.work[kPlants], floors = ready.work[kPlan] + ready.work[kFloor] + ready.work[kBed];
    const double work = model + ready.work[kShade] + floors + ready.work[kReturned] + ready.work[kSkin];
    count_.ready++;
    count_.work += work;
    count_.longest_work = std::max(count_.longest_work, work);
    if (ready.seen <= 0) return;
    count_.late++;
    count_.longest_seen = std::max(count_.longest_seen, ready.seen);
    char text[240];
    std::snprintf(text, sizeof text, "Room %d of floor %d: ready after %.0f ms, %.0f of them in front of the player. %.0f ms of work: model %.0f, shadows %.0f, floors %.0f, light that comes back %.1f, skin %.0f",
                  ready.index, ready.floor, (now - ready.when) * kMilliseconds, ready.seen * kMilliseconds, work * kMilliseconds, model * kMilliseconds, ready.work[kShade] * kMilliseconds,
                  floors * kMilliseconds, ready.work[kReturned] * kMilliseconds, ready.work[kSkin] * kMilliseconds);
    news_.push_back(text);
}

std::string Workshop::report() const {
    const Kept all = kept();
    char text[440];
    std::snprintf(text, sizeof text,
                  "%d rooms got ready, with %.0f ms of work for each and %.0f for the longest one. %d were late, by up to %.0f ms, and %d changed in front of the player, within %.0f ms at most. "
                  "The longest portion took %.0f ms. %d rooms are kept, with %.1f MB, and %d were built",
                  count_.ready, count_.ready ? count_.work / count_.ready * kMilliseconds : 0, count_.longest_work * kMilliseconds, count_.late, count_.longest_seen * kMilliseconds, count_.changed,
                  count_.longest_change * kMilliseconds, longest_ * kMilliseconds, all.rooms, static_cast<double>(all.bytes) / (1 << 20), rooms_.built());
    return text;
}

// When he leaves one
void Workshop::tell_floor() {
    begun_.clear();
    if (measures_ && count_.ready) news_.push_back("Floor " + std::to_string(floor_) + ": " + report());
    count_ = {};
    longest_ = 0;
}

std::vector<std::string> Workshop::take_news() { return std::exchange(news_, {}); }

void Workshop::clear() {
    wanted_.clear();
    begun_.clear();
    floor_ = here_ = next_ = -1;
    arrives_ = true;
    is_done_ = false;
}

}  // namespace beyond
