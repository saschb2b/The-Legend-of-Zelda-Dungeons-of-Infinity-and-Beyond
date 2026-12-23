// Calls, `with`, errors and everything else around the instructions. The instructions themselves are in run.cpp.
#include "script/interpreter.h"

#include <algorithm>

#include "script/convert.h"
#include "script/translate.h"

namespace beyond {

using native::now;

namespace {

// Functions of the library that run scripts which call such functions again use the program's own stack.
constexpr int kMostRuns = 200;

}  // namespace

Interpreter::Interpreter(Scripts& scripts, Program& program)
    : Rules(scripts, program),
      registers_(new Slot[kMostRegisters]),
      frames_(new Frame[kMostCalls]),
      top_(registers_.get()),
      frame_(frames_.get()) {
    *frame_ = {};  // nobody
    loop(nullptr);
}

void Interpreter::start() {
    firsts_.assign(program_.game->objects.size(), {});
    now.firsts = firsts_.data();
}

bool Interpreter::prepare(Routine& routine) {
    if (routine.code) return true;
    std::string error;
    if (!Translator(program_, routine).run(error)) return fail("%s", error.c_str());
    for (Instruction& instruction : routine.instructions) {
        const Op op = static_cast<Op>(instruction.run);
        instruction.run = place_for(op);
        const bool stores_float = op == Op::kSetSelfFloat || op == Op::kSetMemberFloat;
        if (!stores_float && op != Op::kGetSelfFloat && op != Op::kGetMemberFloat && op != Op::kGetObjectFloat) continue;
        const OwnVariable& own = *program_.own_variables.find(Name{instruction.cache.name});
        instruction.cache.place = own.offset;
        if (stores_float) instruction.cache.shape = own.changed;
    }
    routine.code = routine.instructions.data();
    return true;
}

void Interpreter::set_op(Instruction* i, Op op) {
    note(i).op = op;
    i->run = place_for(op);
}

void Interpreter::count(bool on) {
    counting_ = on;
    if (on) {
        counts_.assign(kOpCount, 0);
        call_counts_.assign(program_.functions.size(), 0);
    }
    for (Routine& routine : program_.routines) {
        if (on) routine.calls = routine.steps = 0;
        if (!routine.code) continue;
        for (size_t n = 0; n < routine.notes.size(); n++) routine.code[n].run = place_for(routine.notes[n].op);
    }
}

std::string Interpreter::place_of(const Frame& frame) const {
    const Routine& routine = *frame.routine;
    const uint32_t address = program_.code(routine).start + routine.notes[static_cast<size_t>(frame.next - routine.code)].address;
    return std::string(routine.name) + " (" + std::to_string(address) + ")";
}

// --- From the outside ------------------------------------------------------------------------------------------------

Slot* Interpreter::pass(const Value* arguments, int count) {
    Slot* const first = top_ + count;
    if (depth_ >= kMostRuns || first >= registers_.get() + kMostRegisters) {
        fail("too many calls inside of each other");
        return nullptr;
    }
    for (int n = 0; n < count; n++) first[-1 - n] = Value(arguments[n]).let_go();
    return first;
}

// Ends what `pass` has begun.
void Interpreter::leave(Slot* old_top) {
    depth_--;
    top_ = old_top;
    if (depth_ == 0) parked_.clear();
}

Value Interpreter::run(Routine& routine, Struct& self, Struct& other, const Value* arguments, int count, bool as_constructor) {
    if (scripts_.failed()) return {};  // the error before has not been looked at yet
    Slot* const old_top = top_;
    Slot* const first = pass(arguments, count);
    if (!first) return {};
    const Ref<Struct> held_self(&self), held_other(&other);
    if (routine.native) {
        Slot answer = slot_of(Kind::kUndefined);
        depth_++;
        const bool fine = call_native(routine, first, count, &self, &other, answer);
        leave(old_top);
        const Value given = Value::adopt(answer);
        return as_constructor && fine ? Value(&self) : given;
    }
    if (as_constructor) self.references++;
    if (!enter(routine, first, count, &self, &other, as_constructor ? kFirst | kConstructs : uint32_t{kFirst})) {
        if (as_constructor) self.references--;
        return {};
    }
    depth_++;
    Value answer = Value::adopt(loop(frame_->routine->code));
    leave(old_top);
    return answer;
}

Value Interpreter::run_function(const Function& function, Struct& self, Struct& other, const Value* arguments, int count) {
    if (scripts_.failed()) return {};
    Slot* const old_top = top_;
    Slot* const first = pass(arguments, count);
    if (!first) return {};
    const Ref<Struct> held_self(&self), held_other(&other);
    Slot answer = slot_of(Kind::kUndefined);
    depth_++;
    call_function(static_cast<int>(&function - program_.functions.data()), first, count, &self, &other, answer);
    leave(old_top);
    return Value::adopt(answer);
}

Value Interpreter::run_value(const Value& function, Struct& on, Struct& other, Struct& caller, const Value* arguments, int count) {
    const int number = scripts_.function_of(function);
    if (number < 0) {
        fail("%s cannot be called", kind_name(function));
        return {};
    }
    const Method* const method = function.method();
    Struct* const bound = method ? method->self.structure() : nullptr;
    Struct& self = bound ? *bound : on;
    if (Routine* const routine = program_.routine_of(number)) return run(*routine, self, bound ? caller : other, arguments, count);
    return run_function(program_.functions[static_cast<size_t>(number)], self, bound ? caller : other, arguments, count);
}

Value Interpreter::construct(const Value& constructor, Struct& self, const Value* arguments, int count) {
    Routine* const routine = program_.routine_of(scripts_.function_of(constructor));
    if (!routine) {
        fail("%s is no constructor", kind_name(constructor));
        return {};
    }
    const Ref<Struct> made = scripts_.memory.make_struct(*routine->shape);
    return run(*routine, *made, self, arguments, count, true);
}

// --- Calls -----------------------------------------------------------------------------------------------------------

void Interpreter::release_arguments(Slot* first, int count) {
    for (int n = 0; n < count; n++) count_down(first[-1 - n]);
}

Interpreter::Frame* Interpreter::enter(Routine& routine, Slot* first, int count, Struct* self, Struct* other, uint32_t flags) {
    if (!routine.code && !prepare(routine)) {
        release_arguments(first, count);
        return nullptr;
    }
    const int needed = std::max<int>(count, routine.arguments);
    Slot* const registers = first + (needed - count);
    if (frame_ + 1 >= frames_.get() + kMostCalls || registers + routine.registers >= registers_.get() + kMostRegisters) {
        release_arguments(first, count);
        fail("too many calls inside of each other");
        return nullptr;
    }
    if (needed > count) {
        for (int n = 0; n < count; n++) registers[-1 - n] = first[-1 - n];
        for (int n = count; n < needed; n++) registers[-1 - n] = slot_of(Kind::kUndefined);
    }
    for (int n = 0; n < routine.locals; n++) registers[n].kind = Kind::kUnset;
    if (flags & kHoldsSelf) self->references++;
    if (counting_) routine.calls++;
    *++frame_ = {&routine, registers, routine.code, self, other, needed, count, flags};
    return frame_;
}

// Lets go of everything that a call has held, except for temporary values.
void Interpreter::release_frame(Frame& frame) {
    while (!withs_.empty() && withs_.back().frame == &frame) end_with();
    while (!tries_.empty() && tries_.back().frame == &frame) tries_.pop_back();
    for (int n = 0; n < frame.routine->counted_locals; n++) count_down(frame.registers[n]);
    release_arguments(frame.registers, frame.arguments);
    if (frame.flags & (kHoldsSelf | kConstructs)) count_down(slot_of(frame.self));
}

bool Interpreter::call_function(int number, Slot* first, int count, Struct* self, Struct* other, Slot& result) {
    const Function& function = program_.functions[static_cast<size_t>(number)];
    if (counting_) call_counts_[static_cast<size_t>(number)]++;
    top_ = first;
    if (count < function.least || count > function.most) {
        fail("%s cannot take %d arguments", function.name, count);
        release_arguments(first, count);
    } else {
        Call call(scripts_, function.name, first - 1, count, Call::kOwnsAll, self, other);
        result = function.run(call).let_go();
    }
    if (!scripts_.failed()) return true;
    replace_slot(result, slot_of(Kind::kUndefined));
    return false;
}

// The same for a function of the game that has C++ code.
bool Interpreter::call_native(const Routine& routine, Slot* first, int count, Struct* self, Struct* other, Slot& result) {
    top_ = first;
    {
        Call call(scripts_, routine.name.data(), first - 1, count, Call::kOwnsAll, self, other);
        result = routine.native(call).let_go();
    }
    if (!now.failed) return true;
    replace_slot(result, slot_of(Kind::kUndefined));
    return false;
}

// Calls what lies in register c. Both that and the struct in d, on which it is called, are used up first, because the
// registers of the call may cover theirs.
Interpreter::Frame* Interpreter::call_value(Instruction* i, Slot* r, Struct* self) {
    const Note& known = note(i);
    const bool on_other = known.op == Op::kCallValue;
    const Value function = known.flags & Note::kUsesUpFirst ? Value::adopt(r[i->more.c]) : Value::share(r[i->more.c]);
    const Value on = !on_other ? Value() : known.flags & Note::kUsesUpSecond ? Value::adopt(r[i->more.d]) : Value::share(r[i->more.d]);
    Slot* const first = r + i->b;
    const int count = i->more.number;

    const int number = scripts_.function_of(function);
    Struct* target = self;
    if (number < 0) {
        fail("%s cannot be called", function.is_undefined() ? "undefined" : kind_name(function));
    } else if (const Method* method = function.method(); method && method->self.structure()) {
        target = method->self.structure();
    } else if (on_other) {
        target = owner_of(on.slot());
        if (!target) fail("a method cannot be called on %s", kind_name(on));
    }
    if (scripts_.failed()) {
        release_arguments(first, count);
        return nullptr;
    }
    Routine* routine = program_.routine_of(number);
    if (routine && !routine->native) return enter(*routine, first, count, target, self, kHoldsSelf);
    const Ref<Struct> held(target);
    Slot result = slot_of(Kind::kUndefined);
    if (routine ? call_native(*routine, first, count, target, self, result) : call_function(number, first, count, target, self, result)) r[i->a] = result;
    return nullptr;
}

// `new` for a constructor that is known from the start.
Interpreter::Frame* Interpreter::construct(Instruction* i, Slot* r, Struct* self) {
    Routine& routine = program_.routines[static_cast<size_t>(i->more.number)];
    Struct* const made = scripts_.memory.make_struct(*routine.shape).let_go();
    if (routine.native) {
        Slot unused = slot_of(Kind::kUndefined);
        const bool fine = call_native(routine, r + i->b, i->more.c, made, self, unused);
        count_down(unused);
        if (fine) r[i->a] = slot_of(made);
        else count_down(slot_of(made));
        return nullptr;
    }
    if (Frame* const frame = enter(routine, r + i->b, i->more.c, made, self, kConstructs)) return frame;
    count_down(slot_of(made));
    return nullptr;
}

Slot Interpreter::make_array(Slot* first, int count) {
    Ref<Array> array = scripts_.memory.make_array();
    array->values.reserve(static_cast<size_t>(count));
    for (int n = 0; n < count; n++) array->values.push_back(Value::adopt(first[-1 - n]));
    return slot_of(array.let_go());
}

// --- with ------------------------------------------------------------------------------------------------------------

// Collects the instances for a `with` block. False if there are none, or after an error.
bool Interpreter::start_with(Instruction* i, Slot* r) {
    const Slot owner = r[i->a];
    With with = {frame_, frame_->self, frame_->other, present.size(), present.size(), 0};
    find_for_with(as_value(owner), frame_->self, frame_->other, present);
    with.end = present.size();
    for (size_t n = with.first; n < with.end; n++) present[n]->references++;
    if (note(i).flags & Note::kUsesUpFirst) count_down(owner);
    withs_.push_back(with);
    frame_->other = frame_->self;
    if (!now.failed && next_with()) return true;
    end_with();
    return false;
}

// The list was fixed at the start. Those that were destroyed or put to sleep since then have their turn like the others.
bool Interpreter::next_with() {
    With& with = withs_.back();
    if (with.next == with.end) return false;
    frame_->self = present[with.next++];
    return true;
}

void Interpreter::end_with() {
    const With with = withs_.back();
    withs_.pop_back();
    with.frame->self = with.self;
    with.frame->other = with.other;
    while (present.size() > with.first) {
        Struct* const last = present.back();
        present.pop_back();
        count_down(slot_of(last));
    }
}

// --- Errors ----------------------------------------------------------------------------------------------------------

void Interpreter::start_try(Instruction* i) { tries_.push_back({frame_, i, withs_.size(), frame_->self, frame_->other}); }

bool Interpreter::unwind() {
    while (true) {
        Frame& frame = *frame_;
        scripts_.note_place(place_of(frame));
        const std::vector<int16_t>& live = frame.routine->live[note(frame.next).live];
        if (!tries_.empty() && tries_.back().frame == frame_) {
            // The block itself ends at the start of `catch`, with an instruction of its own.
            const Try block = tries_.back();
            const std::vector<int16_t>& kept = frame.routine->live[note(block.start).live];
            for (const int16_t place : live) {
                if (std::find(kept.begin(), kept.end(), place) == kept.end()) count_down(frame.registers[place]);
            }
            while (withs_.size() > block.withs) end_with();
            frame.self = block.self;
            frame.other = block.other;
            frame.registers[block.start->a] = scripts_.take_error().let_go();
            frame.next = block.start + block.start->more.number;
            return true;
        }
        for (const int16_t place : live) count_down(frame.registers[place]);
        const bool is_first = frame.flags & kFirst;
        release_frame(frame);
        frame_--;
        if (is_first) return false;
    }
}

}  // namespace beyond
