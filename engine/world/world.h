// The world: all instances of the room, their events and the steps in which they move on (docs/WORLD.md).
//
//     World world(game, memory, scripts, drawing);
//     scripts.set_instances(world);        after Scripts::load
//     world.start();                       the start codes and the first room
//     while (!world.ended()) {
//         world.step();                    everything but the drawing
//         …                                draws: world/picture.h
//     }
//     world.stop();                        Game End and Clean Up
//
// Library functions run while a script does, that is, in the middle of a step. So nothing is freed before the step is over:
// a pointer to an instance stays good until then, also when it is destroyed.
//
// Which instances there are and in which order is in `lists`, where they are and what they touch in `bodies`, what is drawn in
// `layers`. Everybody may ask there, but only World makes and destroys instances, sends them to sleep, wakes and moves them.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "core/stopwatch.h"
#include "data/game.h"
#include "script/instance.h"
#include "script/memory.h"
#include "script/scripts.h"
#include "world/bodies.h"
#include "world/cameras.h"
#include "world/layers.h"
#include "world/lists.h"
#include "world/party.h"
#include "world/room.h"
#include "world/sprites.h"
#include "world/time_sources.h"

namespace beyond {

// The kinds of events as the game file and `event_type` count them.
enum EventKind {
    kCreateEvent = 0,
    kDestroyEvent = 1,
    kAlarmEvent = 2,
    kStepEvent = 3,
    kOtherEvent = 7,
    kDrawEvent = 8,
    kCleanUpEvent = 12,
};
// The numbers of the events of a kind, as in `event_number`. An alarm has its own number, everything else 0.
enum StepNumber { kStep = 0, kBeginStep = 1, kEndStep = 2 };
enum OtherNumber { kGameStart = 2, kGameEnd = 3, kRoomStart = 4, kRoomEnd = 5, kAnimationEnd = 7 };
enum DrawNumber {
    kDraw = 0,
    kDrawGui = 64,
    kDrawBegin = 72,
    kDrawEnd = 73,
    kDrawGuiBegin = 74,
    kDrawGuiEnd = 75,
    kPreDraw = 76,
    kPostDraw = 77,
};

class World : public Instances {
public:
    // Everything has to stay as long as the world, and the game has to stay where it is.
    World(const Game& game, Memory& memory, Scripts& scripts, Drawing& drawing);
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // --- The program -------------------------------------------------------------------------------------------------
    // Runs the start codes and opens the first room. That takes a while, so `meanwhile` is called again and again.
    void start(const std::function<void()>& meanwhile = {});
    // One step without the drawing, in the order of docs/WORLD.md. False if the room changed or the game ended in the middle of it:
    // then the rest is left out, also the drawing. The new room is drawn for the first time after a whole step.
    bool step();
    // The end of the program: Game End for every instance, then their Clean Up.
    void stop();

    // Whether the game wants to end: by game_end, or after an error if `strict`.
    bool ended() const { return ended_; }
    void end(int exit_code = 0);
    int exit_code() const { return exit_code_; }

    bool strict = false;                 // end with code 3 at the first script error that nothing catches
    int64_t steps_taken = 0;
    double steps_per_second = 60;        // game_get_speed. Pictures of sprites and sequences go by it
    Stopwatch script_time, collision_time;  // what the events take, and in them the questions about collisions

    // --- What there is -----------------------------------------------------------------------------------------------
    const Game& game;
    Memory& memory;
    Scripts& scripts;
    SpriteTable sprites;
    Room room;
    Cameras cameras;
    Layers layers;
    TimeSources time_sources;
    Lists lists;
    Bodies bodies;
    Party party;                         // several heroes
    const Struct* maker = nullptr;       // whose script makes the next instance

    // --- Rooms -------------------------------------------------------------------------------------------------------
    // The room changes as soon as the present kind of event is over.
    void go_to_room(int number);
    bool is_leaving() const { return next_room_ >= 0; }

    // --- Events ------------------------------------------------------------------------------------------------------
    // The event that is running, for event_type, event_number and event_inherited. Whoever runs a script as part of an event,
    // like those of layers, sets it for that time.
    struct Event {
        int kind = 0;
        int number = 0;
        int object = -1;                 // whose code runs: the object of the instance, or one of its parents
    };
    Event event;
    // The one that took longest since the last call, if script_time is on. Those that it has asked for count as a part of it.
    struct LongEvent {
        Event event;
        double seconds = 0;
    };
    LongEvent take_longest_event() { return std::exchange(longest_event_, {}); }
    std::string describe(const Event& one) const;  // "Step of oLink"

