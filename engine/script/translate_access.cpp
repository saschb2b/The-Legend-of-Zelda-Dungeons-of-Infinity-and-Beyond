// The part of the translator for variables, arrays and calls.
#include <algorithm>
#include <cmath>
#include <string>

#include "script/convert.h"
#include "script/scripts.h"
#include "script/translate.h"

namespace beyond {

namespace {

// "argument3" is argument 3. -1 for other names.
int argument_number(std::string_view name) {
    constexpr std::string_view kStart = "argument";
    if (name.size() <= kStart.size() || name.size() > kStart.size() + 2 || name.substr(0, kStart.size()) != kStart) return -1;
    int number = 0;
    for (const char digit : name.substr(kStart.size())) {
        if (digit < '0' || digit > '9') return -1;
        number = number * 10 + digit - '0';
    }
    return number;
}

Slot real_slot(double number) {
    Slot slot = slot_of(Kind::kReal);
    slot.real = number;
    return slot;
}

}  // namespace

const Game::Variable& Translator::variable(int number) const { return program_.game->variables[static_cast<size_t>(number)]; }

// Whether a variable is one of GameMaker's own, as long as it belongs to an instance.
bool Translator::is_own(int number) const { return variable(number).id == -6 && variable(number).scope == kScopeSelf; }

bool Translator::is_plain_float(int number, bool to_write) const {
    const OwnVariable* own = is_own(number) ? program_.own_variables.find(program_.names[static_cast<size_t>(number)]) : nullptr;
    return own && own->field == Field::kFloat && own->length == 0 && (to_write ? own->can_write : !own->read);
}

// The number of the object that a constant stands for, -1 for anything else.
int Translator::object_of(const Entry& entry) const {
    double number = -1;
    if (entry.where != Entry::kConstant || !to_real(as_value(entry.constant), number)) return -1;
    if (entry.constant.kind == Kind::kReference && entry.constant.reference.thing != Thing::kObject) return -1;
    return number >= 0 && number < static_cast<double>(program_.game->objects.size()) ? static_cast<int>(number) : -1;
}

// --- Variables -------------------------------------------------------------------------------------------------------

// Takes the owner that stands on the stack as a number, or the value below it that the number -9 stands for.
Translator::Entry Translator::pop_owner() {
    Entry owner = pop();
    if (owner.where != Entry::kConstant || !owner.constant.holds_real()) {
        fail("an owner that is only known while running");
        return owner;
    }
    switch (static_cast<int>(owner.constant.real)) {
        case kScopeStack: return pop();
        case kScopeSelf:
        case kScopeOwn: owner.where = Entry::kInSelf; break;
        case kScopeOther: owner.where = Entry::kInOther; break;
        case kScopeGlobal: owner.where = Entry::kInGlobals; break;
        default: break;
    }
    return owner;
}

// Names that stand for a value which never changes, or that the frame of the call holds.
bool Translator::push_known_name(std::string_view name) {
    if (name == "undefined") push_constant('v', slot_of(Kind::kUndefined));
    else if (name == "infinity") push_constant('v', real_slot(INFINITY));
    else if (name == "NaN") push_constant('v', real_slot(NAN));
    else if (name == "pi") push_constant('v', real_slot(3.14159265358979323846));
    else if (name == "argument_count") {
        const int place = take_register();
        emit(Op::kArgumentCount, place);
        push_temporary(place, 'v', false);
    } else if (argument_number(name) >= 0) {
        push_local(argument(argument_number(name)));
    } else {
        return false;
    }
    return true;
}

Translator::Entry Translator::entry_of_local(int local) {
    Entry entry;
    entry.where = Entry::kLocal;
    entry.place = static_cast<int16_t>(local);
    return entry;
}

void Translator::push_local(int local) {
    if (!(knowledge(local) & kSet)) {
        emit(Op::kCheckSet, place_of(local));
        knowledge(local) |= kSet;
    }
    push(entry_of_local(local));
}

// Puts what a load has brought on the stack.
void Translator::push_loaded(int place, int load, bool counted) {
    if (counted) flag(load, Note::kCounted);
    push_temporary(place, 'v', counted, counted ? -1 : load);
}

// Whether nobody else holds a value from which something is about to be loaded. Then it can only go after the load.
bool Translator::is_last_owner(const Entry& entry) {
    return entry.where == Entry::kTemporary && temporary(entry.place).uses == 1 && temporary(entry.place).owned;
}

// With `keeps_owner` the owner stays where it is until the caller releases it.
void Translator::load_member(Entry& owner, int number, bool keeps_owner) {
    if (owner.where == Entry::kInGlobals) {
        load_global(number);
        return;
    }
    const bool own = is_own(number), is_float = is_plain_float(number, false);
    const int object = object_of(owner);
    const int b = owner.where == Entry::kInSelf ? 0 : object >= 0 ? object : read(owner);
    const bool goes = !keeps_owner && is_last_owner(owner);
    const bool counted = goes || is_kept(false);
    if (!goes && !keeps_owner) drop(owner);

    Op op;
    if (owner.where == Entry::kInSelf) op = is_float ? Op::kGetSelfFloat : own ? Op::kGetSelfOwn : counted ? Op::kGetSelf : Op::kLendFromSelf;
    else if (object >= 0) op = is_float ? Op::kGetObjectFloat : own ? Op::kGetObjectOwn : counted ? Op::kGetObject : Op::kLendObject;
    else op = is_float ? Op::kGetMemberFloat : own ? Op::kGetMemberOwn : counted ? Op::kGetMember : Op::kLendMember;
    const int place = take_register();
    emit_name(op, place, b, number);
    push_loaded(place, static_cast<int>(routine_.instructions.size()) - 1, counted);
    if (goes) release(owner);
}

void Translator::store_member(Entry owner, int number, Entry value) {
    if (owner.where == Entry::kInGlobals) {
        const int from = own(value);
        temporary(from) = {};
        emit_name(Op::kSetGlobal, from, 0, number);
        last().more.number = global_place(number);
        return;
    }
    const bool own_name = is_own(number), is_float = is_plain_float(number, true);
    cut(value);
    if (!own_name) own(value);
    const int a = read(value);
    const int b = owner.where == Entry::kInSelf ? 0 : read(owner);
    const bool used_up = drop(value);
    Op op;
    if (owner.where == Entry::kInSelf) op = is_float ? Op::kSetSelfFloat : own_name ? Op::kSetSelfOwn : Op::kSetSelf;
    else op = is_float ? Op::kSetMemberFloat : own_name ? Op::kSetMemberOwn : Op::kSetMember;
    emit_name(op, a, b, number);
    if (used_up) flag(static_cast<int>(routine_.instructions.size()) - 1, Note::kUsesUpFirst);
    release(owner);
}

// Global variables have a fixed place, which they get here if they did not have one yet.
int Translator::global_place(int number) {
    const Name name = program_.names[static_cast<size_t>(number)];
    if (program_.globals.shape->find(name) < 0) program_.globals.add(name, Value::unset());
    return program_.globals.shape->find(name);
}

void Translator::load_global(int number) {
    const bool counted = is_kept(false);
    const int place = take_register();
    const int load = emit(counted ? Op::kGetGlobal : Op::kLendGlobal, place);
    last().more.number = global_place(number);
    push_loaded(place, load, counted);
}

int Translator::static_place(int number) const { return routine_.origin.statics->shape->find(program_.names[static_cast<size_t>(number)]); }

void Translator::load_static(int number) {
    const bool counted = is_kept(false);
    const int place = take_register();
    const int load = emit(counted ? Op::kGetStatic : Op::kLendStatic, place);
    last().more.number = static_place(number);
    push_loaded(place, load, counted);
}

// The array that lies in a variable, for reading or writing one of its elements. If there is none in it, writing puts one
// there. For that the owner must still be in its register, so the caller releases it afterwards.
Translator::Entry Translator::array_in(const Original& original, Entry& owner, bool to_write) {
    const int scope = owner.where == Entry::kConstant ? static_cast<int>(owner.constant.real) : kScopeStack;
    if (scope == kScopeLocal) return entry_of_local(local(original.variable));
    if (scope == kScopeArgument) return entry_of_local(argument(argument_number(variable(original.variable).name)));
    if (scope == kScopeStatic) load_static(original.variable);
    else load_member(owner, original.variable, to_write);
    return pop();
}

void Translator::push_variable(const Original& original) {
    if (original.form == Form::kNormal) {
        Entry owner;
        switch (original.number) {
            case kScopeLocal: push_local(local(original.variable)); return;
            case kScopeArgument:
            case kScopeSelf:
            case kScopeOwn:
                if ((is_own(original.variable) || original.number != kScopeSelf) && push_known_name(variable(original.variable).name)) return;
                owner.where = Entry::kInSelf;
                break;
            case kScopeOther: owner.where = Entry::kInOther; break;
            case kScopeGlobal: owner.where = Entry::kInGlobals; break;
            case kScopeStatic: load_static(original.variable); return;
            case kScopeStack: owner = pop(); break;
            default: owner.constant = real_slot(original.number);
        }
        load_member(owner, original.variable, false);
        // Such as `room`, which is the same everywhere, also in a struct that has a variable with this name.
        if (original.code == Code::kPushOwn && last().run == static_cast<int32_t>(Op::kGetSelfOwn)) last().b = 1;
        return;
    }
    if (original.form == Form::kStackTop) {
        Entry owner = pop_owner();
        load_member(owner, original.variable, false);
        return;
    }

    Entry index = pop();
    Entry owner = pop_owner();
    if (is_argument_array(original, owner)) {
        push(argument_element(index));
        return;
    }
    if (is_own_element(original, owner)) {
        own_element(owner, original.variable, index, nullptr);
        return;
    }
    // What the index needs comes first, so that nothing stands between the loads of the array and of its element.
    const bool to_write = original.form == Form::kArrayWrite;
    if (index.where != Entry::kConstant || to_write) read(index);
    const Entry array = array_in(original, owner, to_write);
    if (!to_write) {
        read_element(array, index);
        return;
    }
    inner_array(array, index);
    release(owner);
}

void Translator::pop_variable(const Original& original) {
    if (original.form == Form::kNormal) {
        Entry value = pop();
        if (original.b == 'b') be_bool(value);
        Entry owner;
        switch (original.number) {
            case kScopeLocal: store_local(local(original.variable), value); return;
            case kScopeArgument: store_local(argument(argument_number(variable(original.variable).name)), value); return;
            case kScopeSelf:
            case kScopeOwn: owner.where = Entry::kInSelf; break;
            case kScopeOther: owner.where = Entry::kInOther; break;
            case kScopeGlobal: owner.where = Entry::kInGlobals; break;
            case kScopeStatic: {
                Entry owned = value;
                const int from = own(owned);
                temporary(from) = {};
                emit(Op::kSetStatic, from);
                last().more.number = static_place(original.variable);
                return;
            }
            default: owner.constant = real_slot(original.number);
        }
        store_member(owner, original.variable, value);
        return;
    }

    // `pop.i` ends a compound assignment: the value lies above its place, otherwise below.
    const bool value_first = original.a == 'i';
    Entry value;
    const auto pop_value = [&] {
        value = pop();
        if (original.b == 'b') be_bool(value);
    };
    if (value_first) pop_value();
    if (original.form == Form::kStackTop) {
        const Entry owner = pop_owner();
        if (!value_first) pop_value();
        // The function of a struct literal is put into a global variable that nobody ever reads.
        constexpr std::string_view kLiteral = "___struct___";
        if (owner.where == Entry::kInGlobals && value.where == Entry::kConstant && variable(original.variable).name.substr(0, kLiteral.size()) == kLiteral) return;
        store_member(owner, original.variable, value);
        return;
    }
    Entry index = pop();
    Entry owner = pop_owner();
    if (!value_first) pop_value();
    if (is_argument_array(original, owner)) {
        if (is_plain_index(index)) store_local(argument(cut_to_int32(index.constant.real)), value);
        else fail("writing argument[n] where n is no constant");  // no game does it
        return;
    }
    if (is_own_element(original, owner)) {
        own_element(owner, original.variable, index, &value);
        return;
    }
    own(value);
    if (!is_plain_index(index)) read(index);
    write_element(array_in(original, owner, true), index, value);
    release(owner);
}

// --- Elements of arrays ----------------------------------------------------------------------------------------------

// Whether an index can stand in the instruction itself.
bool Translator::is_plain_index(const Entry& index) {
    return index.where == Entry::kConstant && index.constant.holds_real() && index.constant.real > -1 && index.constant.real < 1e9;
}

bool Translator::is_argument_array(const Original& original, const Entry& owner) const {
    return owner.where == Entry::kConstant && owner.constant.real == kScopeArgument && variable(original.variable).name == "argument";
}

bool Translator::is_own_element(const Original& original, const Entry& owner) const {
    return is_own(original.variable) && !(owner.where == Entry::kConstant && owner.constant.real == kScopeArgument);
}

// argument[n]
Translator::Entry Translator::argument_element(Entry index) {
    if (is_plain_index(index)) {
        push_local(argument(cut_to_int32(index.constant.real)));
        return pop();
    }
    const int b = read(index);
    const bool used_up = drop(index);
    const int place = take_register();
    const int instruction = emit(Op::kGetArgument, place, b);
    if (used_up) flag(instruction, Note::kUsesUpSecond);
    push_temporary(place, 'v', true);
    return pop();
}

// An element of `alarm`, `view_camera` and the like. Writes it if there is a value.
void Translator::own_element(Entry owner, int number, Entry index, Entry* value) {
    const bool on_self = owner.where == Entry::kInSelf;
    const int b = on_self ? 0 : read(owner);
    const int c = read(index);
    const int from = value ? read(*value) : 0;
    const uint8_t flags = static_cast<uint8_t>((value && drop(*value) ? Note::kUsesUpFirst : 0) | (drop(index) ? Note::kUsesUpSecond : 0));
    const bool goes = is_last_owner(owner);
    const bool counted = goes || is_kept(false);
    if (!goes) drop(owner);
    const int place = value ? from : take_register();
    const int instruction = emit(value ? (on_self ? Op::kSetSelfOwnElement : Op::kSetMemberOwnElement) : (on_self ? Op::kGetSelfOwnElement : Op::kGetMemberOwnElement), place, b);
    last().more = {static_cast<int16_t>(c), 0, static_cast<int32_t>(program_.names[static_cast<size_t>(number)])};
    flag(instruction, flags);
    if (!value) push_loaded(place, instruction, counted);
    if (goes) release(owner);
}

void Translator::read_element(Entry array, Entry index) {
    const bool plain = is_plain_index(index);
    const int b = read(array);
    const int c = plain ? 0 : read(index);
    const bool index_used_up = drop(index);
    const bool goes = is_last_owner(array);
    const bool counted = goes || is_kept(true);
    if (!goes) drop(array);
    const int place = take_register();
    const int load = emit(plain ? (counted ? Op::kGetElementAt : Op::kLendElementAt) : (counted ? Op::kGetElement : Op::kLendElement), place, b);
    last().more = {static_cast<int16_t>(c), 0, plain ? cut_to_int32(index.constant.real) : 0};
    if (index_used_up) flag(load, Note::kUsesUpSecond);
    push_loaded(place, load, counted);
    if (goes) release(array);
}

// The array in an element, which is made if there is none, because something is about to be written into it.
void Translator::inner_array(Entry array, Entry index) {
    const int c = read(index);
    const int b = read(array);
    const bool index_used_up = drop(index);
    const bool goes = is_last_owner(array);
    if (!goes) drop(array);
    const int place = take_register();
    const int load = emit(Op::kGetInner, place, b);
    last().more.c = static_cast<int16_t>(c);
    if (index_used_up) flag(load, Note::kUsesUpSecond);
    push_loaded(place, load, true);
    if (goes) release(array);
    array_may_be_new(array);
}

void Translator::write_element(Entry array, Entry index, Entry value) {
    const int from = own(value);
    const bool plain = is_plain_index(index);
    const int c = plain ? 0 : read(index);
    const int b = read(array);
    temporary(from) = {};
    const bool index_used_up = drop(index);
    const int instruction = emit(plain ? Op::kSetElementAt : Op::kSetElement, from, b);
    last().more = {static_cast<int16_t>(c), 0, plain ? cut_to_int32(index.constant.real) : 0};
    if (index_used_up) flag(instruction, Note::kUsesUpSecond);
    release(array);
    array_may_be_new(array);
}

// Writing into a local variable that holds no array yet puts one there.
void Translator::array_may_be_new(const Entry& array) {
    if (array.where == Entry::kLocal) know(array.place, true);
}

// --- Calls -----------------------------------------------------------------------------------------------------------

// Brings the topmost entries of the stack into a row of registers with nothing of value above it, takes them from the stack
// and gives the register behind them. The first argument is the last one in the row.
//
// A function that asks for `owned` lets go of its arguments only where a bit is set, bit 0 for the first one.
int Translator::place_arguments(int count, uint16_t* owned) {
    if (static_cast<size_t>(count) > state_.stack.size()) {
        fail("too few values for a call");
        return first_temporary_;
    }
    const size_t first = state_.stack.size() - static_cast<size_t>(count);
    const auto is_at = [&](int n, int place) {
        const Entry& entry = state_.stack[first + static_cast<size_t>(n)];
        return entry.where == Entry::kTemporary && !entry.uncut && entry.place == place && temporary(place).uses == 1;
    };
    const auto fits = [&](int low) {
        if (low < first_temporary_) return false;
        for (int place = low; place < above_all(); place++) {
            if (temporary(place).uses == 0 || (place - low < count && is_at(place - low, place)) || leaving_.count(place) > 0) continue;
            return false;
        }
        for (const int place : leaving_) {
            if (place >= low && place < low + count) return false;
        }
        return true;
    };
    int low = home(first);
    for (int n = 0; n < count; n++) {
        const Entry& entry = state_.stack[first + static_cast<size_t>(n)];
        if (entry.where != Entry::kTemporary || !is_at(n, entry.place)) continue;
        low = entry.place - n;
        break;
    }
    if (!fits(low)) low = above_all();
    if (owned) *owned = count > Call::kMostLent ? Call::kOwnsAll : 0;
    for (int n = 0; n < count; n++) {
        Entry& entry = state_.stack[first + static_cast<size_t>(n)];
        if (!owned || count > Call::kMostLent) own(entry, low + n);
        else if (pass(entry, low + n)) *owned = static_cast<uint16_t>(*owned | 1 << (count - 1 - n));
    }
    for (int n = 0; n < count; n++) temporary(low + n) = {};
    state_.stack.resize(first);
    registers_ = std::max(registers_, low + count);
    return low + count;
}

void Translator::finish_call(Op op, int base, int count, int number) {
    const int place = take_register();
    emit(op, place, base);
    last().more = {static_cast<int16_t>(count), 0, number};
    push_temporary(place, 'v', true);
}

void Translator::call_function(int function, int count) {
    if (const Routine* routine = program_.routine_of(function)) {
        finish_call(Op::kCallScript, place_arguments(count), count, routine->number);
        return;
    }
    const Function& called = program_.functions[static_cast<size_t>(function)];
    if (count < called.least || count > called.most) {
        emit_failure(std::string(called.name) + " cannot take " + std::to_string(count) + " arguments");
    }
    uint16_t owned = 0;
    const int base = place_arguments(count, &owned);
    finish_call(Op::kCallFunction, base, count, function);
    last().more.d = static_cast<int16_t>(owned);
}

bool Translator::call(const Original& original) {
    const size_t number = static_cast<size_t>(original.function);
    const Special special = program_.special[number];
    if (special_call(special, original.count())) return true;
    call_function(program_.called[number], original.count());
    if (special != Special::kThrow) return true;
    emit(Op::kReturnNothing);  // it never comes here, but every path has an end
    return false;
}

// True if the call became something else than a call.
bool Translator::special_call(Special special, int count) {
    const auto entry_at = [&](size_t from_top) -> const Entry& { return state_.stack[state_.stack.size() - 1 - from_top]; };
    const auto is_function = [](const Entry& entry) {
        return entry.where == Entry::kConstant && entry.constant.kind == Kind::kReference && entry.constant.reference.thing == Thing::kScript;
    };
    Entry entry;
    switch (special) {
        case Special::kPushSelf: entry.where = Entry::kInSelf, push(entry); return true;
        case Special::kPushOther: entry.where = Entry::kInOther, push(entry); return true;
        case Special::kPushGlobals: entry.where = Entry::kInGlobals, push(entry); return true;
        case Special::kPushNull: push_constant('v', slot_of(Kind::kPointer)); return true;
        case Special::kNewArray: {
            const int base = place_arguments(count);
            const int place = take_register();
            emit(Op::kMakeArray, place, base);
            last().more.number = count;
            push_temporary(place, 'v', true);
            return true;
        }
        case Special::kMethod: {
            if (count != 2 || state_.stack.size() < 2 || !is_function(entry_at(1))) return false;
            const Entry& self = entry_at(0);
            const Entry function = entry_at(1);
            const bool is_real = self.where == Entry::kConstant && self.constant.kind == Kind::kReal;
            const bool for_self = self.where == Entry::kInSelf || (is_real && self.constant.real == kScopeSelf);
            const bool for_nobody = is_real && self.constant.real == kScopeStatic;
            const bool is_constructor = self.where == Entry::kConstant && self.constant.kind == Kind::kPointer;
            if (!for_self && !for_nobody && !is_constructor) return false;
            state_.stack.resize(state_.stack.size() - 2);
            if (is_constructor) {
                push(function);
                return true;
            }
            const int place = take_register();
            emit(Op::kMakeMethod, place, for_self ? 0 : 1);
            last().more.number = function.constant.reference.number;
            push_temporary(place, 'v', true);
            return true;
        }
        case Special::kNewStruct: {
            if (count < 1 || state_.stack.empty() || !is_function(entry_at(0))) return false;
            const Routine* routine = program_.routine_of(entry_at(0).constant.reference.number);
            if (!routine) return false;
            pop();
            finish_call(Op::kNew, place_arguments(count - 1), count - 1, routine->number);
            return true;
        }
        case Special::kTryHook: {
            const Entry catch_block = pop();
            pop();  // the end of the whole, which `b` reaches by itself
            if (!(catch_block.constant.holds_real() && catch_block.constant.real >= 0 && catch_block.constant.real < code_.size)) {
                fail("a try without a catch");  // nobody knows how GameMaker marks that
                return true;
            }
            // What lies below must still be there when an error comes, whatever has happened to the variables until then.
            for (size_t depth = 0; depth < state_.stack.size(); depth++) {
                if (state_.stack[depth].where == Entry::kLocal || state_.stack[depth].where == Entry::kTemporary) own(state_.stack[depth]);
            }
            state_.tries++;
            const State before = state_;
            const uint32_t target = static_cast<uint32_t>(catch_block.constant.real);
            const int place = above_all();
            const int start = emit(Op::kTryStart, place);
            jump_from(start, target);
            push_temporary(place, 'v', true);
            for (size_t n = 0; n < state_.locals.size(); n++) {
                if (counted_locals_[n]) state_.locals[n] |= kMayBeCounted;
            }
            for (uint8_t& known : state_.arguments) known |= kMayBeCounted;
            merge(target);
            if (place != home(state_.stack.size() - 1) || !is_settled(target)) fail("a try block with a mixed up stack");
            state_ = before;
            push_constant('v', slot_of(Kind::kUndefined));
            return true;
        }
        case Special::kTryUnhook:
            emit(Op::kTryEnd);
            state_.tries--;
            push_constant('v', slot_of(Kind::kUndefined));
            return true;
        case Special::kFinishCatch: push_constant('v', slot_of(Kind::kUndefined)); return true;
        case Special::kNone:
        case Special::kThrow: return false;
    }
    return false;
}

// The function lies on top of the stack, below it the struct that it is called on, below that the arguments.
void Translator::call_value(int count) {
    Entry function = pop(), self = pop();
    if (function.where == Entry::kConstant && function.constant.kind == Kind::kReference && self.where == Entry::kInSelf) {
        call_function(function.constant.reference.number, count);
        return;
    }
    const bool on_self = self.where == Entry::kInSelf;
    const int c = read(function), d = on_self ? 0 : read(self);
    // Both are used up at the very start of the call, so they may lie where the called function gets its registers.
    leaving_.clear();
    for (const Entry* entry : {&function, &self}) {
        if (entry->where == Entry::kTemporary && temporary(entry->place).uses == 1) leaving_.insert(entry->place);
    }
    const int base = place_arguments(count);
    leaving_.clear();
    const uint8_t flags = static_cast<uint8_t>((drop(function) ? Note::kUsesUpFirst : 0) | (drop(self) ? Note::kUsesUpSecond : 0));
    const int place = take_register();
    const int instruction = emit(on_self ? Op::kCallValueSelf : Op::kCallValue, place, base);
    last().more = {static_cast<int16_t>(c), static_cast<int16_t>(d), count};
    flag(instruction, flags);
    push_temporary(place, 'v', true);
}

}  // namespace beyond
