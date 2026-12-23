// The slower parts of Call, script/function.h.
#include <algorithm>
#include <cstdarg>
#include <cstdio>

#include "script/convert.h"
#include "script/function.h"
#include "script/scripts.h"

namespace beyond {

const Value& Call::undefined() {
    static const Value value;
    return value;
}

void Call::release() {
    for (int i = 0; i < count_; i++) {
        if (i >= kMostLent || (owned_ >> i & 1)) count_down(first_[-i]);
    }
}

// --- Arguments -------------------------------------------------------------------------------------------------------

void Call::wrong_kind(int i, const char* expected) { fail("argument %d is %s and not %s", i, kind_name((*this)[i]), expected); }

double Call::other_real(int i) {
    double number = 0;
    if (!to_real((*this)[i], number)) wrong_kind(i, "a number");
    return number;
}

int Call::whole(int i) { return cut_to_int32(real(i)); }

int64_t Call::int64(int i) {
    int64_t number = 0;
    if (!to_int64((*this)[i], number)) wrong_kind(i, "a number");
    return number;
}

bool Call::yes(int i) { return is_true((*this)[i]); }

const Text& Call::text(int i) {
    if (i < count_ && ((*this)[i].is_number() || (*this)[i].is_reference())) {
        // The text takes the place of the number, so it lasts as long as the call.
        first_[-i] = Value(to_text((*this)[i])).let_go();
        if (i < kMostLent) owned_ |= 1u << i;
    }
    if (const Text* text = (*this)[i].text()) return *text;
    wrong_kind(i, "a text");
    return empty_text();
}

Array* Call::array(int i) {
    Array* array = (*this)[i].array();
    if (!array) wrong_kind(i, "an array");
    return array;
}

Struct* Call::structure(int i) {
    Struct* structure = (*this)[i].structure();
    if (!structure) wrong_kind(i, "a struct");
    return structure;
}

Stretch Call::stretch(int i, size_t size_of_all) {
    const int64_t size = static_cast<int64_t>(size_of_all);
    int64_t first = whole(i, 0);
    if (first < 0) first += size;
    int64_t count = whole(i + 1, static_cast<int>(size));
    const int step = count < 0 ? -1 : 1;
    // Only the places that exist.
    if (step > 0) {
        if (first < 0) count += first, first = 0;
        count = std::min(count, size - first);
    } else {
        count = -count;
        if (first >= size) count -= first - (size - 1), first = size - 1;
        count = std::min(count, first + 1);
    }
    if (count <= 0) return {};
    return {static_cast<size_t>(first), static_cast<int>(count), step};
}

// --- Errors and scripts ----------------------------------------------------------------------------------------------

Value Call::fail(const char* format, ...) {
    char message[512];
    const int length = snprintf(message, sizeof message, "%s: ", name_);
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(message + length, sizeof message - static_cast<size_t>(length), format, arguments);
    va_end(arguments);
    scripts_.fail(message);
    return {};
}

bool Call::failed() const { return scripts_.failed(); }

Value Call::run(const Value& function, const Value* arguments, int count) { return scripts_.call(function, self, other, arguments, count); }
Value Call::run(const Value& function, std::initializer_list<Value> arguments) {
    return run(function, arguments.begin(), static_cast<int>(arguments.size()));
}

Memory& Call::memory() const { return scripts_.memory; }
Engine& Call::engine() const { return scripts_.engine; }

}  // namespace beyond
