// The part of the translator that knows what stands on GameMaker's stack and in which registers it is.
#include <algorithm>

#include "script/translate.h"

namespace beyond {

namespace {

// Loads that count what they load, for those that only lend it. The others count when their note says so.
Op counting(Op op) {
    switch (op) {
        case Op::kLendText: return Op::kLoadText;
        case Op::kLendFromSelf: return Op::kGetSelf;
        case Op::kLendMember: return Op::kGetMember;
        case Op::kLendObject: return Op::kGetObject;
        case Op::kLendGlobal: return Op::kGetGlobal;
        case Op::kLendStatic: return Op::kGetStatic;
        case Op::kLendElement: return Op::kGetElement;
        case Op::kLendElementAt: return Op::kGetElementAt;
        case Op::kGetSelfFloat:
        case Op::kGetMemberFloat:
        case Op::kGetObjectFloat:
        case Op::kGetSelfOwn:
        case Op::kGetMemberOwn:
        case Op::kGetObjectOwn:
        case Op::kGetSelfOwnElement:
        case Op::kGetMemberOwnElement: return op;
        default: return Op::kCount;
    }
}

// One instruction of GameMaker can load an array from a variable and then its element.
bool is_element(Op op) { return op >= Op::kGetElement && op <= Op::kLendElementAt; }

// Whether something that was lent before the instruction could be gone after it. Not if it only reads: also the functions of the library
// that read one of GameMaker's own variables change nothing.
bool can_free(Op op) {
    return op == Op::kReplace || op == Op::kRelease || (op >= Op::kSetSelf && op <= Op::kSetStatic) ||
           op == Op::kGetInner || op == Op::kSetElement || op == Op::kSetElementAt || (op >= Op::kWithStart && op <= Op::kNew);
}

// Whether `a` is where the instruction puts its result, and nothing else.
bool gives_result(Op op) {
    return op == Op::kMove || (op >= Op::kCopy && op <= Op::kLendText) || (op >= Op::kLendSelf && op <= Op::kLendStatic) ||
           op == Op::kStaticsDone || op == Op::kArgumentCount || op == Op::kGetArgument || (op >= Op::kGetElement && op <= Op::kGetInner) ||
           (op >= Op::kMakeArray && op <= Op::kGreaterNumber) || (op >= Op::kCallScript && op <= Op::kMakeMethod);
}

}  // namespace

// --- Registers -------------------------------------------------------------------------------------------------------

Translator::Temporary& Translator::temporary(int place) {
    const size_t number = static_cast<size_t>(place - first_temporary_);
    if (number >= state_.temporaries.size()) state_.temporaries.resize(number + 1);
    registers_ = std::max(registers_, place + 1);
    return state_.temporaries[number];
}

int Translator::above_all() {
    size_t count = state_.temporaries.size();
    while (count > 0 && state_.temporaries[count - 1].uses == 0) count--;
    return first_temporary_ + static_cast<int>(count);
}

// Every place on the stack has a register of its own. It is only taken if values have changed their places.
int Translator::take_register(size_t depth) {
    const int place = home(depth);
    return temporary(place).uses == 0 ? place : above_all();
}

int Translator::place_of(int local) const { return local >= 0 ? local_places_[static_cast<size_t>(local)] : local; }

uint8_t& Translator::knowledge(int local) {
    if (local >= 0) return state_.locals[static_cast<size_t>(local)];
    const size_t number = static_cast<size_t>(-1 - local);
    if (number >= state_.arguments.size()) state_.arguments.resize(number + 1, kSet | kMayBeCounted);
    return state_.arguments[number];
}

int Translator::local(int variable) { return local_numbers_.at(program_.names[static_cast<size_t>(variable)]); }

int Translator::argument(int number) {
    if (number < 0 || number > 255) fail("an argument with no such number"), number = 0;
    if (number >= routine_.arguments) {
        routine_.arguments = number + 1;
        changed_ = true;
    }
    return -1 - number;
}

// --- The stack -------------------------------------------------------------------------------------------------------

Translator::Entry Translator::pop() {
    if (state_.stack.empty()) {
        fail("nothing on the stack");
        return {};
    }
    const Entry entry = state_.stack.back();
    state_.stack.pop_back();
    return entry;
}

void Translator::push_constant(char kind, const Slot& constant) {
    Entry entry;
    entry.kind = kind;
    entry.constant = constant;
    push(entry);
}

void Translator::push_temporary(int place, char kind, bool owned, int lent_by) {
    temporary(place) = {1, owned, lent_by};
    Entry entry;
    entry.where = Entry::kTemporary;
    entry.kind = kind;
    entry.place = static_cast<int16_t>(place);
    push(entry);
}

int Translator::read(Entry& entry) {
    int place = entry.place;
    int lent_by = -1;
    switch (entry.where) {
        case Entry::kLocal: return place_of(place);
        case Entry::kTemporary: {
            const int by = temporary(place).lent_by;
            if (by >= 0 && by <= unsafe_at_) keep(by);
            return place;
        }
        case Entry::kConstant:
            place = take_register();
            emit_constant(place, entry.constant, false);
            if (entry.constant.is_counted()) lent_by = static_cast<int>(routine_.instructions.size()) - 1;
            break;
        case Entry::kInSelf:
        case Entry::kInOther:
        case Entry::kInGlobals:
            place = take_register();
            lent_by = emit(entry.where == Entry::kInSelf ? Op::kLendSelf : entry.where == Entry::kInOther ? Op::kLendOther : Op::kLendGlobals, place);
            break;
    }
    entry.where = Entry::kTemporary;
    entry.place = static_cast<int16_t>(place);
    temporary(place) = {1, false, lent_by};
    return place;
}

void Translator::own_lent(int place) {
    const int by = temporary(place).lent_by;
    temporary(place).lent_by = -1;
    temporary(place).owned = true;
    Instruction& load = routine_.instructions[static_cast<size_t>(by)];
    Note& note = routine_.notes[static_cast<size_t>(by)];
    const Op op = counting(note.op);
    if (op != Op::kCount && by > unsafe_at_) {
        load.run = static_cast<int32_t>(op);
        note.op = op;
        note.flags |= Note::kCounted;
        for (size_t n = static_cast<size_t>(by) + 1; n < routine_.notes.size(); n++) routine_.notes[n].live = live_with(routine_.notes[n].live, place);
        return;
    }
    keep(by);
    emit(Op::kOwn, place);
}

// A load turned out to be used after something has happened that could free its value. The next round counts it at once.
void Translator::keep(int load) {
    const Note& note = routine_.notes[static_cast<size_t>(load)];
    if (counting(note.op) == Op::kCount || note.op == Op::kLendText) return;  // constants and `self` do not go away
    keep_.insert(key(note.address, is_element(note.op)));
    changed_ = true;
}

int Translator::own(Entry& entry, int target) {
    cut(entry);
    if (entry.where != Entry::kTemporary && entry.where != Entry::kLocal && entry.where != Entry::kConstant) read(entry);
    if (entry.where == Entry::kTemporary && temporary(entry.place).uses == 1) {
        if (temporary(entry.place).lent_by >= 0) own_lent(entry.place);
        if (target < 0 || target == entry.place) return entry.place;
    }
    const int place = target >= 0 ? target : take_register();
    bool owned = false;
    if (entry.where == Entry::kConstant) {
        emit_constant(place, entry.constant, true);
        owned = entry.constant.is_counted();
    } else if (entry.where == Entry::kLocal) {
        owned = knowledge(entry.place) & kMayBeCounted;
        emit(owned ? Op::kCopy : Op::kMove, place, place_of(entry.place));
    } else {
        read(entry);
        const Temporary from = temporary(entry.place);
        owned = from.owned || from.lent_by >= 0;
        if (from.uses == 1) temporary(entry.place) = {};
        else temporary(entry.place).uses--;
        emit(owned && from.uses > 1 ? Op::kCopy : Op::kMove, place, entry.place);
    }
    entry.where = Entry::kTemporary;
    entry.place = static_cast<int16_t>(place);
    temporary(place) = {1, owned, -1};
    return place;
}

// Constants and the variables of the function that calls stay as they are while a function of the library runs.
bool Translator::pass(Entry& entry, int place) {
    cut(entry);
    if (entry.where == Entry::kLocal) {
        emit(Op::kMove, place, place_of(entry.place));
    } else if (entry.where == Entry::kConstant) {
        emit_constant(place, entry.constant, false);
    } else {
        own(entry, place);
        return temporary(place).owned;
    }
    entry.where = Entry::kTemporary;
    entry.place = static_cast<int16_t>(place);
    temporary(place) = {1, false, -1};
    return false;
}

bool Translator::drop(const Entry& entry) {
    if (entry.where != Entry::kTemporary || --temporary(entry.place).uses > 0) return false;
    const bool owned = temporary(entry.place).owned;
    temporary(entry.place) = {};
    return owned;
}

void Translator::release(const Entry& entry) {
    if (drop(entry)) emit(Op::kRelease, entry.place);
}

void Translator::cut(Entry& entry) {
    if (!entry.uncut) return;
    entry.uncut = false;
    const int from = read(entry);
    const bool used_up = drop(entry);
    const int place = take_register();
    const int instruction = emit(Op::kToWhole, place, from);
    if (used_up) flag(instruction, Note::kUsesUpFirst);
    entry.where = Entry::kTemporary;
    entry.place = static_cast<int16_t>(place);
    temporary(place) = {1, false, -1};
}

// --- Local variables -------------------------------------------------------------------------------------------------

void Translator::keep_aliases(int local) {
    for (size_t depth = 0; depth < state_.stack.size(); depth++) {
        Entry& entry = state_.stack[depth];
        if (entry.where != Entry::kLocal || entry.place != local) continue;
        const bool uncut = entry.uncut;
        entry.uncut = false;
        own(entry, take_register(depth));
        entry.uncut = uncut;
    }
}

void Translator::keep_scopes() {
    for (size_t depth = 0; depth < state_.stack.size(); depth++) {
        Entry& entry = state_.stack[depth];
        if (entry.where == Entry::kInSelf || entry.where == Entry::kInOther) own(entry, take_register(depth));
    }
}

void Translator::know(int local, bool counted) {
    knowledge(local) = static_cast<uint8_t>(kSet | (counted ? kMayBeCounted : 0));
    if (counted && local >= 0 && !counted_locals_[static_cast<size_t>(local)]) counted_locals_[static_cast<size_t>(local)] = changed_ = true;
}

void Translator::store_local(int local, Entry value) {
    if (value.where == Entry::kLocal && value.place == local) return;
    cut(value);
    keep_aliases(local);
    const int place = place_of(local);
    bool counted = false;
    if (knowledge(local) & kMayBeCounted) {
        const int from = own(value);
        counted = temporary(from).owned;
        temporary(from) = {};
        emit(Op::kReplace, place, from);
    } else if (value.where == Entry::kConstant) {
        counted = value.constant.is_counted();
        emit_constant(place, value.constant, true);
    } else if (value.where == Entry::kLocal) {
        counted = knowledge(value.place) & kMayBeCounted;
        emit(counted ? Op::kCopy : Op::kMove, place, place_of(value.place));
    } else {
        const int from = own(value);
        counted = temporary(from).owned;
        temporary(from) = {};
        // The instruction that has just made the value can as well put it into the variable.
        if (last().a == from && gives_result(static_cast<Op>(last().run))) last().a = static_cast<int16_t>(place);
        else emit(Op::kMove, place, from);
    }
    know(local, counted);
}

// --- Instructions ----------------------------------------------------------------------------------------------------

int Translator::emit(Op op, int a, int b) {
    const int number = static_cast<int>(routine_.instructions.size());
    Instruction instruction{};
    instruction.run = static_cast<int32_t>(op);
    instruction.a = static_cast<int16_t>(a);
    instruction.b = static_cast<int16_t>(b);
    routine_.instructions.push_back(instruction);
    routine_.notes.push_back({at_, op, 0, live_now()});
    if (can_free(op)) unsafe_at_ = number;
    return number;
}

void Translator::emit_constant(int place, const Slot& constant, bool counted) {
    if (constant.is_counted()) {
        emit(counted ? Op::kLoadText : Op::kLendText, place);
        last().text = constant.text;
    } else {
        emit(Op::kLoad, place, static_cast<int>(constant.kind));
        last().whole = constant.whole;
    }
}

void Translator::emit_name(Op op, int a, int b, int variable) {
    emit(op, a, b);
    const uint32_t name = static_cast<uint32_t>(program_.names[static_cast<size_t>(variable)]);
    if (name > UINT16_MAX) fail("too many names");
    last().cache = {0, 0, static_cast<uint16_t>(name)};
}

void Translator::emit_failure(const std::string& message) {
    routine_.messages.push_back(make_text(message));
    emit(Op::kFail);
    last().text = routine_.messages.back().get();
}

// The registers that own something right now, as a number in Routine::live.
uint16_t Translator::live_now() {
    std::vector<int16_t> places;
    for (size_t n = 0; n < state_.temporaries.size(); n++) {
        if (state_.temporaries[n].owned) places.push_back(static_cast<int16_t>(first_temporary_ + static_cast<int>(n)));
    }
    if (places.empty()) return 0;
    const auto found = std::find(routine_.live.begin(), routine_.live.end(), places);
    if (found != routine_.live.end()) return static_cast<uint16_t>(found - routine_.live.begin());
    if (routine_.live.size() > UINT16_MAX) fail("too many different sets of registers");
    routine_.live.push_back(std::move(places));
    return static_cast<uint16_t>(routine_.live.size() - 1);
}

uint16_t Translator::live_with(uint16_t live, int place) {
    std::vector<int16_t> places = routine_.live[live];
    const auto after = std::lower_bound(places.begin(), places.end(), static_cast<int16_t>(place));
    if (after != places.end() && *after == place) return live;
    places.insert(after, static_cast<int16_t>(place));
    const auto found = std::find(routine_.live.begin(), routine_.live.end(), places);
    if (found != routine_.live.end()) return static_cast<uint16_t>(found - routine_.live.begin());
    routine_.live.push_back(std::move(places));
    return static_cast<uint16_t>(routine_.live.size() - 1);
}

// --- From block to block ---------------------------------------------------------------------------------------------

void Translator::merge(uint32_t target) {
    Block& block = blocks_[target];
    // Whether a value has to be let go of once it lies in a register.
    const auto can_be_counted = [&](const Entry& entry) {
        switch (entry.where) {
            case Entry::kConstant: return entry.constant.is_counted();
            case Entry::kLocal: return (knowledge(entry.place) & kMayBeCounted) != 0;
            case Entry::kTemporary: return temporary(entry.place).owned || temporary(entry.place).lent_by >= 0;
            default: return true;
        }
    };
    if (!block.known) {
        block.known = true;
        block.state.stack = state_.stack;
        block.state.locals = state_.locals;
        block.state.arguments = state_.arguments;
        block.state.tries = state_.tries;
        block.state.temporaries.assign(state_.stack.size(), {});
        for (size_t depth = 0; depth < state_.stack.size(); depth++) {
            Entry& entry = block.state.stack[depth];
            if (entry.where != Entry::kTemporary) continue;
            block.state.temporaries[depth] = {1, can_be_counted(entry), -1};
            entry.place = static_cast<int16_t>(home(depth));
            entry.uncut = false;
        }
        if (target <= block_) changed_ = true;  // its turn was before this one
        return;
    }

    State& there = block.state;
    if (there.stack.size() != state_.stack.size() || there.tries != state_.tries) {
        fail("paths meet with different stacks");
        return;
    }
    for (size_t depth = 0; depth < state_.stack.size(); depth++) {
        Entry& old = there.stack[depth];
        const Entry& now = state_.stack[depth];
        const bool same = old.where == now.where && old.kind == now.kind && old.uncut == now.uncut && old.place == now.place &&
                          old.constant.kind == now.constant.kind && old.constant.whole == now.constant.whole;
        if (old.where != Entry::kTemporary && same) continue;
        Temporary& temporary_there = there.temporaries[depth];
        if (old.where != Entry::kTemporary) {
            temporary_there = {1, can_be_counted(old), -1};
            old.where = Entry::kTemporary;
            old.place = static_cast<int16_t>(home(depth));
            old.uncut = false;
            changed_ = true;
        }
        // The constants 0 and 1 of && and || meet with real answers.
        if (now.kind == 'b' && old.kind != 'b') old.kind = 'b', changed_ = true;
        if (can_be_counted(now) && !temporary_there.owned) temporary_there.owned = changed_ = true;
    }
    const auto merge_knowledge = [&](std::vector<uint8_t>& old, const std::vector<uint8_t>& now) {
        if (old.size() < now.size()) old.resize(now.size(), kSet | kMayBeCounted);
        for (size_t n = 0; n < now.size(); n++) {
            const uint8_t both = static_cast<uint8_t>((old[n] & now[n] & kSet) | ((old[n] | now[n]) & kMayBeCounted));
            if (both != old[n]) old[n] = both, changed_ = true;
        }
    };
    merge_knowledge(there.locals, state_.locals);
    merge_knowledge(there.arguments, state_.arguments);
}

bool Translator::is_settled(uint32_t target) {
    const State& there = blocks_[target].state;
    for (size_t depth = 0; depth < state_.stack.size() && depth < there.stack.size(); depth++) {
        const Entry& now = state_.stack[depth];
        if (there.stack[depth].where != Entry::kTemporary) continue;
        if (now.where != Entry::kTemporary || now.uncut || now.place != home(depth) || temporary(now.place).uses != 1 || temporary(now.place).lent_by >= 0) return false;
    }
    return true;
}

void Translator::settle(uint32_t target) {
    const State there = blocks_[target].state;
    if (there.stack.size() != state_.stack.size()) return;  // `merge` has complained
    std::vector<size_t> open;
    for (size_t depth = 0; depth < state_.stack.size(); depth++) {
        if (there.stack[depth].where != Entry::kTemporary) continue;
        Entry& entry = state_.stack[depth];
        cut(entry);
        if (there.stack[depth].kind == 'b') be_bool(entry);
        open.push_back(depth);
    }
    while (!open.empty()) {
        const size_t before = open.size();
        for (size_t n = 0; n < open.size();) {
            Entry& entry = state_.stack[open[n]];
            const int place = home(open[n]);
            const bool there_already = entry.where == Entry::kTemporary && entry.place == place && temporary(place).uses == 1;
            if (temporary(place).uses > 0 && !there_already) {
                n++;
                continue;
            }
            own(entry, place);
            open.erase(open.begin() + static_cast<ptrdiff_t>(n));
        }
        // Some wait for each other's registers. One of them steps aside.
        if (open.size() == before) own(state_.stack[open.front()], above_all());
    }
}

void Translator::jump_from(int instruction, uint32_t target) { jumps_.push_back({instruction, target}); }

void Translator::go_to(uint32_t target) {
    merge(target);
    settle(target);
    jump_from(emit(Op::kJump), target);
}

}  // namespace beyond
