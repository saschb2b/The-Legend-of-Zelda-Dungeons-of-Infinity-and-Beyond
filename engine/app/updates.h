// Brings the program up to date: does what UpdateSteps decides (docs/PLATFORMS.md, "Updates").
#pragma once

#include <memory>
#include <string>

#include "app/new_program.h"
#include "app/update_steps.h"
#include "system/download.h"
#include "system/own_program.h"
#include "system/real_files.h"

namespace beyond {

class Updates {
public:
    // GitHub's list of our releases.
    static constexpr const char* kAddress = "https://api.github.com/repositories/1377115680/releases?per_page=100";

    struct Request {
        std::string version;             // of the running program
        std::string address = kAddress;  // of the list. Empty if there is nothing to look for
        std::string program;             // the file of the running program, empty if it has none that it could replace
        UpdateSteps::Platform platform = this_platform();

        bool can_replace() const { return platform.way == UpdateSteps::Way::kReplaces && !address.empty() && !program.empty(); }
    };
    // What a release has for the devices that this program was built for.
    static UpdateSteps::Platform this_platform();

    ~Updates() { stop(); }

    void start(Request request);
    bool can_replace() const { return steps_ && request_.can_replace(); }
    // In every turn of the program's loop: hears what the scripts have asked for, loads for so many seconds, and tells them how far it is.
    void work(AboutProgram& about, double seconds);
    void stop();

    // Whether the player wants the new version to begin when this one ends. Then take_place() puts it into the place of the old one, which may
    // still run, and after everything else of the program is closed restart() starts it with the same arguments. On Linux that only comes
    // back if it did not work, on Windows and in the browser this program has to end afterwards.
    bool restarts() const { return steps_ && steps_->restarts(); }
    void take_place();
    void restart(char** arguments);

private:
    std::string new_place() const { return request_.program + ".update"; }
    void begin(UpdateSteps::Do task);
    bool take();
    void end_list();
    void end_file();
    void fail(const Sentence& reason);
    void clear();

    Request request_;
    std::unique_ptr<UpdateSteps> steps_;
    Download download_;
    std::string list_;                   // as much of it as has come
    std::unique_ptr<NewProgram> fresh_;  // while the file of a release is loading
    Trial trial_;
    // Of the program's file, from the first byte of a new version until it has taken its place or is gone. Several windows can be open, each with
    // saves of its own, and they would all write to new_place().
    FolderLock lock_;
    bool loads_ = false, tries_ = false, holds_ = false;
};

}  // namespace beyond
