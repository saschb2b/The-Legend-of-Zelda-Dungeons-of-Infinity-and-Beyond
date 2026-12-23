#include "script/native_code.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

#include "script/interpreter.h"
#include "script/rules.h"

namespace beyond {

using native::now;

namespace {

const char* list_name(Thing thing) {
    switch (thing) {
        case Thing::kObject: return "object";
        case Thing::kSprite: return "sprite";
        case Thing::kSound: return "sound";
        case Thing::kRoom: return "room";
        case Thing::kPath: return "path";
        case Thing::kFont: return "font";
        case Thing::kShader: return "shader";
        case Thing::kSequence: return "sequence";
        case Thing::kTileset: return "tileset";
        default: return "thing";
    }
}

template <typename Entries>
std::string_view name_in(const Entries& entries, int number) {
    const size_t place = static_cast<size_t>(number);
    return place < entries.size() ? std::string_view(entries[place].name) : std::string_view();
}

std::string_view name_of(const Game& game, Thing thing, int number) {
    switch (thing) {
        case Thing::kObject: return name_in(game.objects, number);
        case Thing::kSprite: return name_in(game.sprites, number);
        case Thing::kSound: return name_in(game.sounds, number);
        case Thing::kRoom: return name_in(game.rooms, number);
        case Thing::kPath: return name_in(game.paths, number);
        case Thing::kFont: return name_in(game.fonts, number);
        case Thing::kShader: return name_in(game.shaders, number);
        case Thing::kSequence: return name_in(game.sequences, number);
        case Thing::kTileset: return name_in(game.tilesets, number);
        default: return {};
    }
}

}  // namespace

bool join(const NativeCode& code, Game& game, std::string& error) {
    for (const NativeAsset& asset : code.assets) {
        const std::string_view found = name_of(game, asset.thing, asset.number);
        if (found == asset.name) continue;
        error = std::string("this program was made for another version of the game: its ") + list_name(asset.thing) + ' ' + std::to_string(asset.number) + " is " + asset.name;
        error += found.empty() ? std::string(", the game file has none with this number") : ", in the game file it is " + std::string(found);
        return false;
    }

    std::unordered_map<std::string_view, int> codes, objects;
    for (size_t n = 0; n < game.codes.size(); n++) codes.emplace(game.codes[n].name, static_cast<int>(n));
    for (size_t n = 0; n < game.objects.size(); n++) objects.emplace(game.objects[n].name, static_cast<int>(n));
    const auto code_of = [&](std::string_view name) {
        const auto [found, is_new] = codes.emplace(name, static_cast<int>(game.codes.size()));
        if (is_new) game.codes.emplace_back().name = name;
        return found->second;
    };

    std::unordered_set<int> joined;
    for (const NativeEvent& event : code.events) {
        const auto object = objects.find(event.object), other = objects.find(event.other ? event.other : event.object);
        if (object == objects.end() || other == objects.end()) {
            error = std::string("the game file has no object ") + (object == objects.end() ? event.object : event.other);
            return false;
        }
        std::vector<Game::Event>& events = game.objects[static_cast<size_t>(object->second)].events;
        if (joined.insert(object->second).second) events.clear();
        events.push_back({event.kind, event.other ? other->second : event.number, code_of(code.functions[event.function].name)});
    }
    if (code.start_codes.count > 0) {
        game.start_codes.clear();
        for (const char* const name : code.start_codes) game.start_codes.push_back(code_of(name));
    }
    return true;
}

// --- What Scripts::load does with the tables -------------------------------------------------------------------------

namespace {

// What the numbers in the code stand for. There is one game at a time in a program, so there is one of this, too.
struct Bound {
    std::vector<Name> names;
    std::vector<const OwnVariable*> own;
    std::vector<Function> missing;  // stand in for functions that are not there
    std::vector<const Function*> library;
    std::vector<Routine*> functions;
} bound;

Value run_missing(Call& call) { return call.fail("this function is not there"); }

}  // namespace

void Program::bind(const NativeCode& code) {
    bound = {};
    std::unordered_map<std::string_view, Routine*> by_name;
    for (Routine& routine : routines) by_name.emplace(game->codes[static_cast<size_t>(routine.number)].name, &routine);

    // Functions that the file does not have, and those inside of others, get numbers of their own.
    own_routines.clear();
    own_routines.reserve(static_cast<size_t>(code.functions.count));
    const auto add_routine = [&](std::string_view name, Value (*run)(Call&)) {
        const int number = kFirstOwnFunction + static_cast<int>(own_routines.size());
        Routine& routine = own_routines.emplace_back();
        routine.name = routine.origin.name = name;
        routine.origin.function = number;
        routine.shape = &memory.shapes.empty(&routine.origin);
        routine.native = run;
        return &routine;
    };
    for (const NativeFunction& function : code.functions) {
        Routine* routine = nullptr;
        const bool is_script = function.kind == NativeFunction::kScript, is_foreign = function.kind == NativeFunction::kForeign;
        if (function.kind == NativeFunction::kCode) {
            const auto found = by_name.find(function.name);
            routine = found != by_name.end() ? found->second : nullptr;
        } else if (is_script || is_foreign) {
            const auto found = numbers.find(function.name);
            routine = found != numbers.end() ? routine_of(found->second) : nullptr;
        }
        if (!routine) {
            routine = add_routine(function.name, function.run ? function.run : run_missing);
            if (is_script) numbers.emplace(function.name, routine->origin.function);
        }
        if (function.run) routine->native = function.run;
        bound.functions.push_back(routine);
    }
    for (int n = 0; n < code.functions.count; n++) {
        const NativeFunction& function = code.functions[n];
        Origin& origin = bound.functions[static_cast<size_t>(n)]->origin;
        if (function.parent >= 0) origin.parent = &bound.functions[static_cast<size_t>(function.parent)]->origin;
        if (function.static_count == 0) continue;
        origin.statics = memory.make_struct();
        origin.statics->keeps_places = true;
        for (int i = 0; i < function.static_count; i++) origin.statics->add(memory.names.number(code.statics[function.first_static + i]), Value::unset());
    }

    bound.missing.reserve(static_cast<size_t>(code.library.count));
    for (const char* const name : code.library) {
        const auto found = numbers.find(name);
        if (found != numbers.end() && found->second < kFirstScript) {
            bound.library.push_back(&functions[static_cast<size_t>(found->second)]);
        } else {
            bound.missing.push_back({name, 0, kAnyNumber, run_missing});
            bound.library.push_back(&bound.missing.back());
        }
    }
    for (const char* const name : code.names) bound.names.push_back(memory.names.number(name));
    for (const char* const name : code.own) bound.own.push_back(own_variables.find(memory.names.number(name)));

    now.names = bound.names.data();
    now.own = bound.own.data();
    now.library = bound.library.data();
    now.functions = bound.functions.data();
}

void Scripts::set_native(const NativeCode& code) {
    native_ = &code;
    // These have their places from the start. All others come behind them.
    globals_->values.reserve(static_cast<size_t>(code.globals.count) + 1000);
    for (const char* const name : code.globals) globals_->add(memory.names.number(name), Value::unset());
    now.globals = globals_->values.data();
}

}  // namespace beyond
