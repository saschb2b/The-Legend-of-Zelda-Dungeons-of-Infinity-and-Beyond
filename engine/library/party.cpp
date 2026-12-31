// Several heroes in one world (world/party.h), each with a controller (system/seats.h), and their pictures (library/sight.h): beyond_party_*. The game's own
// scripts call them in NovaParty*.gml.
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <vector>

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

// Of those who have a device each: the first one who is played, and is not there
int find_newcomer(Call& call) {
    for (int hero = 1; hero < Party::kMost; hero++) {
        if (call.engine().input.is_played(hero) && !party(call).has(hero)) return hero;
    }
    return -1;
}
// The place of the new one: this one, or the first that is empty, or -1. Over a wire whoever has said which place it is gets that one
Value join(Call& call) { return party(call).join(call.count() > 0 && call.whole(0) >= 0 ? call.whole(0) : call.engine().input.plays_apart() ? find_newcomer(call) : -1); }
Value leave(Call& call) {
    const int hero = call.whole(0);
    if (!party(call).on()) return {};
    seats(call).give(hero, Seats::kNone);
    party(call).leave(hero);
    Sight& sight = call.engine().sight;
    if (hero >= 0 && hero < Seats::kMost) sight.looks[static_cast<size_t>(hero)] = {};
    if (party(call).on()) return {};
    const int only = call.engine().input.plays_apart() ? sight.only : -1;  // An adventure can end while the line goes on, and he comes into the next one, too.
    sight = {};
    sight.only = only;
    return {};
}
// A built-in pad can be the only possible input, even when no network is in use.
// Neither the current number of pads nor the number of seats in a save says that.
Value couch_can(Call&) {
#if defined(__3DS__)
    return false;
#else
    return true;
#endif
}
Value size(Call& call) { return party(call).size(); }
// So many can be there at once, where they play now. With a number that is so from then on, at one screen and over the internet: only for the staging of tests (tools/stage)
Value most(Call& call) {
    Party& all = party(call);
    if (call.count() > 0) all.most = all.most_apart = std::clamp(call.whole(0), 2, Party::kMost);
    return call.engine().input.plays_apart() ? all.most_apart : all.most;
}
// So many over the internet, for the pages on which somebody invites, before anybody is there
Value most_apart(Call& call) { return party(call).most_apart; }
// So many of them can play on this screen in the HD-2D view, each in a room of his own. Two always can, whatever the device does. With a number that is so from then on: only for the staging of tests
Value fits(Call& call) {
    constexpr int kAlways = 2;
    Party& all = party(call);
    if (call.count() > 0) all.fits = call.whole(0);
    if (all.fits > 0) return std::clamp(all.fits, kAlways, all.most);
    return std::max(call.engine().hd_view.choice.pictures(all.most), kAlways);
}
Value now(Call& call) { return party(call).now(); }
// Everybody has a place that stays his, so there may be empty ones between them. Who comes after this one, or -1: for (var i = 0; i >= 0; i = beyond_party_next(i))
Value next(Call& call) { return party(call).next(std::max(call.whole(0), -1)); }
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
    seats(call).open(call.count() > 0 && call.yes(0), call.count() > 1 && call.yes(1));
    return {};
}
Value invitation(Call& call) { return seats(call).invitation(); }
Value remaining(Call& call) { return seats(call).remaining(); }
Value newcomer(Call& call) {
    if (!call.engine().input.plays_apart()) return seats(call).newcomer();
    return find_newcomer(call) >= 0 ? Seats::kWire : Seats::kNone;
}
// Whether somebody has pressed something on a further controller although nobody may come in now
Value knocks(Call& call) { return seats(call).knocks(); }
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
Value only(Call& call) {
    const int only = call.engine().sight.only;
    return !party(call).on() || only < 0 ? -1 : party(call).has(only) ? only : 0;
}
// The hero of this moment is somewhere else, and nobody here hears the sounds of this group that are his. -1: he is near
Value quiet(Call& call) {
    look(call).quiet = call.whole(0);
    return {};
}
// Whether anybody hears this voice here, from now on or after so many milliseconds
Value hears(Call& call) {
    call.engine().mixer.set_heard(call.whole(0), call.yes(1), call.real(2));
    return {};
}

