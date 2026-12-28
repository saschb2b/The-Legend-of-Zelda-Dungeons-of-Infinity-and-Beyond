// The events of the instances: which there are, in which order they run, and what happens to an error in one.
#include <algorithm>

#include "core/log.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr int kAlarms = 12;

// A mistake that is made in every step gets into the log once. A game that makes more different ones than this has said enough.
constexpr size_t kMostReported = 200;

}  // namespace

// --- Which there are -------------------------------------------------------------------------------------------------

void World::collect_events() {
    places_.fill(-1);
    for (const Game::Object& object : game.objects) {
        for (const Game::Event& from : object.events) {
            const size_t kind = static_cast<size_t>(from.kind), number = static_cast<size_t>(from.number);
            if (kind >= kKinds || number >= kNumbers) continue;
            int16_t& place = places_[kind * kNumbers + number];
            if (place >= 0) continue;
            place = static_cast<int16_t>(kinds_.size());
            kinds_.emplace_back().codes.resize(game.objects.size());
        }
    }
    for (int object = 0; lists.is_object(object); object++) {
        // From the object up to its first ancestor. What was found first counts.
        for (const int ancestor : lists.kin(object)) {
            for (const Game::Event& from : game.objects[static_cast<size_t>(ancestor)].events) {
                const Codes* const kind = find_kind(from.kind, from.number);
                if (!kind) continue;
                Code& code = kinds_[static_cast<size_t>(kind - kinds_.data())].codes[static_cast<size_t>(object)];
                if (code.object < 0) code = {from.code, ancestor};
            }
        }
    }
    for (Codes& kind : kinds_) {
        for (size_t object = 0; object < kind.codes.size(); object++) {
            if (kind.codes[object].code >= 0) kind.objects.push_back(static_cast<int>(object));
        }
    }
    for (int object = 0; lists.is_object(object); object++) {
        bool any = false;
        for (int number = 0; number < kAlarms; number++) any = any || code_of(object, kAlarmEvent, number).code >= 0;
        if (any) alarm_objects_.push_back(object);
    }
}

// --- One event -------------------------------------------------------------------------------------------------------

// An error in an event that a script has asked for goes on in that script, where `catch` can get it.
void World::run(Instance& instance, Code code, int kind, int number) {
    if (code.code < 0) return;
    if (party.on() && kind == kStepEvent && party.has_turns(instance)) return party.each_turn([&] { run(instance, code, kind, number); });
    Stopwatch::Lap lap(script_time);
    const Event before = event;
    event = {kind, number, code.object};
    running_++;
    const bool several = party.on();
    const Party::Running outer = several ? party.begin(instance) : Party::Running();
    scripts.run(code.code, &instance, &instance);
    if (several) party.end(outer);
    running_--;
    if (running_ == 0) report_error();
    if (const double seconds = lap.end(); seconds > longest_event_.seconds) longest_event_ = {event, seconds};
    event = before;
}

void World::perform(Instance& instance, int kind, int number) {
    if (instance.active) run(instance, code_of(instance.object, kind, number), kind, number);
}

void World::perform_as(Instance& instance, int object, int kind, int number) { run(instance, code_of(object, kind, number), kind, number); }

void World::perform_inherited(Instance& instance) {
    if (!lists.is_object(event.object)) return;
    const int parent = game.objects[static_cast<size_t>(event.object)].parent;
    run(instance, code_of(parent, event.kind, event.number), event.kind, event.number);
}

std::string World::describe(const Event& one) const {
    if (!lists.is_object(one.object)) return "a script";
    std::string name;
    switch (one.kind) {
        case kCreateEvent: name = "Create"; break;
        case kDestroyEvent: name = "Destroy"; break;
        case kAlarmEvent: name = "Alarm " + std::to_string(one.number); break;
        case kStepEvent: name = one.number == kBeginStep ? "Begin Step" : one.number == kEndStep ? "End Step" : "Step"; break;
        case kDrawEvent: name = one.number == kDraw ? "Draw" : "Draw " + std::to_string(one.number); break;
        case kCleanUpEvent: name = "Clean Up"; break;
        default: name = "event " + std::to_string(one.kind) + " " + std::to_string(one.number);
    }
    return name + " of " + std::string(game.objects[static_cast<size_t>(one.object)].name);
}

void World::report_error() {
    if (!scripts.failed()) return;
    const ScriptError error = scripts.error();
    scripts.clear_error();
    const std::string whose = party.on() ? " in the moment of hero " + std::to_string(party.now()) : "";
    std::string text = "error in " + describe(event) + whose + ": " + error.message;
    for (const std::string& line : error.trace) text += "\n    in " + line;
    if (reported_.size() < kMostReported && reported_.insert(text).second) log_line("%s", text.c_str());
    if (strict) end(3);
}

