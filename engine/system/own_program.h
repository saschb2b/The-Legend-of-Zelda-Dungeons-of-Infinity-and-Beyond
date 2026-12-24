// The file of the running program: where it is, a new version in its place, and starting it again.
#pragma once

#include <cstdint>
#include <string>

namespace beyond {

// Its path. Empty where a program cannot change itself: on phones, in the browser, and on macOS, where it lies in a signed app.
std::string program_file();

// Puts the new version, a file in the same folder, in the place of the running one, in one step where the system can do that. False
// with a reason if it does not work. Then the old one is still there.
bool replace_program(const std::string& program, const std::string& fresh, std::string& error);

// Windows cannot delete a program that runs. What replace_program left there goes at the next start.
void remove_replaced_program(const std::string& program);

// Starts the program anew with these arguments, the first one is its name. Everything of the old one has to be closed. On Linux it only
// returns if that did not work, on Windows this program has to end then.
bool start_again(const std::string& program, char** arguments);

// Runs another program with --version, unseen and beside this one, to find out whether it starts on this device at all.
class Trial {
public:
    Trial() = default;
    ~Trial() { stop(); }
    Trial(const Trial&) = delete;
    Trial& operator=(const Trial&) = delete;

    void start(const std::string& program);
    // Whether it has not ended yet. One that takes too long is ended.
    bool runs();
    // Whether it ended by itself, and as it should.
    bool good() const { return good_; }
    void stop();

private:
    intptr_t process_ = 0;
    double until_ = 0;
    bool good_ = false;
};

// No program that this one starts gets the files that are open here.
void keep_files_to_ourselves();

}  // namespace beyond
