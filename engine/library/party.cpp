// Several heroes in one world (world/party.h), each with a controller (system/seats.h) and a picture (library/sight.h): beyond_party_*. The game's own
// scripts call them in NovaParty*.gml.
#include <algorithm>
#include <cmath>

#include "library/engine.h"
#include "library/library.h"
#include "library/world.h"
#include "script/convert.h"

namespace beyond {

namespace {

Party& party(Call& call) { return world(call).party; }
Seats& seats(Call& call) { return call.engine().input.seats; }
Sight::Look& look(Call& call) { return call.engine().sight.looks[static_cast<size_t>(std::clamp(party(call).now(), 0, Seats::kMost - 1))]; }
Instance* instance_of(Call& call, int i) { return world(call).find(target_of(call, call[i])); }

// --- What each of them has for himself -------------------------------------------------------------------------------

// Names of global variables
Value own(Call& call) {
    for (int i = 0; i < call.count(); i++) party(call).own(call.scripts().globals(), world(call).memory.names.number(call.text(i)));
    return {};
}
// Those of an instance or a struct
Value own_in(Call& call) {
    Struct* const owner = call[0].is_reference() ? instance_of(call, 0) : call.structure(0);
    for (int i = 1; owner && i < call.count(); i++) party(call).own(*owner, world(call).memory.names.number(call.text(i)));
    return {};
}
// Objects: what is made of them, his tools, and those whose steps run once for each hero
Value own_object(Call& call) {
    for (int i = 0; i < call.count(); i++) party(call).own_object(call.whole(i));
    return {};
}
Value own_tool(Call& call) {
    for (int i = 0; i < call.count(); i++) party(call).own_tool(call.whole(i));
    return {};
}
Value turns(Call& call) {
    for (int i = 0; i < call.count(); i++) party(call).take_turns(call.whole(i));
    return {};
}

// --- Who is there ----------------------------------------------------------------------------------------------------

// The number of the new one
Value join(Call& call) { return party(call).size() < Seats::kMost ? party(call).join() : -1; }
Value leave(Call& call) {
    const int hero = call.whole(0);
    if (!party(call).on()) return {};
    for (int next = hero; next > 0 && next < Seats::kMost; next++) seats(call).give(next, next + 1 < Seats::kMost ? seats(call).slot_of(next + 1) : Seats::kNone);
    party(call).leave(hero);
    Sight& sight = call.engine().sight;
    const int only = call.engine().input.plays_apart() ? sight.only : -1;  // An adventure can end while the line goes on, and he comes into the next one, too.
    sight = {};
    sight.only = only;
    return {};
}
Value size(Call& call) { return party(call).size(); }
// So many can be there at once. With a number that is so from then on: only for the staging of tests (tools/stage)
Value most(Call& call) {
    if (call.count() > 0) party(call).most = std::clamp(call.whole(0), Party::kOpen, Party::kMost);
    return party(call).most;
}
Value now(Call& call) { return party(call).now(); }
// The moment of this one begins. Gives whose it was
Value turn(Call& call) {
    const int before = party(call).now();
    party(call).turn_to(call.whole(0));
    return before;
}
Value set_hero(Call& call) {
    if (Instance* const instance = instance_of(call, 1)) party(call).set_hero(call.whole(0), *instance);
    return {};
}
Value give(Call& call) {
    if (Instance* const instance = instance_of(call, 0)) party(call).give(*instance, call.whole(1));
    return {};
}
// Whose something is, or -1
Value whose(Call& call) {
    const Instance* const instance = instance_of(call, 0);
    return instance ? instance->bearer : -1;
}
Value others_in(Call& call) { return party(call).on() && party(call).others_in(call.whole(0)); }
Value sees_all(Call& call) {
    party(call).sees_all = call.yes(0);
    world(call).version++;
    return {};
}
// This one has fallen, or is away
Value light(Call& call) {
    party(call).set_light(party(call).now(), call.yes(0));
    return {};
}
// Something is busy with the hero of this moment, and nothing any more if it is noone. Then with whom, or -1
Value engage(Call& call) {
    const Instance* const instance = instance_of(call, 0);
    party(call).engage(instance ? instance->id : -1);
    return {};
}
Value engaged(Call& call) {
    const Instance* const instance = instance_of(call, 0);
    return instance ? party(call).engaged(instance->id) : -1;
}
Value struck(Call& call) {
    if (const Instance* const instance = instance_of(call, 0)) party(call).struck(*instance);
    return {};
}

// --- Their controllers -----------------------------------------------------------------------------------------------

// Somebody may come in during the next step. Then the slot of the controller of whoever wants to, NovaPartyKeys for the keys, or -1. True as an argument: the
// first one is alone and has the game waiting
Value open(Call& call) {
    seats(call).open(call.count() > 0 && call.yes(0));
    return {};
}
Value newcomer(Call& call) {
    const Input& input = call.engine().input;
    if (!input.plays_apart()) return seats(call).newcomer();
    const int size = party(call).size();  // He is not there yet, or he is and the scripts look for somebody who moves him (NovaPartyPads_FindEmpty).
    return input.is_played(size) || (size > 1 && input.is_played(size - 1)) ? Seats::kWire : Seats::kNone;
}
// The controller of the hero of this moment, or the keys: takes it, gives its slot or -1, and whether it is there. Whoever plays by himself has none, and is there
Value seat(Call& call) {
    seats(call).give(party(call).now(), call.whole(0));
    return {};
}
Value slot(Call& call) {
    const int now = party(call).now();
    if (call.engine().input.plays_apart()) return call.engine().input.is_played(now) ? Seats::kWire : Seats::kNone;
    return now > 0 ? seats(call).slot_of(now) : call.engine().input.controller_in_hand();
}
Value is_here(Call& call) {
    const Input& input = call.engine().input;
    if (input.plays_apart()) return input.is_played(party(call).now()) && (input.held(party(call).now()).down & Input::kAway) == 0;
    const int slot = seats(call).slot_of(party(call).now());
    return slot == Seats::kNone || slot == Seats::kKeys || call.engine().input.controllers.connected(slot);
}

// --- Each on a device of his own (Input::play) -----------------------------------------------------------------------

// Whether it is so. Whether the scripts of this moment look at this device, to find out what is pressed here, and what that is: the bits, and both thumbs from -1 to 1
Value is_apart(Call& call) { return call.engine().input.plays_apart(); }
Value listen(Call& call) {
    call.engine().input.listen(call.yes(0));
    return {};
}
Value hold(Call& call) {
    const auto push = [&](int i) { return static_cast<int16_t>(std::lround(std::clamp(call.real(i), -1.0, 1.0) * Input::kMostPush)); };
    Input::Held held{static_cast<uint32_t>(call.whole(0)), push(1), push(2), push(3), push(4)};
    if (call.engine().input.lost_controller() != 0) held.down |= Input::kAway;
    call.engine().input.hold(held);
    return {};
}
// What the hero of this moment holds: 0 for the bits, 1 and 2 for his left thumb across and down, 3 and 4 for the right one
Value held(Call& call) {
    const Input& input = call.engine().input;
    const int now = party(call).now(), what = call.whole(0);
    if (!input.is_played(now)) return 0;
    const Input::Held& all = input.held(now);
    if (what == 0) return static_cast<double>(all.down & ~Input::kAway);
    return static_cast<double>(what == 1 ? all.x : what == 2 ? all.y : what == 3 ? all.right_x : all.right_y) / Input::kMostPush;
}
// Whose picture this device draws then, or -1
Value only(Call& call) { return party(call).on() ? std::min(call.engine().sight.only, party(call).size() - 1) : -1; }
// The friend is somewhere else, and nobody here hears the sounds of this group that are his. -1: he is near
Value quiet(Call& call) {
    call.engine().sight.quiet = call.whole(0);
    return {};
}

// --- Their picture ---------------------------------------------------------------------------------------------------

// So many parts, and in whose moment it is drawn if there is only one for all
Value sight(Call& call) {
    Sight& sight = call.engine().sight;
    sight.parts = std::clamp(call.whole(0), 1, Seats::kMost);
    sight.lead = std::clamp(call.count() > 1 ? call.whole(1) : 0, 0, std::max(party(call).size() - 1, 0));
    return {};
}
// For the hero of this moment: the eye is so far beside his camera, and beside the end of that one's way through a door
Value eye(Call& call) {
    Sight::Look& mine = look(call);
    mine.x = call.real(0), mine.y = call.real(1);
    mine.end_x = call.real(2), mine.end_y = call.real(3);
    return {};
}
// The way of his picture from the one for all to his own: the window that he has then, where the picture begins in it and where it ends as left, top, width and
// height, and how much of the way is behind it. At 0 and 1 it rests, and whoever draws it still wants to know what comes. Gives where it is now
Value way(Call& call) {
    Sight::Look& mine = look(call);
    const Size window{call.whole(0), call.whole(1)};
    const auto place = [&](int first) { return Placing{window, call.whole(first), call.whole(first + 1), {call.whole(first + 2), call.whole(first + 3)}}; };
    mine.way = Slide{place(2), place(6), std::clamp(call.real(10), 0.0, 1.0)};
    const Placing now = mine.way->now();
    Ref<Array> array = call.memory().make_array();
    for (const int number : {now.left, now.top, now.shown.width, now.shown.height}) array->values.emplace_back(number);
    return array;
}

// A light in the room at x, y, on its lower floor or not, so high over that. It reaches so far, in this colour and so strong, and comes from a small light in the
// air that is so large. `name` is a number of its own, the same in every picture. NovaPartySight_Look says anew what there is
Value shine(Call& call) {
    const int colour = call.whole(6);
    const auto part = [&](int place) { return static_cast<float>(((colour >> place) & 255) / 255.0 * call.real(7)); };
    Shine light;
    light.name = call.whole(0);
    light.x = static_cast<float>(call.real(1)), light.y = static_cast<float>(call.real(2));
    light.low = call.yes(3);
    light.over = static_cast<float>(call.real(4)), light.reach = static_cast<float>(call.real(5));
    light.colour = {part(0), part(8), part(16)};
    light.spark = static_cast<float>(call.real(8));
    call.engine().sight.shines.push_back(light);
    return {};
}

const Function party_functions[] = {
    {"beyond_party_own", 1, kAnyNumber, own},
    {"beyond_party_own_in", 2, kAnyNumber, own_in},
    {"beyond_party_object", 1, kAnyNumber, own_object},
    {"beyond_party_tools", 1, kAnyNumber, own_tool},
    {"beyond_party_turns", 1, kAnyNumber, turns},
    {"beyond_party_join", 0, 0, join},
    {"beyond_party_leave", 1, 1, leave},
    {"beyond_party_size", 0, 0, size},
    {"beyond_party_most", 0, 1, most},
    {"beyond_party_now", 0, 0, now},
    {"beyond_party_turn", 1, 1, turn},
    {"beyond_party_hero", 2, 2, set_hero},
    {"beyond_party_give", 2, 2, give},
    {"beyond_party_whose", 1, 1, whose},
    {"beyond_party_others_in", 1, 1, others_in},
    {"beyond_party_all", 1, 1, sees_all},
    {"beyond_party_light", 1, 1, light},
    {"beyond_party_engage", 1, 1, engage},
    {"beyond_party_engaged", 1, 1, engaged},
    {"beyond_party_struck", 1, 1, struck},
    {"beyond_party_open", 0, 1, open},
    {"beyond_party_newcomer", 0, 0, newcomer},
    {"beyond_party_seat", 1, 1, seat},
    {"beyond_party_slot", 0, 0, slot},
    {"beyond_party_here", 0, 0, is_here},
    {"beyond_party_apart", 0, 0, is_apart},
    {"beyond_party_listen", 1, 1, listen},
    {"beyond_party_hold", 5, 5, hold},
    {"beyond_party_held", 1, 1, held},
    {"beyond_party_only", 0, 0, only},
    {"beyond_party_quiet", 1, 1, quiet},
    {"beyond_party_sight", 1, 2, sight},
    {"beyond_party_eye", 4, 4, eye},
    {"beyond_party_way", 11, 11, way},
    {"beyond_party_shine", 9, 9, shine},
};

}  // namespace

void add_party_functions(Scripts& scripts) { scripts.add(party_functions); }

}  // namespace beyond
