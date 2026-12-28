#include "language/plural.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>

namespace beyond {

namespace {

// Works a formula out while it reads it. Formulas are short, and few texts have a number.
class Formula {
public:
    Formula(std::string_view text, int64_t n) : rest_(text), n_(n) {}

    bool work_out(int64_t& result) {
        result = choice();
        skip_spaces();
        return good_ && rest_.empty();
    }

private:
    static constexpr int kDeepest = 40;  // brackets inside of brackets

    // Whether two numbers can be added and multiplied. No language counts that far.
    bool can_take(int64_t one, int64_t other) {
        constexpr int64_t kMost = int64_t{1} << 31;
        good_ = good_ && std::max(one, other) < kMost && std::min(one, other) > -kMost;
        return good_;
    }

    void skip_spaces() { rest_.remove_prefix(std::min(rest_.find_first_not_of(" \t"), rest_.size())); }
    bool take(std::string_view sign) {
        skip_spaces();
        if (rest_.substr(0, sign.size()) != sign) return false;
        rest_.remove_prefix(sign.size());
        return true;
    }

    int64_t choice() {
        if (++depth_ > kDeepest) good_ = false;
        int64_t value = good_ ? either() : 0;
        if (good_ && take("?")) {
            const int64_t yes = choice();
            good_ = good_ && take(":");
            const int64_t no = good_ ? choice() : 0;
            value = value ? yes : no;
        }
        depth_--;
        return value;
    }
    int64_t either() {
        int64_t value = both();
        while (good_ && take("||")) value = (both() != 0) | (value != 0);
        return value;
    }
    int64_t both() {
        int64_t value = same();
        while (good_ && take("&&")) value = (same() != 0) & (value != 0);
        return value;
    }
    int64_t same() {
        int64_t value = compare();
        while (good_) {
            if (take("==")) value = value == compare();
            else if (take("!=")) value = value != compare();
            else break;
        }
        return value;
    }
    int64_t compare() {
        int64_t value = sum();
        while (good_) {
            if (take("<=")) value = value <= sum();
            else if (take(">=")) value = value >= sum();
            else if (take("<")) value = value < sum();
            else if (take(">")) value = value > sum();
            else break;
        }
        return value;
    }
    int64_t sum() {
        int64_t value = product();
        while (good_) {
            const bool more = take("+");
            if (!more && !take("-")) break;
            const int64_t other = product();
            if (can_take(value, other)) value += more ? other : -other;
        }
        return value;
    }
    int64_t product() {
        int64_t value = one();
        while (good_) {
            const bool times = take("*"), parts = !times && take("/");
            if (!times && !parts && !take("%")) break;
            const int64_t other = one();
            if (!can_take(value, other)) break;
            if (times) {
                value *= other;
            } else if (other == 0) {
                good_ = false;
            } else {
                value = parts ? value / other : value % other;
            }
        }
        return value;
    }
    int64_t one() {
        if (take("(")) {
            const int64_t value = choice();
            good_ = good_ && take(")");
            return value;
        }
        if (++depth_ > kDeepest) good_ = false;
        int64_t value = 0;
        if (good_ && take("!")) {
            value = one() == 0;
        } else if (take("n")) {
            value = n_;
        } else {
            int32_t number = 0;  // so that no product of a few of them is too large
            const auto read = std::from_chars(rest_.data(), rest_.data() + rest_.size(), number);
            good_ = good_ && read.ec == std::errc() && number >= 0 && number < 1000000;
            rest_.remove_prefix(static_cast<size_t>(read.ptr - rest_.data()));
            value = number;
        }
        depth_--;
        return value;
    }

    std::string_view rest_;
    int64_t n_;
    bool good_ = true;
    int depth_ = 0;
};

std::string_view behind(std::string_view field, std::string_view name) {
    const size_t at = field.find(name);
    if (at == std::string_view::npos) return {};
    field.remove_prefix(at + name.size());
    return field.substr(0, field.find(';'));
}

}  // namespace

bool PluralRule::read(std::string_view field) {
    const std::string_view count = behind(field, "nplurals="), formula = behind(field, "plural=");
    constexpr int kMost = 8;
    constexpr size_t kLongest = 500;
    int forms = 0;
    std::from_chars(count.data(), count.data() + count.size(), forms);
    int64_t result;
    if (forms < 1 || forms > kMost || formula.empty() || formula.size() > kLongest || !Formula(formula, 1).work_out(result)) return false;
    forms_ = forms;
    formula_ = formula;
    return true;
}

int PluralRule::form(double count) const {
    constexpr double kMost = 1e9;
    int64_t result = 0;
    if (!Formula(formula_, static_cast<int64_t>(std::min(kMost, std::fabs(count)))).work_out(result)) return 0;
    return static_cast<int>(std::clamp<int64_t>(result, 0, forms_ - 1));
}

}  // namespace beyond
