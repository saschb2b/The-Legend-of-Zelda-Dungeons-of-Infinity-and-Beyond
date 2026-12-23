#include "script/scripts.h"

#include <algorithm>

#include "script/convert.h"
#include "script/interpreter.h"

namespace beyond {

namespace {

constexpr std::string_view kScriptPrefix = "gml_Script_";
// So the compiler calls the function that fills a struct in curly braces.
constexpr std::string_view kLiteral = "___struct___";

// The name of a function as the scripts write it.
std::string_view plain_name(std::string_view name) {
    return name.substr(0, kScriptPrefix.size()) == kScriptPrefix ? name.substr(kScriptPrefix.size()) : name;
}

struct SpecialName {
    std::string_view name;
    Special special;
};
constexpr SpecialName special_names[] = {
    {"@@This@@", Special::kPushSelf},
    {"@@Other@@", Special::kPushOther},
    {"@@Global@@", Special::kPushGlobals},
    {"@@NullObject@@", Special::kPushNull},
    {"@@NewGMLArray@@", Special::kNewArray},
    {"@@NewGMLObject@@", Special::kNewStruct},
    {"method", Special::kMethod},
    {"@@try_hook@@", Special::kTryHook},
    {"@@try_unhook@@", Special::kTryUnhook},
    {"@@finish_catch@@", Special::kFinishCatch},
    {"@@throw@@", Special::kThrow},
};

Special special_of(std::string_view name) {
    for (const SpecialName& special : special_names) {
        if (special.name == name) return special.special;
    }
    return Special::kNone;
}

Value run_missing(Call& call) { return call.fail("this function is not there"); }

Value throw_value(Call& call) {
    call.scripts().fail_with(call[0]);
    return {};
}

}  // namespace

// Functions that the translator does not always turn into something better, and that need to see more than others.
struct Scripts::Inside {
    // `new` for a constructor that is only known now.
    static Value new_struct(Call& call) {
        Scripts& scripts = call.scripts();
        Routine* const routine = scripts.program_->routine_of(scripts.function_of(call[0]));
        if (!routine) return call.fail("%s is no constructor", kind_name(call[0]));
        const Ref<Struct> made = scripts.memory.make_struct(*routine->shape);
        std::vector<Value> arguments;
        for (int i = 1; i < call.count(); i++) arguments.push_back(call[i]);
        return scripts.interpreter_->run(*routine, *made, *call.self, arguments.data(), call.count() - 1, true);
    }