// --- Their picture ---------------------------------------------------------------------------------------------------

WindowParts& parts(Call& call) { return call.engine().sight.parts; }
Value list_of(Call& call, std::initializer_list<int> numbers) {
    Ref<Array> array = call.memory().make_array();
    for (const int number : numbers) array->values.emplace_back(number);
    return array;
}
Value place_of(Call& call, const Pane& pane) { return list_of(call, {pane.left, pane.top, pane.width(), pane.height()}); }
Value places_of(Call& call, const std::vector<Pane>& panes) {
    Ref<Array> array = call.memory().make_array();
    for (const Pane& pane : panes) array->values.push_back(place_of(call, pane));
    return array;
}
std::vector<int> whole_numbers(const Array& array) {
    std::vector<int> all;
    for (const Value& value : array.values) {  // bits that a script has put together are 64 long
        double number = 0;
        all.push_back(to_real(value, number) ? static_cast<int>(number) : 0);
    }
    return all;
}

// How a window of this size is divided among so many pictures (library/window_parts.h): each part as [left, top, width, height]. There can be one more than pictures
Value cells(Call& call) { return places_of(call, WindowParts::cells({call.whole(0), call.whole(1)}, std::clamp(call.whole(2), 1, WindowParts::kMost))); }
// The window has this size, and where the picture of the game lies in each of those parts, from the corner of that one: stages[pictures - 1][part]. Without arguments:
// [width, height] as they were told, or [0, 0] if nobody has said anything yet
Value window(Call& call) {
    if (call.count() < 3) return list_of(call, {parts(call).window().width, parts(call).window().height});
    std::vector<std::vector<Pane>> stages;
    for (const Value& of : call.array(2)->values) {
        std::vector<Pane>& mine = stages.emplace_back();
        const Array* const places = of.array();
        if (!places) continue;
        for (const Value& place : places->values) {
            const Array* const numbers = place.array();
            const std::vector<int> at = numbers ? whole_numbers(*numbers) : std::vector<int>();
            mine.push_back(at.size() < 4 ? Pane() : Pane{at[0], at[1], at[0] + at[2], at[1] + at[3]});
        }
    }
    parts(call).fit({std::max(call.whole(0), 1), std::max(call.whole(1), 1)}, std::move(stages));
    return {};
}
// Who is in one picture now: a bit for each of them, for each picture. It is drawn in the moment of the first of `leads` who is in it. `over` are the bits of those who have walked
// into what another one of these pictures shows. True if somebody has to go somewhere for all that, and so much of this way is behind them then
Value divide(Call& call) {
    std::vector<uint32_t> groups;
    for (const int bits : whole_numbers(*call.array(0))) groups.push_back(static_cast<uint32_t>(bits));
    double over = 0;
    if (call.count() > 2) to_real(call[2], over);
    return groups.empty() ? false : parts(call).divide(groups, whole_numbers(*call.array(1)), static_cast<uint32_t>(over));
}
Value way(Call& call) {
    parts(call).go(call.real(0));
    return {};
}
// A part of the window: [in whose moment it is drawn, whose picture it is, who has been in one picture with them before this way, and who is after it], and then where it is
// now and where the picture of the game is in it, both as left, top, width and height, and whether it stays where it is. Undefined if there are not so many of them
Value part(Call& call) {
    const WindowParts& all = parts(call);
    const int number = call.whole(0);
    if (number < 0 || static_cast<size_t>(number) >= all.all().size()) return {};
    const WindowPart& one = all.all()[static_cast<size_t>(number)];
    const Pane pane = all.now(one);
    const Placing place = all.placing(one);
    return list_of(call, {one.lead, static_cast<int>(one.heroes), static_cast<int>(one.before), static_cast<int>(one.then), pane.left, pane.top, pane.width(), pane.height(), place.left, place.top,
                          place.shown.width, place.shown.height, one.from == one.to && one.stage_from == one.stage_to});
}
// The lines between them, as [left, top, right, bottom, whether it comes on this way, whether it goes], and what is left over for the map
Value seams(Call& call) {
    Ref<Array> array = call.memory().make_array();
    for (const WindowSeam& seam : parts(call).seams()) array->values.push_back(list_of(call, {seam.line.left, seam.line.top, seam.line.right, seam.line.bottom, seam.begins, seam.ends}));
    return array;
}
Value left_over(Call& call) { return places_of(call, parts(call).left_over()); }
// Where each picture is when this way is over: [whose it is, left, top, width, height]
Value goals(Call& call) {
    Ref<Array> array = call.memory().make_array();
    for (size_t group = 0; group < parts(call).groups().size(); group++) {
        const Pane pane = parts(call).goal(group);
        array->values.push_back(list_of(call, {static_cast<int>(parts(call).groups()[group]), pane.left, pane.top, pane.width(), pane.height()}));
    }
    return array;
}
// From here on scripts draw as if this part of the window was all of it: left, top, width and height. Without a word all of it is there again
Value draw_in(Call& call) {
    Engine& engine = call.engine();
    std::optional<TouchControls::Part>& whole = engine.sight.whole;
    if (!whole) whole = engine.window.game();
    const TouchControls::Part part = call.count() < 4 ? *whole : TouchControls::Part{whole->x + call.whole(0), whole->y + call.whole(1), std::max(call.whole(2), 1), std::max(call.whole(3), 1)};
    engine.window.show_game_in(part);
    engine.drawing.graphics.set_window_place(part.x, engine.window.whole_height() - part.y - part.height);
    engine.picture.set_window(part.width, part.height);
    engine.drawing.graphics.set_view(0, 0, static_cast<float>(part.width), static_cast<float>(part.height), {0, 0, part.width, part.height});
    if (call.count() < 4) whole.reset();
    return {};
}
// For the hero of this moment: the eye is so far beside his camera, and beside the end of that one's way through a door
Value eye(Call& call) {
    Sight::Look& mine = look(call);
    mine.x = call.real(0), mine.y = call.real(1);
    mine.end_x = call.real(2), mine.end_y = call.real(3);
    return {};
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
    {"beyond_party_join", 0, 1, join},
    {"beyond_party_leave", 1, 1, leave},
    {"beyond_couch_can", 0, 0, couch_can},
    {"beyond_party_size", 0, 0, size},
    {"beyond_party_most", 0, 1, most},
    {"beyond_party_most_apart", 0, 0, most_apart},
    {"beyond_party_fits", 0, 1, fits},
    {"beyond_party_now", 0, 0, now},
    {"beyond_party_next", 1, 1, next},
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
    {"beyond_party_open", 0, 2, open},
    {"beyond_party_invitation", 0, 0, invitation},
    {"beyond_party_remaining", 0, 0, remaining},
    {"beyond_party_newcomer", 0, 0, newcomer},
    {"beyond_party_knocks", 0, 0, knocks},
    {"beyond_party_seat", 1, 1, seat},
    {"beyond_party_slot", 0, 0, slot},
    {"beyond_party_here", 0, 0, is_here},
    {"beyond_party_apart", 0, 0, is_apart},
    {"beyond_party_listen", 1, 1, listen},
    {"beyond_party_hold", 5, 5, hold},
    {"beyond_party_held", 1, 1, held},
    {"beyond_party_only", 0, 0, only},
    {"beyond_party_quiet", 1, 1, quiet},
    {"beyond_party_hears", 3, 3, hears},
    {"beyond_party_cells", 3, 3, cells},
    {"beyond_party_window", 0, 3, window},
    {"beyond_party_divide", 2, 3, divide},
    {"beyond_party_way", 1, 1, way},
    {"beyond_party_part", 1, 1, part},
    {"beyond_party_seams", 0, 0, seams},
    {"beyond_party_left_over", 0, 0, left_over},
    {"beyond_party_goals", 0, 0, goals},
    {"beyond_party_draw_in", 0, 4, draw_in},
    {"beyond_party_eye", 4, 4, eye},
    {"beyond_party_shine", 9, 9, shine},
};

}  // namespace

void add_party_functions(Scripts& scripts) { scripts.add(party_functions); }

}  // namespace beyond
