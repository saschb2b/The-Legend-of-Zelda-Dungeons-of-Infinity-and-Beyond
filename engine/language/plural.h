// The rule by which a language picks its form for a number: "1 rupee", "2 rupees".
#pragma once

#include <string>
#include <string_view>

namespace beyond {

class PluralRule {
public:
    // What stands behind "Plural-Forms:" in the head of a PO file, "nplurals=2; plural=(n > 1);". The formula is one of the language C with n for
    // the number. False if it cannot be read. Without one the rule is that of English: the first form for 1, the second for all others.
    bool read(std::string_view field);

    int forms() const { return forms_; }
    // From 0 on, always one of `forms`. What stands behind the point does not count.
    int form(double count) const;

private:
    std::string formula_ = "n != 1";
    int forms_ = 2;
};

}  // namespace beyond
