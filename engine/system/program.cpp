#include "system/program.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

#include "system/files.h"
#endif

namespace beyond {

#if defined(__EMSCRIPTEN__)

namespace {

struct Running {
    void* program;
    bool (*frame)(void* program);
    int (*stop)(void* program);
    bool ended = false;
    int exit_code = 0;
    double ended_at = 0;
};

void frame_of_browser(void* argument) {
    constexpr double kLongest = 5000;  // milliseconds
    Running& running = *static_cast<Running*>(argument);
    if (!running.ended) {
        if (running.frame(running.program)) return;
        running.exit_code = running.stop(running.program);
        running.ended = true;
        running.ended_at = emscripten_get_now();
    }
    // When the page hears of the end it may go away or start the program anew. By then the last saves have to be there.
    if (!Files::all_stored() && emscripten_get_now() - running.ended_at < kLongest) return;
    emscripten_cancel_main_loop();
    emscripten_force_exit(running.exit_code);  // calls Module.onExit
}

}  // namespace

int run(void* program, bool (*frame)(void*), int (*stop)(void*)) {
    emscripten_set_main_loop_arg(frame_of_browser, new Running{program, frame, stop, false, 0, 0}, 0, false);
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