    // Whether instances of an object have an event, their own or a parent's. Without Draw an instance draws its sprite.
    bool has_event(int object, int kind, int number) const { return code_of(object, kind, number).object >= 0; }
    // Runs an event of one instance, if it has it. Does nothing for an instance that is destroyed or asleep. A script error ends
    // the event. It is reported, or goes on in the script that asked for this event.
    void perform(Instance& instance, int kind, int number);
    // event_perform_object: as if the instance were one of another object.
    void perform_as(Instance& instance, int object, int kind, int number);
    // event_inherited: what the parent of the event's object would do.
    void perform_inherited(Instance& instance);
    // What comes after every kind of event, also after each kind of drawing event: the lists are brought in order and the room
    // changes, if a script has asked for that. True if it did, or if the game has ended: then the rest of the frame is left out.
    bool finish_events();
    // Reports a script error if there is one, and clears it. For whoever runs a script from outside of an event.
    void report_error();

    // --- Instances ---------------------------------------------------------------------------------------------------
    Instance* first(int object) override { return lists.first(object); }
    void list(int object, std::vector<Instance*>& into) override { lists.list(object, into); }

    // Makes an instance on a layer, or on none in particular for a depth, and runs its Create event. `variables` gives it those of
    // a struct before that.
    Instance& create(int object, float x, float y, Layer& layer, Struct* variables = nullptr);
    Instance& create(int object, float x, float y, float depth, Struct* variables = nullptr);
    // Runs its Destroy and Clean Up events, then it is gone. Does nothing if that is already going on.
    void destroy(Instance& instance, bool with_destroy_event = true);
    void put_to_sleep(Instance& instance);
    void wake(Instance& instance);
    // instance_change. With events: Destroy as the old object, Create as the new one.
    void change_object(Instance& instance, int object, bool with_events);

private:
    friend struct WholeState;
    struct Code {
        int code = -1;                   // in Game::codes, -1 for an event that does nothing
        int object = -1;                 // that has it, -1 if there is no such event
    };
    // One kind of event with one number, if any object has it.
    struct Codes {
        std::vector<Code> codes;         // for each object, also what it has from its parents
        std::vector<int> objects;        // that have code for it, sorted
    };
    static constexpr size_t kKinds = 16, kNumbers = 256;
    struct Part {                        // the instances of one object in turn_
        int object;
        size_t first, last;              // last is just past them
    };

    // --- events.cpp --------------------------------------------------------------------------------------------------
    void collect_events();
    const Codes* find_kind(int kind, int number) const {
        if (static_cast<size_t>(kind) >= kKinds || static_cast<size_t>(number) >= kNumbers) return nullptr;
        const int place = places_[static_cast<size_t>(kind) * kNumbers + static_cast<size_t>(number)];
        return place >= 0 ? &kinds_[static_cast<size_t>(place)] : nullptr;
    }
    Code code_of(int object, int kind, int number) const {
        const Codes* const found = find_kind(kind, number);
        return found && lists.is_object(object) ? found->codes[static_cast<size_t>(object)] : Code();
    }
    void run(Instance& instance, Code code, int kind, int number);
    void run_for_all(int kind, int number);
    void run_alarms();
    void advance_pictures();
    void move_instances();
    bool run_step();
    bool finish();

    // --- rooms.cpp ---------------------------------------------------------------------------------------------------
    bool change_room();
    void leave_room();
    void open_room(int number);
    Instance& make(int object, float x, float y, int id);
    Instance& begin(Instance& instance, Struct* variables);
    void clean_up_all(bool persistent_too);
    void let_go(std::vector<Instance*>& instances);

    std::vector<Codes> kinds_;
    std::array<int16_t, kKinds * kNumbers> places_;  // in kinds_, by the kind and the number. -1 if no object has it
    std::vector<int> alarm_objects_;     // that have any alarm, sorted
    std::vector<Instance*> turn_;        // those whose turn it is in the present kind of event
    std::vector<Part> parts_;
    std::vector<Instance*> ending_;      // those whose Destroy or Clean Up runs
    std::vector<Instance*> gone_;        // destroyed, but somebody may still have a pointer to them until the step is over
    struct Kept {
        Instance* instance;
        std::string layer;               // its name
    };
    std::vector<Kept> kept_;             // persistent ones on their way to the next room
    int next_room_ = -1;
    int next_id_ = kFirstInstance;
    int running_ = 0;                    // events inside of each other
    LongEvent longest_event_;
    bool ended_ = false;
    int exit_code_ = 0;
    std::unordered_set<std::string> reported_;  // the same mistake again and again is reported once
};

}  // namespace beyond
