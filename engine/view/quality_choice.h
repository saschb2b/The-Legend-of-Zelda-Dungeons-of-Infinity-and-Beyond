// Which quality suits this computer, for a player who leaves that to the program.
//
// It is measured how long the view really takes for a picture. What the other qualities would take is a known multiple of that. This happens behind the
// first page of every start, where the graphics chip has nothing else to do (steady_time.h), beginning with what the last start has found. What is too
// slow goes, and if there seems to be time for something better, that is tried and measured as well, one step in each start. What did not fit then is not
// tried again in the next few starts. What did fit in the last start and does not in this one gets another chance in the next: something else may have run on
// the computer.
//
// The first start of a phone waits for the original game, and meanwhile the chip is measured with a small picture and the shaders are made that it can do
// (chip_test.h). Then this begins with what that has found.
//
// Beside the game it is only measured where many pictures come too late: a village asks for more than a cellar. A graphics chip with little to do gets
// slower to save energy, and then every picture takes longer. So there a quality is only given up if the pictures really come too late as well.
//
// best() and scale() are what suits the computer. Nothing may change in front of somebody who can act, so whoever draws keeps what he has until nobody
// sees the rooms, and says with every time what he has measured. The program keeps the result with the settings.
//
// On a large screen the two upper qualities can be drawn with more pixels: as many as the window shows, if there is time for them
// (fitting.h). Where even the smallest one takes too long it has fewer than the window could show, down to one for each of the game. That last step is
// only taken when pictures with two of them were really too slow, also if the player wants this quality.
//
// A window of another shape than the game's picture shows what lies around that (fitting.h). Where pictures come too late beside the game that goes first,
// before the game's own picture loses anything that others have: only what is finer than the plain scale goes before it. It stays where that would gain
// nothing: the weakest chips have only time for every second picture of the screen, with it and without it. On a phone that is held upright it is twice as
// large as the game's picture. So there, and on the widest screens, the first page tells already whether there is time for it, and what is better than the
// full quality with the plain scale is only taken if it leaves that time.
//
// A phone is turned while somebody plays. What was found for the window before is kept, so turning it back asks for nothing, and a new size begins with
// what the last pictures tell about it: nobody stands still for that.
//
// Some computers have no graphics chip, or no driver for it, and their processor draws. That can take a hundred times as long, and its shaders minutes:
// Apple's renderer needs a quarter of an hour for a single one of the full quality.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <optional>
#include <string_view>
#include <utility>

#include "view/fitting.h"
#include "view/quality.h"

namespace beyond {

// By the name of what draws.
bool has_graphics_chip(std::string_view renderer);

class QualityChoice {
public:
    static constexpr int kSamples = 9;         // pictures for one verdict beside the game
    static constexpr double kMost = 0.010;     // seconds. The rest of a sixtieth belongs to the game and to the way to the screen
    static constexpr double kMostAround = 0.015;  // with all that lies around the game's picture. Sixty a second still come in time then
    static constexpr double kLate = 0.020;     // seconds from one picture to the next
    static constexpr double kThirty = 0.026;   // for all pictures of those who play side by side. The rest of a thirtieth belongs to the game
    static constexpr double kVeryLate = kLate + 1.0 / 60;  // where every second picture of the screen would do
    static constexpr int kPlainScale = kPlainSteps;  // the most for the two lighter qualities, and what the others begin with
    static constexpr double kCosts[kQualities] = {0.7, 1, 2.2, 4.8};  // for one picture, in relation to each other (docs/VIEW.md)

    // What suited the last time, in a window that could show this scale: so many pixels in a row for one of the game. 0 if nothing is
    // known yet.
    struct Found {
        int scale = 0;
        Quality quality = Quality::kFull;
        int fine = 0;   // the scale that there is time for, 0 for the plain one
        int rests = 0;  // so many starts go by before something better is tried again. Below 0 it is not sure that there is time for this
        bool alone = false;  // There is no time for what lies around the game's picture.
        bool operator==(const Found& other) const { return scale == other.scale && quality == other.quality && fine == other.fine && rests == other.rests && alone == other.alone; }
        bool operator!=(const Found& other) const { return !(*this == other); }
    };
    static constexpr int kRests = 6;

    // Before that everything is drawn in the best quality and nothing is measured: a test has to give the same pictures on every computer.
    void switch_on(const Found& found);
    bool on() const { return on_; }

    // Before every picture, with the player's own choice: 0 for none, 1 for the first quality. A window that shows another scale has a result of its
    // own.
    void begin(int scale, int own = 0);
    Quality best() const { return found_.quality; }
    int scale() const { return scale(found_.quality); }  // to draw it with,
    int scale(Quality quality) const;                    // or another one that has to do until that is there
    // For all that a window shows which is so many times as large as the game's picture
    bool has_time_around(double larger) const;
    // Whether every shader means a long wait here. Then a computer that nobody knows begins with the smallest quality, which has the fewest.
    void be_careful(bool careful) { is_careful_ = careful; }
    // The processor draws. So it begins like that as well, and takes nothing better than the light quality by itself. Before switch_on().
    void do_without_chip() { has_chip_ = false; }
    bool has_chip() const { return has_chip_; }
    // Its chip has been measured already, and it should have time for this one. After switch_on(), and nothing if this knows the computer.
    void expect(Quality quality);
    // For tests: the smallest quality has this scale, whatever there is time for. 0 leaves that to this.
    void keep_scale(int scale) { kept_scale_ = scale; }
    // The result for the settings, once after each change. As long as something better is only tried it is what to go back to, if the program does not
    // come back from there. What the player has chosen himself does not count. `leaves`: somebody else covers the program now, and it may never come
    // back. That says nothing about what is only tried, so the next start begins with it.
    bool take_news(Found& found, bool leaves = false);
    // Whether it has chosen something since the last question, for the log
    bool take_change() { return std::exchange(has_chosen_, false); }

