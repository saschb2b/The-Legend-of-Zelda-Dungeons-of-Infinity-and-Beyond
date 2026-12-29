// A net below HDR where few graphics chips have shown it yet, on Windows. Nobody can try them all, and on a picture that stays black nobody finds the way
// to the option.
//
// HDR comes on by itself there. Before anything is made for it a file beside log.txt says that it is on trial. That ends when Link has walked for half a
// minute, which nobody makes him do without seeing anything, or when the player has said "Keep it". From then on this chip is known to be good. A start that
// finds the trial of the one before goes without HDR, and the row in the options says Off (app/home.cpp). It is no matter how that one ended: whoever sees
// nothing closes the window, too.
//
// Whoever only looks at the title closes it as well. So the program looks for itself whether its pictures get to Windows and move (HdrPicture::look_back). That
// is no proof that somebody sees them, and so it is worth two more starts with HDR and no more.
#pragma once

#include <string>
#include <vector>

namespace beyond {

class HdrTrial {
public:
    static constexpr int kEnough = 1800;  // steps in which Link walks
    static constexpr int kTries = 3;      // starts in a row whose pictures got there, and nobody played on

    // Why HDR has to stay off after what the starts before have left in this folder, for the log. Nothing if it may come.
    static std::string refuses(const std::string& folder);
    // The trial is over then, and what is known of chips stays.
    static void forget(const std::string& folder);

    // Before the window opens. Without this nothing is ever on trial.
    void start(const std::string& folder);
    // As soon as there is an OpenGL that says its name.
    void know(const std::string& chip);
    // HDR is about to come: before a context for it, and before its first picture.
    void begin();
    // Whether the program still has to look for itself, and what it says when the pictures have got there and move.
    bool looks() const { return notes_.is_on_trial && notes_.moved == 0; }
    void see();
    // Link has walked for so many steps more. `is_shown`: with HDR. Where it could not come, or has gone again, the trial ends the same way, but nobody knows
    // then how HDR would be.
    void walk(int steps, bool is_shown);
    void trust();
    // The player has found the way out of the game or switched HDR off, so the picture was there. The next start has another trial.
    void leave();

private:
    struct Notes {
        bool is_on_trial = false;
        int moved = 0;                  // in so many starts in a row, with this one. kUnknown in the file of 3.0.0, which did not look
        std::vector<std::string> good;  // chips
    };
    static constexpr int kUnknown = -1;
    static Notes read(const std::string& path);
    static bool write(const std::string& path, const Notes& notes);
    bool is_good() const;

    std::string path_, chip_;  // empty as long as there is none
    Notes notes_;
    int moved_before_ = 0;
    bool waits_for_name_ = false;
    int walked_ = 0;
    bool was_shown_ = false;
};

}  // namespace beyond
