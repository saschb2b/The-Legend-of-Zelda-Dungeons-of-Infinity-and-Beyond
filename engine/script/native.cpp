// The slower half of script/native.h: finds things by their name, reports errors, and leads to the rules that the interpreter has, too.
#include "script/native.h"

#include "core/format.h"
#include "core/log.h"
#include "script/interpreter.h"

namespace beyond {

Value NativeCall::refuse(Call& call) { return call.fail("it cannot take %d arguments", call.count()); }

namespace native {

namespace {

Rules& rules() { return *now.rules; }
Interpreter& interpreter() { return static_cast<Interpreter&>(*now.rules); }
Name name_of(const Place& at) { return now.names[at.name]; }

// Answers after an error. See Rules.
Instance& nobody() { return rules().nobody(); }
Value& nothing() { return rules().park({}); }

void remember(const Struct& owner, Place& at, int place) {
    if (place < 0 || &owner == now.global_struct) return;
    at.shape = owner.shape_number;
    at.place = static_cast<uint32_t>(place);
}

// A variable that lies in the struct or instance itself, nullptr if there is none.
Value* find_here(Struct& owner, Place& at) {
    const Name name = name_of(at);
    if (owner.is_instance && rules().own(name)) return nullptr;
    Value* const found = owner.find(name);
    if (found) remember(owner, at, static_cast<int>(found - owner.values.data()));
    return found;
}

// Also one that needs a function, or that the constructor has given to all of its structs. nullptr if there is none.
const Value* find_anywhere(Struct& owner, Place& at) {
    if (const Value* const found = find_here(owner, at)) return found;
    Value value;
    return rules().read(owner, name_of(at), value) == Rules::Found::kYes ? &rules().park(std::move(value)) : nullptr;
}

Struct* find_owner(const Value& value, Place& at) {
    Struct* const found = rules().find_owner(value, nullptr, nullptr);
    if (!found) rules().name_missing_owner(value, name_of(at));
    return found;
}

}  // namespace

// --- Errors ----------------------------------------------------------------------------------------------------------

void note_place(const char* function, const char* file, int line) {
    now.scripts->note_place(std::string(function) + " (" + file + ':' + std::to_string(line) + ')');
}

bool Recursion::give_up() { return !rules().fail("too many calls inside of each other"); }

void throw_value(const Value& value) { now.scripts->fail_with(value); }
Value take_error() { return now.scripts->take_error(); }

Value& missing_local(const char* name) {
    rules().fail("the local variable %s is not set", name);
    return nothing();
}
Value& missing_global(int place) {
    rules().fail("the variable %s is not set", std::string(now.global_struct->name(static_cast<size_t>(place))).c_str());
    return nothing();
}

const Value& expect(const Value& value, unsigned kinds, const char* place) {
    // kUnset has no letter there: it is an error where it is read.
    static constexpr unsigned kBits[] = {1, 2, 4, 0, 8, 16, 32, 64, 0, 128, 256, 512, 2048};
    const unsigned bit = value.instance() ? 1024 : kBits[static_cast<size_t>(value.kind())];
    if (!failed() && (bit & ~kinds) != 0) log_line("the compiler did not expect %s in %s: %s", kind_name(value), place, to_text(value).substr(0, 60).c_str());
    return value;
}

// --- Numbers ---------------------------------------------------------------------------------------------------------

double other_real(const Value& value) {
    double number = 0;
    if (!to_real(value, number)) rules().fail("%s is no number to calculate with", kind_name(value));
    return number;
}
int64_t other_int64(const Value& value) {
    int64_t number = 0;
    if (!to_int64(value, number)) rules().fail("%s is no number to calculate with", kind_name(value));
    return number;
}

Value calculate(Sign sign, const Value& a, const Value& b, bool small_constant) {
    Slot result(Kind::kUndefined);
    rules().calculate(sign, a, b, small_constant, result);
    return Value::adopt(result);
}
Value negate(const Value& value) {
    Slot result(Kind::kUndefined);
    rules().negate(value, result);
    return Value::adopt(result);
}
double other_quotient(double a, double b) { return number_in(calculate(Sign::kQuotient, a, b, false)); }
double other_remainder(double a, double b) { return number_in(calculate(Sign::kRemainder, a, b, false)); }

bool compare(Comparison form, const Value& a, const Value& b) { return Rules::compare(form, a, b); }

int other_case(const Value& value) {
    double number;
    bool found = true;
    if (const Text* const text = value.text()) number = leading_number(text->view(), found);
    else found = to_real(value, number);
    return found ? case_of(number) : kNoCase;
}

// --- Variables -------------------------------------------------------------------------------------------------------

const Value& find(Struct& owner, Place& at) {
    if (const Value* const found = find_anywhere(owner, at)) return *found;
    if (!failed()) rules().fail("the variable %s is not set", rules().name_of(name_of(at)).c_str());
    return undefined;
}
const Value& find(const Value& owner, Place& at) {
    Struct* const found = find_owner(owner, at);
    return found ? get(*found, at) : static_cast<const Value&>(undefined);
}

const Value& find_or_undefined(Struct& owner, Place& at) {
    const Value* const found = find_anywhere(owner, at);
    return found ? *found : static_cast<const Value&>(undefined);
}
const Value& find_or_undefined(const Value& owner, Place& at) {
    if (Struct* const found = rules().find_owner(owner, nullptr, nullptr)) return find_or_undefined(*found, at);
    if (owner.is_undefined()) rules().fail("undefined has no variable %s", rules().name_of(name_of(at)).c_str());
    return undefined;
}

Value& find_to_change(Struct& owner, Place& at) {
    if (Value* const found = find_here(owner, at)) return *found;
    // One that the constructor has given to all of its structs: this struct gets its own.
    const Value inherited = find(owner, at);
    if (failed()) return nothing();
    int place = 0;
    if (!rules().write_or_fail(owner, name_of(at), inherited, place) || place < 0) return nothing();
    return owner.values[static_cast<size_t>(place)];
}
Value& find_to_change(const Value& owner, Place& at) {
    Struct* const found = find_owner(owner, at);
    return found ? change(*found, at) : nothing();
}

Value& find_or_make(Struct& owner, Place& at) {
    if (Value* const found = find_here(owner, at)) return *found;
    if (failed()) return nothing();
    int place = 0;
    if (!rules().write_or_fail(owner, name_of(at), Value(), place)) return nothing();
    // The global struct says no place, so it is looked for again.
    Value* const made = find_here(owner, at);
    return made ? *made : nothing();
}
Value& find_or_make(const Value& owner, Place& at) {
    Struct* const found = find_owner(owner, at);
    return found ? make(*found, at) : nothing();
}

void set_other(Struct& owner, Place& at, Value value) {
    int place = -1;
    if (!failed() && rules().write_or_fail(owner, name_of(at), std::move(value), place)) remember(owner, at, place);
}
void set_other(const Value& owner, Place& at, Value value) {
    if (failed()) return;
    std::vector<Instance*> all;
    if (rules().find_all(owner, all)) {
        if (all.empty()) rules().name_missing_owner(owner, name_of(at));
        for (Instance* const instance : all) set(*instance, at, value);
    } else if (Struct* const found = find_owner(owner, at)) {
        set(*found, at, std::move(value));
    }
}

Value& static_variable(int function, int place) { return now.functions[function]->origin.statics->values[static_cast<size_t>(place)]; }
bool is_first_call(int function) { return !std::exchange(now.functions[function]->statics_done, true); }

void put(Value& variable, Value result) {
    if (!failed()) variable = std::move(result);
}

Value step(Value& variable, int by, bool gives_new) {
    if (failed()) return {};
    const Value before = variable;
    put(variable, add(before, by));
    return gives_new ? variable : before;
}

// --- Owners ----------------------------------------------------------------------------------------------------------

Instance& other_first(int object) {
    if (Instance* const found = rules().first_of(object)) return *found;
    rules().name_missing_owner(Value::reference(Thing::kObject, object), kNoName);
    return nobody();
}
Struct& other_owner(const Value& value) {
    if (Struct* const found = rules().find_owner(value, nullptr, nullptr)) return *found;
    rules().name_missing_owner(value, kNoName);
    return nobody();
}
Instance& other_instance(const Value& value) {
    Struct& found = other_owner(value);
    if (found.is_instance) return static_cast<Instance&>(found);
    rules().fail("a struct is no instance");
    return nobody();
}

With::With(const Value& whom) : first_(rules().present.size()), last_(first_) {
    std::vector<Struct*>& present = rules().present;
    if (failed() || !rules().find_for_with(whom, nullptr, nullptr, present)) present.resize(first_);
    last_ = present.size();
    for (size_t n = first_; n < last_; n++) present[n]->references++;
    if (now.moments) hero_ = now.moments->now();
}
With::With(Struct& one) : With(Value(&one)) {}
Struct& With::at(size_t place) {
    Struct& one = *rules().present[place];
    if (now.moments) now.moments->enter(one);
    return one;
}
void With::release() {
    std::vector<Struct*>& present = rules().present;
    bool was_another = false;
    while (present.size() > first_) {
        Struct* const last = present.back();
        present.pop_back();
        was_another = was_another || (last->is_instance && static_cast<Instance*>(last)->bearer >= 0);
        count_down(slot_of(last));
    }
    if (was_another && now.moments && hero_ >= 0) now.moments->turn_to(hero_);
}

// --- GameMaker's own variables ---------------------------------------------------------------------------------------

namespace {

Value read_or_fail(int variable, Struct& owner, const Value* index) {
    Value value;
    const OwnVariable& own = *now.own[variable];
    if (rules().read_own(own, owner, index, value) == Rules::Found::kNo) rules().fail("%s cannot be read here", own.name.data());
    return value;
}
void write_or_fail(int variable, Struct& owner, const Value* index, const Value& value) {
    const OwnVariable& own = *now.own[variable];
    if (!failed() && rules().write_own(own, owner, value, index) == Rules::Found::kNo) rules().fail("%s cannot be changed", own.name.data());
}

}  // namespace

Value read_own(int variable, Struct& owner) { return read_or_fail(variable, owner, nullptr); }
Value read_own(int variable, Struct& owner, Place& at) { return owner.is_instance ? read_own(variable, owner) : get(owner, at); }
Value read_own(int variable, const Value& whom, Place& at) {
    Struct* const found = find_owner(whom, at);
    return found ? read_own(variable, *found, at) : Value();
}
void write_own(int variable, Struct& owner, const Value& value) { write_or_fail(variable, owner, nullptr, value); }
void write_own(int variable, Struct& owner, Place& at, const Value& value) {
    if (owner.is_instance) write_own(variable, owner, value);
    else set(owner, at, value);
}
void write_own(int variable, const Value& whom, Place& at, const Value& value) {
    if (Struct* const found = whom.structure()) write_own(variable, *found, at, value);
    else set(whom, at, value);
}
void write_own(int variable, Asset object, const Value& value) {
    std::vector<Instance*> all;
    if (!failed() && rules().find_all(object, all) && all.empty()) rules().name_missing_owner(object, kNoName);
    for (Instance* const instance : all) write_own(variable, *instance, value);
}

static Name name_of_own(int variable) { return now.memory->names.number(now.own[variable]->name); }
Value own_element(int variable, Struct& owner, const Value& index) {
    Value value;
    if (!failed()) rules().read_own_element(owner, name_of_own(variable), index, value);
    return value;
}
Value own_element(int variable, const Value& whom, const Value& index) { return own_element(variable, owner(whom), index); }
void set_own_element(int variable, Struct& owner, const Value& index, const Value& value) {
    if (!failed()) rules().write_own_element(owner, name_of_own(variable), index, value);
}
void set_own_element(int variable, const Value& whom, const Value& index, const Value& value) {
    std::vector<Instance*> all;
    if (failed()) return;
    if (!rules().find_all(whom, all)) return set_own_element(variable, owner(whom), index, value);
    if (all.empty()) rules().name_missing_owner(whom, name_of_own(variable));
    for (Instance* const instance : all) set_own_element(variable, *instance, index, value);
}

Value engine_value(int variable) { return read_or_fail(variable, *now.global_struct, nullptr); }
Value engine_value(int variable, const Value& index) { return read_or_fail(variable, *now.global_struct, &index); }
void set_engine_value(int variable, const Value& value) { write_or_fail(variable, *now.global_struct, nullptr, value); }
void set_engine_value(int variable, const Value& index, const Value& value) { write_or_fail(variable, *now.global_struct, &index, value); }

// --- Arrays ----------------------------------------------------------------------------------------------------------

const Value& other_element(const Value& whom, const Value& index) {
    size_t place = 0;
    if (failed() || !rules().find_index(index, place)) return undefined;
    const Array* const array = whom.array();
    if (!array) rules().fail("%s is no array", kind_name(whom));
    else if (rules().check_index(*array, place)) return array->values[place];
    return undefined;
}
Array& other_array(Value& variable) {
    Array* const array = failed() ? nullptr : rules().array_in(variable);
    return array ? *array : rules().nothing();
}
Value& other_element_to_set(Array& array, const Value& index) {
    size_t place = 0;
    return !failed() && rules().find_index(index, place) ? array.grow_to(place) : nothing();
}

Value make_list() { return now.memory->make_array(); }
Value make_list(std::initializer_list<Value> values) {
    if (failed()) return {};
    Ref<Array> array = now.memory->make_array();
    array->values = values;
    return array;
}
Value list_of_numbers(std::initializer_list<double> numbers) {
    Ref<Array> array = now.memory->make_array();
    array->values.assign(numbers.begin(), numbers.end());
    return array;
}

// --- Functions -------------------------------------------------------------------------------------------------------

const Value& Given::operator[](double i) const {
    const int place = whole(i);
    if (place >= 0 && place < count_) return at(place);
    if (!failed()) rules().fail("there is no argument %d", place);
    return undefined;
}

Value run_value(Struct& self, const Value& function, std::initializer_list<Value> arguments) {
    if (failed()) return {};
    return interpreter().run_value(function, self, self, self, arguments.begin(), static_cast<int>(arguments.size()));
}
Value run_member(Struct& self, Struct& on, Place& at, std::initializer_list<Value> arguments) {
    const Value function = get(on, at);  // a copy, because the function may change the variable
    if (failed()) return {};
    return interpreter().run_value(function, on, self, self, arguments.begin(), static_cast<int>(arguments.size()));
}
Value run_member(Struct& self, const Value& on, Place& at, std::initializer_list<Value> arguments) {
    if (failed()) return {};
    Struct* const found = find_owner(on, at);
    return found ? run_member(self, *found, at, arguments) : Value();
}
Value run_global(Struct& self, Global global, std::initializer_list<Value> arguments) {
    const Value function = get(global);
    if (failed()) return {};
    return interpreter().run_value(function, *now.global_struct, self, self, arguments.begin(), static_cast<int>(arguments.size()));
}
Value run_foreign(int function, Struct& self, Struct& other, std::initializer_list<Value> arguments) {
    if (failed()) return {};
    return interpreter().run(*now.functions[function], self, other, arguments.begin(), static_cast<int>(arguments.size()));
}
Value run_constructor(Struct& self, const Value& constructor, std::initializer_list<Value> arguments) {
    if (failed()) return {};
    return interpreter().construct(constructor, self, arguments.begin(), static_cast<int>(arguments.size()));
}

Value function(int number) { return Value::reference(Thing::kScript, now.functions[number]->origin.function); }
Value library_function(int number) { return Value::reference(Thing::kScript, now.scripts->find_function(now.library[number]->name)); }
Value method(int number, Struct& self) { return now.memory->make_method(&self, now.functions[number]->origin.function); }
Value method(int number) { return now.memory->make_method(Value(), now.functions[number]->origin.function); }
Ref<Struct> make_struct(int constructor) { return now.memory->make_struct(*now.functions[constructor]->shape); }

Shape& shape_of(const uint32_t* names, int count) {
    Shape* shape = &now.memory->shapes.empty();
    for (int n = 0; n < count; n++) shape = &now.memory->shapes.add(*shape, now.names[names[n]]);
    return *shape;
}
Value empty_struct() { return now.memory->make_struct(); }

Instance& self_of(Call& call) {
    if (Instance* const instance = call.instance()) return *instance;
    call.fail("only instances can call this");
    return nobody();
}
Instance& other_of(Call& call) {
    if (call.other->is_instance) return static_cast<Instance&>(*call.other);
    call.fail("only instances can call this");
    return nobody();
}

}  // namespace native
}  // namespace beyond
