#include "system/program.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

#include "system/files.h"
#elif defined(_WIN32)
#include <windows.h>

#include <cstdio>
#endif

namespace beyond {

void find_console() {
#if defined(_WIN32)
    // Whoever wants the output in a file or a pipe has given the program its place already.
    const bool wants_output = !GetStdHandle(STD_OUTPUT_HANDLE), wants_errors = !GetStdHandle(STD_ERROR_HANDLE);
    if ((!wants_output && !wants_errors) || !AttachConsole(ATTACH_PARENT_PROCESS)) return;
    if (wants_output) freopen("CONOUT$", "w", stdout);
    if (wants_errors) freopen("CONOUT$", "w", stderr);
#endif
}

#if defined(__EMSCRIPTEN__)

namespace {

EM_JS(void, call_on_opened, (), {
    if (Module["onOpened"]) Module["onOpened"]();
});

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

void tell_opened() { call_on_opened(); }

int run(void* program, bool (*frame)(void*), int (*stop)(void*)) {
    emscripten_set_main_loop_arg(frame_of_browser, new Running{program, frame, stop, false, 0, 0}, 0, false);
    return 0;
}

#else

void tell_opened() {}

int run(void* program, bool (*frame)(void*), int (*stop)(void*)) {
    while (frame(program)) {
    }
    return stop(program);
}

#endif

}  // namespace beyond
