#include "system/program.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace beyond {

#if defined(__EMSCRIPTEN__)

namespace {

struct Running {
    void* program;
    bool (*frame)(void* program);
    int (*stop)(void* program);
};

void frame_of_browser(void* argument) {
    const Running& running = *static_cast<Running*>(argument);
    if (running.frame(running.program)) return;
    emscripten_cancel_main_loop();
    emscripten_force_exit(running.stop(running.program));
}

}  // namespace

int run(void* program, bool (*frame)(void*), int (*stop)(void*)) {
    emscripten_set_main_loop_arg(frame_of_browser, new Running{program, frame, stop}, 0, false);
    return 0;
}

#else

int run(void* program, bool (*frame)(void*), int (*stop)(void*)) {
    while (frame(program)) {
    }
    return stop(program);
}

#endif

}  // namespace beyond
