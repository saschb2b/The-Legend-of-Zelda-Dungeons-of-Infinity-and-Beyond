// The functions that scripts call, written in C++. ARCHITECTURE.md has an example.
//
//     Value lengthdir_x(Call& call) { return single::lengthdir_x(call.single(0), call.single(1)); }
//     const Function motion_functions[] = {{"lengthdir_x", 2, 2, lengthdir_x}};
//
// A file of the library ends with such a table, and Scripts::add takes it at the start.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <string_view>

#include "script/array.h"
#include "script/instance.h"
#include "script/method.h"
#include "script/struct.h"
#include "script/text.h"
#include "script/value.h"

namespace beyond {

class Scripts;
struct Engine;  // everything there is, defined by the program

// Places in an array or list that lie in a row, one after the other upwards or downwards. All of them exist.
struct Stretch {
    size_t first = 0;
    int count = 0;
    int step = 1;  // or -1
    size_t place(int n) const { return first + static_cast<size_t>(static_cast<ptrdiff_t>(n) * step); }
    size_t lowest() const { return step > 0 || count == 0 ? first : place(count - 1); }
};

// One call of a function: its arguments, who calls, and the way back to the rest of the program.
//
// The functions that read an argument as something report an error if it is something else, and answer 0, an empty text or
// nullptr. So look at pointers before using them. For numbers and texts it does no harm to go on, the result is not used.
class Call {
public:
    // --- Arguments, counted from 0 -----------------------------------------------------------------------------------
    int count() const { return count_; }
    const Value& operator[](int i) const { return i < count_ ? reinterpret_cast<const Value&>(first_[-i]) : undefined(); }

    double real(int i) {
        const Value& value = (*this)[i];
        return value.holds_real() ? value.real() : other_real(i);
    }
    float single(int i) { return static_cast<float>(real(i)); }
    int whole(int i);        // cut towards zero, beyond the range the nearest. Also the number of an asset or an instance
    int64_t int64(int i);    // cut towards zero, an int64 keeps all of its digits
    bool yes(int i);         // whether a script would take it for true
    const Text& text(int i);  // a number or a reference becomes its text, as scripts ask for things like string_length(-1)
    Array* array(int i);
    Struct* structure(int i);  // or an instance

    // The same with an answer for an argument that was left out or is undefined.
    double real(int i, double otherwise) { return is_given(i) ? real(i) : otherwise; }
    int whole(int i, int otherwise) { return is_given(i) ? whole(i) : otherwise; }
    bool yes(int i, bool otherwise) { return is_given(i) ? yes(i) : otherwise; }
    bool is_given(int i) const { return i < count_ && !(*this)[i].is_undefined(); }

    // Argument i as an offset and the one behind it as a length, for a function that works on a part of `size` places. Without
    // them it is all places. An offset below 0 counts from the end, a length below 0 goes backwards from the offset.
    Stretch stretch(int i, size_t size);

    // --- Who calls ---------------------------------------------------------------------------------------------------
    Struct* self;   // never nullptr
    Struct* other;  // never nullptr
    Instance* instance() const { return self->is_instance ? static_cast<Instance*>(self) : nullptr; }

    // --- Errors ------------------------------------------------------------------------------------------------------
    // Reports an error in the script, with a format like printf. The function should then return, the answer does not count.
    //     if (size < 0) return call.fail("a size of %d", size);
    Value fail(const char* format, ...)
#if defined(__MINGW_PRINTF_FORMAT)  // see core/log.h
        __attribute__((format(__MINGW_PRINTF_FORMAT, 2, 3)))
#elif defined(__GNUC__)
        __attribute__((format(printf, 2, 3)))
#endif
        ;
    // Whether an argument was wrong, or a script that was run by `run` had an error.
    bool failed() const;

    // --- Running scripts ---------------------------------------------------------------------------------------------
    // Runs a function or method that the script gave as a value. If it fails, `failed()` is true and this function should
    // return as soon as it can.
    Value run(const Value& function, std::initializer_list<Value> arguments);
    Value run(const Value& function, const Value* arguments, int count);

    // --- The rest of the program -------------------------------------------------------------------------------------
    Scripts& scripts() const { return scripts_; }
    Memory& memory() const;
    Engine& engine() const;
    const char* name() const { return name_; }  // of the function

private:
    friend class Rules;
    friend class Interpreter;
    friend class Translator;
    friend struct NativeCall;  // script/native.h
    // Some of the arguments are only lent. This call has to let go of the others: those with a bit in `owned`, bit 0 for the
    // first one, and all behind the first kMostLent.
    static constexpr int kMostLent = 16;
    static constexpr uint32_t kOwnsAll = 0xFFFF;
    Call(Scripts& scripts, const char* name, Slot* first, int count, uint32_t owned, Struct* the_self, Struct* the_other)
        : self(the_self), other(the_other), scripts_(scripts), name_(name), first_(first), count_(count), owned_(owned) {}
    ~Call() {
        if (owned_ != 0) release();
    }
    Call(const Call&) = delete;
    Call& operator=(const Call&) = delete;
    void release();
    static const Value& undefined();
    double other_real(int i);
    void wrong_kind(int i, const char* expected);

    Scripts& scripts_;
    const char* name_;
    Slot* first_;  // the arguments lie one after the other downwards
    int count_;
    uint32_t owned_;
};

struct Function {
    const char* name;
    int least, most;     // how many arguments it takes
    Value (*run)(Call&);
};
constexpr int kAnyNumber = 0x7FFF;

// One of GameMaker's own variables that needs a function, because it is no plain field or because changing it has effects.
//
//     Value read_bbox_left(Call& call) { return call.instance() ? Value(box_of(call).left) : Value(); }
//     const Variable box_variables[] = {{"bbox_left", read_bbox_left, nullptr}, {"depth", nullptr, write_depth}};
//
// `self` is the instance that the variable belongs to. `write` gets the new value as argument 0. For an element of an array
// such as view_camera[1] its index comes last: argument 0 of `read`, argument 1 of `write`.
struct Variable {
    const char* name;
    Value (*read)(Call&);   // nullptr: the plain field is read, if there is one (script/variables.h)
    void (*write)(Call&);   // nullptr: the plain field is written. Without one the variable cannot be changed
};

}  // namespace beyond
