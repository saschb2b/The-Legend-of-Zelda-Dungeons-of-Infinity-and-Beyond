#include "app/app.h"
#include "app/shader_work.h"
#include "net/epic.h"
#include "script/native_code.h"
#include "system/program.h"

#include <string_view>

// The game's scripts as C++ code, if the program is built with them (docs/COMPILER.md).
#ifdef BEYOND_SCRIPTS
static const beyond::NativeCode* const scripts = &beyond::game_scripts;
#else
static const beyond::NativeCode* const scripts = nullptr;
#endif

#if defined(BEYOND_XBOX)
int Juego_Main(int count, char** arguments) {
#elif defined(__WIIU__)
int run_wiiu(int count, char** arguments) {
#else
int main(int count, char** arguments) {
    if (count > 1 && std::string_view(arguments[1]) == "--prepare-shaders") return beyond::leave_main(beyond::prepare_shaders(count, arguments));
    if (count == 2 && std::string_view(arguments[1]) == "--online") {
        beyond::find_console();
        return beyond::leave_main(beyond::check_epic());
    }
#endif
    static beyond::App app(scripts);  // the browser goes on with it after main() has ended
    const int code = app.start(count, arguments);
    return beyond::leave_main(code == beyond::App::kGoesOn ? beyond::run(app) : code);
}
