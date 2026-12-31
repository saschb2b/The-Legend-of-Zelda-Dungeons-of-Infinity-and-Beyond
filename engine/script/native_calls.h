// Belongs to script/native.h: calls between the C++ code of the scripts, functions that are values, those that are still interpreted, and
// those of the library.
#pragma once

#include <initializer_list>

#include "script/function.h"
#include "script/native_access.h"
#include "script/scripts.h"
#include "script/struct.h"

namespace beyond {

// Runs a function of the library for C++ code. The slots stay with the caller.
struct NativeCall {
    static Value run(const Function& function, Struct& self, Struct& other, Slot* slots, int count) {
        Call call(*native::now.scripts, function.name, slots + (count > 0 ? count - 1 : 0), count, 0, &self, &other);
        if (__builtin_expect(count < function.least || count > function.most, 0)) return refuse(call);
        return function.run(call);
    }
    [[gnu::cold]] static Value refuse(Call& call);
};

namespace native {

// --- The library -----------------------------------------------------------------------------------------------------

// An argument that is only lent: nothing is counted.
struct Lent {
    Kind kind;
    union {
        double real;
        int64_t whole;
        Reference reference;
        Counted* counted;
    };
    Lent(const Value& value) : kind(value.kind()), whole(value.slot().whole) {}
    Lent(const Constant& constant) : kind(constant.slot.kind), whole(constant.slot.whole) {}
    Lent(double number) : kind(Kind::kReal), real(number) {}
    Lent(int number) : kind(Kind::kReal), real(number) {}
    Lent(bool yes) : kind(Kind::kBool), real(yes) {}
    Lent(int64_t number) : kind(Kind::kInt64), whole(number) {}
    Lent(Asset asset) : kind(Kind::kReference), reference{asset.number, asset.thing} {}

    Slot slot() const {
        Slot slot(kind);
        slot.whole = whole;
        return slot;
    }
};

// A function of the library. Nothing happens after an error.
template <typename... Arguments>
Value call_library(int function, Struct& self, Struct& other, Arguments... arguments) {
    if (failed()) return {};
    Slot slots[sizeof...(arguments) + 1];  // the last argument comes first
    if constexpr (sizeof...(arguments) > 0) {
        size_t place = sizeof...(arguments);
        ((slots[--place] = Lent(arguments).slot()), ...);
    }
    return NativeCall::run(*now.library[function], self, other, slots, static_cast<int>(sizeof...(arguments)));
}
// The same for one that does not ask who called it.
template <typename... Arguments>
Value call_library(int function, Arguments... arguments) { return call_library(function, global_struct(), global_struct(), arguments...); }
// Answers of a kind that is known. After an error there is none.
inline double number_in(const Value& answer) { return BEYOND_LIKELY(answer.holds_real()) ? answer.real() : 0; }
inline bool truth_in(const Value& answer) { return answer.kind() == Kind::kBool && answer.real() != 0; }
inline int64_t whole_in(const Value& answer) { return answer.kind() == Kind::kInt64 ? answer.int64() : 0; }

// --- Functions that are only known now -------------------------------------------------------------------------------

Value run_value(Struct& self, const Value& function, std::initializer_list<Value> arguments);
Value run_member(Struct& self, Struct& on, Place& at, std::initializer_list<Value> arguments);
Value run_member(Struct& self, const Value& on, Place& at, std::initializer_list<Value> arguments);
Value run_global(Struct& self, Global function, std::initializer_list<Value> arguments);
Value run_foreign(int function, Struct& self, Struct& other, std::initializer_list<Value> arguments);
Value run_constructor(Struct& self, const Value& constructor, std::initializer_list<Value> arguments);

// Calls a function that is a value. If it is not bound to anybody, it runs for `self`.
template <typename... Arguments>
Value call(Struct& self, const Value& function, Arguments&&... arguments) {
    return run_value(self, function, {to_value(std::forward<Arguments>(arguments))...});
}
// The function in a variable of `on`, for whom it runs: oCamera.Shake(5).
template <typename Owner, typename... Arguments>
Value call_member(Struct& self, Owner&& on, Place& at, Arguments&&... arguments) {
    return run_member(self, on, at, {to_value(std::forward<Arguments>(arguments))...});
}
template <typename... Arguments>
Value call_global(Struct& self, Global function, Arguments&&... arguments) {
    return run_global(self, function, {to_value(std::forward<Arguments>(arguments))...});
}
// A function that only the game file has.
template <typename... Arguments>
Value call_foreign(int function, Struct& self, Struct& other, Arguments&&... arguments) {
    return run_foreign(function, self, other, {to_value(std::forward<Arguments>(arguments))...});
}
// `new` for a constructor that is only known now.
template <typename... Arguments>
Value construct(Struct& self, const Value& constructor, Arguments&&... arguments) {
    return run_constructor(self, constructor, {to_value(std::forward<Arguments>(arguments))...});
}

// The arguments of a function that asks for argument[n] or argument_count.
class Given {
public:
    // Lent values, or those of a list that lives until the call is over.
    Given(std::initializer_list<Value> values) : count_(static_cast<int>(values.size())) { first_ = values.begin(); }
    explicit Given(const Call& call) : first_(call.count() > 0 ? &call[0] : nullptr), count_(call.count()), step_(-1) {}

    double count() const { return count_; }
    // Undefined if it was left out.
    const Value& at(int i) const { return i < count_ ? first_[i * step_] : static_cast<const Value&>(undefined); }
    // Fails if there is none.
    const Value& operator[](double i) const;

private:
    const Value* first_ = nullptr;
    int count_;
    ptrdiff_t step_ = 1;
};

// --- Functions of ours as values -------------------------------------------------------------------------------------

Value function(int number);                       // a reference to it
Value library_function(int number);
Value method(int number, Struct& self);           // bound to a struct or an instance
Value method(int number);                         // runs for whoever it is called on
Ref<Struct> make_struct(int constructor);         // a new struct for a constructor of ours

// A struct in curly braces: literal(at.point, 5, 7). The names of its members are known from the start.
template <int kCount>
struct Literal {
    uint32_t names[kCount];  // in the compiler's list of names
    uint32_t game = 0;       // in which it was made, see now.h
    Shape* shape = nullptr;  // that such a struct has in the end
};
struct Inner {  // a function in the braces, which belongs to the new struct
    int function;
};
Shape& shape_of(const uint32_t* names, int count);
template <int kCount, typename... Values>
Value literal(Literal<kCount>& what, Values&&... values) {
    if (failed()) return {};
    Shape& shape = what.game == now.game ? *what.shape : shape_of(what.names, kCount);
    if (!shape.is_single()) what.shape = &shape, what.game = now.game;
    Ref<Struct> made = now.memory->make_struct(shape);
    made->values.reserve(kCount);
    const auto add = [&made](auto&& value) {
        if constexpr (std::is_same_v<std::decay_t<decltype(value)>, Inner>) made->values.push_back(method(value.function, *made));
        else made->values.push_back(to_value(std::forward<decltype(value)>(value)));
    };
    (add(std::forward<Values>(values)), ...);
    return made;
}
Value empty_struct();

// For a function that the rest of the program calls: who `self` and `other` are if it needs them to be instances. They fail if not.
Instance& self_of(Call& call);
Instance& other_of(Call& call);

}  // namespace native
}  // namespace beyond
