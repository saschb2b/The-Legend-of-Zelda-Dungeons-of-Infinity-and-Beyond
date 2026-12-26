// The AppImage in the list of apps of a Linux desktop: ../docs/PLATFORMS.md, "The list of apps". There is no Setup that could put it there, so it
// does that by itself once the title is there, and the player can turn it off.
//
// Everything on the disk happens in a thread beside the game. A list can have hundreds of entries, and a disk can be slow.
#pragma once

#include <memory>
#include <string>

#include "library/program.h"

namespace beyond {

struct Options;

class AppList {
public:
    struct Request {
        std::string image;     // the AppImage. Empty if this start has nothing to do with the list
        std::string inside;    // its folder: there are the words for the entry, and the picture
        std::string data;      // where a desktop looks for what belongs to this player only: ~/.local/share
        std::string version;   // of this program
        bool wanted = true;    // by the player
        bool unpacks = false;  // nothing can be mounted here, and the file only starts if it is told to unpack itself
    };
    struct Result {
        bool can = false;  // whether what the player chooses changes anything here
        std::string said;  // for the log: what was done, or why it was not. Empty if there was nothing to do
    };

    // Only for somebody who has opened the AppImage of a release: without any option, and with the saves in the place that the system has for them.
    // BEYOND_APP_LIST in the environment names a folder in place of ~/.local/share, for tests, which have options.
    static Request request_of(const Options& options);
    // Looks through the list and does what the player wants.
    static Result apply(const Request& request);

    ~AppList() { stop(); }

    // Before the window opens. If there is our entry, the window belongs to it.
    void open(Request request);
    // The title is there. Whoever gives up before that has nothing left behind.
    void start();
    // In every turn of the program's loop. `at_once`: the steps of a test do not depend on how long the thread takes.
    void work(AppListTalk& talk, bool at_once = false);
    void stop();

private:
    struct Work;
    static int run(void* argument);
    void begin();
    bool end();

    Request request_;
    std::shared_ptr<Work> work_;  // while the thread is there, which also has it
    bool is_due_ = false;
};

}  // namespace beyond
