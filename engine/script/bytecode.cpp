#include "script/bytecode.h"

#include <cstdio>

namespace beyond {

namespace {

char kind_of(uint32_t number) {
    constexpr char kKinds[] = "dfilbvs????????e";
    return kKinds[number & 15];
}

const char* name_of(Code code) {
    switch (code) {
        case Code::kConvert: return "conv";
        case Code::kMultiply: return "mul";
        case Code::kDivide: return "div";
        case Code::kQuotient: return "rem";
        case Code::kRemainder: return "mod";
        case Code::kAdd: return "add";
        case Code::kSubtract: return "sub";
        case Code::kAnd: return "and";
        case Code::kOr: return "or";
        case Code::kXor: return "xor";
        case Code::kNegate: return "neg";
        case Code::kNot: return "not";
        case Code::kShiftLeft: return "shl";
        case Code::kShiftRight: return "shr";
        case Code::kCompare: return "cmp";
        case Code::kPop: return "pop";
        case Code::kPushSmall: return "pushi";
        case Code::kDuplicate: return "dup";
        case Code::kCallValue: return "callv";
        case Code::kReturn: return "ret";
        case Code::kExit: return "exit";
        case Code::kDrop: return "popz";
        case Code::kJump: return "b";
        case Code::kJumpTrue: return "bt";
        case Code::kJumpFalse: return "bf";
        case Code::kWith: return "pushenv";
        case Code::kWithNext: return "popenv";
        case Code::kPush: return "push";
        case Code::kPushLocal: return "pushloc";
        case Code::kPushGlobal: return "pushglb";
        case Code::kPushOwn: return "pushbltn";
        case Code::kCall: return "call";
        case Code::kBreak: return "break";
    }
    return "?";
}

std::string scope_name(int scope) {
    switch (scope) {
        case kScopeSelf: return "self";
        case kScopeOther: return "other";
        case kScopeAll: return "all";
        case kScopeNoone: return "noone";
        case kScopeGlobal: return "global";
        case kScopeOwn: return "builtin";
        case kScopeLocal: return "local";
        case kScopeStack: return "stacktop";
        case kScopeArgument: return "argument";
        case kScopeStatic: return "static";
        default: return "object " + std::to_string(scope);
    }
}

const char* form_name(Form form) {
    switch (form) {
        case Form::kArray: return "array";
        case Form::kArrayRead: return "array_push";
        case Form::kStackTop: return "stacktop";
        case Form::kArrayWrite: return "array_pop";
        case Form::kNormal: return "normal";
    }
    return "?";
}

const char* newer_name(int number) {
    constexpr const char* kNames[] = {"chkindex", "pushaf", "popaf", "pushac", "setowner", "isstaticok", "setstatic", "savearef",
                                      "restorearef", "isnullish", "pushref"};
    return number <= -1 && number >= -11 ? kNames[-1 - number] : "?";
}

}  // namespace

Original read_original(const Game& game, const Game::Code& code, uint32_t at) {
    const Bytes bytes = code.bytecode;
    const uint32_t word = bytes.u32(at);
    const size_t address = code.start + at;
    Original original;
    original.at = at;
    original.size = 4;
    original.code = static_cast<Code>(word >> 24);
    original.a = kind_of(word >> 16);
    original.b = kind_of(word >> 20);
    original.number = static_cast<int16_t>(word & 0xFFFF);

    const auto read_variable = [&] {
        original.variable = game.variable_at(address);
        original.form = static_cast<Form>(bytes.u32(at + 4) >> 24 & 0xF8);
        original.size = 8;
    };
    switch (original.code) {
        case Code::kJump:
        case Code::kJumpTrue:
        case Code::kJumpFalse:
        case Code::kWith:
        case Code::kWithNext: {
            const uint32_t offset = word & 0xFFFFFF;
            original.leaves = original.code == Code::kWithNext && offset == 0xF00000;
            // A signed number of 23 bits, counted in words from this instruction on.
            const int64_t steps = static_cast<int64_t>(offset & 0x7FFFFF) - (static_cast<int64_t>(offset & 0x400000) << 1);
            original.target = original.leaves ? 0 : static_cast<uint32_t>(at + 4 * steps);
            break;
        }
        case Code::kPushSmall:
            original.whole = original.number;
            break;
        case Code::kPop:
            if (original.a != 'e') read_variable();
            break;
        case Code::kPush:
        case Code::kPushLocal:
        case Code::kPushGlobal:
        case Code::kPushOwn:
            switch (original.a) {
                case 'v': read_variable(); break;
                case 'e': original.whole = original.number; break;
                case 'd': original.real = bytes.f64(at + 4), original.size = 12; break;
                case 'l': original.whole = bytes.i64(at + 4), original.size = 12; break;
                case 's': original.whole = bytes.u32(at + 4), original.size = 8; break;
                default:  // i, b
                    original.whole = bytes.i32(at + 4), original.size = 8;
                    original.function = game.function_at(address);
                    original.variable = game.variable_at(address);
                    break;
            }
            break;
        case Code::kCall:
            original.function = game.function_at(address);
            original.size = 8;
            break;
        case Code::kBreak:
            if (original.a == 'i') {
                original.size = 8;
                original.function = game.function_at(address);
                original.whole = bytes.u32(at + 4);
            }
            break;
        default: break;
    }
    return original;
}

std::string text_of(const Game& game, const Original& original) {
    std::string text = name_of(original.code);
    text += '.', text += original.a;
    const bool two_kinds = (original.code <= Code::kCompare && original.code != Code::kNegate && original.code != Code::kNot) ||
                           original.code == Code::kPop;
    if (two_kinds) text += '.', text += original.b;

    char number[64];
    const auto variable = [&] {
        const Game::Variable& found = game.variables[static_cast<size_t>(original.variable)];
        text += ' ' + scope_name(original.number) + '.' + std::string(found.name) + " (" + form_name(original.form) + ')';
    };
    if (original.code == Code::kCompare) {
        constexpr const char* kSigns[] = {"?", "<", "<=", "==", "!=", ">=", ">"};
        text += ' ', text += kSigns[original.comparison() <= 6 ? original.comparison() : 0];
    } else if (original.is_jump()) {
        text += " -> " + std::to_string(original.target);
    } else if (original.leaves) {
        text += " leave";
    } else if (original.code == Code::kBreak) {
        text = newer_name(original.number);
        if (original.function >= 0) text += " &" + std::string(game.functions[static_cast<size_t>(original.function)].name);
        else if (original.a == 'i') text += ' ' + std::to_string(original.whole >> 24) + ':' + std::to_string(original.whole & 0xFFFFFF);
    } else if (original.function >= 0) {
        text += ' ' + std::string(game.functions[static_cast<size_t>(original.function)].name);
        if (original.code == Code::kCall) text += " #" + std::to_string(original.count());
    } else if (original.code == Code::kCallValue) {
        text += " #" + std::to_string(original.count());
    } else if (original.code == Code::kDuplicate) {
        snprintf(number, sizeof number, " %#x", static_cast<unsigned>(original.count()));
        text += number;
    } else if (original.pushes_variable() || (original.code == Code::kPop && original.variable >= 0)) {
        variable();
    } else if (original.code == Code::kPop) {
        text += " swap " + std::to_string(original.number);
    } else if (original.code >= Code::kPush && original.code <= Code::kPushOwn && original.a == 'd') {
        snprintf(number, sizeof number, " %.17g", original.real);
        text += number;
    } else if (original.code >= Code::kPush && original.code <= Code::kPushOwn && original.a == 's') {
        text += " \"" + std::string(game.strings[static_cast<size_t>(original.whole)]) + '"';
    } else if (original.variable >= 0) {
        text += " #" + std::string(game.variables[static_cast<size_t>(original.variable)].name);
    } else if (original.code == Code::kPushSmall || (original.code >= Code::kPush && original.code <= Code::kPushOwn)) {
        text += ' ' + std::to_string(original.whole);
    }
    return text;
}

}  // namespace beyond
