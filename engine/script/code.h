// Only for the files of this folder: what the translator makes of GameMaker's bytecode, and what the interpreter runs.
//
// Every call of a function has a row of registers of 16 bytes. r[0] and up are its local variables, behind them the temporary
// values, which stand for GameMaker's stack. The arguments lie below: argument 0 is r[-1], argument 1 is r[-2]. As a script
// works out its arguments from the last to the first, they are already in this order when the call comes, and the registers of
// the called function simply begin behind them.
//
// Who counts: local variables and arguments own what they hold and let go of it when the function ends. For temporary values
// the translator knows at every place what they are, so nothing is looked up or cleared while running:
//   plain    a number or something else that is not counted
//   owned    a value that this register has to let go of, or that moves on to another place
//   lent     a value that somebody else owns, a variable or an array. It is only used while nothing can change there
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "script/shape.h"
#include "script/value.h"

namespace beyond {

class Call;

// Name and meaning of every instruction. In the meaning a, b, c, d are registers, K a constant, NAME a variable, N a number
// and JUMP the place where it goes on. show.cpp prints them like this.
//
// Loads of variables come as `Get`, which counts the value, and as `Lend`, which does not.
#define BEYOND_OPS(X)                                                                                                        \
    /* Values */                                                                                                             \
    X(Move, "a = b")                              /* without counting */                                                     \
    X(Copy, "a = copy b")                                                                                                    \
    X(Load, "a = K")                              /* anything that is not counted. b holds the kind */                       \
    X(LoadText, "a = copy TEXT")                                                                                             \
    X(LendText, "a = TEXT")                                                                                                  \
    X(Own, "own a")                               /* counts a value that was only lent */                                    \
    X(Replace, "a = b, release old a")                                                                                       \
    X(Release, "release a")                                                                                                  \
    X(CheckSet, "check that a is set")                                                                                       \
    X(LendSelf, "a = self")                                                                                                  \
    X(LendOther, "a = other")                                                                                                \
    X(LendGlobals, "a = global")                                                                                             \
    /* Variables. Which struct or instance: self, a struct in b, an instance by its number in b, the first of object N */    \
    X(GetSelf, "a = copy self.NAME")                                                                                         \
    X(LendFromSelf, "a = self.NAME")                                                                                         \
    X(GetSelfFloat, "a = float self.NAME")                                                                                   \
    X(GetMember, "a = copy b.NAME")                                                                                          \
    X(LendMember, "a = b.NAME")                                                                                              \
    X(GetMemberFloat, "a = float b.NAME")                                                                                    \
    X(GetInstance, "a = copy instance b.NAME")                                                                               \
    X(LendInstance, "a = instance b.NAME")                                                                                   \
    X(GetInstanceFloat, "a = float instance b.NAME")                                                                         \
    X(GetObject, "a = copy object B.NAME")                                                                                   \
    X(LendObject, "a = object B.NAME")                                                                                       \
    X(GetObjectFloat, "a = float object B.NAME")                                                                             \
    X(GetSelfOwn, "a = own self.NAME")            /* GameMaker's own variables. b = 1: also if self is a struct */           \
    X(GetMemberOwn, "a = own b.NAME")                                                                                        \
    X(GetObjectOwn, "a = own object B.NAME")                                                                                 \
    X(GetSelfOwnElement, "a = own self.NAME[c]")                                                                             \
    X(GetMemberOwnElement, "a = own b.NAME[c]")                                                                              \
    X(GetGlobal, "a = copy global.NAME")                                                                                     \
    X(LendGlobal, "a = global.NAME")                                                                                         \
    X(GetStatic, "a = copy static.NAME")                                                                                     \
    X(LendStatic, "a = static.NAME")                                                                                         \
    X(SetSelf, "self.NAME = a")                                                                                              \
    X(SetSelfFloat, "float self.NAME = a")                                                                                   \
    X(SetMember, "b.NAME = a")                                                                                               \
    X(SetMemberFloat, "float b.NAME = a")                                                                                    \
    X(SetInstance, "instance b.NAME = a")                                                                                    \
    X(SetInstanceFloat, "float instance b.NAME = a")                                                                         \
    X(SetSelfOwn, "own self.NAME = a")                                                                                       \
    X(SetMemberOwn, "own b.NAME = a")                                                                                        \
    X(SetSelfOwnElement, "own self.NAME[c] = a")                                                                             \
    X(SetMemberOwnElement, "own b.NAME[c] = a")                                                                              \
    X(SetGlobal, "global.NAME = a")                                                                                          \
    X(SetStatic, "static.NAME = a")                                                                                          \
    X(StaticsDone, "a = the statics are made")                                                                               \
    X(SetStaticsDone, "the statics are made")                                                                                \
    X(ArgumentCount, "a = argument_count")                                                                                   \
    X(GetArgument, "a = copy argument[b]")                                                                                   \
    /* Elements of arrays */                                                                                                 \
    X(GetElement, "a = copy b[c]")                                                                                           \
    X(LendElement, "a = b[c]")                                                                                               \
    X(GetElementAt, "a = copy b[N]")                                                                                         \
    X(LendElementAt, "a = b[N]")                                                                                             \
    X(GetInner, "a = copy array b[c]")            /* to write into it. Made if there is none */                              \
    X(SetElement, "b[c] = a")                                                                                                \
    X(SetElementAt, "b[N] = a")                                                                                              \
    X(MakeArray, "a = array of N values below b")                                                                            \
    /* Calculating */                                                                                                        \
    X(Add, "a = b + c")                                                                                                      \
    X(Subtract, "a = b - c")                                                                                                 \
    X(Multiply, "a = b * c")                                                                                                 \
    X(Divide, "a = b / c")                                                                                                   \
    X(Quotient, "a = b div c")                                                                                               \
    X(Remainder, "a = b % c")                                                                                                \
    X(AddNumber, "a = b + REAL")                                                                                             \
    X(SubtractNumber, "a = b - REAL")                                                                                        \
    X(MultiplyNumber, "a = b * REAL")                                                                                        \
    X(DivideNumber, "a = b / REAL")                                                                                          \
    X(QuotientNumber, "a = b div REAL")                                                                                      \
    X(RemainderNumber, "a = b % REAL")                                                                                       \
    X(SubtractFrom, "a = REAL - b")                                                                                          \
    X(And, "a = b & c")                                                                                                      \
    X(Or, "a = b | c")                                                                                                       \
    X(Xor, "a = b ^ c")                                                                                                      \
    X(ShiftLeft, "a = b << c")                                                                                               \
    X(ShiftRight, "a = b >> c")                                                                                              \
    X(Negate, "a = -b")                                                                                                      \
    X(Invert, "a = ~b")                                                                                                      \
    X(ToBool, "a = b as bool")                                                                                               \
    X(ToNotBool, "a = !b")                                                                                                   \
    X(ToReal, "a = b as real")                                                                                               \
    X(ToWhole, "a = b cut")                                                                                                  \
    X(ToInt64, "a = b as int64")                                                                                             \
    /* Comparing. In the same order in all groups */                                                                         \
    X(Less, "a = b < c")                                                                                                     \
    X(LessEqual, "a = b <= c")                                                                                               \
    X(Equal, "a = b == c")                                                                                                   \
    X(NotEqual, "a = b != c")                                                                                                \
    X(GreaterEqual, "a = b >= c")                                                                                            \
    X(Greater, "a = b > c")                                                                                                  \
    X(LessNumber, "a = b < REAL")                                                                                            \
    X(LessEqualNumber, "a = b <= REAL")                                                                                      \
    X(EqualNumber, "a = b == REAL")                                                                                          \
    X(NotEqualNumber, "a = b != REAL")                                                                                       \
    X(GreaterEqualNumber, "a = b >= REAL")                                                                                   \
    X(GreaterNumber, "a = b > REAL")                                                                                         \
    X(JumpLess, "if a < b JUMP")                                                                                             \
    X(JumpLessEqual, "if a <= b JUMP")                                                                                       \
    X(JumpEqual, "if a == b JUMP")                                                                                           \
    X(JumpNotEqual, "if a != b JUMP")                                                                                        \
    X(JumpGreaterEqual, "if a >= b JUMP")                                                                                    \
    X(JumpGreater, "if a > b JUMP")                                                                                          \
    X(JumpUnlessLess, "unless a < b JUMP")                                                                                   \
    X(JumpUnlessLessEqual, "unless a <= b JUMP")                                                                             \
    X(JumpUnlessEqual, "unless a == b JUMP")                                                                                 \
    X(JumpUnlessNotEqual, "unless a != b JUMP")                                                                              \
    X(JumpUnlessGreaterEqual, "unless a >= b JUMP")                                                                          \
    X(JumpUnlessGreater, "unless a > b JUMP")                                                                                \
    X(JumpLessNumber, "if a < REAL NEAR")                                                                                    \
    X(JumpLessEqualNumber, "if a <= REAL NEAR")                                                                              \
    X(JumpEqualNumber, "if a == REAL NEAR")                                                                                  \
    X(JumpNotEqualNumber, "if a != REAL NEAR")                                                                               \
    X(JumpGreaterEqualNumber, "if a >= REAL NEAR")                                                                           \
    X(JumpGreaterNumber, "if a > REAL NEAR")                                                                                 \
    X(JumpUnlessLessNumber, "unless a < REAL NEAR")                                                                          \
    X(JumpUnlessLessEqualNumber, "unless a <= REAL NEAR")                                                                    \
    X(JumpUnlessEqualNumber, "unless a == REAL NEAR")                                                                        \
    X(JumpUnlessNotEqualNumber, "unless a != REAL NEAR")                                                                     \
    X(JumpUnlessGreaterEqualNumber, "unless a >= REAL NEAR")                                                                 \
    X(JumpUnlessGreaterNumber, "unless a > REAL NEAR")                                                                       \
    /* Going on elsewhere */                                                                                                 \
    X(Jump, "JUMP")                                                                                                          \
    X(JumpIf, "if a JUMP")                                                                                                   \
    X(JumpUnless, "unless a JUMP")                                                                                           \
    X(JumpUndefined, "if a is undefined JUMP")                                                                               \
    X(JumpDefined, "unless a is undefined JUMP")                                                                             \
    X(WithStart, "with a, else JUMP")                                                                                        \
    X(WithNext, "with the next JUMP")                                                                                        \
    X(WithEnd, "leave with")                                                                                                 \
    X(TryStart, "try, catch into a JUMP")                                                                                    \
    X(TryEnd, "end of try")                                                                                                  \
    /* Functions. The arguments lie below b, N is their count */                                                             \
    X(CallScript, "a = SCRIPT (N below b)")                                                                                  \
    X(CallFunction, "a = FUNCTION (N below b)")   /* d: which arguments it has to let go of */                               \
    X(CallValue, "a = d.c (N below b)")           /* function c with self d */                                               \
    X(CallValueSelf, "a = c (N below b)")                                                                                    \
    X(New, "a = new SCRIPT (N below b)")                                                                                     \
    X(MakeMethod, "a = method N of b")            /* b: 0 self, 1 nobody */                                                  \
    X(Return, "return a")                                                                                                    \
    X(ReturnNothing, "return")                                                                                               \
    X(Fail, "error TEXT")

enum class Op : uint8_t {
#define BEYOND_OP(name, meaning) k##name,
    BEYOND_OPS(BEYOND_OP)
#undef BEYOND_OP
    kCount,
};
constexpr int kOpCount = static_cast<int>(Op::kCount);

// Groups that belong together have the same order in the list.
inline Op at_distance(Op first, int distance) { return static_cast<Op>(static_cast<int>(first) + distance); }

struct Instruction {
    // Where a variable was found the last time. The place counts if the shape is still the same.
    struct Cache {
        uint32_t shape;  // 0: never
        uint16_t place;  // in the values, or the offset of a field in InstanceFields
        uint16_t name;
    };
    struct More {
        int16_t c, d;
        int32_t number;  // a jump counts instructions from this one on
    };

