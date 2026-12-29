// test_library_levels GAME_FOLDER EMPTY_FOLDER PACK
// Compare what the scripts receive, including the order of every list. Struct members are looked up by name.
#include "library/json_files.h"
#include "script/array.h"
#include "script/struct.h"
#include "script/text.h"
#include "tests/files.h"

using namespace beyond;

namespace {

size_t values = 0;

bool equal(const Value& a, const Value& b) {
    ++values;
    if (a.kind() != b.kind()) return false;
    if (a.holds_real()) {
        const double left = a.real(), right = b.real();
        return memcmp(&left, &right, sizeof left) == 0;
    }
    if (a.text()) return a.text()->view() == b.text()->view();
    if (a.array()) {
        const auto& left = a.array()->values;
        const auto& right = b.array()->values;
        if (left.size() != right.size()) return false;
        for (size_t i = 0; i < left.size(); ++i) {
            if (!equal(left[i], right[i])) {
                printf(" at [%zu]", i);
                return false;
            }
        }
        return true;
    }
    if (a.structure()) {
        const Struct& left = *a.structure();
        Struct& right = *b.structure();
        if (left.size() != right.size()) return false;
        for (size_t i = 0; i < left.size(); ++i) {
            const Value* other = right.find(left.name(i));
            if (!other || !equal(left.values[i], *other)) {
                printf(" in %s", std::string(left.name(i)).c_str());
                return false;
            }
        }
        return true;
    }
    return a.is_undefined();
}

}  // namespace

int main(int count, char** args) {
    if (count != 4) return printf("test_library_levels GAME_FOLDER EMPTY_FOLDER PACK\n"), 0;
    const auto pack = read_file(args[3]);
    Files original, built;
    std::string error;
    if (!original.open(args[1], args[2], error) || !built.open(args[2], args[2], error) || !built.set_added(view(pack), {"additions.txt"}, error))
        return printf("%s\n", error.c_str()), 1;
    Options options;
    for (const char* name : {"data\\data_d", "data\\data_r"}) {
        Memory memory;
        Value a, b;
        values = 0;
        if (!JsonFiles(memory, original, options).take(name, a, error) || !JsonFiles(memory, built, options).take(name, b, error))
            return printf("%s\n", error.c_str()), 1;
        if (!equal(a, b)) return printf(" in %s\n", name), 1;
        printf("%s: %zu values, 0 differences\n", name, values);
    }
}
