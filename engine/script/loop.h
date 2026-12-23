// Only for run.cpp: the pieces that its loop is made of, the quick way through each kind of instruction.
//
// In the macros `i` is the instruction, `r` the registers of the running function. What does not fit goes to one of the labels
// at the end of the loop.
#pragma once

#include <cmath>

#include "script/interpreter.h"

// Where the compiler knows how to jump to a label that lies in a variable, every instruction jumps straight to the next one.
// Elsewhere, or with BEYOND_SWITCH, they are the cases of a `switch`.
#if defined(__GNUC__) && !defined(__EMSCRIPTEN__) && !defined(BEYOND_SWITCH)
#define BEYOND_GOTO 1
#pragma GCC diagnostic ignored "-Wpedantic"
#else
#define BEYOND_GOTO 0
#endif

namespace beyond {

namespace {

inline void set_real(Slot& to, double number) {
    to.kind = Kind::kReal;
    to.real = number;
}
inline void set_bool(Slot& to, bool truth) {
    to.kind = Kind::kBool;
    to.real = truth ? 1.0 : 0.0;
}
inline void set_int64(Slot& to, int64_t number) {
    to.kind = Kind::kInt64;
    to.whole = number;
}

inline bool are_real(const Slot& a, const Slot& b) { return (static_cast<uint32_t>(a.kind) | static_cast<uint32_t>(b.kind)) < static_cast<uint32_t>(Kind::kInt64); }

inline bool is_small(double number) { return std::fabs(number) < 0x1p31; }

// The place in an array that a number means. One that is below 0 or no number at all gives a place that no array has.
inline uint32_t index_of(double number) { return is_small(number) ? static_cast<uint32_t>(static_cast<int32_t>(number)) : UINT32_MAX; }

// `left div right` and `left % right`, for the numbers that turn up nearly always. False for all others.
inline bool find_quotient(double left, double right, double& result) {
    if (!is_small(left) || !is_small(right) || static_cast<int32_t>(right) == 0) return false;
    result = static_cast<int32_t>(left) / static_cast<int32_t>(right);
    return true;
}
inline bool find_remainder(double left, double right, double& result) {
    if (!(left >= 0) || !is_small(left) || !is_small(right)) return false;
    if (left < right) {
        result = left;
        return true;
    }
    const int32_t x = static_cast<int32_t>(left), y = static_cast<int32_t>(right);
    if (y <= 0 || x != left || y != right) return false;
    result = x % y;
    return true;
}

inline bool to_whole(const Slot& slot, int64_t& number) {
    if (slot.kind == Kind::kInt64) {
        number = slot.whole;
        return true;
    }
    if (!slot.holds_real() || !(std::fabs(slot.real) < 0x1p62)) return false;
    number = static_cast<int64_t>(slot.real);
    return true;
}

inline float& float_of(Struct* owner, const Instruction* i) {
    return *reinterpret_cast<float*>(reinterpret_cast<char*>(static_cast<InstanceFields*>(static_cast<Instance*>(owner))) + i->cache.place);
}

}  // namespace

#if BEYOND_GOTO
#define OP(name) name:
#define RUN(place) goto* static_cast<const void*>(base + (place))
#else
#define OP(name) case Op::k##name:
#define RUN(place)                                                             \
    do {                                                                       \
        run = place;                                                           \
        goto dispatch;                                                         \
    } while (0)
#endif
#define DISPATCH RUN(i->run)

#define NEXT                                                                   \
    do {                                                                       \
        i++;                                                                   \
        DISPATCH;                                                              \
    } while (0)
#define JUMP(distance)                                                         \
    do {                                                                       \
        i += (distance);                                                       \
        DISPATCH;                                                              \
    } while (0)

// The quick way of `a = copy b.NAME` and its likes. `owner` is a struct or an instance.
#define LOAD(owner, counted)                                                   \
    do {                                                                       \
        if ((owner)->shape_number != i->cache.shape) goto slow_load;           \
        const Slot& from = (owner)->values.data()[i->cache.place].slot();      \
        if (counted) count_up(from);                                           \
        r[i->a] = from;                                                        \
        NEXT;                                                                  \
    } while (0)
#define LOAD_FLOAT(owner)                                                      \
    do {                                                                       \
        if (!(owner)->is_instance) goto slow_load;                             \
        set_real(r[i->a], float_of(owner, i));                                 \
        NEXT;                                                                  \
    } while (0)
#define LOAD_OWN(owner)                                                        \
    do {                                                                       \
        frame_->next = i;                                                      \
        if (!load_own(i, r, *static_cast<Instance*>(owner))) goto failed;      \
        NEXT;                                                                  \
    } while (0)
#define STORE(owner)                                                                             \
    do {                                                                                         \
        if ((owner)->shape_number != i->cache.shape) goto slow_store;                            \
        replace_slot(const_cast<Slot&>((owner)->values.data()[i->cache.place].slot()), r[i->a]); \
        NEXT;                                                                                    \
    } while (0)
// The cache of these holds what the world has to be told: InstanceFields::changed.
#define STORE_FLOAT(owner)                                                      \
    do {                                                                        \
        if (!(owner)->is_instance || !r[i->a].holds_real()) goto slow_store;    \
        Instance* const instance = static_cast<Instance*>(owner);               \
        float_of(instance, i) = static_cast<float>(r[i->a].real);               \
        const uint32_t news = i->cache.shape & ~uint32_t{instance->changed};    \
        if (news != 0) instances_->note(*instance, static_cast<uint8_t>(news)); \
        NEXT;                                                                   \
    } while (0)

// Both forms of `+`, `-`, `*` and `/`: with a register and with a number on the right.
#define CALCULATE(name, sign)                                                  \
    OP(name) {                                                                 \
        const Slot &x = r[i->b], &y = r[i->more.c];                            \
        if (!are_real(x, y)) goto slow_calculate;                              \
        set_real(r[i->a], x.real sign y.real);                                 \
        NEXT;                                                                  \
    }                                                                          \
    OP(name##Number) {                                                         \
        const Slot& x = r[i->b];                                               \
        if (!x.holds_real()) goto slow_calculate;                              \
        set_real(r[i->a], x.real sign i->real);                                \
        NEXT;                                                                  \
    }
#define CALCULATE_WHOLE(name, function)                                                 \
    OP(name) {                                                                          \
        const Slot &x = r[i->b], &y = r[i->more.c];                                     \
        double result;                                                                  \
        if (!are_real(x, y) || !function(x.real, y.real, result)) goto slow_calculate;  \
        set_real(r[i->a], result);                                                      \
        NEXT;                                                                           \
    }                                                                                   \
    OP(name##Number) {                                                                  \
        const Slot& x = r[i->b];                                                        \
        double result;                                                                  \
        if (!x.holds_real() || !function(x.real, i->real, result)) goto slow_calculate; \
        set_real(r[i->a], result);                                                      \
        NEXT;                                                                           \
    }
#define CALCULATE_BITS(name, result)                                                  \
    OP(name) {                                                                        \
        int64_t x, y;                                                                 \
        if (!to_whole(r[i->b], x) || !to_whole(r[i->more.c], y)) goto slow_calculate; \
        set_int64(r[i->a], result);                                                   \
        NEXT;                                                                         \
    }

// The six forms of a comparison. `test` looks at the difference `d` of both sides and the epsilon `e`. A difference that is
// not a number comes from infinities or from sides that are no numbers themselves, which is for the slow way to sort out.
// The number that stands in an instruction is always finite.
#define COMPARE(name, test)                                                          \
    OP(name) {                                                                       \
        const Slot &x = r[i->b], &y = r[i->more.c];                                  \
        if (!are_real(x, y)) goto slow_compare;                                      \
        const double d = x.real - y.real, e = scripts.epsilon;                       \
        const bool truth = test;                                                     \
        if (!truth && d != d) goto slow_compare;                                     \
        set_bool(r[i->a], truth);                                                    \
        NEXT;                                                                        \
    }                                                                                \
    OP(name##Number) {                                                               \
        const Slot& x = r[i->b];                                                     \
        double d;                                                                    \
        const double e = scripts.epsilon;                                            \
        if (x.holds_real()) d = x.real - i->real;                                    \
        else if (x.kind == Kind::kInt64) d = static_cast<double>(x.whole) - i->real; \
        else goto slow_compare;                                                      \
        set_bool(r[i->a], test);                                                     \
        NEXT;                                                                        \
    }                                                                                \
    OP(Jump##name) {                                                                 \
        const Slot &x = r[i->a], &y = r[i->b];                                       \
        if (!are_real(x, y)) goto slow_jump;                                         \
        const double d = x.real - y.real, e = scripts.epsilon;                       \
        if (test) JUMP(i->more.number);                                              \
        if (d != d) goto slow_jump;                                                  \
        NEXT;                                                                        \
    }                                                                                \
    OP(JumpUnless##name) {                                                           \
        const Slot &x = r[i->a], &y = r[i->b];                                       \
        if (!are_real(x, y)) goto slow_jump_unless;                                  \
        const double d = x.real - y.real, e = scripts.epsilon;                       \
        if (test) NEXT;                                                              \
        if (d != d) goto slow_jump_unless;                                           \
        JUMP(i->more.number);                                                        \
    }                                                                                \
    OP(Jump##name##Number) {                                                         \
        const Slot& x = r[i->a];                                                     \
        double d;                                                                    \
        const double e = scripts.epsilon;                                            \
        if (x.holds_real()) d = x.real - i->real;                                    \
        else if (x.kind == Kind::kInt64) d = static_cast<double>(x.whole) - i->real; \
        else goto slow_jump_near;                                                    \
        if (test) JUMP(i->b);                                                        \
        NEXT;                                                                        \
    }                                                                                \
    OP(JumpUnless##name##Number) {                                                   \
        const Slot& x = r[i->a];                                                     \
        double d;                                                                    \
        const double e = scripts.epsilon;                                            \
        if (x.holds_real()) d = x.real - i->real;                                    \
        else if (x.kind == Kind::kInt64) d = static_cast<double>(x.whole) - i->real; \
        else goto slow_jump_unless_near;                                             \
        if (test) NEXT;                                                              \
        JUMP(i->b);                                                                  \
    }

}  // namespace beyond
