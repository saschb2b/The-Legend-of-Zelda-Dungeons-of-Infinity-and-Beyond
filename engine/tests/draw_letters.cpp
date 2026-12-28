// The list of the letters on a sheet: a range that is damaged must not run through every number.
#include "draw/letters.h"
#include "tests/system_checks.h"

using namespace beyond;

int main() {
    const auto read = [](const char* range) { return LetterSheet::read(std::string("sheet small\nfrom ") + range, "small").letters; };
    check(read("32 34") == std::vector<uint32_t>{32, 33, 34}, "both ends of a range");
    check(read("1114111 2147483647") == std::vector<uint32_t>{0x10ffff}, "the last sign");
    check(read("2147483647 2147483647").empty(), "a range behind it");
    check(read("-1 1") == std::vector<uint32_t>{0, 1}, "a negative beginning");
    return result();
}
