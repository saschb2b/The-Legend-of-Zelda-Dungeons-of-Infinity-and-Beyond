// What libFuzzer calls with every file that it makes up. BEYOND_FUZZED is one of programs.h.
#include "tests/fuzz/programs.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    beyond::BEYOND_FUZZED({data, size});
    return 0;
}
