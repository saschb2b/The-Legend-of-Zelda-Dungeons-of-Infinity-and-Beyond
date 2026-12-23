// How GameMaker turns values into other kinds and compares them. docs/LANGUAGE.md, "Values", has the rules.
//
// Call has the same for the arguments of a function, with an error report where a value does not fit.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "script/value.h"

namespace beyond {

// --- Numbers ---------------------------------------------------------------------------------------------------------
// The number of a real, bool, int32, int64 or reference. False for everything else, also for a text.
bool to_real(const Value& value, double& number);
bool to_int64(const Value& value, int64_t& number);
// Cuts towards zero. Beyond the range it gives the nearest number, for "not a number" 0.
int64_t cut_to_int64(double number);
int32_t cut_to_int32(double number);
// Whether a condition takes a value for true: a number above 0.5, a struct, an array, a method.
bool is_true(const Value& value);

// --- Texts -----------------------------------------------------------------------------------------------------------
// What string(value) gives.
std::string to_text(const Value& value);
// What typeof(value) gives.
const char* kind_name(const Value& value);
// "sprite", "object" … as it stands in the text of a reference.
const char* thing_name(Thing thing);

// --- Comparing -------------------------------------------------------------------------------------------------------
enum class Order {
    kLess,
    kEqual,
    kGreater,
    kUnordered,  // with "not a number": all six comparisons are false, even !=
    kDifferent,  // things that have no order: only != is true
};
// `epsilon` is how far two numbers can be apart and still count as equal: Scripts::epsilon for comparisons in scripts.
Order compare(const Value& a, const Value& b, double epsilon);
enum class Comparison { kLess, kLessEqual, kEqual, kNotEqual, kGreaterEqual, kGreater };
inline bool are_equal(const Value& a, const Value& b, double epsilon) { return compare(a, b, epsilon) == Order::kEqual; }

// Whether a search in an array, list or grid takes two values for the same. It differs from == for a bool next to a text.
// Searches in arrays use Scripts::epsilon, those in ds_ structures 1e-8.
bool is_match(const Value& a, const Value& b, double epsilon);

// --- Calculating -----------------------------------------------------------------------------------------------------
enum class Sign { kAdd, kSubtract, kMultiply, kDivide, kQuotient, kRemainder, kAnd, kOr, kXor, kShiftLeft, kShiftRight };

}  // namespace beyond
