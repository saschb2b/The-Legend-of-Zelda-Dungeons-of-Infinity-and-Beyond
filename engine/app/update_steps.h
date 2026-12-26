// What the page of the updates shows, and what has to be done for it: docs/PLATFORMS.md, "Updates".
//
// It only decides, as FirstStart does for the first page. It hears what the player wants and what has happened, and gives a state for
// the page and what to do next. The network, files and the program itself are the business of app/updates.h. All times are seconds of
// any clock.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "app/releases.h"
#include "library/program.h"
#include "system/download.h"

namespace beyond {

class UpdateSteps {
public:
    // How a new version comes to a device.
    enum class Way {
        kReplaces,   // the program puts the new one in its own place and starts it
        kOpensPage,  // the player loads it from the page of the release, or a store does
        kTells,      // the same, where no page can be opened
        kReloads,    // a website has the new version as soon as its page is loaded again
        kLauncher,   // RecompLauncher has started the program and replaces it by itself
    };
    struct Platform {
        Way way;
        std::string file;     // of a release. Empty if every release is for this platform
        std::string program;  // the name of the program in it. Empty if the file is the program itself
        std::string words = "Its page opens in your browser.";  // where the player gets it, if the program does not bring it
    };
    enum Do {
        kNothing,
        kLoadList,
        kLoadFile,  // file(), from its first byte on, and unpack the program
        kGoOn,      // from where it stopped
        kTry,       // whether the new program starts on this device
        kOpenPage,  // page()
        kStop,      // nothing of all that is wanted any more
    };

    UpdateSteps(const std::string& installed, Platform platform);

    // From the page: check, install, restart, cancel. What does not fit to the state does nothing.
    void ask(std::string_view action);
    // What to do now. Everything but kNothing is said once.
    Do next(double now);
    const UpdateState& state() const { return state_; }
    // Whether the new program has to take the place of this one when it ends.
    bool restarts() const { return restarts_; }

    const Platform& platform() const { return platform_; }
    const ReleaseFile& file() const { return file_; }
    const std::string& page() const { return page_; }

    // The whole list has come.
    void listed(std::string_view json);
    // So many bytes of the file are there.
    void arrived(uint64_t count);
    // All of it, it is right, and the new program lies beside this one.
    void stored();
    // It starts, or does not.
    void tried(bool starts);
    // What was loading ended early.
    void broke_off(Download::Problem problem, double now);
    // The rest cannot go on, for a reason in a sentence that the player understands, and in a word for the statistics.
    void failed(const std::string& reason, const char* trouble = "other");

private:
    void change(const char* state, std::string message = {});

    Version version_ = {};
    bool has_version_ = false;
    Platform platform_;
    UpdateState state_;
    Do next_ = kNothing;
    double next_at_ = 0;
    ReleaseFile file_;
    std::string page_;
    uint64_t count_ = 0, last_count_ = 0;  // bytes of the file, now and when it last broke off
    int tries_ = 0;                        // that ended early, one after the other
    bool restarts_ = false;
};

}  // namespace beyond