// --- All events of one kind ------------------------------------------------------------------------------------------

// Everybody who is there now has a turn. Those that are gone or asleep when it comes lose it, those that are made or woken
// meanwhile wait for the next kind of event.
void World::run_for_all(int kind, int number) {
    const Codes* const found = find_kind(kind, number);
    if (!found) return;
    turn_.clear();
    for (const int object : found->objects) {
        for (const Lists::Entry& entry : lists.own(object)) turn_.push_back(entry.instance);
    }
    for (size_t n = 0; n < turn_.size(); n++) perform(*turn_[n], kind, number);
}

// Here everybody who is there before alarm 0 has a turn for all twelve.
void World::run_alarms() {
    turn_.clear();
    parts_.clear();
    for (const int object : alarm_objects_) {
        const size_t first = turn_.size();
        for (const Lists::Entry& entry : lists.own(object)) turn_.push_back(entry.instance);
        if (turn_.size() > first) parts_.push_back({object, first, turn_.size()});
    }
    for (int number = 0; number < kAlarms; number++) {
        const Codes* const kind = find_kind(kAlarmEvent, number);
        if (!kind) continue;
        for (const Part& part : parts_) {
            if (kind->codes[static_cast<size_t>(part.object)].code < 0) continue;
            for (size_t n = part.first; n < part.last; n++) {
                Instance& instance = *turn_[n];
                int& alarm = instance.alarm[number];
                if (alarm < 0 || !instance.active) continue;
                // It stays at 0 until the next step, where it goes on to -1 without an event.
                if (--alarm == 0) perform(instance, kAlarmEvent, number);
            }
        }
    }
}

// --- What the instances do by themselves -----------------------------------------------------------------------------

// Goes through the room's list as it is, with those that an earlier Animation End has made, destroyed or put to sleep.
void World::advance_pictures() {
    const float steps = static_cast<float>(steps_per_second);
    for (size_t n = 0; n < lists.room().size(); n++) {
        Instance& instance = *lists.room()[n];
        const SpriteFacts* const sprite = sprites.find(instance.sprite);
        const float rate = !sprite ? 1 : sprite->speed_kind == 0 ? sprite->speed / steps : sprite->speed;
        instance.image_index = single::fused(instance.image_speed, rate, instance.image_index);
        bool has_ended = !sprite;
        if (sprite) {
            const float pictures = static_cast<float>(sprite->pictures);
            has_ended = instance.image_index >= pictures || instance.image_index < 0;
            if (has_ended) instance.image_index += instance.image_index < 0 ? pictures : -pictures;
        }
        if (has_ended) run(instance, code_of(instance.object, kOtherEvent, kAnimationEnd), kOtherEvent, kAnimationEnd);
    }
}

void World::move_instances() {
    for (Instance* const instance : lists.room()) {
        if (!instance->active) continue;
        if (instance->friction < 0 || instance->friction > 0) instance->motion.slow(instance->friction);
        if (instance->gravity < 0 || instance->gravity > 0) instance->motion.add(instance->gravity_direction, instance->gravity);
        const float across = instance->motion.hspeed, down = instance->motion.vspeed;
        if (!(across < 0 || across > 0 || down < 0 || down > 0)) continue;
        instance->x += across;
        instance->y += down;
        note(*instance, kMoved);
    }
}

// --- The step --------------------------------------------------------------------------------------------------------

bool World::step() {
    if (ended_) return false;
    steps_taken++;
    for (Instance* const instance : lists.room()) {
        instance->xprevious = instance->x;
        instance->yprevious = instance->y;
    }
    advance_pictures();
    if (party.on()) party.turn_to(0);  // the last picture that has ended may be one of the second hero's, and what runs by the clock is not his
    layers.step(steps_per_second, sprites);
    const bool cut = run_step();
    let_go(gone_);
    return !cut;
}

// True if the room has changed or the game has ended in the middle of it.
bool World::run_step() {
    if (change_room()) return true;
    time_sources.step(*this);
    if (change_room()) return true;
    run_for_all(kStepEvent, kBeginStep);
    if (finish()) return true;
    run_alarms();
    if (finish()) return true;
    // One that an alarm has started is a step further in this step's picture already, one from a Step event is not.
    layers.step_sequences(steps_per_second);
    run_for_all(kStepEvent, kStep);
    if (finish()) return true;
    move_instances();
    run_for_all(kStepEvent, kEndStep);
    if (party.on()) party.turn_to(0);
    return finish();
}

// The scripts remember the first instance of an object as long as `version` stays the same.
bool World::finish() {
    if (lists.tidy(layers, false)) version++;
    return change_room() || ended_;
}

bool World::finish_events() {
    if (lists.tidy(layers, true)) version++;
    return change_room() || ended_;
}

}  // namespace beyond
