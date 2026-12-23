#include "script/convert.h"

#include <cmath>
#include <cstdio>

#include "core/format.h"
#include "script/array.h"
#include "script/struct.h"
#include "script/method.h"
#include "script/text.h"

namespace beyond {

bool to_real(const Value& value, double& number) {
    if (value.holds_real()) number = value.real();
    else if (value.kind() == Kind::kInt64) number = static_cast<double>(value.int64());
    else if (value.is_reference()) number = value.reference().number;
    else return false;
    return true;
}

bool to_int64(const Value& value, int64_t& number) {
    if (value.kind() == Kind::kInt64) {
        number = value.int64();
        return true;
    }
    double real;
    if (!to_real(value, real)) return false;
    number = cut_to_int64(real);
    return true;
}

int64_t cut_to_int64(double number) {
    if (number >= 0x1p63) return INT64_MAX;
    if (number < -0x1p63) return INT64_MIN;
    return number == number ? static_cast<int64_t>(number) : 0;
}

int32_t cut_to_int32(double number) {
    if (number >= 0x1p31) return INT32_MAX;
    if (number < -0x1p31) return INT32_MIN;
    return number == number ? static_cast<int32_t>(number) : 0;
}

namespace {

bool is_word(std::string_view text, std::string_view lower_case) {
    if (text.size() != lower_case.size()) return false;
    for (size_t i = 0; i < text.size(); i++) {
        if ((text[i] | 0x20) != lower_case[i]) return false;
    }
    return true;
}

// The truth of a text: the word, or the number that it starts with. False if it has neither.
bool truth_of_text(std::string_view text, bool& truth) {
    truth = is_word(text, "true");
    if (truth || is_word(text, "false")) return true;
    bool found;
    truth = leading_number(text, found) > 0.5;
    return found;
}

Order compare_reals(double a, double b, double epsilon) {
    const double difference = a - b;
    if (difference < -epsilon) return Order::kLess;
    if (difference > epsilon) return Order::kGreater;
    if (difference == difference || a == b) return Order::kEqual;  // the second for infinity
    return a != a && b != b ? Order::kGreater : Order::kUnordered;
}

template <typename Number>
Order compare_exactly(const Number& a, const Number& b) {
    return a < b ? Order::kLess : b < a ? Order::kGreater : Order::kEqual;
}

Order reversed(Order order) { return order == Order::kLess ? Order::kGreater : order == Order::kGreater ? Order::kLess : order; }

// A text counts as the number that it starts with, a whole one next to an int64.
Order compare_text(std::string_view text, const Value& number, double epsilon) {
    bool found;
    if (number.kind() == Kind::kInt64) {
        const int64_t whole = leading_whole_number(text, found);
        return found ? compare_exactly(whole, number.int64()) : Order::kDifferent;
    }
    double other;
    if (!to_real(number, other)) return Order::kDifferent;
    const double real = leading_number(text, found);
    if (real != real) return Order::kUnordered;  // "nan", also next to such a number
    return found ? compare_reals(real, other, epsilon) : Order::kDifferent;
}

}  // namespace

Order compare(const Value& a, const Value& b, double epsilon) {
    if (a.kind() == b.kind()) {
        switch (a.kind()) {
            case Kind::kReal:
            case Kind::kBool:
            case Kind::kInt32: return compare_reals(a.real(), b.real(), epsilon);
            case Kind::kInt64:
            case Kind::kPointer: return compare_exactly(a.int64(), b.int64());
            case Kind::kText: return a.text() == b.text() ? Order::kEqual : compare_exactly(a.text()->view(), b.text()->view());
            case Kind::kReference:
                if (a.reference().thing != b.reference().thing) return Order::kDifferent;
                return compare_exactly(a.reference().number, b.reference().number);
            case Kind::kUndefined: return Order::kEqual;
            default: return a.slot().counted == b.slot().counted ? Order::kEqual : Order::kDifferent;
        }
    }
    if (const Text* text = a.text()) return compare_text(text->view(), b, epsilon);
    if (const Text* text = b.text()) return reversed(compare_text(text->view(), a, epsilon));
    double x, y;
    return to_real(a, x) && to_real(b, y) ? compare_reals(x, y, epsilon) : Order::kDifferent;
}

bool is_match(const Value& a, const Value& b, double epsilon) {
    const Text* text = a.text() ? a.text() : b.text();
    const Value& other = a.text() ? b : a;
    if (text && other.kind() == Kind::kBool) {
        bool truth;
        return truth_of_text(text->view(), truth) && truth == (other.real() > 0.5);
    }
    return are_equal(a, b, epsilon);
}

bool is_true(const Value& value) {
    double number;
    if (to_real(value, number)) return number > 0.5;
    if (const Text* text = value.text()) {
        bool truth;
        return truth_of_text(text->view(), truth) && truth;
    }
    if (value.kind() == Kind::kPointer) return value.int64() != 0;
    return !value.is_undefined();
}

namespace {

// False if it has given up, because a struct that holds itself has no end.
bool append_text(std::string& text, const Value& value, int depth) {
    if (depth > 32) return false;
    const auto append_inner = [&](const Value& inner) {
        if (!inner.text()) return append_text(text, inner, depth + 1);
        text += '"', text += inner.text()->view(), text += '"';
        return true;
    };
    char number[40];
    switch (value.kind()) {
        case Kind::kReal:
        case Kind::kInt32: text += number_text(value.real()); break;
        case Kind::kBool: text += value.real() > 0.5 ? "1" : "0"; break;
        case Kind::kInt64: text += std::to_string(value.int64()); break;
        case Kind::kPointer:
            snprintf(number, sizeof number, "0x%llx", static_cast<unsigned long long>(value.int64()));
            text += number;
            break;
        case Kind::kReference:
            text += "ref ", text += thing_name(value.reference().thing), text += ' ', text += std::to_string(value.reference().number);
            break;
        case Kind::kText: text += value.text()->view(); break;
        case Kind::kArray: {
            text += "[ ";
            const std::vector<Value>& values = value.array()->values;
            for (size_t i = 0; i < values.size(); i++) {
                if (i > 0) text += ',';
                if (!append_inner(values[i])) return false;
            }
            text += " ]";
            break;
        }
        case Kind::kStruct: {
            text += "{ ";
            const Struct& structure = *value.structure();
            bool is_first = true;
            for (size_t i = 0; i < structure.size(); i++) {
                if (structure.values[i].kind() == Kind::kUnset) continue;
                if (!is_first) text += ", ";
                is_first = false;
                text += structure.name(i), text += " : ";
                if (!append_inner(structure.values[i])) return false;
            }
            text += " }";
            break;
        }
        case Kind::kMethod: text += "function " + std::to_string(value.method()->function); break;
        case Kind::kUndefined: text += "undefined"; break;
        case Kind::kUnset: break;
    }
    return true;
}

}  // namespace

std::string to_text(const Value& value) {
    std::string text;
    if (!append_text(text, value, 0)) text += "...";
    return text;
}

const char* kind_name(const Value& value) {
    switch (value.kind()) {
        case Kind::kReal: return "number";
        case Kind::kBool: return "bool";
        case Kind::kInt32: return "int32";
        case Kind::kInt64: return "int64";
        case Kind::kReference: return "ref";
        case Kind::kPointer: return "ptr";
        case Kind::kText: return "string";
        case Kind::kArray: return "array";
        case Kind::kStruct: return "struct";
        case Kind::kMethod: return "method";
        case Kind::kUndefined:
        case Kind::kUnset: break;
    }
    return "undefined";
}

const char* thing_name(Thing thing) {
    switch (thing) {
        case Thing::kObject: return "object";
        case Thing::kSprite: return "sprite";
        case Thing::kSound: return "sound";
        case Thing::kRoom: return "room";
        case Thing::kPath: return "path";
        case Thing::kScript: return "script";
        case Thing::kFont: return "font";
        case Thing::kTimeline: return "timeline";
        case Thing::kShader: return "shader";
        case Thing::kSequence: return "sequence";
        case Thing::kAnimationCurve: return "animcurve";
        case Thing::kInstance: return "instance";
        case Thing::kLayer: return "layer";
        case Thing::kTileset: return "tileset";
    }
    return "?";
}

}  // namespace beyond