    // Behind the first page, until nothing is to be measured any more: this quality really takes so long for a picture, with so many pixels in a row for
    // one of the game. Then best() or scale() may be something else, which wants to be measured as well. `larger`: that is the time for the game's
    // picture alone, and the window is so many times as large (title_time.h). 0 if all of it is in that time.
    bool wants_time() const { return on_ && looks_ && !is_held_; }
    void judge(Quality quality, int scale, double seconds, double larger = 0);
    // The better one that was found needs shaders that take too long to be translated now. So it comes with the next start.
    void put_off();

    // Beside the game: the seconds since the last picture, at every one, and what one of the next took, if this asks for it. `beside`: which part of it
    // showed what lies around the game's own, from 0 to 1.
    void pass(double seconds);
    void add(Quality quality, int scale, double seconds, double beside = 0);
    double seconds() const { return seconds_; }             // for a picture, at the last verdict
    // What one in this quality should take after that, or 0 if nothing has been measured.
    double takes(Quality quality, int scale) const { return seconds_ > 0 ? guess(seconds_, measured_, drawn_, quality, scale) : 0; }

    // As long as this is on it measures nothing and chooses nothing, whatever the pictures take.
    void hold(bool on) { is_held_ = on; }
    // So many pictures like the one that is measured have to be ready together, because so many people play side by side on this screen.
    void share(int pictures) {
        if (std::exchange(shares_, pictures) != pictures) count_ = 0;
    }
    // For a view that is drawn beside another one: it takes what that has found, and finds nothing itself.
    void follow(const QualityChoice& other) {
        *this = other;
        is_held_ = true;
        news_ = has_chosen_ = false;
    }
    // For whoever only wants to know: what a picture would take in another quality, or with another scale, if one takes so many seconds in this one, and
    // whether there would be time for one that takes so long. A guess has to fit easily.
    static double guess(double seconds, Quality quality, int scale, Quality other, int other_scale);
    static bool has_time(double seconds, bool is_guess);
    // So many pictures, each of another room, come thirty times a second in the smallest quality. `most` if nothing has been measured
    int pictures(int most) const;

private:
    struct Window {
        Found found;
        int slow = kQualities, too_fine = 0;
    };

    void turn(int scale);
    void take(Quality quality);
    void decide(double seconds, bool in_time, bool is_start);
    bool gains_alone(double seconds, double alone) const;
    void leave_out_around();
    double takes_around(Quality quality, int scale, double larger) const;
    double counted(double seconds, Quality quality, int scale) const;
    int find_quality(double seconds, bool in_time, bool may_rise) const;
    int find_scale(Quality quality, double seconds, bool in_time, bool may_rise) const;
    bool is_late() const { return late_ * 5 > pictures_; }
    bool is_very_late() const { return very_late_ * 5 > pictures_; }

    void tell() { news_ = has_chosen_ = true; }

    bool on_ = false, known_ = false, news_ = false, has_chosen_ = false, is_careful_ = false, has_chip_ = true, is_held_ = false;
    int own_ = 0, kept_scale_ = 0;
    std::optional<Quality> expected_;    // to begin with, on a computer that nobody knows
    Found found_;
    Found automatic_;                    // the same without the player's own choice
    Quality measured_ = Quality::kFull;  // what was measured last,
    int drawn_ = 1;                      // with this scale,
    double seconds_ = 0;                 // and what it took. 0 for nothing yet
    int slow_ = kQualities;              // the lowest quality that was really too slow,
    int too_fine_ = 0;                   // and the lowest scale for this one, 0 for none
    bool looks_ = false;                 // whether something is to be measured
    bool is_tried_ = false;              // whether the present quality or scale is better than all that was measured,
    Found sure_;                         // and what is not
    bool has_risen_ = false, is_refined_ = false;  // whether there was a better quality in this start already, or a finer scale
    Found fitted_, later_;               // what the last start has found, if this one has not, and what the next one begins with. A scale of 0 for nothing
    int count_ = 0, shares_ = 1;
    double times_[kSamples] = {};
    double beside_ = 0;                  // the part of them that lies around the game's picture
    double alone_ = 0, larger_ = 0;      // what the first page has told of the game's picture alone: seconds for one unit of work in the light quality
    int pictures_ = 0, late_ = 0, very_late_ = 0;  // since the last verdict
    Window before_;                      // the one before this, with a scale of 0 if there was none
};

}  // namespace beyond
