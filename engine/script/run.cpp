// The loop that runs the instructions. script/code.h says what each of them does.
//
// Here is only the quick way through them: numbers that are doubles, variables where they were the last time. For everything
// else an instruction goes to one of the places at the end, which call the functions of access.cpp and calculate.cpp.
#include "script/loop.h"

namespace beyond {

using native::now;

Slot Interpreter::loop(Instruction* i) {
#if BEYOND_GOTO
    const char* const base = static_cast<const char*>(&&Move);
    if (!i) {
        int number = 0;
#define BEYOND_OP(name, meaning) places_[number++] = static_cast<int32_t>(static_cast<const char*>(&&name) - base);
        BEYOND_OPS(BEYOND_OP)
#undef BEYOND_OP
        places_[number] = static_cast<int32_t>(static_cast<const char*>(&&count_step) - base);
        return {};
    }
#else
    int32_t run = 0;
    if (!i) {
        for (int number = 0; number <= kOpCount; number++) places_[number] = number;
        return {};
    }
#endif

    Scripts& scripts = scripts_;
    Slot* r = frame_->registers;
    Struct* self = frame_->self;
    Slot answer;
    DISPATCH;

#if !BEYOND_GOTO
dispatch:
    switch (static_cast<Op>(run)) {
        case Op::kCount: goto count_step;
#endif

    // --- Values ------------------------------------------------------------------------------------------------------
    OP(Move) {
        r[i->a] = r[i->b];
        NEXT;
    }
    OP(Copy) {
        count_up(r[i->b]);
        r[i->a] = r[i->b];
        NEXT;
    }
    OP(Load) {
        r[i->a].kind = static_cast<Kind>(i->b);
        r[i->a].whole = i->whole;
        NEXT;
    }
    OP(LoadText) {
        i->text->references++;
        r[i->a].kind = Kind::kText;
        r[i->a].text = i->text;
        NEXT;
    }
    OP(LendText) {
        r[i->a].kind = Kind::kText;
        r[i->a].text = i->text;
        NEXT;
    }
    OP(Own) {
        count_up(r[i->a]);
        NEXT;
    }
    OP(Replace) {
        replace_slot(r[i->a], r[i->b]);
        NEXT;
    }
    OP(Release) {
        count_down(r[i->a]);
        NEXT;
    }
    OP(CheckSet) {
        if (r[i->a].kind != Kind::kUnset) NEXT;
        frame_->next = i;
        missing_local(i->a);
        goto failed;
    }
    OP(LendSelf) {
        r[i->a].kind = Kind::kStruct;
        r[i->a].structure = self;
        NEXT;
    }
    OP(LendOther) {
        r[i->a].kind = Kind::kStruct;
        r[i->a].structure = frame_->other;
        NEXT;
    }
    OP(LendGlobals) {
        r[i->a].kind = Kind::kStruct;
        r[i->a].structure = &globals_;
        NEXT;
    }

    // --- Variables ---------------------------------------------------------------------------------------------------
    OP(GetSelf) { LOAD(self, true); }
    OP(LendFromSelf) { LOAD(self, false); }
    OP(GetSelfFloat) { LOAD_FLOAT(self); }
    OP(GetMember) {
        if (r[i->b].kind != Kind::kStruct) goto slow_load;
        LOAD(r[i->b].structure, true);
    }
    OP(LendMember) {
        if (r[i->b].kind != Kind::kStruct) goto slow_load;
        LOAD(r[i->b].structure, false);
    }
    OP(GetMemberFloat) {
        if (r[i->b].kind != Kind::kStruct) goto slow_load;
        LOAD_FLOAT(r[i->b].structure);
    }
    OP(GetInstance) {
        Instance* const instance = instance_of(r[i->b]);
        if (!instance) goto slow_load;
        LOAD(instance, true);
    }
    OP(LendInstance) {
        Instance* const instance = instance_of(r[i->b]);
        if (!instance) goto slow_load;
        LOAD(instance, false);
    }
    OP(GetInstanceFloat) {
        Instance* const instance = instance_of(r[i->b]);
        if (!instance) goto slow_load;
        LOAD_FLOAT(instance);
    }
    OP(GetObject) {
        Instance* const instance = remembered_first_of(i->b);
        if (!instance) goto slow_load;
        LOAD(instance, true);
    }
    OP(LendObject) {
        Instance* const instance = remembered_first_of(i->b);
        if (!instance) goto slow_load;
        LOAD(instance, false);
    }
    OP(GetObjectFloat) {
        Instance* const instance = remembered_first_of(i->b);
        if (!instance) goto slow_load;
        LOAD_FLOAT(instance);
    }
    OP(GetSelfOwn) {
        if (!self->is_instance) goto slow_load;
        LOAD_OWN(self);
    }
    OP(GetMemberOwn) {
        Instance* const instance = r[i->b].kind != Kind::kStruct ? instance_of(r[i->b]) : r[i->b].structure->is_instance ? static_cast<Instance*>(r[i->b].structure) : nullptr;
        if (!instance) goto slow_load;
        LOAD_OWN(instance);
    }
    OP(GetObjectOwn) {
        Instance* const instance = remembered_first_of(i->b);
        if (!instance) goto slow_load;
        LOAD_OWN(instance);
    }
    OP(GetSelfOwnElement)
    OP(GetMemberOwnElement) {
        frame_->next = i;
        if (!load_own_element(i, r)) goto failed;
        NEXT;
    }
    OP(GetGlobal) {
        const Slot& from = globals_.values.data()[i->more.number].slot();
        if (from.kind == Kind::kUnset) goto slow_load;
        count_up(from);
        r[i->a] = from;
        NEXT;
    }
    OP(LendGlobal) {
        const Slot& from = globals_.values.data()[i->more.number].slot();
        if (from.kind == Kind::kUnset) goto slow_load;
        r[i->a] = from;
        NEXT;
    }
    OP(GetStatic) {
        const Slot& from = frame_->routine->origin.statics->values.data()[i->more.number].slot();
        if (from.kind == Kind::kUnset) goto slow_load;
        count_up(from);
        r[i->a] = from;
        NEXT;
    }
    OP(LendStatic) {
        const Slot& from = frame_->routine->origin.statics->values.data()[i->more.number].slot();
        if (from.kind == Kind::kUnset) goto slow_load;
        r[i->a] = from;
        NEXT;
    }
    OP(SetSelf) { STORE(self); }
    OP(SetSelfFloat) { STORE_FLOAT(self); }
    OP(SetMember) {
        if (r[i->b].kind != Kind::kStruct) goto slow_store;
        STORE(r[i->b].structure);
    }
    OP(SetMemberFloat) {
        if (r[i->b].kind != Kind::kStruct) goto slow_store;
        STORE_FLOAT(r[i->b].structure);
    }
    OP(SetInstance) {
        Instance* const instance = instance_of(r[i->b]);
        if (!instance) goto slow_store;
        STORE(instance);
    }
    OP(SetInstanceFloat) {
        Instance* const owner = instance_of(r[i->b]);
        if (!owner) goto slow_store;
        STORE_FLOAT(owner);
    }
    OP(SetSelfOwn)
    OP(SetMemberOwn) { goto slow_store; }
    OP(SetSelfOwnElement)
    OP(SetMemberOwnElement) {
        frame_->next = i;
        if (!store_own_element(i, r)) goto failed;
        NEXT;
    }
    OP(SetGlobal) {
        replace_slot(const_cast<Slot&>(globals_.values.data()[i->more.number].slot()), r[i->a]);
        NEXT;
    }
    OP(SetStatic) {
        replace_slot(const_cast<Slot&>(frame_->routine->origin.statics->values.data()[i->more.number].slot()), r[i->a]);
        NEXT;
    }
    OP(StaticsDone) {
        r[i->a].kind = Kind::kBool;
        r[i->a].real = frame_->routine->statics_done;
        NEXT;
    }
    OP(SetStaticsDone) {
        frame_->routine->statics_done = true;
        NEXT;
    }
    OP(ArgumentCount) {
        set_real(r[i->a], frame_->passed);
        NEXT;
    }
    OP(GetArgument) {
        frame_->next = i;
        if (!get_argument(i, r)) goto failed;
        NEXT;
    }

    // --- Elements of arrays ------------------------------------------------------------------------------------------
#define FIND_ELEMENT(index, slow)                                              \
    if (r[i->b].kind != Kind::kArray) goto slow;                               \
    Array* const array = r[i->b].array;                                        \
    const uint32_t at = index;                                                 \
    if (at >= array->values.size()) goto slow;                                 \
    Slot& element = const_cast<Slot&>(array->values.data()[at].slot())

    OP(GetElement) {
        if (!r[i->more.c].holds_real()) goto slow_load_element;
        FIND_ELEMENT(index_of(r[i->more.c].real), slow_load_element);
        count_up(element);
        r[i->a] = element;
        NEXT;
    }
    OP(LendElement) {
        if (!r[i->more.c].holds_real()) goto slow_load_element;
        FIND_ELEMENT(index_of(r[i->more.c].real), slow_load_element);
        r[i->a] = element;
        NEXT;
    }
    OP(GetElementAt) {
        FIND_ELEMENT(static_cast<uint32_t>(i->more.number), slow_load_element);
        count_up(element);
        r[i->a] = element;
        NEXT;
    }
    OP(LendElementAt) {
        FIND_ELEMENT(static_cast<uint32_t>(i->more.number), slow_load_element);
        r[i->a] = element;
        NEXT;
    }
    OP(GetInner) {
        frame_->next = i;
        if (!inner_array(i, r)) goto failed;
        NEXT;
    }
    OP(SetElement) {
        if (!r[i->more.c].holds_real()) goto slow_store_element;
        FIND_ELEMENT(index_of(r[i->more.c].real), slow_store_element);
        replace_slot(element, r[i->a]);
        NEXT;
    }
    OP(SetElementAt) {
        FIND_ELEMENT(static_cast<uint32_t>(i->more.number), slow_store_element);
        replace_slot(element, r[i->a]);
        NEXT;
    }
    OP(MakeArray) {
        r[i->a] = make_array(r + i->b, i->more.number);
        NEXT;
    }
#undef FIND_ELEMENT

    // --- Calculating -------------------------------------------------------------------------------------------------
    CALCULATE(Add, +)
    CALCULATE(Subtract, -)
    CALCULATE(Multiply, *)
    CALCULATE(Divide, /)
    CALCULATE_WHOLE(Quotient, find_quotient)
    CALCULATE_WHOLE(Remainder, find_remainder)
    OP(SubtractFrom) {
        if (!r[i->b].holds_real()) goto slow_calculate;
        set_real(r[i->a], i->real - r[i->b].real);
        NEXT;
    }
    CALCULATE_BITS(And, x & y)
    CALCULATE_BITS(Or, x | y)
    CALCULATE_BITS(Xor, x ^ y)
    CALCULATE_BITS(ShiftLeft, static_cast<int64_t>(static_cast<uint64_t>(x) << (y & 63)))
    CALCULATE_BITS(ShiftRight, x >> (y & 63))
    OP(Negate) {
        const Slot& from = r[i->b];
        if (!from.holds_real()) goto slow_convert;
        const Kind kind = from.kind;
        r[i->a].real = -from.real;
        r[i->a].kind = kind;
        NEXT;
    }
    OP(ToBool) {
        if (!r[i->b].holds_real()) goto slow_convert;
        set_bool(r[i->a], r[i->b].real > 0.5);
        NEXT;
    }
    OP(ToNotBool) {
        if (!r[i->b].holds_real()) goto slow_convert;
        set_bool(r[i->a], !(r[i->b].real > 0.5));
        NEXT;
    }
    OP(ToReal) {
        if (!r[i->b].holds_real()) goto slow_convert;
        set_real(r[i->a], r[i->b].real);
        NEXT;
    }
    OP(ToWhole) {
        if (!r[i->b].holds_real() || !is_small(r[i->b].real)) goto slow_convert;
        set_real(r[i->a], static_cast<int32_t>(r[i->b].real));
        NEXT;
    }
    OP(Invert)
    OP(ToInt64) { goto slow_convert; }

    // --- Comparing ---------------------------------------------------------------------------------------------------
    COMPARE(Less, d < -e)
    COMPARE(LessEqual, d <= e)
    COMPARE(Equal, std::fabs(d) <= e)
    COMPARE(NotEqual, std::fabs(d) > e)
    COMPARE(GreaterEqual, d >= -e)
    COMPARE(Greater, d > e)

    // --- Going on elsewhere ------------------------------------------------------------------------------------------
    OP(Jump) { JUMP(i->more.number); }
    OP(JumpIf) {
        if (!r[i->a].holds_real()) goto slow_truth;
        if (r[i->a].real > 0.5) JUMP(i->more.number);
        NEXT;
    }
    OP(JumpUnless) {
        if (!r[i->a].holds_real()) goto slow_truth;
        if (r[i->a].real > 0.5) NEXT;
        JUMP(i->more.number);
    }
    OP(JumpUndefined) {
        if (is_nullish(r[i->a])) JUMP(i->more.number);
        NEXT;
    }
    OP(JumpDefined) {
        if (is_nullish(r[i->a])) NEXT;
        JUMP(i->more.number);
    }
    OP(WithStart) {
        frame_->next = i;
        const bool found = start_with(i, r);
        if (now.failed) goto failed;
        self = frame_->self;
        if (!found) JUMP(i->more.number);
        NEXT;
    }
    OP(WithNext) {
        const bool found = next_with();
        if (!found) end_with();
        self = frame_->self;
        if (found) JUMP(i->more.number);
        NEXT;
    }
    OP(WithEnd) {
        end_with();
        self = frame_->self;
        NEXT;
    }
    OP(TryStart) {
        start_try(i);
        NEXT;
    }
    OP(TryEnd) {
        tries_.pop_back();
        NEXT;
    }

    // --- Functions ---------------------------------------------------------------------------------------------------
    OP(CallScript) {
        frame_->next = i;
        Routine& routine = program_.routines[static_cast<size_t>(i->more.number)];
        if (routine.native) {
            if (!call_native(routine, r + i->b, i->more.c, self, frame_->other, answer)) goto failed;
            r[i->a] = answer;
            NEXT;
        }
        if (!enter(routine, r + i->b, i->more.c, self, frame_->other, 0)) goto failed;
        goto entered;
    }
    OP(CallFunction) {
        frame_->next = i;
        Slot* const first = r + i->b;
        const Function& function = program_.functions[static_cast<size_t>(i->more.number)];
        top_ = first;
        Slot result;
        {
            Call call(scripts, function.name, first - 1, i->more.c, static_cast<uint16_t>(i->more.d), self, frame_->other);
            result = function.run(call).let_go();
        }
        if (now.failed) {
            count_down(result);
            goto failed;
        }
        r[i->a] = result;  // where an argument may have been
        NEXT;
    }
    OP(CallValue)
    OP(CallValueSelf) {
        frame_->next = i;
        if (call_value(i, r, self)) goto entered;
        if (now.failed) goto failed;
        NEXT;
    }
    OP(New) {
        frame_->next = i;
        if (construct(i, r, self)) goto entered;
        if (now.failed) goto failed;
        NEXT;
    }
    OP(MakeMethod) {
        r[i->a] = slot_of(scripts.memory.make_method(i->b == 0 ? Value(self) : Value(), i->more.number).let_go());
        NEXT;
    }
    OP(Return) {
        answer = r[i->a];
        r[i->a].kind = Kind::kUndefined;
        goto leave;
    }
    OP(ReturnNothing) {
        answer = slot_of(Kind::kUndefined);
        goto leave;
    }
    OP(Fail) {
        frame_->next = i;
        scripts.fail(i->text->view());
        goto failed;
    }
#if !BEYOND_GOTO
    }
#endif

// While the interpreter counts, every instruction leads here first.
count_step: {
    const Op op = note(i).op;
    frame_->routine->steps++;
    counts_[static_cast<size_t>(op)]++;
    if (op == Op::kCallFunction) call_counts_[static_cast<size_t>(i->more.number)]++;
    RUN(places_[static_cast<int>(op)]);
}

entered:
    i = frame_->next;
    r = frame_->registers;
    self = frame_->self;
    DISPATCH;

leave: {
    Frame& frame = *frame_;
    for (int n = 0, end = frame.routine->counted_locals; n < end; n++) count_down(r[n]);
    for (int n = 1, end = frame.arguments; n <= end; n++) count_down(r[-n]);
    frame_--;
    if (frame.flags != 0) {
        if (frame.flags & kConstructs) count_down(answer), answer = slot_of(frame.self);
        else if (frame.flags & kHoldsSelf) count_down(slot_of(frame.self));
        if (frame.flags & kFirst) return answer;
    }
    i = frame_->next;
    r = frame_->registers;
    self = frame_->self;
    r[i->a] = answer;
    NEXT;
}

    // --- The slow ways -----------------------------------------------------------------------------------------------
slow_load:
    frame_->next = i;
    if (!load(i, r)) goto failed;
    NEXT;
slow_store:
    frame_->next = i;
    if (!store(i, r)) goto failed;
    NEXT;
slow_load_element:
    frame_->next = i;
    if (!load_element(i, r)) goto failed;
    NEXT;
slow_store_element:
    frame_->next = i;
    if (!store_element(i, r)) goto failed;
    NEXT;
slow_calculate:
    frame_->next = i;
    if (!calculate(i, r)) goto failed;
    NEXT;
slow_convert:
    frame_->next = i;
    if (!convert(i, r)) goto failed;
    NEXT;
slow_compare:
    set_bool(r[i->a], compare(i, r[i->b], r[i->more.c]));
    NEXT;
slow_jump:
    if (compare(i, r[i->a], r[i->b])) JUMP(i->more.number);
    NEXT;
slow_jump_unless:
    if (compare(i, r[i->a], r[i->b])) NEXT;
    JUMP(i->more.number);
slow_jump_near:
    if (compare(i, r[i->a], {})) JUMP(i->b);
    NEXT;
slow_jump_unless_near:
    if (compare(i, r[i->a], {})) NEXT;
    JUMP(i->b);
slow_truth:
    if (is_taken(i, r[i->a])) JUMP(i->more.number);
    NEXT;

failed:
    if (!unwind()) return slot_of(Kind::kUndefined);
    goto entered;
}

}  // namespace beyond
