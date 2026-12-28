// What the program says, and nobody wants to hear: system/program.h. Who has started it may have given it no place for that, or end before it, as a launcher
// does that is closed while somebody plays. Without begin_program() the next line would end the program then, and so this test.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include "system/program.h"

#if !defined(_WIN32)
#include <unistd.h>
#endif

#include "core/log.h"
#include "system/platform.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

#if defined(_WIN32)
void check_places() {}
void check_reader() {}  // there it is a mistake like any other
#else
constexpr int kPlaces = 3;  // where the program hears something, says something and says what is wrong

// Takes them away, and gives them back at its end.
class Aside {
public:
    Aside() {
        fflush(stdout);
        for (int i = 0; i < kPlaces; i++) kept_[i] = dup(i);
        for (int i = 0; i < kPlaces; i++) close(i);
    }
    ~Aside() {
        for (int i = 0; i < kPlaces; i++) dup2(kept_[i], i), close(kept_[i]);
        clearerr(stdout);
    }

private:
    int kept_[kPlaces] = {};
};

// Its files must not get their numbers, or a save would hold what the program says.
void check_places() {
    int number = 0;
    {
        const Aside aside;
        find_console();
        FILE* const file = tmpfile();
        log_line("A line for nobody");
        print_line("Another one");
        number = file ? fileno(file) : -1;
        if (file) fclose(file);
    }
    check(number >= kPlaces, "the first file has a number of its own: " + std::to_string(number));
}

void check_reader() {
    int ends[2] = {};
    if (pipe(ends) != 0) return check(false, "a pipe");
    bool is_lost = false;
    {
        const Aside aside;
        for (int i = 0; i < kPlaces; i++) dup2(ends[1], i);
        close(ends[1]), close(ends[0]);
        log_line("A line that nobody reads");
        print_line("Another one");
        is_lost = ferror(stdout) != 0;
    }
    check(is_lost, "nobody has read it");
}
#endif

}  // namespace

int main() {
    check_places();
    begin_program();
    check_reader();
    end_program();
    return result();
}
