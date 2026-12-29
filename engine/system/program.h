// Beginning and end of the program on every platform.
//
// On some platforms SDL has the real main() and calls the program's under another name. So the file with main() must include this.
#pragma once

#include <SDL_main.h>

namespace beyond {

// Whether the display calls the program for each picture. Otherwise the program runs by itself and waits for the display.
#if defined(__EMSCRIPTEN__)
constexpr bool kCalledByDisplay = true;
#else
constexpr bool kCalledByDisplay = false;
#endif

// Before the first message and the first file: on Windows a program with a window has no console. If it was started from one, its messages go there. Elsewhere
// they go nowhere if there is no place for them.
void find_console();

// Between these two the system says when the player looks away, and does not end the program before everything is stored. Only the Switch has
// to be asked for that.
void begin_program();
void end_program();
// Last resort on Windows when the graphics driver has not returned. Only after saving and closing the log.
[[noreturn]] void end_without_driver();

// Whether there is much to do now and little to draw, as while the game is opened. The Switch then makes its processor faster and its graphics
// chip slower.
void hurry(bool much_to_do);

// Whether nobody can give the program arguments. Then they may stand in a file in the folder of the app.
#if defined(__SWITCH__)
constexpr const char* kArgumentsFile = "arguments.txt";
#else
constexpr const char* kArgumentsFile = nullptr;
#endif

// What main() gives back at its end. iOS goes on after that and leaves the last picture there for ever, so there the program ends in here.
int leave_main(int exit_code);

// Calls frame() again and again as long as it gives true, then stop(), and gives stop()'s exit code.
// The browser must never be blocked. There this returns at once, main() ends, and the browser goes on calling frame() for each
// picture. So `program` must stay when main() ends.
template <typename Program>
int run(Program& program);

// Tells the page around the program in the browser that the game is there now: calls Module.onOpened, if the page has it.
void tell_opened();

// Whether that page still loads the original game, while the program is there already and gets ready for it: Module.isLoading, if the page has it.
bool page_is_loading();

// The same with plain functions.
int run(void* program, bool (*frame)(void* program), int (*stop)(void* program));

template <typename Program>
int run(Program& program) {
    return run(&program, [](void* self) { return static_cast<Program*>(self)->frame(); },
               [](void* self) { return static_cast<Program*>(self)->stop(); });
}

}  // namespace beyond
