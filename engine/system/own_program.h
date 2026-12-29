// The file of the running program: where it is, a new version in its place, and starting it again.
#pragma once

#include <cstdint>
#include <string>

namespace beyond {

// Its path. Empty where a program cannot change itself: on phones, in the browser, and on macOS, where it lies in a signed app.
// If it has come in an AppImage, that is its file.
std::string program_file();
// The AppImage that this program has been opened from, empty if it lies in the open. Linux shows it to the program as a folder, but
// the player only sees this one file.
std::string app_image();
// Whether another process shows that folder, as long as it runs. Where the system does not allow that, the AppImage has unpacked itself.
bool is_image_mounted();
// The picture that lies in it, for the program's window. Empty without one.
std::string app_image_icon();

// Puts the new version, a file in the same folder, in the place of the running one, in one step where the system can do that. False
// with a reason if it does not work. Then the old one is still there.
bool replace_program(const std::string& program, const std::string& fresh, std::string& error);

// On Windows a new version can already be running while the driver still has the old one's shader cache open.
void wait_for_previous_program();

// Windows cannot delete a program that runs. What replace_program left there goes at the next start.
void remove_replaced_program(const std::string& program);

// Starts the program anew with these arguments, the first one is its name. Everything of the old one has to be closed. On Linux it only
// returns if that did not work, on Windows, on the Switch and in the browser this program has to end then. The browser loads the whole page again.
bool start_again(const std::string& program, char** arguments);

// Whether the game runs, and in which version, for Windows: Setup waits for the end of it, and the list of what is installed names the version
// that Setup has brought until somebody corrects it. Elsewhere this does nothing.
void tell_windows(const std::string& version);

// On the Switch nobody can try a new version before it takes the place of the old one. So the old one stays beside it, as NAME-before.nro,
// until the new one has shown that it works. The menu shows it as long as it is there, for a new one that does not even get to main().
// On other systems these three do nothing.
//
// Before anything that could go wrong. True if the last start of this new version came to a bad end. Then the old one is back in its place,
// and this program has to end, so that it begins.
bool goes_back();
void ends_well();    // the player has ended it
void has_proved();   // the game has begun, so the old version can go

// Runs another program with --version, unseen and beside this one, to find out whether it starts on this device at all. The Switch only runs
// one at a time, so there it looks whether the file is a program of this game, and complete.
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
