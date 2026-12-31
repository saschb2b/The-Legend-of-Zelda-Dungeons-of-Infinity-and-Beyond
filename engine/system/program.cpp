#include "system/program.h"

#include <cstdlib>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

#include "system/files.h"
#include "system/platform.h"
#elif defined(_WIN32)
#include <windows.h>

#include <cstdio>
#elif defined(__SWITCH__)
#include "system/switch.h"
#elif defined(__vita__)
#include "system/vita.h"
#elif defined(__WIIU__)
#include <SDL.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#endif

#include <cstdlib>

#include "core/log.h"
#include "system/own_pages.h"

namespace beyond {

[[noreturn]] void end_without_driver() {
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    TerminateProcess(GetCurrentProcess(), 1);  // ExitProcess can take the same lock in the driver's DLL again.
#endif
    std::_Exit(1);
}

// --- A crash: a line of its own at the end of the log. The Switch has its own way for that (switch.cpp) ----------------------------------

#if defined(_WIN32) && !defined(BEYOND_XBOX)

static LONG WINAPI say_crash(EXCEPTION_POINTERS* crash) {
    log_line("%s with error 0x%08lx", kCrashes, crash->ExceptionRecord->ExceptionCode);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void watch_for_crashes() { SetUnhandledExceptionFilter(say_crash); }

// What the program loads from here on comes from Windows' own folder. All of ours are there.
static void take_libraries_of_windows() {
    using Choose = BOOL(WINAPI*)(DWORD);
    const FARPROC found = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetDefaultDllDirectories");  // a Windows 7 without updates has none
    if (found) reinterpret_cast<Choose>(reinterpret_cast<void*>(found))(LOAD_LIBRARY_SEARCH_SYSTEM32);
}

#elif !defined(__EMSCRIPTEN__) && !defined(BEYOND_XBOX) && !defined(__SWITCH__) && !defined(__WIIU__) && !defined(__3DS__) && !defined(__vita__)

constexpr int kCrashSignals[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};

static struct sigaction& before_us(int signal) {
    static struct sigaction all[64];
    return all[signal];
}

// Only what is allowed in the middle of anything. Afterwards the same happens once more, and the system has its turn.
static void say_crash(int signal, siginfo_t* from, void*) {
    char text[80];
    size_t size = 0;
    const auto say = [&](const char* words) {
        while (*words && size < sizeof text) text[size++] = *words++;
    };
    const char number[] = {static_cast<char>('0' + signal / 10), static_cast<char>('0' + signal % 10), '\n', '\0'};
    say(kCrashes), say(" with signal "), say(number);
    [[maybe_unused]] const auto written = ::write(log_file() ? fileno(log_file()) : STDERR_FILENO, text, size);
    sigaction(signal, &before_us(signal), nullptr);
    if (from->si_code <= 0) raise(signal);  // somebody has sent it, so it does not come again by itself
}

static void watch_for_crashes() {
#if !defined(__ANDROID__)
    static char room[64 * 1024];  // for the function when the stack is full. Android has some
    stack_t stack = {};
    stack.ss_sp = room;
    stack.ss_size = sizeof room;
    sigaltstack(&stack, nullptr);
#endif
    struct sigaction action = {};
    action.sa_sigaction = say_crash;
    action.sa_flags = SA_ONSTACK | SA_SIGINFO;
    for (const int signal : kCrashSignals) sigaction(signal, &action, &before_us(signal));
}

#endif

void find_console() {
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    // Whoever wants the output in a file or a pipe has given the program its place already.
    const bool wants_output = !GetStdHandle(STD_OUTPUT_HANDLE), wants_errors = !GetStdHandle(STD_ERROR_HANDLE);
    if ((!wants_output && !wants_errors) || !AttachConsole(ATTACH_PARENT_PROCESS)) return;
    if (wants_output) freopen("CONOUT$", "w", stdout);
    if (wants_errors) freopen("CONOUT$", "w", stderr);
#elif !defined(__EMSCRIPTEN__) && !defined(BEYOND_XBOX) && !defined(__SWITCH__) && !defined(__WIIU__) && !defined(__3DS__) && !defined(__vita__)
    // Some launchers give a program none of the three. The next files that it opens would get their numbers, and whatever it says would go into those.
    for (const int number : {STDIN_FILENO, STDOUT_FILENO, STDERR_FILENO}) {
        if (fcntl(number, F_GETFD) < 0) open("/dev/null", O_RDWR);  // takes the first number that is free
    }
#endif
}

#if defined(__vita__)
void begin_program() { begin_vita(); }
void end_program() { end_vita(); }
void hurry(bool) {}
#elif defined(__SWITCH__)
void begin_program() { hold_switch(); }
void end_program() { let_switch_go(); }
void hurry(bool much_to_do) { hurry_switch(much_to_do); }
#elif defined(__WIIU__)
// SDL owns ProcUI and the scan buffers. Let its event pump release and reacquire them.
void begin_program() { SDL_SetHint(SDL_HINT_RENDER_DRIVER, "WiiU GX2"); }
void end_program() { SDL_Quit(); }
void hurry(bool) {}
#else
void begin_program() {
#if !defined(__EMSCRIPTEN__) && !defined(BEYOND_XBOX) && !defined(__3DS__)
    watch_for_crashes();
#endif
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    take_libraries_of_windows();
#elif !defined(__EMSCRIPTEN__) && !defined(BEYOND_XBOX) && !defined(__3DS__)
    signal(SIGPIPE, SIG_IGN);  // A launcher that has started it may close first. Then nobody reads what the program says, and it goes on.
#endif
    take_own_pages();
}
void end_program() {}
void hurry(bool) {}
#endif

int leave_main(int exit_code) {
#if defined(__IPHONEOS__)
    std::exit(exit_code);
#else
    return exit_code;
#endif
}

#if defined(__EMSCRIPTEN__)

namespace {

EM_JS(void, call_on_opened, (), {
    if (Module["onOpened"]) Module["onOpened"]();
});

EM_JS(int, ask_whether_loading, (), { return Module["isLoading"] ? 1 : 0; });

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
    tell_unsaved(false, {});
    emscripten_cancel_main_loop();
    emscripten_force_exit(running.exit_code);  // calls Module.onExit
}

}  // namespace

void tell_opened() { call_on_opened(); }
bool page_is_loading() { return ask_whether_loading() != 0; }

int run(void* program, bool (*frame)(void*), int (*stop)(void*)) {
    emscripten_set_main_loop_arg(frame_of_browser, new Running{program, frame, stop, false, 0, 0}, 0, false);
    return 0;
}

#else

void tell_opened() {}
bool page_is_loading() { return false; }

int run(void* program, bool (*frame)(void*), int (*stop)(void*)) {
    while (frame(program)) {
    }
    return stop(program);
}

#endif

}  // namespace beyond
