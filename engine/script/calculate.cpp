// Arithmetic and comparisons with anything else than two doubles. docs/LANGUAGE.md has the rules.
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

// What a calculation does, whatever its form.
enum class Sign { kAdd, kSubtract, kMultiply, kDivide, kQuotient, kRemainder, kAnd, kOr, kXor, kShiftLeft, kShiftRight };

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

// Whole numbers of 64 bits, which run over at their ends. `/`, `div` and `%` need a `y` that is not 0.
int64_t calculate_whole(Sign sign, int64_t x, int64_t y) {
    const uint64_t a = static_cast<uint64_t>(x), b = static_cast<uint64_t>(y);
    switch (sign) {
        case Sign::kAdd: return static_cast<int64_t>(a + b);
        case Sign::kSubtract: return static_cast<int64_t>(a - b);
        case Sign::kMultiply: return static_cast<int64_t>(a * b);
        case Sign::kDivide:
        case Sign::kQuotient: return y == -1 ? static_cast<int64_t>(0 - a) : x / y;
        case Sign::kRemainder: return y == -1 ? 0 : x % y;
        case Sign::kAnd: return x & y;
        case Sign::kOr: return x | y;
        case Sign::kXor: return x ^ y;
        case Sign::kShiftLeft: return static_cast<int64_t>(a << (b & 63));
        case Sign::kShiftRight: return x >> (b & 63);
    }
    return 0;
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

    if (sign == Sign::kAdd && left.text() && right.text()) {
        r[i->a] = slot_of(join(*left.text(), *right.text()).let_go());
        return true;
    }
    double x, y;
    if (!to_real(left, x) || !to_real(right, y)) {
        const Value& wrong = to_real(left, x) ? right : left;
        if (sign == Sign::kAdd && (left.text() || right.text())) return fail("a text and a %s cannot be added", kind_name(left.text() ? right : left));
        return fail("%s is no number to calculate with", kind_name(wrong));
    }

    const bool int64_left = left.kind() == Kind::kInt64, int64_right = right.kind() == Kind::kInt64;
    const auto is_small = [&](const Value& value) { return value.kind() == Kind::kInt32 || (known.flags & Note::kSmallConstant); };
    bool is_whole = false;
    switch (sign) {
        case Sign::kAdd:
        case Sign::kSubtract:
        case Sign::kMultiply:
        case Sign::kRemainder: is_whole = (int64_left && (int64_right || is_small(right))) || (int64_right && is_small(left)); break;
        case Sign::kDivide: is_whole = int64_left && int64_right; break;
        case Sign::kQuotient: is_whole = int64_right || (int64_left && is_small(right)); break;
        default: is_whole = true;
    }
    int64_t whole_x = 0, whole_y = 0;
    if (is_whole || sign == Sign::kQuotient) to_int64(left, whole_x), to_int64(right, whole_y);
    const bool divides = sign == Sign::kQuotient || sign == Sign::kRemainder || (sign == Sign::kDivide && is_whole);
    if (divides && (is_whole || sign == Sign::kQuotient ? whole_y == 0 : y == 0)) return fail("a division by 0");
    if (is_whole) {
        r[i->a] = slot_of(Kind::kInt64, calculate_whole(sign, whole_x, whole_y));
        return true;
    }
    double result = 0;
    switch (sign) {
        case Sign::kAdd: result = x + y; break;
        case Sign::kSubtract: result = x - y; break;
        case Sign::kMultiply: result = x * y; break;
        case Sign::kDivide: result = x / y; break;
        case Sign::kQuotient: result = static_cast<double>(calculate_whole(sign, whole_x, whole_y)); break;
        default: result = std::fmod(x, y);
    }
    r[i->a] = slot_of_real(result);
    return true;
}

bool Interpreter::convert(Instruction* i, Slot* r) {
    const Note known = note(i);
    const Value value = known.flags & Note::kUsesUpFirst ? Value::adopt(r[i->b]) : Value::share(r[i->b]);
    double real;
    int64_t whole;
    if (known.op == Op::kToBool || known.op == Op::kToNotBool) {
        r[i->a] = Value(is_true(value) == (known.op == Op::kToBool)).slot();
        return true;
    }
    if (!to_real(value, real) || !to_int64(value, whole)) return fail("%s is no number", kind_name(value));
    switch (known.op) {
        case Op::kToReal: r[i->a] = slot_of_real(real); break;
        case Op::kToWhole: r[i->a] = slot_of_real(std::trunc(real)); break;
        case Op::kToInt64: r[i->a] = slot_of(Kind::kInt64, whole); break;
        case Op::kNegate: r[i->a] = value.kind() == Kind::kInt64 ? slot_of(Kind::kInt64, calculate_whole(Sign::kSubtract, 0, whole)) : slot_of_real(-real); break;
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

    const Order order = beyond::compare(as_value(left), as_value(has_number ? number : right), scripts_.epsilon);
    if (known.flags & Note::kUsesUpFirst) count_down(left);
    if (known.flags & Note::kUsesUpSecond) count_down(right);
    switch (form % 6) {
        case 0: return order == Order::kLess;
        case 1: return order == Order::kLess || order == Order::kEqual;
        case 2: return order == Order::kEqual;
        case 3: return order != Order::kEqual && order != Order::kUnordered;
        case 4: return order == Order::kGreater || order == Order::kEqual;
        default: return order == Order::kGreater;
    }
}

bool Interpreter::is_taken(const Instruction* i, const Slot& value) {
    const Note known = note(i);
    const bool truth = is_true(as_value(value));
    if (known.flags & Note::kUsesUpFirst) count_down(value);
    return truth == (known.op == Op::kJumpIf);
}

}  // namespace beyond
