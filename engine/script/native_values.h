// Belongs to script/native.h: errors, constants, numbers and comparisons.
#pragma once

#include <cmath>
#include <limits>
#include <type_traits>
#include <utility>

#include "script/convert.h"
#include "script/now.h"
#include "script/text.h"
#include "script/value.h"

namespace beyond::native {

#define BEYOND_LIKELY(test) __builtin_expect(!!(test), 1)

// --- Errors ----------------------------------------------------------------------------------------------------------

inline bool failed() { return __builtin_expect(now.failed, 0); }
// Whether a loop goes on: not after an error in its condition.
inline bool go(bool test) { return test && !failed(); }

[[gnu::cold]] void note_place(const char* function, const char* file, int line);  // for the trace of the error

// The function that is running, for messages about errors. `return here.left(12);` notes that an error has ended it in line 12.
template <typename Answer>
struct Here {
    const char* function;
    const char* file;

    [[gnu::cold, gnu::noinline]] Answer left(int line) const {
        note_place(function, file, line);
        return Answer();
    }
    // return here.answer(12, …) for something that can fail.
    template <typename T>
    Answer answer(int line, T&& value) const {
        if (failed()) return left(line);
        return Answer(std::forward<T>(value));
    }
};

#define BEYOND_JOIN_NOW(a, b) a##b
#define BEYOND_JOIN(a, b) BEYOND_JOIN_NOW(a, b)
// Behind a statement that can fail: the number is its line in the script.
#define CHECK(line) \
    if (failed()) return here.left(line)
// IF(12, test) { … } else { … }, for a test that can fail.
#define IF(line, ...)                                                                              \
    if (const bool BEYOND_JOIN(test_, __LINE__) = (__VA_ARGS__); failed()) return here.left(line); \
    else if (BEYOND_JOIN(test_, __LINE__))
// The same for `switch`. Its value is made by case_of or find_case.
#define SWITCH(line, ...)                                                                         \
    if (const int BEYOND_JOIN(case_, __LINE__) = (__VA_ARGS__); failed()) return here.left(line); \
    else switch (BEYOND_JOIN(case_, __LINE__))
// All three inside of `try`, where an error leads to a label.
#define TRY_CHECK(line, label) \
    if (failed()) goto label
#define TRY_IF(line, label, ...)                                                       \
    if (const bool BEYOND_JOIN(test_, __LINE__) = (__VA_ARGS__); failed()) goto label; \
    else if (BEYOND_JOIN(test_, __LINE__))
#define TRY_SWITCH(line, label, ...)                                                  \
    if (const int BEYOND_JOIN(case_, __LINE__) = (__VA_ARGS__); failed()) goto label; \
    else switch (BEYOND_JOIN(case_, __LINE__))

// `throw`, and what `catch` gets. Taking it means that nothing has failed any more.
void throw_value(const Value& value);
Value take_error();

// Stands in functions that can lead back to themselves, so that one that never comes to an end is an error and no crash.
class Recursion {
public:
    Recursion() { now.depth++; }
    ~Recursion() { now.depth--; }
    Recursion(const Recursion&) = delete;
    Recursion& operator=(const Recursion&) = delete;
    bool is_too_deep() const { return !BEYOND_LIKELY(now.depth <= kMost) && give_up(); }

private:
    static constexpr int kMost = 1000;
    [[gnu::cold]] static bool give_up();
};

// --- Constants -------------------------------------------------------------------------------------------------------
// A number of C++ is a real of the scripts, a bool a bool, and an int64_t an int64, such as the name of an enum. An `int` is a whole number
// that stands in the text of the script.

constexpr double kInfinity = std::numeric_limits<double>::infinity(), kNaN = std::numeric_limits<double>::quiet_NaN();

// Turns into a Value wherever one is wanted.
struct Constant {
    Slot slot;
    operator const Value&() const { return as_value(slot); }
};
inline constexpr Constant undefined{Slot(Kind::kUndefined)}, null_pointer{Slot(Kind::kPointer)};

// One of the game's sprites, sounds, objects …
struct Asset {
    Thing thing;
    int number;
    operator Value() const { return Value::reference(thing, number); }
};

// A text that stands in a script: TEXT("Hello"). It is there from the start and never goes.
template <size_t kSize>
struct FixedText {
    Text text;
    char bytes[kSize];
};
constexpr uint32_t count_letters(const char* bytes, size_t size) {
    uint32_t count = 0;
    for (size_t i = 0; i < size; i++) count += (static_cast<unsigned char>(bytes[i]) & 0xC0) != 0x80;
    return count;
}
#define TEXT(letters)                                                                                                                          \
    ([]() -> const Value& {                                                                                                                    \
        static FixedText<sizeof(letters)> the_text = {{{1u << 30}, sizeof(letters) - 1, count_letters(letters, sizeof(letters) - 1), 0, 0}, letters}; \
        static constexpr Slot the_slot(&the_text.text);                                                                                        \
        return as_value(the_slot);                                                                                                             \
    }())

// Anything as a Value of the kind that it has in the scripts.
inline const Value& to_value(const Value& value) { return value; }
inline Value to_value(Value&& value) { return std::move(value); }
inline Value to_value(double number) { return number; }
inline Value to_value(int number) { return number; }
inline Value to_value(bool yes) { return yes; }
inline Value to_value(int64_t number) { return Value::int64(number); }
inline Value to_value(Asset asset) { return asset; }
inline const Value& to_value(const Constant& constant) { return constant; }

// Only in code that was made with --check-kinds: says so if a value is of a kind that the compiler has ruled out for this place. `kinds`
// has a bit for each that it allows, see compiler/kinds.py.
const Value& expect(const Value& value, unsigned kinds, const char* place);

// --- Numbers and truth -----------------------------------------------------------------------------------------------

double other_real(const Value& value);  // fails if it is no number
int64_t other_int64(const Value& value);

inline double real(const Value& value) { return BEYOND_LIKELY(value.holds_real()) ? value.real() : other_real(value); }
inline double real(double number) { return number; }
inline double real(int number) { return number; }
inline double real(bool yes) { return yes; }
inline double real(int64_t number) { return static_cast<double>(number); }
inline double real(Asset asset) { return asset.number; }
inline int64_t int64(const Value& value) { return value.kind() == Kind::kInt64 ? value.int64() : other_int64(value); }

inline bool yes(double number) { return number > 0.5; }
inline bool yes(int64_t number) { return number > 0; }
inline bool yes(const Value& value) { return BEYOND_LIKELY(value.holds_real()) ? value.real() > 0.5 : is_true(value); }

// A place in an array: cut towards zero. What cannot be one becomes -1.
inline int whole(double number) { return std::fabs(number) < 0x1p31 ? static_cast<int>(number) : -1; }
// How often `repeat` goes round.
inline int64_t times(double number) { return failed() ? 0 : cut_to_int64(number); }

inline bool is_undefined(const Value& value) { return value.is_undefined(); }
inline bool is_nullish(const Value& value) { return value.is_undefined() || (value.kind() == Kind::kPointer && value.int64() == 0); }
// a ?? b
inline const Value& or_else(const Value& a, const Value& b) { return is_nullish(a) ? b : a; }

namespace inside {
// Whether something is a number that a double can stand for, and that double.
inline bool is_real(const Value& value) { return value.holds_real(); }
inline bool is_real(const Constant&) { return false; }
inline bool is_real(Asset) { return false; }
template <typename Number>
std::enable_if_t<std::is_arithmetic_v<Number>, bool> is_real(Number) { return true; }
inline double number(const Value& value) { return value.real(); }
inline double number(const Constant&) { return 0; }
inline double number(Asset) { return 0; }
template <typename Number>
std::enable_if_t<std::is_arithmetic_v<Number>, double> number(Number number) { return static_cast<double>(number); }

template <typename T>
constexpr bool kIsConstant = std::is_same_v<T, int> || std::is_same_v<T, int64_t>;
}  // namespace inside

// --- Calculating -----------------------------------------------------------------------------------------------------
// For operands whose kinds are only known now. Two reals simply are `a + b` in the code.

// With `small_constant`, one of both is a whole constant, which counts as an int32 beside an int64 (docs/LANGUAGE.md).
Value calculate(Sign sign, const Value& a, const Value& b, bool small_constant);
Value negate(const Value& value);

template <typename A, typename B>
Value calculate_other(Sign sign, const A& a, const B& b) {
    return calculate(sign, to_value(a), to_value(b), std::is_same_v<A, int> || std::is_same_v<B, int>);
}
#define BEYOND_CALCULATE(name, sign, kind)                                                                            \
    template <typename A, typename B>                                                                                 \
    Value name(const A& a, const B& b) {                                                                              \
        if (BEYOND_LIKELY(inside::is_real(a) && inside::is_real(b))) return inside::number(a) sign inside::number(b); \
        return calculate_other(Sign::kind, a, b);                                                                     \
    }
BEYOND_CALCULATE(add, +, kAdd)
BEYOND_CALCULATE(subtract, -, kSubtract)
BEYOND_CALCULATE(multiply, *, kMultiply)
BEYOND_CALCULATE(divide, /, kDivide)
#undef BEYOND_CALCULATE
template <typename A, typename B>
Value quotient_of(const A& a, const B& b) { return calculate_other(Sign::kQuotient, a, b); }
template <typename A, typename B>
Value remainder_of(const A& a, const B& b) { return calculate_other(Sign::kRemainder, a, b); }

// `div` and `%` of two reals, first for the numbers that turn up nearly always.
double other_quotient(double a, double b);
double other_remainder(double a, double b);
inline double quotient(double a, double b) {
    if (std::fabs(a) < 0x1p31 && std::fabs(b) < 0x1p31 && static_cast<int32_t>(b) != 0) return static_cast<int32_t>(a) / static_cast<int32_t>(b);
    return other_quotient(a, b);
}
inline double remainder(double a, double b) {
    if (a >= 0 && a < 0x1p31 && std::fabs(b) < 0x1p31) {
        if (a < b) return a;
        const int32_t x = static_cast<int32_t>(a), y = static_cast<int32_t>(b);
        if (y > 0 && x == a && y == b) return x % y;
    }
    return other_remainder(a, b);
}

// The bits of whole numbers. A real is cut towards zero.
inline int64_t bits(double number) { return std::fabs(number) < 0x1p62 ? static_cast<int64_t>(number) : cut_to_int64(number); }
inline int64_t bits(bool yes) { return yes; }
inline int64_t bits(const Value& value) { return value.holds_real() ? bits(value.real()) : int64(value); }
inline int64_t shift_left(int64_t a, int64_t b) { return static_cast<int64_t>(static_cast<uint64_t>(a) << (b & 63)); }
inline int64_t shift_right(int64_t a, int64_t b) { return a >> (b & 63); }

// --- Comparing -------------------------------------------------------------------------------------------------------

// Numbers that are not further apart than the epsilon are equal. With a constant on one side nothing can be endless or no number on both
// sides, which two numbers have to look out for.
bool compare(Comparison form, const Value& a, const Value& b);

#define BEYOND_COMPARE(name, form, test, endless)                                                    \
    template <typename A, typename B>                                                                \
    bool name(const A& a, const B& b) {                                                              \
        if (BEYOND_LIKELY(inside::is_real(a) && inside::is_real(b))) {                               \
            const double x = inside::number(a), y = inside::number(b), d = x - y, e = now.epsilon;   \
            if constexpr (inside::kIsConstant<A> || inside::kIsConstant<B>) return test;             \
            else return (test) || (endless);                                                         \
        }                                                                                            \
        return compare(Comparison::form, to_value(a), to_value(b));                                  \
    }
BEYOND_COMPARE(less, kLess, d < -e, false)
BEYOND_COMPARE(less_equal, kLessEqual, d <= e, x == y)
BEYOND_COMPARE(equal, kEqual, std::fabs(d) <= e, x == y)
BEYOND_COMPARE(not_equal, kNotEqual, std::fabs(d) > e, x != x && y != y)
BEYOND_COMPARE(greater_equal, kGreaterEqual, d >= -e, x == y || (x != x && y != y))
BEYOND_COMPARE(greater, kGreater, d > e, x != x && y != y)
#undef BEYOND_COMPARE

// References next to an asset, or to a number such as `noone`.
inline bool equal(const Value& value, Asset asset) {
    if (value.is_reference()) return value.reference().number == asset.number && value.reference().thing == asset.thing;
    return compare(Comparison::kEqual, value, asset);
}
inline bool equal(const Value& value, int number) {
    if (value.is_reference()) return value.reference().number == number;
    return equal<Value, int>(value, number);
}
inline bool not_equal(const Value& value, Asset asset) {
    if (value.is_reference()) return value.reference().number != asset.number || value.reference().thing != asset.thing;
    return compare(Comparison::kNotEqual, value, asset);
}
inline bool not_equal(const Value& value, int number) {
    if (value.is_reference()) return value.reference().number != number;
    return not_equal<Value, int>(value, number);
}

// For `switch` over whole numbers: the one that a value is equal to, kNoCase if there is none.
constexpr int kNoCase = INT32_MIN;
int other_case(const Value& value);
inline int case_of(double number) {
    if (!(std::fabs(number) < 0x1p31)) return kNoCase;
    const int nearest = static_cast<int>(number + (number < 0 ? -0.5 : 0.5));
    return std::fabs(number - nearest) <= now.epsilon ? nearest : kNoCase;
}
inline int case_of(int64_t number) { return static_cast<int>(number) == number ? static_cast<int>(number) : kNoCase; }
inline int case_of(bool yes) { return yes; }
inline int case_of(const Value& value) { return BEYOND_LIKELY(value.holds_real()) ? case_of(value.real()) : other_case(value); }
// The same over assets of one kind: switch (case_of(value, Thing::kObject)) { case oLink.number: …
inline int case_of(const Value& value, Thing thing) {
    if (value.is_reference()) return value.reference().thing == thing ? value.reference().number : kNoCase;
    return case_of(value);
}
// For everything else: the place of the first one that is equal, or how many there are.
template <typename Whom, typename... Cases>
int find_case(const Whom& value, const Cases&... cases) {
    int place = 0;
    (void)((equal(value, cases) || (place++, false)) || ...);
    return place;
}

}  // namespace beyond::native
