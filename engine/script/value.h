// The values of the scripts: what a variable, a place in an array or an argument can hold.
//
// A Value has 16 bytes: its kind, and a number or a pointer. Texts, arrays, structs and methods live in memory of their own
// and count who refers to them. Value and Ref do the counting by themselves, so code that keeps to them can neither leak nor
// use what is gone. A plain pointer (Array*, Struct*) is only lent: it is good as long as somebody else keeps the thing, for
// example as long as the function runs that got it as an argument.
//
//     Value a = 5;                       a real, like every C++ number        Value e = Value::int64(5);
//     Value b = true;                    a bool                               Value f = Value::reference(Thing::kSprite, 41);
//     Value c = "text";                  a new text                           Value g;    undefined
//     Value d = memory.make_array();     arrays and structs come from Memory (script/memory.h)
//
// How GameMaker turns one kind into another and compares them is in script/convert.h.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace beyond {

class Memory;     // script/memory.h
struct Text;      // script/text.h
struct Array;     // script/array.h
struct Struct;    // script/struct.h
struct Method;    // script/method.h
struct Instance;  // script/instance.h

// The order matters: those below 4 hold a double, those from kText on are counted.
enum class Kind : uint32_t {
    kReal,       // nearly every number
    kBool,       // `true` and `false`, held as 1 and 0
    kInt32,      // a whole number that was read from a buffer, held as a double
    kInt64 = 4,
    kUndefined,
    kReference,  // an asset or an instance
    kPointer,    // from ptr(), a whole number. pointer_null is 0
    kUnset,      // marks a variable that was never set. Scripts and library functions never get to see it
    kText,
    kArray,
    kStruct,     // also an instance, when a script uses `self` as a value
    kMethod,
};

// What a reference refers to. Up to 14 these are the numbers of the game file.
enum class Thing : int32_t {
    kObject = 0,
    kSprite = 1,
    kSound = 2,
    kRoom = 3,
    kPath = 4,
    kScript = 5,  // a function: see script/scripts.h for its number
    kFont = 6,
    kTimeline = 7,
    kShader = 8,
    kSequence = 9,
    kAnimationCurve = 10,
    kInstance = 14,
    kLayer = 100,
    kTileset,
};

struct Reference {
    int32_t number;
    Thing thing;
};

// The first base of everything that is counted.
struct Counted {
    uint32_t references = 0;
};

// The first base of arrays, structs and methods, which Memory has a list of.
struct Container : Counted {
    Container(Kind the_kind, Memory& the_memory);
    Container(const Container&) = delete;
    Container& operator=(const Container&) = delete;

    const Kind kind;
    Memory& memory;

private:
    friend struct WholeState;
    friend class Memory;
    uint32_t place_;       // in the memory's list
    uint32_t inside_ = 0;  // only while collecting: how many of the references come from other containers

public:
    bool is_packed = false;  // still empty, because its content is packed (script/packed.h). Value::array and structure open it
};

// The bytes of a value without any counting. Only the interpreter and the memory work with it.
struct alignas(8) Slot {
    Kind kind;
    union {
        double real;    // kReal, kBool, kInt32
        int64_t whole;  // kInt64, kPointer
        Reference reference;
        Counted* counted;  // each of the following
        Text* text;
        Array* array;
        Struct* structure;
        Method* method;
    };

    // Kind and content move one by one. As one piece of 16 bytes they would have to wait for the two that were just written.
    Slot() = default;
    constexpr explicit Slot(Kind the_kind) : kind(the_kind), whole(0) {}
    constexpr explicit Slot(Text* the_text) : kind(Kind::kText), text(the_text) {}
    Slot(const Slot& other) : kind(other.kind), whole(other.whole) {}
    Slot& operator=(const Slot& other) {
        kind = other.kind;
        whole = other.whole;
        return *this;
    }

    bool holds_real() const { return kind <= Kind::kInt32; }
    bool is_counted() const { return kind >= Kind::kText; }
};
static_assert(sizeof(Slot) == 16);

inline Slot slot_of(Kind kind, int64_t whole = 0) {
    Slot slot;
    slot.kind = kind, slot.whole = whole;
    return slot;
}
inline Slot slot_of(Text* text) {
    Slot slot = slot_of(Kind::kText);
    slot.text = text;
    return slot;
}
inline Slot slot_of(Array* array) {
    Slot slot = slot_of(Kind::kArray);
    slot.array = array;
    return slot;
}
inline Slot slot_of(Struct* structure) {
    Slot slot = slot_of(Kind::kStruct);
    slot.structure = structure;
    return slot;
}
inline Slot slot_of(Method* method) {
    Slot slot = slot_of(Kind::kMethod);
    slot.method = method;
    return slot;
}
Slot slot_of(Instance* instance);

// Frees something that nobody refers to any more. Only its pointer is needed, which all kinds have in the same place.
void dispose(Kind kind, Counted* thing);
// Gives an array or a struct its content.
void unpack(Container& container);

inline void count_up(const Slot& slot) {
    if (slot.is_counted()) slot.counted->references++;
}
inline void count_down(const Slot& slot) {
    if (slot.is_counted() && --slot.counted->references == 0) dispose(slot.kind, slot.counted);
}

// Puts something into a place that owns what it holds, and lets go of what was there.
inline void replace_slot(Slot& to, const Slot& from) {
    const Kind kind = to.kind;
    Counted* const counted = to.counted;
    to = from;
    if (kind >= Kind::kText && --counted->references == 0) dispose(kind, counted);
}