    int32_t run;  // where the interpreter's code for it lies, or the Op itself where there is no computed goto
    int16_t a, b;
    union {
        More more;
        Cache cache;
        double real;
        int64_t whole;
        Reference reference;
        Text* text;
    };
};
static_assert(sizeof(Instruction) == 16);

// What is only needed when something goes wrong or takes the slow way. One for each instruction, in the same order.
struct Note {
    enum : uint8_t {
        kUsesUpFirst = 1,    // the first operand is owned and has to be let go of. Plain numbers do not care, so the quick way
        kUsesUpSecond = 2,   //   through an instruction never looks here
        kSmallConstant = 4,  // the constant operand is an int32: with an int64 the result is an int64
        kInt64Constant = 8,  // the constant operand is an int64
        kCounted = 16,       // a load whose value has to be counted, also when it takes the slow way
    };
    uint32_t address;    // of GameMaker's instruction in its code
    Op op;
    uint8_t flags;
    uint16_t live;       // number in Routine::live: what is owned while it runs, apart from its own operands
};

// One piece of the game's code: a function, an event …
struct Routine {
    Value (*native)(Call&) = nullptr;  // its C++ code. Then nothing of what the interpreter needs is ever filled in
    Instruction* code = nullptr;  // nullptr as long as it was not needed
    int32_t registers = 0;        // counted from r[0]
    int16_t locals = 0;           // all are marked as not set at the start
    int16_t counted_locals = 0;   // so many of the first ones can hold something that is counted
    int32_t arguments = 0;        // so many places it uses. Missing ones are filled with undefined
    int32_t number = 0;           // in Game::codes
    bool statics_done = false;    // its static variables have their values
    std::string_view name;

    std::vector<Instruction> instructions;
    std::vector<Note> notes;
    std::vector<std::vector<int16_t>> live;
    std::vector<Name> local_names;
    std::vector<Ref<Text>> messages;  // of the Fail instructions
    Origin origin;                // for the structs that it makes as a constructor. Its static variables are in there too
    Shape* shape = nullptr;       // that these structs have at first

    uint64_t calls = 0;           // both only counted if somebody wants to know: Scripts::count
    uint64_t steps = 0;
};

// All the calls that are going on together.
#if defined(__3DS__)
// New 3DS runs compiled scripts and only uses interpreter registers to pass arguments across native calls.
constexpr int kMostRegisters = 1 << 14;
constexpr int kMostCalls = 512;
#else
constexpr int kMostRegisters = 1 << 18;
constexpr int kMostCalls = 4000;
#endif

}  // namespace beyond
