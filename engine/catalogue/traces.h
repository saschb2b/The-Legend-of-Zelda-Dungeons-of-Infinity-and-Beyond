// Who has built a body: every function of the view that was called for that, and how many faces were there more when it was done. For that the view is built once
// more with calls at the beginning and the end of each function (BEYOND_TRACES in CMakeLists.txt). Without them this knows nothing.
#pragma once

#include <cstdint>
#include <vector>

#include "catalogue/bodies.h"

namespace beyond {

struct Traced {
    int by = -1;             // the one that has called it, a number in the same list
    uintptr_t function = 0;  // its place in the program, which addr2line knows by name, file and line,
    uintptr_t from = 0;      // and that of the first call
    int calls = 0;
    int faces = 0;           // with those of all that it has called itself
};

class Trace {
public:
    explicit Trace(const Built& watched);
    ~Trace();
    Trace(const Trace&) = delete;
    Trace& operator=(const Trace&) = delete;
    const std::vector<Traced>& calls() const { return calls_; }
    // The innermost of these that has built each of the faces in Built::seen or Built::plants, as long as nobody has moved them. -1: nobody knows
    const std::vector<int>& makers() const { return makers_; }

    void enter(void* function, void* from);  // for the functions that the compiler calls
    void leave();

private:
    const Built& watched_;
    std::vector<Traced> calls_;
    std::vector<int> makers_;
    struct Open {
        int call;
        size_t before;
    };
    std::vector<Open> open_;
    bool busy_ = false;
};

}  // namespace beyond
