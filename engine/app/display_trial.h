// A net below the display options, like the one below HDR (hdr_trial.h). Nobody can try every device, and on one of them the program may die of what its player
// has chosen. It would do so at every start, and they could not even get to the option.
//
// As soon as a place has been on 600 pictures and no shader is missing, display.txt beside log.txt keeps the options with which that went well, and the log says
// so. After a start that did not end by itself the next one (app/home.cpp) goes back to them, if somebody has changed them since. If not, it may have been
// the player: most handhelds end a program from outside. So only the third such start in a row that never got so far takes back every choice, for an update can
// break what has worked. Where nothing is known, whatever asks for more than a new game does goes at once. The flat view and a smaller extended view ask for
// less, so they always stay.
#pragma once

#include <cstdint>
#include <string>

namespace beyond {

class Files;

class DisplayTrial {
public:
    static constexpr int kEnough = 600;  // pictures, in which a player could have got to the options
    static constexpr int kTries = 3;     // starts in a row

    // After a start that has `said` this in its log and ended like that (Options::last_end), before anybody reads the options.
    static void look_back(const std::string& folder, const std::string& saves, const std::string& said, const std::string& end);

    // Before the window opens. Without this nothing is kept.
    void start(const std::string& folder, const std::string& saves);
    // With every picture of the game. `counts`: it shows a place, and all shaders for that are there.
    void shown(bool counts, const Files& files);

private:
    std::string path_;      // empty as long as there is none
    std::string kept_;      // all that stands there
    std::string now_;       // the same for what the player has chosen,
    int64_t changes_ = -1;  // when so much had changed in the saves,
    int pictures_ = 0;      // and so many were shown with it
};

}  // namespace beyond
