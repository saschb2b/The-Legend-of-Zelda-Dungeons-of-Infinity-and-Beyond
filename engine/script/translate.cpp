// The translator's way through the code: blocks, constants, calculating and everything small.
#include "script/translate.h"

#include <cmath>

#include "script/convert.h"

namespace beyond {

namespace {

// GameMaker's stack counts bytes when it duplicates and swaps.
int stack_size(char kind) {
    switch (kind) {
        case 'v': return 16;
        case 'd':
        case 'l': return 8;
        default: return 4;
    }
}

// The kind of a result: of its two operands' kinds the one that stands later here.
char wider(char a, char b) {
    constexpr std::string_view kOrder = "sbefildv";
    return kOrder.find(a) > kOrder.find(b) ? a : b;
}

}  // namespace

Translator::Translator(Program& program, Routine& routine) : program_(program), routine_(routine), code_(program.code(routine)) {}

void Translator::fail(const std::string& reason) {
    if (error_.empty()) error_ = std::string(routine_.name) + " (" + std::to_string(code_.start + at_) + "): " + reason;
}

bool Translator::run(std::string& error) {
    routine_.arguments = code_.arguments;
    find_blocks();
    counted_locals_.assign(local_numbers_.size(), false);
    first_temporary_ = static_cast<int>(local_numbers_.size());
    do {
        start_round();
        for (auto& [address, block] : blocks_) {
            if (!block.known) continue;
            state_ = block.state;
            translate_block(address);
            if (error_.empty()) continue;
            error = error_;
            return false;
        }
    } while (changed_);
    finish();
    error = error_;
    return error_.empty();
}

// --- Blocks ----------------------------------------------------------------------------------------------------------

// Follows every path once: which instructions there are, where paths meet, which local and static variables are used.
void Translator::find_blocks() {
    const uint32_t end = code_.size;
    original_at_.assign(end / 4 + 1, -1);
    std::vector<uint32_t> open = {code_.offset};
    blocks_[code_.offset];
    const auto start_at = [&](uint32_t address) {
        blocks_[address];
        open.push_back(address);
    };
    while (!open.empty()) {
        uint32_t at = open.back();
        open.pop_back();
        while (at < end && original_at_[at / 4] < 0) {
            const Original original = read_original(*program_.game, code_, at);
            original_at_[at / 4] = static_cast<int>(originals_.size());
            originals_.push_back(original);
            at += original.size;
            if (original.is_jump()) start_at(original.target);
            if (original.code == Code::kJumpTrue || original.code == Code::kJumpFalse || original.code == Code::kWith || original.code == Code::kWithNext) blocks_[at];
            if (original.code == Code::kJump || original.code == Code::kReturn || original.code == Code::kExit) break;
            if (original.code == Code::kCall) {
                const Special special = program_.special[static_cast<size_t>(original.function)];
                if (special == Special::kThrow) break;
                // Two constants have just been pushed: `push.i END, conv, push.i CATCH, conv`.
                if (special == Special::kTryHook) start_at(static_cast<uint32_t>(read_original(*program_.game, code_, original.at - 12).whole));
            }
            if (original.variable < 0 || (!original.pushes_variable() && original.code != Code::kPop)) continue;
            const Name name = program_.names[static_cast<size_t>(original.variable)];
            const int scope = variable(original.variable).scope;
            if (scope == kScopeLocal) {
                local_numbers_.emplace(name, static_cast<int>(local_numbers_.size()));
            } else if (scope == kScopeStatic) {
                Ref<Struct>& statics = routine_.origin.statics;
                if (!statics) statics = program_.memory.make_struct();
                statics->keeps_places = true;
                if (statics->shape->find(name) < 0) statics->add(name, Value::unset());
            }
        }
    }
}

void Translator::start_round() {
    routine_.instructions.clear();
    routine_.notes.clear();
    routine_.live.assign(1, {});
    routine_.messages.clear();
    labels_.clear();
    jumps_.clear();
    inner_jumps_.clear();
    changed_ = false;
    unsafe_at_ = -1;
    registers_ = first_temporary_;

    // The variables that can hold something counted come first, so that the end of the function only looks at these.
    local_places_.assign(counted_locals_.size(), 0);
    int place = 0;
    for (const bool counted : {true, false}) {
        for (size_t n = 0; n < counted_locals_.size(); n++) {
            if (counted_locals_[n] == counted) local_places_[n] = place++;
        }
        if (counted) routine_.counted_locals = static_cast<int16_t>(place);
    }

    Block& first = blocks_[code_.offset];
    if (!first.known) {
        first.known = true;
        first.state.locals.assign(counted_locals_.size(), 0);
        first.state.arguments.assign(static_cast<size_t>(routine_.arguments), kSet | kMayBeCounted);
    }
}

void Translator::translate_block(uint32_t address) {
    labels_[address] = static_cast<int>(routine_.instructions.size());
    block_ = address;
    for (uint32_t at = address;;) {
        at_ = at;
        if (at >= code_.size || original_at_[at / 4] < 0) {
            emit(Op::kReturnNothing);  // the end of the code
            return;
        }
        const Original& original = originals_[static_cast<size_t>(original_at_[at / 4])];
        next_ = at + original.size;
        if (!translate(original) || !error_.empty()) return;
        at = next_;
        if (blocks_.count(at) > 0) {
            go_to(at);
            return;
        }
    }
}

bool Translator::translate(const Original& original) {
    switch (original.code) {
        case Code::kPushSmall:
        case Code::kPush:
        case Code::kPushLocal:
        case Code::kPushGlobal:
        case Code::kPushOwn:
            if (original.a == 'v') {
                push_variable(original);
                return true;
            }
            return push_value(original);
        case Code::kPop:
            if (original.a == 'e') fail("a form of pop that is not known");
            else pop_variable(original);
            return true;
        case Code::kConvert: return convert(original);
        case Code::kAdd:
        case Code::kSubtract:
        case Code::kMultiply:
        case Code::kDivide:
        case Code::kQuotient:
        case Code::kRemainder:
        case Code::kAnd:
        case Code::kOr:
        case Code::kXor:
        case Code::kShiftLeft:
        case Code::kShiftRight: return calculate(original);
        case Code::kNegate:
        case Code::kNot: return negate_or_invert(original);
        case Code::kCompare: return compare(original);
        case Code::kDuplicate: duplicate(original); return true;
        case Code::kDrop: release(pop()); return true;
        case Code::kCall: return call(original);
        case Code::kCallValue: call_value(original.count()); return true;
        case Code::kReturn:
        case Code::kExit: leave(original); return false;
        case Code::kJump: go_to(original.target); return false;
        case Code::kJumpTrue:
        case Code::kJumpFalse: jump_if(original); return false;
        case Code::kWith: with(original); return false;
        case Code::kWithNext: return with_next(original);
        case Code::kBreak: return newer(original);
    }
    fail("an instruction that is not known");
    return false;
}

// --- Constants and conversions ---------------------------------------------------------------------------------------

bool Translator::push_value(const Original& original) {
    Slot constant = slot_of(Kind::kReal);
    char kind = original.a == 'e' || original.code == Code::kPushSmall ? 'i' : original.a;
    switch (original.a) {
        case 'd': constant.real = original.real; break;
        case 'l': constant = slot_of(Kind::kInt64, original.whole); break;
        case 'b': constant.kind = Kind::kBool, constant.real = original.whole != 0; break;
        case 's': constant = slot_of(&program_.text(original.whole)); break;
        default:
            if (original.function >= 0) constant = function_slot(original.function);
            else if (original.variable >= 0) constant.real = static_cast<double>(static_cast<uint32_t>(program_.names[static_cast<size_t>(original.variable)]));
            else constant.real = static_cast<double>(original.whole);
    }
    // The 0 or 1 that a && or || leaves behind when its first half has decided.
    if (constant.holds_real()) {
        const Fate fate = fate_of_condition(next_);
        if (fate.jumps) {
            go_to(constant.real != 0 ? fate.if_true : fate.if_false);
            return false;
        }
    }
    push_constant(kind, constant);
    return true;
}

Slot Translator::function_slot(int function) const {
    return Value::reference(Thing::kScript, program_.called[static_cast<size_t>(function)]).slot();
}

// `true` and `false` are pushed as 1 and 0. Only what comes next says that they are no numbers.
void Translator::be_bool(Entry& entry) {
    if (entry.where == Entry::kConstant && entry.constant.kind == Kind::kReal) entry.constant.kind = Kind::kBool;
}

bool Translator::convert(const Original& original) {
    const char to = original.b;
    Entry entry = pop();
    if (original.a == 'b' && to == 'v') be_bool(entry);
    if (to == 'b') {
        if (entry.where != Entry::kConstant) {
            const int a = read(entry);
            return decide({Op::kJumpIf, Op::kToBool, a, 0, false, 0, static_cast<uint8_t>(drop(entry) ? Note::kUsesUpFirst : 0)});
        }
        const bool truth = is_true(Value::share(entry.constant));
        entry.constant = slot_of(Kind::kBool);
        entry.constant.real = truth;
        entry.kind = 'b';
        push(entry);
        return true;
    }

    if (to != 'v' && to != 'i' && to != 'd' && to != 'l') fail("a conversion that is not known");
    const bool is_number = entry.where == Entry::kConstant && entry.constant.kind <= Kind::kInt64;
    if (to == 'v') {
        cut(entry);
    } else if (is_number) {
        const Slot old = entry.constant;
        const double real = old.kind == Kind::kInt64 ? static_cast<double>(old.whole) : old.real;
        if (to == 'l') entry.constant = slot_of(Kind::kInt64, old.kind == Kind::kInt64 ? old.whole : cut_to_int64(real));
        else entry.constant.kind = Kind::kReal, entry.constant.real = to == 'i' ? std::trunc(real) : real;
    } else if (to == 'i' && original.a != 'b') {
        entry.uncut = true;
    } else if (to == 'd' && original.a == 'i') {
        cut(entry);
    } else {
        cut(entry);
        const int from = read(entry);
        const bool used_up = drop(entry);
        const int place = take_register();
        const int instruction = emit(to == 'l' ? Op::kToInt64 : Op::kToReal, place, from);
        if (used_up) flag(instruction, Note::kUsesUpFirst);
        push_temporary(place, to, false);
        return true;
    }
    entry.kind = to;
    push(entry);
    return true;
}

// --- Calculating -----------------------------------------------------------------------------------------------------

bool Translator::calculate(const Original& original) {
    Entry right = pop(), left = pop();
    cut(right);
    cut(left);
    const char kind = wider(left.kind, right.kind);
    const auto constant_flag = [](const Entry& entry) { return static_cast<uint8_t>(entry.where == Entry::kConstant && entry.kind == 'i' ? Note::kSmallConstant : 0); };
    const uint8_t small = static_cast<uint8_t>(constant_flag(left) | constant_flag(right));
    const auto is_real = [](const Entry& entry) { return entry.where == Entry::kConstant && entry.constant.holds_real(); };

    if (original.code == Code::kXor && kind == 'b') {  // ^^ of two bools
        const int b = read(left), c = read(right);
        drop(left);
        drop(right);
        const int place = take_register();
        emit(Op::kNotEqual, place, b);
        last().more.c = static_cast<int16_t>(c);
        push_temporary(place, 'b', false);
        return true;
    }

    Op op;
    switch (original.code) {
        case Code::kAdd: op = Op::kAdd; break;
        case Code::kSubtract: op = Op::kSubtract; break;
        case Code::kMultiply: op = Op::kMultiply; break;
        case Code::kDivide: op = Op::kDivide; break;
        case Code::kQuotient: op = Op::kQuotient; break;
        case Code::kRemainder: op = Op::kRemainder; break;
        case Code::kAnd: op = Op::kAnd; break;
        case Code::kOr: op = Op::kOr; break;
        case Code::kXor: op = Op::kXor; break;
        case Code::kShiftLeft: op = Op::kShiftLeft; break;
        default: op = Op::kShiftRight; break;
    }
    const bool has_number_form = op <= Op::kRemainder;
    const bool swaps = (op == Op::kAdd || op == Op::kMultiply) && is_real(left);
    // Only two texts, or something that nobody knows yet, can give a text.
    const bool may_be_text = op == Op::kAdd && !is_real(left) && !is_real(right);

    if (has_number_form && (is_real(right) || swaps || (op == Op::kSubtract && is_real(left)))) {
        const bool from_number = !is_real(right) && op == Op::kSubtract;
        Entry& entry = is_real(right) ? left : right;
        const double real = is_real(right) ? right.constant.real : left.constant.real;
        const int b = read(entry);
        const bool used_up = drop(entry);
        const int place = take_register();
        const int instruction = emit(from_number ? Op::kSubtractFrom : at_distance(Op::kAddNumber, static_cast<int>(op) - static_cast<int>(Op::kAdd)), place, b);
        last().real = real;
        flag(instruction, static_cast<uint8_t>((used_up ? Note::kUsesUpFirst : 0) | small));
        push_temporary(place, kind, false);
        return true;
    }
    const int b = read(left), c = read(right);
    const uint8_t flags = static_cast<uint8_t>((drop(left) ? Note::kUsesUpFirst : 0) | (drop(right) ? Note::kUsesUpSecond : 0) | small);
    const int place = take_register();
    const int instruction = emit(op, place, b);
    last().more.c = static_cast<int16_t>(c);
    flag(instruction, flags);
    push_temporary(place, kind, may_be_text);
    return true;
}

bool Translator::negate_or_invert(const Original& original) {
    Entry entry = pop();
    cut(entry);
    if (original.code == Code::kNot && original.a == 'b') {
        if (entry.where == Entry::kConstant) {
            entry.constant = Value(!is_true(Value::share(entry.constant))).slot();
            push(entry);
            return true;
        }
        const int a = read(entry);
        return decide({Op::kJumpUnless, Op::kToNotBool, a, 0, false, 0, static_cast<uint8_t>(drop(entry) ? Note::kUsesUpFirst : 0)});
    }
    const int from = read(entry);
    const bool used_up = drop(entry);
    const int place = take_register();
    const int instruction = emit(original.code == Code::kNegate ? Op::kNegate : Op::kInvert, place, from);
    if (used_up) flag(instruction, Note::kUsesUpFirst);
    push_temporary(place, entry.kind, false);
    return true;
}

void Translator::leave(const Original& original) {
    Entry entry;
    int place = 0;
    if (original.code == Code::kReturn) {
        entry = pop();
        cut(entry);
        // A local variable gives its value away, it is not needed any more.
        if (entry.where == Entry::kLocal) place = place_of(entry.place);
        else temporary(place = own(entry)) = {};
    }
    while (!state_.stack.empty()) release(pop());
    for (int n = 0; n < state_.tries; n++) emit(Op::kTryEnd);
    emit(original.code == Code::kReturn ? Op::kReturn : Op::kReturnNothing, place);
}

// --- Other instructions ----------------------------------------------------------------------------------------------

void Translator::duplicate(const Original& original) {
    const int unit = stack_size(original.a);
    const int size = original.count() & 0xFF, extra = original.count() >> 8;
    const auto take = [&](int bytes) {  // the topmost entries, the lowest first
        std::vector<Entry> taken;
        while (bytes > 0 && !state_.stack.empty()) {
            taken.insert(taken.begin(), pop());
            bytes -= stack_size(taken.front().kind);
        }
        if (bytes != 0) fail("a value would be cut in two");
        return taken;
    };
    if (extra & 0x80) {  // the topmost values change places with those below them
        const std::vector<Entry> top = take(size * unit), below = take((extra >> 3 & 15) * unit);
        state_.stack.insert(state_.stack.end(), top.begin(), top.end());
        state_.stack.insert(state_.stack.end(), below.begin(), below.end());
        return;
    }
    std::vector<Entry> top = take((size + 1) * unit);
    for (int copies = 0; copies < 2; copies++) {
        for (Entry& entry : top) {
            if (copies == 0) cut(entry);
            else if (entry.where == Entry::kTemporary) temporary(entry.place).uses++;
            push(entry);
        }
    }
}

bool Translator::newer(const Original& original) {
    switch (original.number) {
        case kElement: {
            const Entry index = pop(), array = pop();
            read_element(array, index);
            return true;
        }
        case kSetElement: {
            const Entry index = pop(), array = pop(), value = pop();
            write_element(array, index, value);
            return true;
        }
        case kInnerArray: {
            const Entry index = pop(), array = pop();
            inner_array(array, index);
            return true;
        }
        case kStaticsDone: {
            const int place = take_register();
            emit(Op::kStaticsDone, place);
            push_temporary(place, 'b', false);
            return true;
        }
        case kSetStaticsDone: emit(Op::kSetStaticsDone); return true;
        case kSaveArray:
        case kRestoreArray: return true;  // it never leaves the stack here
        case kIsNullish: {
            if (state_.stack.empty()) break;
            const int a = read(state_.stack.back());
            const Fate fate = fate_of_condition(next_);
            if (!fate.jumps) fail("?? without a jump");
            else branch({Op::kJumpUndefined, Op::kCount, a, 0, false, 0, 0}, fate.if_true, fate.if_false);
            return false;
        }
        case kPushReference:
            if (original.function >= 0) push_constant('v', function_slot(original.function));
            else push_constant('v', Value::reference(static_cast<Thing>(original.whole >> 24), static_cast<int>(original.whole & 0xFFFFFF)).slot());
            return true;
        default: break;
    }
    fail("an instruction that is not known");
    return false;
}

void Translator::with(const Original& original) {
    Entry owner = pop();
    if (owner.where == Entry::kConstant && owner.constant.holds_real() && owner.constant.real == kScopeStack) owner = pop();
    keep_scopes();
    for (Entry& entry : state_.stack) {
        if (entry.where == Entry::kTemporary && temporary(entry.place).lent_by >= 0) own_lent(entry.place);
    }
    const int a = read(owner);
    const uint8_t flags = drop(owner) ? Note::kUsesUpFirst : 0;
    const uint32_t behind = original.target + 4;  // the target is the `popenv` of the block
    merge(behind);
    if (!is_settled(behind)) fail("a with block that moves values");
    const int instruction = emit(Op::kWithStart, a);
    flag(instruction, flags);
    jump_from(instruction, behind);
    go_to(next_);
}

bool Translator::with_next(const Original& original) {
    keep_scopes();
    if (original.leaves) {
        emit(Op::kWithEnd);
        return true;
    }
    for (Entry& entry : state_.stack) {
        if (entry.where == Entry::kTemporary && temporary(entry.place).lent_by >= 0) own_lent(entry.place);
    }
    merge(original.target);
    settle(original.target);
    jump_from(emit(Op::kWithNext), original.target);
    go_to(next_);
    return false;
}

}  // namespace beyond
