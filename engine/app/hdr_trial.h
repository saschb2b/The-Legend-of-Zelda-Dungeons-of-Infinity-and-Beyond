// A net below HDR where few graphics chips have shown it yet, on Windows. Nobody can try them all, and on a picture that stays black nobody finds the way
// to the option.
//
// HDR comes on by itself there. Before anything is made for it a file beside log.txt says that it is on trial. That ends as soon as the program finds that
// its pictures get to Windows and move (HdrPicture::look_back). Where it cannot look, it ends when Link has walked for half a minute, which nobody makes him
// do without seeing anything, or when the player has said "Keep it". From then on this chip is known to be good. A start that finds the trial of the one
// before goes without HDR, and the row in the options says Off (app/home.cpp). It is no matter how that one ended: whoever sees nothing closes the window, too.
#pragma once

#include <string>
#include <vector>

namespace beyond {

class HdrTrial {
public:
    static constexpr int kEnough = 1800;  // steps in which Link walks

    // Whether the start before has left a trial in this folder. It is over then, and what is known of chips stays.
    static bool was_left(const std::string& folder);
    static void forget(const std::string& folder);

    // Before the window opens. Without this nothing is ever on trial.
    void start(const std::string& folder);
    // As soon as there is an OpenGL that says its name.
    void know(const std::string& chip);
    // HDR is about to come: before a context for it, and before its first picture.
    void begin();
    bool is_on() const { return notes_.is_on_trial; }
    // Link has walked for so many steps more. `is_shown`: with HDR. Where it could not come, or has gone again, the trial ends the same way, but nobody knows
    // then how HDR would be.
    void walk(int steps, bool is_shown);
    void trust();
    // The player has found the way out of the game or switched HDR off, so the picture was there. The next start has another trial.
    void leave();

private:
    struct Notes {
        bool is_on_trial = false;
        std::vector<std::string> good;  // chips
    };
    static Notes read(const std::string& path);
    static bool write(const std::string& path, const Notes& notes);
    bool is_good() const;

    std::string path_, chip_;  // empty as long as there is none
    Notes notes_;
    bool waits_for_name_ = false;
    int walked_ = 0;
    bool was_shown_ = false;
};

}  // namespace beyond
