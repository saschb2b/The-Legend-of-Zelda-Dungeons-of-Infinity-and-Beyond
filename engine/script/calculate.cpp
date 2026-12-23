// Arithmetic and comparisons with anything else than two doubles, by the rules of rules.cpp.
#include <cmath>

#include "script/convert.h"
#include "script/interpreter.h"

namespace beyond {

namespace {

Slot slot_of_real(double number) {
    Slot slot = slot_of(Kind::kReal);
    slot.real = number;
    return slot;
}

Sign sign_of(Op op) {
    if (op >= Op::kAdd && op <= Op::kRemainder) return static_cast<Sign>(static_cast<int>(op) - static_cast<int>(Op::kAdd));
    if (op >= Op::kAddNumber && op <= Op::kRemainderNumber) return static_cast<Sign>(static_cast<int>(op) - static_cast<int>(Op::kAddNumber));
    switch (op) {
        case Op::kSubtractFrom: return Sign::kSubtract;
        case Op::kAnd: return Sign::kAnd;
        case Op::kOr: return Sign::kOr;
        case Op::kXor: return Sign::kXor;
        case Op::kShiftLeft: return Sign::kShiftLeft;
        default: return Sign::kShiftRight;
    }
}

}  // namespace

bool Interpreter::calculate(Instruction* i, Slot* r) {
    const Note known = note(i);
    const Sign sign = sign_of(known.op);
    const bool has_number = known.op >= Op::kAddNumber && known.op <= Op::kSubtractFrom;
    // These hold the operands until the end, so that they go away whatever comes.
    const Value first = known.flags & Note::kUsesUpFirst ? Value::adopt(r[i->b]) : Value::share(r[i->b]);
    const Value second = has_number ? Value(i->real) : known.flags & Note::kUsesUpSecond ? Value::adopt(r[i->more.c]) : Value::share(r[i->more.c]);
    const Value& left = known.op == Op::kSubtractFrom ? second : first;
    const Value& right = known.op == Op::kSubtractFrom ? first : second;

    return Rules::calculate(sign, left, right, known.flags & Note::kSmallConstant, r[i->a]);
}

bool Interpreter::convert(Instruction* i, Slot* r) {
    const Note known = note(i);
    const Value value = known.flags & Note::kUsesUpFirst ? Value::adopt(r[i->b]) : Value::share(r[i->b]);
    if (known.op == Op::kNegate) return negate(value, r[i->a]);
    if (known.op == Op::kToBool || known.op == Op::kToNotBool) {
        r[i->a] = Value(is_true(value) == (known.op == Op::kToBool)).slot();
        return true;
    }
    double real;
    int64_t whole;
    if (!to_real(value, real) || !to_int64(value, whole)) return fail("%s is no number", kind_name(value));
    switch (known.op) {
        case Op::kToReal: r[i->a] = slot_of_real(real); break;
        case Op::kToWhole: r[i->a] = slot_of_real(std::trunc(real)); break;
        case Op::kToInt64: r[i->a] = slot_of(Kind::kInt64, whole); break;
        default: r[i->a] = slot_of(Kind::kInt64, ~whole);
    }
    return true;
}

bool Interpreter::compare(const Instruction* i, const Slot& left, const Slot& right) {
    const Note known = note(i);
    const bool jumps = known.op >= Op::kJumpLess;
    const int form = static_cast<int>(known.op) - static_cast<int>(jumps ? Op::kJumpLess : Op::kLess);
    const bool has_number = form >= (jumps ? 12 : 6);
    Slot number = slot_of_real(i->real);
    if (known.flags & Note::kInt64Constant) number = slot_of(Kind::kInt64, static_cast<int64_t>(i->real));

    const bool answer = Rules::compare(static_cast<Comparison>(form % 6), as_value(left), as_value(has_number ? number : right));
    if (known.flags & Note::kUsesUpFirst) count_down(left);
    if (known.flags & Note::kUsesUpSecond) count_down(right);
    return answer;
}

bool Interpreter::is_taken(const Instruction* i, const Slot& value) {
    const Note known = note(i);
    const bool truth = is_true(as_value(value));
    if (known.flags & Note::kUsesUpFirst) count_down(value);
    return truth == (known.op == Op::kJumpIf);
}

}  // namespace beyond
