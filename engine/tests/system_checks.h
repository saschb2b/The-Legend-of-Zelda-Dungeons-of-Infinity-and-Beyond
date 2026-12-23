// What the tests of system/ and app/ have in common.
#pragma once

#include <cstdio>
#include <string>

namespace beyond {

inline int checks = 0, failures = 0;

inline void check(bool good, const std::string& what) {
    checks++;
    if (good) return;
    failures++;
    printf("WRONG %s\n", what.c_str());
}

// The same for two values, which are printed if they differ.
template <typename Value>
void check_same(const Value& is, const Value& should_be, const std::string& what) {
    using std::to_string;
    check(is == should_be, what + ": " + to_string(is) + " instead of " + to_string(should_be));
}
inline void check_same(const std::string& is, const std::string& should_be, const std::string& what) {
    check(is == should_be, what + ": \"" + is + "\" instead of \"" + should_be + "\"");
}

// For the end of main().
inline int result() {
    printf("%d checks, %d wrong\n", checks, failures);
    return failures != 0;
}

}  // namespace beyond
