#include "script/json.h"

#include <cmath>

#include "core/format.h"
#include "core/text.h"
#include "script/array.h"
#include "script/convert.h"
#include "script/packed.h"
#include "script/struct.h"

namespace beyond {

namespace {

// As many arrays and structs can be inside of each other. GameMaker's manual names this limit.
constexpr int kDeepest = 128;

bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_in_number(char c) { return is_digit(c) || c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-'; }

// Every text ends with a 0, which belongs to nothing that is read here. So looking at the next character is always safe.
class JsonReader {
public:
    JsonReader(Memory& memory, const Text& text)
        : memory_(memory), empty_(memory.shapes.empty()), packer_(memory), start_(text.data()), end_(start_ + text.size), at_(start_) {}

    bool read(Value& value) {
        if (!read_value(0)) return false;
        skip_space();
        if (at_ != end_) return fail("the end is expected");
        value = packer_.open();
        return true;
    }
    std::string error() const { return std::string(error_) + " at character " + std::to_string(at_ - start_); }

private:
    bool fail(const char* error) {
        error_ = error;
        return false;
    }
    // Nearly always there is none.
    void skip_space() {
        while (static_cast<uint8_t>(*at_) <= ' ' && (*at_ == ' ' || *at_ == '\n' || *at_ == '\r' || *at_ == '\t')) at_++;
    }
    // Goes past a character, if it is the next one after spaces.
    bool take(char c) {
        skip_space();
        if (*at_ != c) return false;
        at_++;
        return true;
    }

    bool read_value(int depth) {
        skip_space();
        switch (*at_) {
            case '{':
            case '[':
                if (depth == kDeepest) return fail("too many arrays and structs are inside of each other");
                return *at_ == '{' ? read_struct(depth) : read_array(depth);
            case '"': {
                std::string_view text;
                if (!read_text(text)) return false;
                add_text(text);
                return true;
            }
            case 't': return read_word("true") && (packer_.add_bool(true), true);
            case 'f': return read_word("false") && (packer_.add_bool(false), true);
            case 'n': return read_word("null") && (packer_.add_undefined(), true);
            default: return read_number();
        }
    }

    bool read_word(std::string_view word) {
        for (const char c : word) {
            if (*at_ != c) return fail("this is no value");
            at_++;
        }
        return true;
    }

    bool read_number() {
        const char* const first = at_;
        const bool is_negative = *at_ == '-';
        if (is_negative) at_++;
        // Nearly all numbers are short and whole, with or without a ".0" behind.
        const char* const digits = at_;
        int64_t whole = 0;
        while (is_digit(*at_) && at_ < digits + 15) whole = whole * 10 + (*at_++ - '0');
        if (at_ == digits) return fail("a value is expected");
        if (at_[0] == '.' && at_[1] == '0' && !is_in_number(at_[2])) at_ += 2;
        double number = static_cast<double>(is_negative ? -whole : whole);
        if (whole == 0 && is_negative) number = -0.0;
        if (is_in_number(*at_)) {
            while (is_in_number(*at_)) at_++;
            bool found;
            number = whole_text_number({first, static_cast<size_t>(at_ - first)}, found);
            if (!found) return fail("this is no number");
        }
        packer_.add_number(number);
        return true;
    }

    // What stands in quotes. It is good until the next text is read.
    bool read_text(std::string_view& text) {
        const char* const first = ++at_;
        while (*at_ != '"' && *at_ != '\\' && at_ != end_) at_++;
        text = {first, static_cast<size_t>(at_ - first)};
        if (*at_ == '\\') {
            unescaped_ = text;
            while (*at_ != '"' && at_ != end_) {
                if (*at_ != '\\') unescaped_ += *at_++;
                else if (!read_escape()) return false;
            }
            text = unescaped_;
        }
        if (at_ == end_) return fail("a text has no end");
        at_++;
        return true;
    }

    bool read_escape() {
        static constexpr std::string_view kLetters = "\"\\/bfnrt", kMeanings = "\"\\/\b\f\n\r\t";
        const size_t place = kLetters.find(at_[1]);
        if (place != kLetters.npos) {
            unescaped_ += kMeanings[place];
            at_ += 2;
            return true;
        }
        uint32_t character, second;
        if (at_[1] != 'u' || !read_hex(at_ + 2, character)) return fail("a \\ without a meaning");
        at_ += 6;
        // Characters from 65536 on come as a pair.
        if (character >> 10 == 0xD800 >> 10 && at_[0] == '\\' && at_[1] == 'u' && read_hex(at_ + 2, second) && second >> 10 == 0xDC00 >> 10) {
            character = 0x10000 + ((character & 0x3FF) << 10 | (second & 0x3FF));
            at_ += 6;
        }
        append_character(unescaped_, character);
        return true;
    }

    // Four hexadecimal digits.
    static bool read_hex(const char* at, uint32_t& number) {
        number = 0;
        for (int n = 0; n < 4; n++) {
            const char c = at[n], letter = static_cast<char>(c | 0x20);
            if (is_digit(c)) number = number * 16 + static_cast<uint32_t>(c - '0');
            else if (letter >= 'a' && letter <= 'f') number = number * 16 + static_cast<uint32_t>(letter - 'a' + 10);
            else return false;
        }
        return true;
    }

    // Some numbers have no form in JSON.
    void add_text(std::string_view text) {
        const bool is_special = text.size() > 2 && text[0] == '@' && text[1] == '@';
        for (const double number : {std::nan(""), HUGE_VAL, -HUGE_VAL}) {
            if (!is_special) break;
            const std::string quoted = exact_text(number);
            if (text == std::string_view(quoted).substr(1, quoted.size() - 2)) return packer_.add_number(number);
        }
        packer_.add_text(text);
    }

    bool read_array(int depth) {
        const size_t start = packer_.begin();
        uint32_t count = 0;
        at_++;
        if (!take(']')) {
            do {
                if (!read_value(depth + 1)) return false;
                count++;
            } while (take(','));
            if (!take(']')) return fail("a , or ] is expected");
        }
        packer_.end_array(start, count);
        return true;
    }

    bool read_struct(int depth) {
        const size_t start = packer_.begin();
        Shape* shape = &empty_;
        at_++;
        if (!take('}') && !read_variables(depth, shape)) {
            memory_.shapes.leave(*shape);
            return false;
        }
        packer_.end_struct(start, *shape);
        return true;
    }

    // Whether this name comes next, without anything special in it. Then `at_` is behind it.
    bool take_name(Name name) {
        const std::string_view text = memory_.names.text(name);
        if (static_cast<size_t>(end_ - at_) < text.size() + 2 || at_[text.size() + 1] != '"') return false;
        const char* const first = at_ + 1;
        for (size_t n = 0; n < text.size(); n++) {
            if (first[n] != text[n] || first[n] == '\\') return false;
        }
        at_ += text.size() + 2;
        return true;
    }

    bool read_variables(int depth, Shape*& shape) {
        // Most structs have the same names as the last one at this depth.
        Shape*& usual = usual_[depth];
        bool is_usual = usual != nullptr;
        size_t count = 0;  // of the names so far
        do {
            skip_space();
            if (*at_ != '"') return fail("a name is expected");
            const size_t before = packer_.place();
            bool is_new = true;
            if (is_usual && count < usual->size() && take_name(usual->name(count))) {
                count++;
            } else {
                if (is_usual) shape = &first_names(*usual, count);
                is_usual = false;
                std::string_view name;
                if (!read_text(name)) return false;
                const Name number = memory_.names.number(name);
                is_new = shape->find(number) < 0;
                if (is_new) shape = &memory_.shapes.add(*shape, number);
            }
            if (!take(':')) return fail("a : is expected");
            if (!read_value(depth + 1)) return false;
            if (!is_new) packer_.drop(before);
        } while (take(','));
        if (is_usual) shape = &first_names(*usual, count);
        if (!shape->is_single()) usual = shape;
        return take('}') || fail("a , or } is expected");
    }

    // The shape with the first names of another one.
    Shape& first_names(Shape& other, size_t count) {
        if (count == other.size()) return other;
        Shape* shape = &empty_;
        for (size_t n = 0; n < count; n++) shape = &memory_.shapes.add(*shape, other.name(n));
        return *shape;
    }

    Memory& memory_;
    Shape& empty_;
    Packer packer_;
    const char* const start_;
    const char* const end_;
    const char* at_;
    std::string unescaped_;
    Shape* usual_[kDeepest] = {};  // that the last struct at each depth had
    const char* error_ = "";
};

void append_quoted(std::string& json, std::string_view text) {
    json += '"';
    for (const char c : text) {
        static constexpr std::string_view kSpecial = "\"\\\b\f\n\r\t", kLetters = "\"\\bfnrt";
        const size_t place = kSpecial.find(c);
        if (place != kSpecial.npos) {
            json += '\\', json += kLetters[place];
        } else if (static_cast<uint8_t>(c) < 0x20) {
            static constexpr char kDigits[] = "0123456789abcdef";
            json += "\\u00", json += kDigits[c >> 4], json += kDigits[c & 15];
        } else {
            json += c;
        }
    }
    json += '"';
}

bool append_json(std::string& json, const Value& value, bool pretty, size_t depth) {
    if (depth == kDeepest && (value.array() || value.structure())) return false;
    const auto go_to_new_line = [&](size_t new_depth) {
        if (pretty) json += '\n', json.append(new_depth * 2, ' ');
    };
    if (const Array* array = value.array()) {
        json += '[';
        for (size_t n = 0; n < array->values.size(); n++) {
            if (n > 0) json += ',';
            go_to_new_line(depth + 1);
            if (!append_json(json, array->values[n], pretty, depth + 1)) return false;
        }
        go_to_new_line(depth);
        json += ']';
    } else if (const Struct* structure = value.structure()) {
        json += '{';
        bool is_first = true;
        for (size_t n = 0; n < structure->size(); n++) {
            if (structure->values[n].kind() == Kind::kUnset) continue;
            if (!is_first) json += ',';
            is_first = false;
            go_to_new_line(depth + 1);
            append_quoted(json, structure->name(n));
            json += ':';
            if (!append_json(json, structure->values[n], pretty, depth + 1)) return false;
        }
        go_to_new_line(depth);
        json += '}';
    } else if (value.is_undefined()) {
        json += "null";
    } else if (value.kind() == Kind::kBool) {
        json += value.real() > 0.5 ? "true" : "false";
    } else if (value.holds_real()) {
        json += exact_text(value.real());
    } else if (value.kind() == Kind::kInt64) {
        json += std::to_string(value.int64());
    } else {
        append_quoted(json, to_text(value));
    }
    return true;
}

}  // namespace

bool read_json(Memory& memory, const Text& text, Value& value, std::string& error) {
    JsonReader reader(memory, text);
    if (reader.read(value)) return true;
    error = reader.error();
    return false;
}

bool write_json(const Value& value, bool pretty, std::string& json) { return append_json(json, value, pretty, 0); }

}  // namespace beyond
