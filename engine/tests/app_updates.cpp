// A program that brings itself up to date, for updates.py: this one is the old version, and a copy of it with a mark at its end the new one.
//
//     test_app_updates LIST FILE PROGRAM CANCEL SECONDS [MORE …]
//
// looks for a new version in the list at that address, loads FILE of the release, takes PROGRAM out of it, and starts again. It prints
// every new state, and ends when there is nothing more to do, or after so many seconds. After CANCEL seconds the player closes the page,
// -1 for never. It is version 2.3.0, or what INSTALLED in the environment says.
// With the mark NEW! at its end it only writes the arguments it was started with into the file `started` beside itself.
// With the mark BAD! it does not start.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include "app/updates.h"
#include "system/clock.h"
#include "system/real_files.h"

using namespace beyond;

namespace {

std::string mark_of(const std::string& program) {
    FileReader file;
    uint8_t mark[4] = {};
    if (file.open(program) && file.size() > sizeof mark) file.read(file.size() - sizeof mark, mark, sizeof mark);
    return {reinterpret_cast<const char*>(mark), sizeof mark};
}

int say_started(int count, char** arguments) {
    std::string text, error;
    for (int i = 1; i < count; i++) (text += arguments[i]) += '\n';
    return !write_file(program_folder() + "started", {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error);
}

}  // namespace

int main(int count, char** arguments) {
    const std::string program = program_file(), mark = mark_of(program);
    if (count == 2 && std::string(arguments[1]) == "--version") return mark == "BAD!";
    if (mark == "NEW!") return say_started(count, arguments);
    if (count < 6) return printf("test_app_updates LIST FILE PROGRAM CANCEL SECONDS [MORE …]\n"), 2;

    Updates updates;
    const char* const installed = std::getenv("INSTALLED");
    updates.start({installed ? installed : "2.3.0", arguments[1], program, {UpdateSteps::Way::kReplaces, arguments[2], arguments[3]}});
    AboutProgram about;
    about.asked = {"check"};
    const double begin = Clock::now(), cancel = std::strtod(arguments[4], nullptr), end = begin + std::strtod(arguments[5], nullptr);
    std::string last;
    double longest = 0;
    bool closed = false;
    while (Clock::now() < end && !updates.restarts()) {
        if (cancel >= 0 && Clock::now() > begin + cancel && !closed) {
            about.asked = {"cancel"};
            closed = true;
        }
        const double before = Clock::now();
        updates.work(about, 0.006);
        longest = std::max(longest, Clock::now() - before);
        const std::string now = about.update.state + " | " + about.update.message + " | " + about.update.available;
        if (now != last) printf("%s\n", now.c_str());
        fflush(stdout);
        last = now;
        if (about.update.state == "available") about.asked = {"install"};
        if (about.update.state == "ready") about.asked = {"restart"};
        if (about.update.state == "error" || about.update.state == "current" || about.update.state == "idle") break;
        Clock::sleep(0.01);
    }
    printf("longest %.3f\n", longest);
    fflush(stdout);
    updates.stop();
    if (!updates.restarts()) return 0;
    updates.take_place();
    updates.restart(arguments);
    return 0;
}
