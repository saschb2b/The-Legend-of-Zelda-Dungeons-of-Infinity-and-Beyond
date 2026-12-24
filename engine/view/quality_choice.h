// Which quality suits this computer, for a player who leaves that to the program.
//
// It is measured how long the view really takes for a picture. What the other qualities would take is a known multiple of that. The
// program keeps the result with the settings, so that the next game begins with it, and still looks a few times whether it holds. After
// that it only looks again where many pictures come too late: a village asks for more than a cellar.
//
// A graphics processor with little to do gets slower to save energy, and then every picture takes longer. So a quality that was chosen
// is only given up if the pictures really come too late as well.
//
// Another quality has other shaders, and some computers take seconds to translate them (shader_set.h). That says nothing about how fast they draw.
// So best() is the quality that suits the computer, whoever draws keeps the one he has until he can take that, and what that one takes counts too.
//
// On a large screen the two upper qualities can be drawn with more pixels: as many as the window shows, if there is time for them
// (fitting.h). Where even the smallest one takes too long it has fewer than the window could show.
//
// A phone is turned while somebody plays. What was found for the window before is kept, so turning it back asks for nothing, and a new size begins with
// what the last pictures tell about it: nobody stands still for that.
//
// Some computers have no graphics chip, or no driver for it, and their processor draws. That can take a hundred times as long, and its shaders minutes:
// Apple's renderer needs a quarter of an hour for a single one of the full quality.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <string_view>

#include "view/fitting.h"
#include "view/quality.h"

namespace beyond {

// By the name of what draws.
bool has_graphics_chip(std::string_view renderer);

class QualityChoice {
public:
    static constexpr int kSamples = 9;         // pictures for one verdict
    static constexpr double kMost = 0.010;     // seconds. The rest of a sixtieth belongs to the game and to the way to the screen
    static constexpr double kLate = 0.020;     // seconds from one picture to the next
    static constexpr int kPlainScale = kPlainSteps;  // the most for the two lighter qualities, and what the others begin with
    static constexpr double kCosts[kQualities] = {0.7, 1, 2.2, 4.8};  // for one picture, in relation to each other (docs/VIEW.md)

    // What suited the last time, in a window that could show this scale: so many pixels in a row for one of the game. 0 if nothing is
    // known yet.
    struct Found {
        int scale = 0;
        Quality quality = Quality::kFull;
        int fine = 0;  // the scale that there is time for, 0 as long as that has not been measured or in the light quality
    };

    // Before that everything is drawn in the best quality and nothing is measured: a test has to give the same pictures on every computer.
    void switch_on(const Found& found);
    bool on() const { return on_; }

    // Before every picture, with the player's own choice: 0 for none, 1 for the first quality. A window that shows another scale has a result of its
    // own.
    void begin(int scale, int own = 0);
    Quality best() const { return found_.quality; }
    int scale() const;  // to draw it with
    // Whether every shader means a long wait here. Then a computer that nobody knows begins with the smallest quality, which has the fewest.
    void be_careful(bool careful) { is_careful_ = careful; }
    // The processor draws. So it begins like that as well, and takes nothing better than the light quality by itself. Before switch_on().
    void do_without_chip() { has_chip_ = false; }
    // The result for the settings. Each change is given only once.
    bool take_news(Found& found);

    bool unknown() const { return on_ && !known_; }         // not even a guess: one picture should be drawn a few times
    bool wants_time() const { return on_ && looks_ > 0; }   // of some of the next pictures
    void look_again() { looks_ = looks_ > 0 ? looks_ : 1; }  // because from now on another one is drawn
    void add(Quality quality, double seconds);
    void pass(double seconds);                              // since the last picture, at every one
    void decide();                                          // with fewer samples, if they take too long
    double seconds() const { return seconds_; }             // for a picture, at the last verdict

private:
    static constexpr int kLooks = 3;
    struct Window {
        Found found;
        int slow = kQualities, too_fine = 0, looks = 0;
    };

    void turn(int scale);
    int find_quality(double seconds, int drawn, bool in_time) const;
    void change(Quality quality);
    bool is_late() const { return late_ * 5 > pictures_; }

    bool on_ = false, known_ = false, news_ = false, is_careful_ = false, has_chip_ = true;
    int own_ = 0;
    Found found_;
    Quality measured_ = Quality::kFull;  // that the samples belong to
    int slow_ = kQualities;              // the lowest one that was really too slow,
    int too_fine_ = 0;                   // and the lowest scale for this one, 0 for none
    int looks_ = 0;                      // verdicts still to come
    int count_ = 0;
    double times_[kSamples] = {};
    int pictures_ = 0, late_ = 0;        // since the last verdict
    double seconds_ = 0;
    Window before_;                      // the one before this, with a scale of 0 if there was none
};

}  // namespace beyond