    // The first thing that a constructor does after it has called the one that it inherits from.
    static Value inherit(Call& call) {
        Scripts& scripts = call.scripts();
        const Routine* const parent = scripts.program_->routine_of(scripts.function_of(call[0]));
        Routine* const running = scripts.interpreter_->running();
        if (parent && running && parent != running) running->origin.parent = &parent->origin;
        return {};
    }
};

Routine* Program::routine_of(int function) {
    const size_t number = static_cast<size_t>(function - kFirstScript);
    if (function < kFirstScript || number >= game->scripts.size() || game->scripts[number].code < 0) return nullptr;
    return &routines[static_cast<size_t>(game->scripts[number].code)];
}

// --- The start -------------------------------------------------------------------------------------------------------

Scripts::Scripts(Memory& the_memory, Engine& the_engine)
    : memory(the_memory),
      engine(the_engine),
      own_variables(the_memory.names),
      globals_(the_memory.make_struct(the_memory.shapes.separate(the_memory.shapes.empty()))),
      program_(std::make_unique<Program>(memory, own_variables, *globals_)),
      interpreter_(std::make_unique<Interpreter>(*this, *program_)) {
    const Function functions[] = {
        {"@@NewGMLObject@@", 1, kAnyNumber, Inside::new_struct},
        {"@@CopyStatic@@", 1, 1, Inside::inherit},
        {"@@throw@@", 1, 1, throw_value},
    };
    add(functions);
    globals_->keeps_places = true;
}

Scripts::~Scripts() = default;

void Scripts::add(const Function* table, size_t count) {
    for (size_t n = 0; n < count; n++) {
        program_->numbers[table[n].name] = static_cast<int>(program_->functions.size());
        program_->functions.push_back(table[n]);
    }
}

void Scripts::set_instances(Instances& instances) { interpreter_->set_instances(instances); }

void Scripts::load(const Game& game) {
    Program& program = *program_;
    program.game = &game;
    program.names.clear();
    for (const Game::Variable& variable : game.variables) program.names.push_back(memory.names.number(variable.name));
    program.texts.assign(game.strings.size(), {});
    program.routines = std::vector<Routine>(game.codes.size());
    for (size_t n = 0; n < game.codes.size(); n++) {
        Routine& routine = program.routines[n];
        routine.number = static_cast<int>(n);
        routine.name = plain_name(game.codes[n].name);
        routine.shape = &memory.shapes.empty();
    }

    // A file of scripts is in the list too, often with the same name as one of its functions. The function is what counts.
    std::unordered_map<std::string_view, int> scripts;
    for (size_t n = 0; n < game.scripts.size(); n++) {
        const std::string_view name = plain_name(game.scripts[n].name);
        const int number = kFirstScript + static_cast<int>(n);
        if (name.size() != game.scripts[n].name.size()) scripts[name] = number;
        else scripts.emplace(name, number);
        Routine* const routine = program.routine_of(number);
        if (!routine || name.find(kLiteral) != name.npos) continue;
        routine->origin.name = name;
        routine->origin.function = number;
        routine->shape = &memory.shapes.empty(&routine->origin);
    }

    // Those of the library go first, because they may take the place of a script.
    const auto number_of = [&](std::string_view name, bool is_script) {
        const auto known = program.numbers.find(name);
        if (known != program.numbers.end()) return known->second;
        const auto script = scripts.find(name);
        return is_script && script != scripts.end() ? script->second : -1;
    };
    missing_.clear();
    program.called.clear();
    program.special.clear();
    for (const Game::Function& function : game.functions) {
        const std::string_view name = plain_name(function.name);
        const Special special = special_of(name);
        int number = number_of(name, name.size() != function.name.size());
        if (number < 0) {
            number = static_cast<int>(program.functions.size());
            const Function stand_in = {name.data(), 0, kAnyNumber, run_missing};
            add(&stand_in, 1);
            if (special == Special::kNone || special == Special::kMethod) missing_.push_back(name);
        }
        program.special.push_back(special);
        program.called.push_back(number);
    }
    for (const auto& [name, number] : scripts) program.numbers.emplace(name, number);
    interpreter_->start();
}

// --- Running ---------------------------------------------------------------------------------------------------------

Value Scripts::run(int code, Struct* self, Struct* other) {
    Struct& runs_for = self ? *self : *globals_;
    return interpreter_->run(program_->routines[static_cast<size_t>(code)], runs_for, other ? *other : runs_for, nullptr, 0);
}

Value Scripts::call(const Value& function, Struct* self, Struct* other, const Value* arguments, int count) {
    if (failed_) return {};
    const int number = function_of(function);
    if (number < 0) {
        fail(std::string(kind_name(function)) + " cannot be called");
        return {};
    }
    Struct* caller = self ? self : globals_.get();
    Struct* runs_for = caller;
    if (const Method* method = function.method(); method && method->self.structure()) {
        runs_for = method->self.structure();
        other = caller;
    }
    if (!other) other = caller;
    if (Routine* routine = program_->routine_of(number)) return interpreter_->run(*routine, *runs_for, *other, arguments, count);
    return interpreter_->run_function(program_->functions[static_cast<size_t>(number)], *runs_for, *other, arguments, count);
}

int Scripts::find_function(std::string_view name) const {
    const auto found = program_->numbers.find(name);
    return found != program_->numbers.end() ? found->second : -1;
}

std::string_view Scripts::function_name(int function) const {
    const size_t number = static_cast<size_t>(function);
    if (function >= 0 && number < program_->functions.size()) return program_->functions[number].name;
    const size_t script = static_cast<size_t>(function - kFirstScript);
    if (function >= kFirstScript && program_->game && script < program_->game->scripts.size()) return plain_name(program_->game->scripts[script].name);
    return {};
}

int Scripts::function_of(const Value& value) const {
    int number = -1;
    double real;
    if (const Method* method = value.method()) number = method->function;
    else if (value.is_reference() && value.reference().thing != Thing::kScript) return -1;
    else if (to_real(value, real)) number = cut_to_int32(real);
    if (number >= kFirstScript) return program_->routine_of(number) ? number : -1;
    return static_cast<size_t>(number) < program_->functions.size() ? number : -1;  // a number below 0 becomes a large one
}

// --- Errors ----------------------------------------------------------------------------------------------------------

void Scripts::clear_error() {
    failed_ = false;
    error_ = {};
}

void Scripts::fail(std::string_view message) {
    if (failed_) return;  // what follows from the first error is of no interest
    const Ref<Struct> thrown = memory.make_struct();
    const std::vector<std::string> trace = interpreter_->trace();
    const Ref<Array> lines = memory.make_array();
    for (const std::string& line : trace) lines->values.emplace_back(line);
    thrown->set("message", message);
    thrown->set("longMessage", message);
    thrown->set("script", trace.empty() ? std::string() : trace.front());
    thrown->set("stacktrace", lines);
    fail_with(thrown);
    error_.message = message;
}

void Scripts::fail_with(const Value& thrown) {
    if (failed_) return;
    failed_ = true;
    error_.trace = interpreter_->trace();
    error_.thrown = thrown;
    Struct* const structure = thrown.structure();
    const Value* const message = structure ? structure->find("message") : nullptr;
    error_.message = to_text(message ? *message : thrown);
}

// --- Variables -------------------------------------------------------------------------------------------------------

bool Scripts::read(Struct& owner, Name name, Value& value) { return interpreter_->read(owner, name, value) == Interpreter::Found::kYes; }
bool Scripts::write(Struct& owner, Name name, const Value& value) { return interpreter_->write(owner, name, value) == Interpreter::Found::kYes; }
Struct* Scripts::find_owner(const Value& value, Struct* self, Struct* other) { return interpreter_->find_owner(value, self, other); }

}  // namespace beyond
