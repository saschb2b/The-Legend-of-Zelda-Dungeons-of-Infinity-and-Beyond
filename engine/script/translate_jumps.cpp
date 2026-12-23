// The translator's conditions and jumps, and the end of its work, where they are connected.
#include "script/translate.h"

#include <cmath>

namespace beyond {

namespace {

bool is_small_number(const Slot& constant) { return constant.holds_real() && std::isfinite(constant.real); }

// The instruction that jumps when this one does not.
Op opposite(Op jump) {
    if (jump >= Op::kJumpLess && jump <= Op::kJumpGreater) return at_distance(jump, 6);
    if (jump >= Op::kJumpUnlessLess && jump <= Op::kJumpUnlessGreater) return at_distance(jump, -6);
    if (jump >= Op::kJumpLessNumber && jump <= Op::kJumpGreaterNumber) return at_distance(jump, 6);
    if (jump >= Op::kJumpUnlessLessNumber && jump <= Op::kJumpUnlessGreaterNumber) return at_distance(jump, -6);
    switch (jump) {
        case Op::kJumpIf: return Op::kJumpUnless;
        case Op::kJumpUnless: return Op::kJumpIf;
        case Op::kJumpUndefined: return Op::kJumpDefined;
        default: return Op::kJumpUndefined;
    }
}

}  // namespace

// --- Conditions ------------------------------------------------------------------------------------------------------

bool Translator::compare(const Original& original) {
    Entry right = pop(), left = pop();
    cut(right);
    cut(left);
    int test = original.comparison() - 1;  // 0 <, 1 <=, 2 ==, 3 !=, 4 >=, 5 >
    if (test < 0 || test > 5) {
        fail("a comparison that is not known");
        return false;
    }
    if (left.where == Entry::kConstant && right.where != Entry::kConstant) {
        std::swap(left, right);
        if (test != 2 && test != 3) test = 5 - test;
    }
    Condition condition;
    condition.jump = at_distance(Op::kJumpLess, test);
    condition.set = at_distance(Op::kLess, test);
    if (right.where == Entry::kConstant && right.constant.kind == Kind::kUndefined && (test == 2 || test == 3) && !is_last_owner(left) && fate_of_condition(next_).jumps) {
        condition.jump = test == 2 ? Op::kJumpUndefined : Op::kJumpDefined;
        condition.a = read(left);
        drop(left);
        return decide(condition);
    }

    // Numbers that a double holds exactly can stand in the instruction.
    const Slot& constant = right.constant;
    constexpr int64_t kExact = int64_t{1} << 52;
    const bool is_int64 = constant.kind == Kind::kInt64 && constant.whole > -kExact && constant.whole < kExact;
    if (right.where == Entry::kConstant && (is_small_number(constant) || is_int64)) {
        condition.has_real = true;
        condition.real = is_int64 ? static_cast<double>(constant.whole) : constant.real;
        if (is_int64) condition.flags |= Note::kInt64Constant;
        condition.jump = at_distance(Op::kJumpLessNumber, test);
        condition.set = at_distance(Op::kLessNumber, test);
        condition.a = read(left);
        if (drop(left)) condition.flags |= Note::kUsesUpFirst;
        return decide(condition);
    }
    condition.a = read(left);
    condition.b = read(right);
    if (drop(left)) condition.flags |= Note::kUsesUpFirst;
    if (drop(right)) condition.flags |= Note::kUsesUpSecond;
    return decide(condition);
}

// What becomes of the condition that lies on the stack when the code goes on at an address.
Translator::Fate Translator::fate_of_condition(uint32_t at) const {
    bool negated = false;
    for (int steps = 0; steps < 16 && at < code_.size && original_at_[at / 4] >= 0; steps++) {
        const Original& original = originals_[static_cast<size_t>(original_at_[at / 4])];
        const uint32_t next = at + original.size;
        switch (original.code) {
            case Code::kJump: at = original.target; break;
            case Code::kNot:
                if (original.a != 'b') return {};
                negated = !negated;
                at = next;
                break;
            case Code::kJumpTrue:
            case Code::kJumpFalse:
                if (negated == (original.code == Code::kJumpTrue)) return {true, next, original.target};
                return {true, original.target, next};
            default: return {};
        }
    }
    return {};
}

// Turns a condition into a jump if that is all it is there for, or into a value. True if the block goes on.
bool Translator::decide(const Condition& condition) {
    const Fate fate = fate_of_condition(next_);
    if (fate.jumps) {
        branch(condition, fate.if_true, fate.if_false);
        return false;
    }
    const int place = take_register();
    const int instruction = emit(condition.set, place, condition.a);
    if (condition.has_real) last().real = condition.real;
    else last().more.c = static_cast<int16_t>(condition.b);
    flag(instruction, condition.flags);
    push_temporary(place, 'b', false);
    return true;
}

void Translator::branch(const Condition& condition, uint32_t if_true, uint32_t if_false) {
    // What is only lent does not outlive the block.
    for (const Entry& entry : state_.stack) {
        if (entry.where == Entry::kTemporary && temporary(entry.place).lent_by >= 0) own_lent(entry.place);
    }
    const auto jump = [&](Op op) {
        const int instruction = emit(op, condition.a, condition.b);
        if (condition.has_real) last().real = condition.real;
        flag(instruction, condition.flags);
        return instruction;
    };
    merge(if_true);
    merge(if_false);
    const bool true_is_settled = is_settled(if_true), false_is_settled = is_settled(if_false);
    // The block that comes next in the code needs no jump.
    const bool true_comes_next = if_true > block_ && (if_false <= block_ || if_true < if_false);
    if (false_is_settled && (!true_is_settled || true_comes_next)) {
        jump_from(jump(opposite(condition.jump)), if_false);
        go_to(if_true);
    } else if (true_is_settled) {
        jump_from(jump(condition.jump), if_true);
        go_to(if_false);
    } else {
        const int instruction = jump(opposite(condition.jump));
        const State before = state_;
        go_to(if_true);
        state_ = before;
        inner_jumps_.emplace_back(instruction, static_cast<int>(routine_.instructions.size()));
        go_to(if_false);
    }
}

void Translator::jump_if(const Original& original) {
    Entry entry = pop();
    cut(entry);
    const bool on_true = original.code == Code::kJumpTrue;
    if (entry.where == Entry::kConstant) {
        go_to((entry.constant.real != 0) == on_true ? original.target : next_);
        return;
    }
    Condition condition;
    condition.jump = Op::kJumpIf;
    condition.a = read(entry);
    if (drop(entry)) condition.flags = Note::kUsesUpFirst;
    branch(condition, on_true ? original.target : next_, on_true ? next_ : original.target);
}

// --- The end ---------------------------------------------------------------------------------------------------------

// Connects the jumps, takes out what no path reaches and jumps that only go to the next instruction.
void Translator::finish() {
    std::vector<Instruction>& code = routine_.instructions;
    const size_t count = code.size();
    std::vector<int> target(count, -1);
    for (const Jump& jump : jumps_) target[static_cast<size_t>(jump.instruction)] = labels_.at(jump.target);
    for (const auto& [instruction, to] : inner_jumps_) target[static_cast<size_t>(instruction)] = to;
    const auto op_at = [&](int at) { return static_cast<Op>(code[static_cast<size_t>(at)].run); };
    for (int& to : target) {
        for (int steps = 0; to >= 0 && op_at(to) == Op::kJump && steps < 100; steps++) to = target[static_cast<size_t>(to)];
    }

    std::vector<bool> reached(count, false);
    std::vector<int> open = {labels_.at(code_.offset)};
    while (!open.empty()) {
        int at = open.back();
        open.pop_back();
        while (!reached[static_cast<size_t>(at)]) {
            reached[static_cast<size_t>(at)] = true;
            const int to = target[static_cast<size_t>(at)];
            const Op op = op_at(at);
            if (op == Op::kJump) {
                at = to;
                continue;
            }
            if (to >= 0) open.push_back(to);
            if (op == Op::kReturn || op == Op::kReturnNothing || op == Op::kFail) break;
            at++;
        }
    }
    // From behind, so that it is known what comes next. A jump to it is not needed. A jump back to a condition that would leave
    // the loop, which is how nearly every loop ends, asks for the condition itself.
    int next_kept = -1;
    const auto is_next = [&](int to) {
        while (to < static_cast<int>(count) && !reached[static_cast<size_t>(to)]) to++;
        return to == next_kept;
    };
    for (size_t at = count; at-- > 0;) {
        if (!reached[at]) continue;
        const int to = target[at];
        if (op_at(static_cast<int>(at)) == Op::kJump) {
            if (to > static_cast<int>(at) && is_next(to)) {
                reached[at] = false;
                continue;
            }
            const Op op = op_at(to);
            const int distance = static_cast<int>(at) - to;
            if (op >= Op::kJumpLess && op <= Op::kJumpDefined && op != Op::kJump && distance > 0 && distance < INT16_MAX && is_next(target[static_cast<size_t>(to)])) {
                code[at] = code[static_cast<size_t>(to)];
                code[at].run = static_cast<int32_t>(opposite(op));
                routine_.notes[at] = routine_.notes[static_cast<size_t>(to)];
                routine_.notes[at].op = opposite(op);
                target[at] = to + 1;
            }
        }
        next_kept = static_cast<int>(at);
    }

    std::vector<int> place(count + 1, 0);
    int kept = 0;
    for (size_t at = 0; at < count; at++) {
        place[at] = kept;
        kept += reached[at];
    }
    place[count] = kept;
    for (size_t at = 0; at < count; at++) {
        if (!reached[at]) continue;
        Instruction& instruction = code[at];
        if (target[at] >= 0) {
            const int distance = place[static_cast<size_t>(target[at])] - place[at];
            const Op op = static_cast<Op>(instruction.run);
            if (op >= Op::kJumpLessNumber && op <= Op::kJumpUnlessGreaterNumber) {
                instruction.b = static_cast<int16_t>(distance);
                if (instruction.b != distance) fail("a jump that is too long");
            } else {
                instruction.more.number = distance;
            }
        }
        code[static_cast<size_t>(place[at])] = instruction;
        routine_.notes[static_cast<size_t>(place[at])] = routine_.notes[at];
    }
    code.resize(static_cast<size_t>(kept));
    routine_.notes.resize(static_cast<size_t>(kept));
    code.shrink_to_fit();
    routine_.notes.shrink_to_fit();

    routine_.registers = registers_;
    routine_.locals = static_cast<int16_t>(local_places_.size());
    routine_.local_names.resize(local_places_.size());
    for (const auto& [name, number] : local_numbers_) routine_.local_names[static_cast<size_t>(local_places_[static_cast<size_t>(number)])] = name;
}

}  // namespace beyond
