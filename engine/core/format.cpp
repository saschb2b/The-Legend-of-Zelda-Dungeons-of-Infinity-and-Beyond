#include "core/format.h"

#include <algorithm>
#include <cfloat>
#include <charconv>
#include <cmath>
#include <cstring>

namespace beyond {
namespace {

// The decimal digits of a number from 0 on, without zeros in front. `point` of them stand before the point.
// A negative `point` means zeros between the point and the first digit.
struct Digits {
    std::string digits;
    int point = 0;
};

// All digits of mantissa * 2^exponent. For a negative exponent that is mantissa * 5^-exponent, moved behind the point.
Digits exact_digits(uint64_t mantissa, int exponent) {
    constexpr uint32_t kGroup = 1000000000;
    uint32_t groups[90] = {static_cast<uint32_t>(mantissa % kGroup), static_cast<uint32_t>(mantissa / kGroup % kGroup),
                           static_cast<uint32_t>(mantissa / kGroup / kGroup)};  // Nine digits each, the lowest first
    int count = 3;
    const auto multiply = [&](uint32_t factor) {  // Factors below kGroup, so that the last carry is one group
        uint64_t carry = 0;
        for (int i = 0; i < count; i++) {
            carry += static_cast<uint64_t>(groups[i]) * factor;
            groups[i] = static_cast<uint32_t>(carry % kGroup);
            carry /= kGroup;
        }
        if (carry) groups[count++] = static_cast<uint32_t>(carry);
    };
    const uint32_t base = exponent < 0 ? 5 : 2;
    const uint32_t many = exponent < 0 ? 244140625 : 1u << 29;  // base^12, base^29
    const int step = exponent < 0 ? 12 : 29;
    int left = std::abs(exponent);
    for (; left >= step; left -= step) multiply(many);
    for (; left > 0; left--) multiply(base);

    Digits result;
    for (int i = count - 1; i >= 0; i--) {
        char group[9];
        for (int place = 8; place >= 0; place--, groups[i] /= 10) group[place] = static_cast<char>('0' + groups[i] % 10);
        result.digits.append(group, 9);
    }
    result.digits.erase(0, std::min(result.digits.find_first_not_of('0'), result.digits.size()));
    result.point = static_cast<int>(result.digits.size()) + std::min(exponent, 0);
    return result;
}

// Finds |value| = mantissa * 2^exponent. The next larger double has the mantissa + 1.
void take_apart(double value, uint64_t& mantissa, int& exponent) {
    uint64_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    mantissa = bits & 0xFFFFFFFFFFFFFull;
    exponent = static_cast<int>(bits >> 52 & 0x7FF) - 1075;
    if (exponent == -1075) exponent = -1074;  // 0 and the smallest numbers
    else mantissa |= 1ull << 52;
}

// Keeps the first `keep` digits and rounds the last of them, a half to the even neighbour.
void round_digits(Digits& number, int keep) {
    std::string& digits = number.digits;
    if (keep >= static_cast<int>(digits.size())) return;
    if (keep < 0) return digits.clear();
    const size_t kept = static_cast<size_t>(keep);
    const bool odd = kept > 0 && (digits[kept - 1] - '0') % 2 == 1;
    const bool more = digits.find_first_not_of('0', kept + 1) != std::string::npos;
    const bool up = digits[kept] > '5' || (digits[kept] == '5' && (more || odd));
    digits.resize(kept);
    if (!up) return;
    const size_t last = digits.find_last_not_of('9');
    if (last == std::string::npos) {  // 9.99 becomes 10.0
        digits.assign(kept + 1, '0');
        digits[0] = '1';
        number.point++;
        return;
    }
    digits[last]++;
    std::fill(digits.begin() + static_cast<std::ptrdiff_t>(last) + 1, digits.end(), '0');
}

// The nearest whole number to |value| * 10^decimals as digits.
std::string rounded_digits(double value, int decimals) {
    uint64_t mantissa;
    int exponent;
    take_apart(value, mantissa, exponent);
    if (decimals <= 3 && exponent <= 0) {  // The usual case: the product fits into 64 bits.
        static constexpr uint32_t kPowers[] = {1, 10, 100, 1000};
        const uint64_t product = mantissa * kPowers[decimals];
        uint64_t whole = 0;
        if (exponent == 0) {
            whole = product;
        } else if (exponent > -64) {
            const uint64_t rest = product << (64 + exponent);
            whole = product >> -exponent;
            if (rest > 1ull << 63 || (rest == 1ull << 63 && whole % 2 == 1)) whole++;
        }
        char digits[20];
        return {digits, std::to_chars(digits, digits + sizeof digits, whole).ptr};
    }
    Digits number = exact_digits(mantissa, exponent);
    const int wanted = number.point + decimals;
    round_digits(number, wanted);
    if (number.digits.empty()) return "0";
    number.digits.resize(static_cast<size_t>(number.point + decimals), '0');
    return number.digits;
}

const char* name_of(double value) { return std::isnan(value) ? "NaN" : value < 0 ? "-inf" : "inf"; }

std::string text_with_decimals(double value, int decimals) {
    if (!std::isfinite(value)) return name_of(value);
    const size_t behind = static_cast<size_t>(decimals);
    std::string text = rounded_digits(value, decimals);
    if (text.size() <= behind) text.insert(0, behind + 1 - text.size(), '0');
    if (behind > 0) text.insert(text.size() - behind, 1, '.');
    if (std::signbit(value)) text.insert(0, 1, '-');
    return text;
}

bool is_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
char small(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
int hex_digit(char c) {
    if (is_digit(c)) return c - '0';
    return small(c) >= 'a' && small(c) <= 'f' ? small(c) - 'a' + 10 : -1;
}

// Whether a text begins with a word in small letters, whatever the size of its own.
bool begins_with(std::string_view text, std::string_view word) {
    if (text.size() < word.size()) return false;
    for (size_t i = 0; i < word.size(); i++) {
        if (small(text[i]) != word[i]) return false;
    }
    return true;
}

// Whether a < b, by their digits.
bool less(const Digits& a, const Digits& b) {
    if (a.point != b.point) return a.point < b.point;
    const size_t size = std::max(a.digits.size(), b.digits.size());
    for (size_t i = 0; i < size; i++) {
        const char one = i < a.digits.size() ? a.digits[i] : '0', other = i < b.digits.size() ? b.digits[i] : '0';
        if (one != other) return one < other;
    }
    return false;
}

// The double nearest to a number of any length, of two equally near the even one.
double nearest_double(const Digits& number) {
    if (number.digits.empty()) return 0;
    if (number.point > 310) return HUGE_VAL;
    if (number.point < -330) return 0;
    const size_t used = std::min<size_t>(number.digits.size(), 19);
    uint64_t begin = 0;
    for (size_t i = 0; i < used; i++) begin = begin * 10 + static_cast<uint64_t>(number.digits[i] - '0');
    const int power = number.point - static_cast<int>(used);
    if (used == number.digits.size() && begin <= 1ull << 53 && std::abs(power) <= 22) {
        // Both numbers are exact here, so there is only one rounding.
        static constexpr double kPowers[] = {1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
                                             1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
        return power < 0 ? static_cast<double>(begin) / kPowers[-power] : static_cast<double>(begin) * kPowers[power];
    }
    // A first guess, off by a few steps at most. Then compare with the exact middle between it and its neighbours.
    double guess = static_cast<double>(begin) * std::pow(10.0, power / 2) * std::pow(10.0, power - power / 2);
    guess = std::min(guess, DBL_MAX);
    const auto middle_above = [](double value) {
        uint64_t mantissa;
        int exponent;
        take_apart(value, mantissa, exponent);
        return exact_digits(2 * mantissa + 1, exponent - 1);
    };
    const auto is_even = [](double value) {
        uint64_t bits;
        std::memcpy(&bits, &value, sizeof bits);
        return bits % 2 == 0;
    };
    while (guess > 0) {
        const double below = std::nextafter(guess, 0.0);
        const Digits middle = middle_above(below);
        if (less(middle, number) || (!less(number, middle) && is_even(guess))) break;
        guess = below;
    }
    while (guess < HUGE_VAL) {
        const Digits middle = middle_above(guess);
        if (less(number, middle) || (!less(middle, number) && is_even(guess))) break;
        guess = std::nextafter(guess, HUGE_VAL);
    }
    return guess;
}

// Reads a number like 12.5e-3 at the start of `text` and moves the start behind it.
double take_decimal(std::string_view& text, bool& found) {
    Digits number;
    bool behind = false;
    found = false;
    for (; !text.empty() && (is_digit(text[0]) || (text[0] == '.' && !behind)); text.remove_prefix(1)) {
        if (text[0] == '.') {
            behind = true;
            continue;
        }
        found = true;
        const bool leading_zero = text[0] == '0' && number.digits.empty();
        if (!leading_zero) number.digits += text[0];
        if (!behind && !leading_zero) number.point++;
        if (behind && leading_zero) number.point--;
    }
    if (!found || !begins_with(text, "e")) return nearest_double(number);
    size_t at = text.size() > 1 && (text[1] == '-' || text[1] == '+') ? 2 : 1;
    if (at >= text.size() || !is_digit(text[at])) return nearest_double(number);  // An "e" that belongs to a word
    const int sign = text[1] == '-' ? -1 : 1;
    int exponent = 0;
    for (; at < text.size() && is_digit(text[at]); at++) exponent = std::min(exponent * 10 + (text[at] - '0'), 100000);
    number.point += sign * exponent;
    text.remove_prefix(at);
    return nearest_double(number);
}

// Reads any number at the start of `text` and moves the start behind it.
double take_number(std::string_view& text, bool& found) {
    while (!text.empty() && is_space(text[0])) text.remove_prefix(1);
    const bool negative = !text.empty() && text[0] == '-';
    if (!text.empty() && (text[0] == '-' || text[0] == '+')) text.remove_prefix(1);
    double value = 0;
    found = true;
    if (begins_with(text, "0x") && text.size() > 2 && hex_digit(text[2]) >= 0) {
        text.remove_prefix(2);
        for (; !text.empty() && hex_digit(text[0]) >= 0; text.remove_prefix(1)) value = value * 16 + hex_digit(text[0]);
    } else if (begins_with(text, "inf")) {
        value = HUGE_VAL;
        text.remove_prefix(begins_with(text, "infinity") ? 8 : 3);
    } else if (begins_with(text, "nan")) {
        value = NAN;
        text.remove_prefix(3);
    } else {
        value = take_decimal(text, found);
    }
    return negative && found ? -value : value;
}

}  // namespace

std::string number_text(double value) {
    if (value == std::trunc(value) && std::fabs(value) < 1e18) {
        char digits[24];
        return {digits, std::to_chars(digits, digits + sizeof digits, static_cast<int64_t>(value)).ptr};
    }
    return text_with_decimals(value, 2);
}

std::string exact_text(double value) {
    if (std::isnan(value)) return "\"@@nan$$\"";
    if (std::isinf(value)) return value < 0 ? "\"@@-infinity$$\"" : "\"@@infinity$$\"";
    const char* sign = std::signbit(value) ? "-" : "";
    if (value == 0) return std::string(sign) + "0.0";
    uint64_t mantissa;
    int exponent;
    take_apart(value, mantissa, exponent);
    Digits number = exact_digits(mantissa, exponent);
    round_digits(number, 17);
    std::string& digits = number.digits;
    digits.resize(digits.find_last_not_of('0') + 1);
    const int size = static_cast<int>(digits.size());
    if (number.point < -3 || number.point > 17) {  // 1.5e+20
        const int power = number.point - 1;
        if (size > 1) digits.insert(1, 1, '.');
        digits += power < 0 ? "e-" : "e+";
        if (std::abs(power) < 10) digits += '0';
        digits += std::to_string(std::abs(power));
    } else if (number.point <= 0) {
        digits.insert(0, "0." + std::string(static_cast<size_t>(-number.point), '0'));
    } else if (size <= number.point) {
        digits.append(static_cast<size_t>(number.point - size), '0');
        digits += ".0";
    } else {
        digits.insert(static_cast<size_t>(number.point), 1, '.');
    }
    return sign + digits;
}

std::string fixed_text(double value, int places, int decimals) {
    decimals = std::max(decimals, 0);
    std::string text = text_with_decimals(value, decimals);
    const int width = places + (decimals > 0 ? decimals + 1 : 0);
    if (width > static_cast<int>(text.size())) text.insert(0, static_cast<size_t>(width) - text.size(), ' ');
    return text;
}

double leading_number(std::string_view text, bool& found) { return take_number(text, found); }

double whole_text_number(std::string_view text, bool& found) {
    const double value = take_number(text, found);
    while (!text.empty() && is_space(text[0])) text.remove_prefix(1);
    if (!text.empty()) found = false;
    return found ? value : 0;
}

int64_t leading_whole_number(std::string_view text, bool& found) {
    while (!text.empty() && is_space(text[0])) text.remove_prefix(1);
    const bool negative = !text.empty() && text[0] == '-';
    if (!text.empty() && (text[0] == '-' || text[0] == '+')) text.remove_prefix(1);
    int base = 10;
    if (begins_with(text, "0x") && text.size() > 2 && hex_digit(text[2]) >= 0) {
        base = 16;
        text.remove_prefix(2);
    }
    // Counting downwards also reaches the lowest number, which has no positive twin.
    int64_t value = 0;
    found = false;
    for (; !text.empty(); text.remove_prefix(1)) {
        const int digit = hex_digit(text[0]);
        if (digit < 0 || digit >= base) break;
        found = true;
        value = value < (INT64_MIN + digit) / base ? INT64_MIN : value * base - digit;
    }
    return negative ? value : value == INT64_MIN ? INT64_MAX : -value;
}

}  // namespace beyond
