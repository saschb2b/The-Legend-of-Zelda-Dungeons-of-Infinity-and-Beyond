// The start without FOLDER: finds the folder of the app, holds its saves, because of two programs that play with the same ones each would put its
// own over those of the other, and keeps what the program says in log.txt. What the start before said is in log-before.txt then.
// docs/PLATFORMS.md, "Where things lie".
#pragma once

#include <cstdio>
#include <string>

#include "library/options.h"
#include "system/real_files.h"
#include "view/quality_choice.h"

namespace beyond {

class Files;

class Home {
public:
    Home() = default;
    ~Home() { close(); }
    Home(const Home&) = delete;
    Home& operator=(const Home&) = delete;

    // Puts into the options what the command line did not say: the folder with the game, that of the saves, that of what is kept for the
    // next start, and what the player has chosen for the window. Nothing that goes wrong here ends the program. The log says it, and the first page as soon as it matters.
    // False if another program has the saves. Then nothing has changed, and this can be called once more to go on `anyway`.
    bool open(Options& options, bool anyway = false);
#ifdef __APPLE__
    // A test with its own folder skips the first page, but the title still needs to know the driver.
    static void read_driver(Options& options);
    // After the game has opened its settings, so a download alone never changes them.
    static void keep_driver(const DriverTrial& driver, Files& files);
#endif
    // The choice that the scripts will read. Negative for a flat picture, zero for Automatic.
    int quality() const { return quality_; }
    int for_window(int scale) const {
        return !quality_ && measured_.scale == scale && scale > 0 ? static_cast<int>(measured_.quality) + 1 : quality_;
    }

    // Another program may have the saves now.
    void leave_saves() { saves_.let_go(); }
    // The end of the log, too.
    void close();

private:
    bool take_saves(const std::string& folder);

    std::string home_;  // folder of whoever plays
    int quality_ = 0;
    QualityChoice::Found measured_;
    FolderLock saves_;
    FILE* log_ = nullptr;
};

}  // namespace beyond
