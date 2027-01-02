// Only the launcher has a network connection. The game still runs offline.
#pragma once

#include <string>

#include "app/setup.h"
#include "welcome.h"

namespace beyond::ctr {

// The UI checks HOME and B even while waiting for the first bytes.
struct Display {
    virtual void show(Page page, int percent = 0) = 0;
    virtual bool running() = 0;
    virtual bool retry(Page reason) = 0;
};

enum class Result { Ready, Offline, Clock, Cancelled, WrongZip, Card, NoSpace };

// One writer per attempt. Only the game's Setup can put the verified file into use.
struct Package {
    Display& screen;
    Setup setup;
    std::string error;
    const uint64_t length;
    bool stopped = false;

    Package(Display& display, uint64_t size) : screen(display), length(size) {}
    bool put(Bytes bytes, Page page);
    Result finish(Result failure);
};

Result download(Package& package, const char* url);
bool prepare(const std::string& folder, Display& screen);

}  // namespace beyond::ctr