// A counted pointer to a Text, Array, Struct, Method or Instance. It can be empty.
template <typename T>
class Ref {
public:
    Ref() = default;
    explicit Ref(T* target) : target_(target) {
        if (target_) target_->references++;
    }
    Ref(const Ref& other) : Ref(other.target_) {}
    Ref(Ref&& other) noexcept : target_(other.let_go()) {}
    Ref& operator=(Ref other) noexcept {
        std::swap(target_, other.target_);
        return *this;
    }
    ~Ref() {
        if (target_ && --target_->references == 0) dispose(slot_of(target_).kind, target_);
    }

    T* get() const { return target_; }
    T* operator->() const { return target_; }
    T& operator*() const { return *target_; }
    explicit operator bool() const { return target_ != nullptr; }

    // Gives away the pointer together with the duty to count it down.
    T* let_go() { return std::exchange(target_, nullptr); }

private:
    T* target_ = nullptr;
};

class Value {
public:
    Value() : slot_(slot_of(Kind::kUndefined)) {}
    Value(const Value& other) : slot_(other.slot_) { count_up(slot_); }
    Value(Value&& other) noexcept : slot_(other.slot_) { other.slot_.kind = Kind::kUndefined; }
    ~Value() { count_down(slot_); }

    Value& operator=(const Value& other) { return *this = Value(other); }
    Value& operator=(Value&& other) noexcept {
        replace_slot(slot_, other.let_go());
        return *this;
    }

    // --- Making values -----------------------------------------------------------------------------------------------
    // A bool stays a bool, every other number becomes a real.
    template <typename Number, std::enable_if_t<std::is_arithmetic_v<Number>, int> = 0>
    Value(Number number) {
        slot_.kind = std::is_same_v<Number, bool> ? Kind::kBool : Kind::kReal;
        slot_.real = static_cast<double>(number);
    }
    Value(std::string_view text);
    Value(const char* text) : Value(std::string_view(text)) {}
    Value(const std::string& text) : Value(std::string_view(text)) {}
    Value(std::nullptr_t) = delete;

    // These share the thing, nothing is copied. An empty pointer becomes undefined.
    template <typename T, typename = decltype(slot_of(static_cast<T*>(nullptr)))>
    Value(T* thing) : slot_(thing ? slot_of(thing) : slot_of(Kind::kUndefined)) {
        count_up(slot_);
    }
    template <typename T>
    Value(const Ref<T>& thing) : Value(thing.get()) {}
    template <typename T>
    Value(Ref<T>&& thing) : slot_(thing ? slot_of(thing.let_go()) : slot_of(Kind::kUndefined)) {}

    static Value int64(int64_t number) { return adopt(slot_of(Kind::kInt64, number)); }
    static Value int32(int32_t number) {
        Value value(number);
        value.slot_.kind = Kind::kInt32;
        return value;
    }
    static Value reference(Thing thing, int number) {
        Value value;
        value.slot_.kind = Kind::kReference;
        value.slot_.reference = {number, thing};
        return value;
    }
    static Value pointer(int64_t address) { return adopt(slot_of(Kind::kPointer, address)); }

    // --- Looking at them ---------------------------------------------------------------------------------------------
    Kind kind() const { return slot_.kind; }
    bool is_undefined() const { return slot_.kind == Kind::kUndefined; }
    bool is_number() const { return slot_.kind <= Kind::kInt64; }  // a real, bool, int32 or int64
    bool holds_real() const { return slot_.holds_real(); }         // a real, bool or int32
    bool is_reference() const { return slot_.kind == Kind::kReference; }

    // What it holds. Look at the kind before you ask.
    double real() const { return slot_.real; }               // if holds_real()
    int64_t int64() const { return slot_.whole; }            // if Kind::kInt64 or kPointer
    Reference reference() const { return slot_.reference; }  // if is_reference()

    // These are nullptr if the value is something else.
    Text* text() const { return slot_.kind == Kind::kText ? slot_.text : nullptr; }
    Array* array() const { return slot_.kind == Kind::kArray ? open(), slot_.array : nullptr; }
    Struct* structure() const { return slot_.kind == Kind::kStruct ? open(), slot_.structure : nullptr; }
    Method* method() const { return slot_.kind == Kind::kMethod ? slot_.method : nullptr; }
    Instance* instance() const;  // a struct that is an instance

    // --- For the interpreter -----------------------------------------------------------------------------------------
    const Slot& slot() const { return slot_; }
    // Takes over the count that a slot stands for, or gives it away.
    static Value adopt(const Slot& slot) {
        Value value;
        value.slot_ = slot;
        return value;
    }
    static Value share(const Slot& slot) {
        count_up(slot);
        return adopt(slot);
    }
    static Value unset() { return adopt(slot_of(Kind::kUnset)); }
    Slot let_go() {
        const Slot slot = slot_;
        slot_.kind = Kind::kUndefined;
        return slot;
    }

private:
    void open() const {
        Container& container = *static_cast<Container*>(slot_.counted);
        if (container.is_packed) unpack(container);
    }

    Slot slot_;
};
static_assert(sizeof(Value) == 16);

// Looks at a slot as a value without counting it.
inline const Value& as_value(const Slot& slot) { return reinterpret_cast<const Value&>(slot); }

}  // namespace beyond
