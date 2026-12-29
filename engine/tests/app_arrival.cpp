// Brings the game into a folder as the app does at its first start, a piece in every frame, and prints each page that a player would
// see. For tests/first_start.py.
//
//   test_app_arrival FOLDER ADDRESS SIZE ZIP_SIZE CHECKSUM [SECONDS [PRESSES [BESIDE [SECOND]]]]
//
// It takes at most SECONDS, and presses a button so often when the page stands. BESIDE is the folder of the program. The last line
// says whether the game is there, and how long the longest frame was.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <algorithm>
#include <cstdlib>

#include "app/arrival.h"
#include "system/clock.h"
#include "tests/system_checks.h"

using namespace beyond;

int main(int count, char** arguments) {
    if (count < 6) return printf("It needs an address and what comes from there, see tests/first_start.py\n"), 0;
    Arrival::Request request;
    request.folder = arguments[1];
    request.address = arguments[2];
    request.original = {strtoull(arguments[3], nullptr, 10), strtoull(arguments[4], nullptr, 10), arguments[5]};
    const double seconds = count > 6 ? atof(arguments[6]) : 60;
    int presses = count > 7 ? atoi(arguments[7]) : 0;
    if (count > 8) request.beside_program = arguments[8];
    if (count > 9) request.second = arguments[9];

    const Texts texts;
    Arrival arrival(texts, request);
    std::string shown;
    double longest = 0, stands_since = 0;
    const double begin = Clock::now();
    bool there = false;
    while (!there && Clock::now() < begin + seconds) {
        const double before = Clock::now();
        there = !arrival.work(0.008);
        longest = std::max(longest, Clock::now() - before);
        const FirstStart::Page page = arrival.page();
        const std::string text = page.line + " | " + page.detail + (page.detail.empty() || page.does.empty() ? "" : " ") + page.does;
        if (text != shown) {
            printf("%6.2f %5.3f %s\n", before - begin, page.progress, text.c_str());
            fflush(stdout);
            shown = text;
            stands_since = before;
        }
        if (page.stands && presses > 0 && before > stands_since + 0.3) {
            presses--;
            arrival.press();
        }
        Clock::sleep(0.008);
    }
    printf("%s, the longest frame took %.1f ms\n", there ? "It is there" : "It is not there", longest * 1000);
    return 0;
}
