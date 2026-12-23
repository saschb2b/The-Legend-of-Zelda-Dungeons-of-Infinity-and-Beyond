// Only for the files of this folder: reads GameMaker's own instructions. tools/bytecode.py describes them in full.
#pragma once

#include <cstdint>
#include <string>

#include "data/game.h"

namespace beyond {

enum class Code : uint8_t {
    kConvert = 0x07, kMultiply = 0x08, kDivide = 0x09, kQuotient = 0x0A, kRemainder = 0x0B, kAdd = 0x0C, kSubtract = 0x0D,
    kAnd = 0x0E, kOr = 0x0F, kXor = 0x10, kNegate = 0x11, kNot = 0x12, kShiftLeft = 0x13, kShiftRight = 0x14, kCompare = 0x15,
    kPop = 0x45, kPushSmall = 0x84, kDuplicate = 0x86, kCallValue = 0x99, kReturn = 0x9C, kExit = 0x9D, kDrop = 0x9E,
    kJump = 0xB6, kJumpTrue = 0xB7, kJumpFalse = 0xB8, kWith = 0xBA, kWithNext = 0xBB,
    kPush = 0xC0, kPushLocal = 0xC1, kPushGlobal = 0xC2, kPushOwn = 0xC3, kCall = 0xD9, kBreak = 0xFF,
};

// The numbers of the newer instructions, all of them Code::kBreak.
enum Newer : int16_t {
    kElement = -2, kSetElement = -3, kInnerArray = -4, kStaticsDone = -6, kSetStaticsDone = -7, kSaveArray = -8, kRestoreArray = -9,
    kIsNullish = -10, kPushReference = -11,
};

// How a variable's owner is given.
enum class Form : uint8_t { kArray = 0x00, kArrayRead = 0x10, kStackTop = 0x80, kArrayWrite = 0x90, kNormal = 0xA0 };

// Scopes of variables, and owners that stand on the stack as numbers.
constexpr int kScopeSelf = -1, kScopeOther = -2, kScopeAll = -3, kScopeNoone = -4, kScopeGlobal = -5, kScopeOwn = -6, kScopeLocal = -7,
              kScopeStack = -9, kScopeArgument = -15, kScopeStatic = -16;

struct Original {
    uint32_t at = 0;      // address in Game::Code::bytecode
    uint32_t size = 0;    // in bytes
    Code code = Code::kExit;
    char a = 0, b = 0;    // kinds of values: d real, i int32, l int64, b bool, v any value, s text, e a small constant
    int16_t number = 0;   // the lowest 16 bits
    uint32_t target = 0;  // of a jump
    bool leaves = false;  // a kWithNext that only ends the block
    Form form = Form::kNormal;
    int variable = -1;    // number in Game::variables
    int function = -1;    // number in Game::functions
    double real = 0;      // the constant of `push.d`
    int64_t whole = 0;    // the constant of the other kinds, for a text its number in Game::strings

    bool is_jump() const { return code >= Code::kJump && code <= Code::kWithNext && !leaves; }
    bool pushes_variable() const { return code >= Code::kPush && code <= Code::kPushOwn && a == 'v'; }
    int count() const { return number & 0xFFFF; }  // of arguments
    int comparison() const { return static_cast<uint16_t>(number) >> 8; }  // 1 <, 2 <=, 3 ==, 4 !=, 5 >=, 6 >
};

Original read_original(const Game& game, const Game::Code& code, uint32_t at);

// One line for people, in the form of tools/bytecode.py.
std::string text_of(const Game& game, const Original& original);

}  // namespace beyond
