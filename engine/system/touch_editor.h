// Moves the buttons of a touch screen about and makes them larger, with the fingers that lie on them. Its page is game/scripts/NovaTouchPage.gml.
//
// A finger picks the button on which it comes down, and carries it. A, B, X and Y go together, until somebody taps on one of them that is picked already. What is picked
// has a handle at one of its corners that a finger can pull, and two fingers make it larger as well. Nothing gets onto something else or out of the window: it stays as near
// to the finger as there is room. And it is drawn to where it is in line with something.
//
//     editor.start();                             from then on fingers move the buttons and press none of them
//     if (editor.down(finger, x, y)) return;      while is_on(): the finger belongs to the buttons, as with TouchControls
//     editor.keep_clear(panel);                   for each picture: there a finger is not for the buttons
//     editor.try_out();                           from then on they are as in the game, until start()
#pragma once

#include <cstdint>
#include <vector>

#include "system/touch_controls.h"

namespace beyond {

class TouchEditor {
public:
    using Shape = TouchControls::Shape;
    // In units: the disc of the handle, and how far around a button its frame lies, or around what is picked.
    static constexpr float kHandleRadius = 11, kFrame = 3, kPickedFrame = 5;
    explicit TouchEditor(TouchControls& touch) : touch_(touch) {}

    void start();
    void try_out();
    void stop();
    bool is_on() const { return mode_ != kOff; }
    bool is_moving() const { return mode_ == kMoves; }

    bool down(int64_t finger, float x, float y);
    bool move(int64_t finger, float x, float y);
    bool up(int64_t finger);
    void release_all();
    void keep_clear(const Shape& panel) { panel_ = panel; }

    // What a page has buttons for. Each of them can be taken back, as can everything that a finger does until it leaves.
    void undo();
    void swap_sides();
    void reset();
    bool can_undo() const { return !history_.empty(); }

    // For the page. In a window that has been turned nothing is picked, and what was done in the other one stays.
    void follow_window();
    uint32_t picked() const { return picked_; }  // bits by TouchControls::Control
    bool is_carried() const { return way_ == kCarries || way_ == kPulls || way_ == kPinches; }
    bool is_busy() const { return way_ != kRests; }  // a finger is on it
    Shape around() const { return TouchControls::around(now(), picked_); }
    Shape handle() const;       // where it lies, as large as it takes a finger
    bool handle_rises() const { return right_ != lower_; }  // pulled to the upper right or the lower left, not along the other diagonal
    int size() const;           // of what is picked, in percent of always
    // The nearest place to this one in that part of the window where a panel hides none of them, nor the handle, nor `other`, all of them so many pixels away. False if there
    // is none.
    bool find_room(Shape& panel, const TouchControls::Part& within, float apart, const Shape& other) const { return touch_.find_free(panel, within, apart, {handle(), other}); }
    struct Line {
        float x = 0, y = 0, end_x = 0, end_y = 0;
    };
    const std::vector<Line>& lines() const { return lines_; }  // what it is in line with while it is carried. None of them goes over a button

private:
    using Shapes = TouchControls::Shapes;
    enum Mode { kOff, kMoves, kTries };
    enum Gesture { kRests, kPicks, kCarries, kPulls, kPinches };
    struct Finger {
        int64_t number = 0;
        Shift at{};
    };

    // What a line can say about it and another one: it is right below or above that, stands as high, or as far from its side of the screen as that from the other side. Or it lies
    // in the middle of the screen.
    enum Rule { kNone, kBelow, kAsHigh, kSameTop, kSameBottom, kOpposite, kCentred };
    struct Match {
        Rule rule = kNone;
        uint32_t other = 0;  // a bit for each of them
        float way = 0;       // so far it has to go for that
    };

    void go_to(Mode mode);
    const Shapes& now() const { return touch_.shapes(); }
    const TouchLayout& layout() const { return touch_.layout(touch_.upright()); }
    float unit() const { return touch_.screen().density; }
    bool is_there(int control) const { return touch_.has(static_cast<TouchControls::Control>(control), TouchControls::kPlay); }
    int find(float x, float y) const;
    void pick(int control);
    void choose_corner();
    bool handle_is_seen() const;
    void begin(Gesture gesture);
    void remember(const TouchLayout& before);
    void carry(Shift way);
    float way_to(Rule rule, const Shape& box, const Shape& other) const;
    bool find_home(Shift& way) const;
    void find_matches(const Shape& box, Match& across, Match& down) const;
    void draw_line(const Match& match);
    void add_line(const Line& line);
    void resize(float scale, Shift anchor, Shift way);
    void put(const Shapes& shapes, bool resized);
    std::vector<uint32_t> others() const;

    TouchControls& touch_;
    Mode mode_ = kOff;
    TouchScreen screen_;                 // for which the rest holds
    Shape panel_;
    std::vector<Finger> fingers_;        // the first one carries or pulls, the second one helps
    Gesture way_ = kRests;
    uint32_t picked_ = 0;
    bool is_single_ = false;             // one of the four round ones alone
    bool was_picked_ = false;            // before the finger came
    int right_ = 1, lower_ = 1;          // the corner with the handle: 0 or 1
    Shift from_, middle_;                  // where the first finger was when it began, and the middle between two
    float far_ = 0;                      // between two of them
    Shapes begin_;                       // how all lay then
    TouchLayout before_;
    std::vector<TouchLayout> history_;
    std::vector<Line> lines_;
};

}  // namespace beyond
