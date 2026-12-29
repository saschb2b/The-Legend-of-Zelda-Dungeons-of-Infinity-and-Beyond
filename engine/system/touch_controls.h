// The buttons that lie on a touch screen, for phones, tablets and the browser: where they are, what the fingers hold on them and how
// they look. Also where the game's picture goes, so that both have room.
//
// Plain data goes in and comes out, without SDL and OpenGL. Places are pixels of the window as the player sees it, y grows
// downwards. The sizes in the .cpp are units like those of a web page, because the buttons were made for one. A phone has
// TouchScreen::density pixels for each.
//
//     touch.set_screen(screen);                   whenever something of it may have changed
//     if (touch.down(finger, x, y)) return;       the finger belongs to the buttons and means nothing else
//     TouchControls::Held now = touch.take();     before each step
//     touch.set_aside(control);                   for each picture in which the game has no use for it
//     touch.set_faint(control);                   for each picture in which it lies over somebody who has to be seen
//     touch.set_sign(control, place);             for each picture in which something says there what it does at the moment
//     touch.set_thing(control, surface);          for each picture in which what it does has a picture of its own
//     touch.set_use(TouchControls::kPlay);        for each picture that is no page
//     draw(touch.pieces(seconds), touch.discs()); for each picture
//
// Where they lie is in touch_places.cpp, everything else in touch_controls.cpp. TouchEditor lets the player move them.
#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include "system/nearest.h"
#include "system/touch_layout.h"
#include "system/touch_letters.h"

namespace beyond {

// What the system says about the window.
struct TouchScreen {
    int width = 0, height = 0;                     // pixels
    float density = 1;                             // pixels for a unit
    int left = 0, top = 0, right = 0, bottom = 0;  // so much of each edge is lost to a notch or round corners, in pixels
    bool still = false;                            // the player has asked the system for less movement

    bool operator==(const TouchScreen& other) const;
};

// A finger that a test puts on the screen: it lies there in the steps begin <= step < end, and slides to the second place in that time. From there it can go on.
struct ScriptedFinger {
    int64_t begin = 0;
    int x = 0, y = 0;  // pixels
    int64_t end = 0;
    int end_x = x, end_y = y;
    struct Stop {
        int64_t step = 0;
        int x = 0, y = 0;
    };
    std::vector<Stop> more{};
    int control = -1;         // or it comes down on this TouchControls::Control, wherever that is at the time, and slides from there by end_x and end_y,
    int right = 0, down = 0;  // or presses one way of the D-pad or the stick: -1, 0 or 1
};

class TouchControls {
public:
    TouchControls();

    // In the order of their pictures. kSelect says PAUSE and kStart says BAG, for that is what they do.
    enum Control { kA, kB, kX, kY, kL, kR, kSelect, kStart, kStatus, kPad, kControls };

    void set_screen(const TouchScreen& screen);
    // The buttons are there from the first touch on, until the player presses a key or takes the mouse. While there is a
    // controller, they are not.
    bool shown() const { return wanted_ && !controller_ && !never_; }
    void show() { wanted_ = true; }
    // For a device with a touch screen that always has real buttons beside it.
    void show_never() { never_ = true; }
    void hide();
    void set_controller(bool there);
    // The game has no use for this one in the next picture: it fades away, presses nothing and leaves its place to something else.
    // It comes back by itself once a picture is drawn without this having been said again. A finger that lies there presses nothing until it has been lifted.
    void set_aside(Control control);
    // Whether that has been said for the picture that is being made, or for the last one if nobody has said yet what the next one is.
    bool is_away(Control control) const { return !has(control) || ((next_use_ >= 0 ? next_aside_ : aside_) >> control & 1); }
    // Somebody who has to be seen is behind this one in the next picture: one sees through it, and it works as always. It ends as the other does.
    void set_faint(Control control);
    // What the next picture is. Without a word it is a page: there they lie as always, and what is beside them is something to read and to touch. While the
    // game is played they are as the player wants them, a finger that comes down a little beside a button means it, and the whole corner below PAUSE steers.
    // An upright window has its pages above them, so there they stay as they are in the game, and so does all that a thumb can do below the page.
    // During a message each of them stays where it is then, so that a thumb finds it again, but none that lies beside the words is larger than usual.
    // What comes beside them belongs to the message. kShow is a page that shows the player how they are in the game.
    enum Use { kPage, kMessage, kPlay, kShow };
    void set_use(Use use) { next_use_ = use, has_page_ = use != kPlay || (is_said_ && has_page_), is_said_ = true; }
    // Whether there was a page or a message in one of the last pictures. Of two heroes one may have a page open while the other one plays, and each has a picture
    // then. The title says nothing and is none.
    bool has_page() const { return has_page_; }
    bool is_in_game() const { return shown() && use() != kPage; }
    // L and R turn the leaves of a page, and the game itself has no use for them, unless the player has put something on them. So while it is played they are not there, PAUSE
    // and BAG have the upper corners, also on a page, and L and R come beside them. `on` until this is said again: the game needs them, too. Then they have the corners everywhere.
    void use_shoulders(bool on);
    bool has(Control control, Use use) const { return use == kPage || in_game(control); }
    bool has(Control control) const { return has(control, use()); }

    // What the player has chosen for the game.
    struct Choice {
        bool stick = false;  // instead of the D-pad, on pages, too
        float size = 1;      // of all that the thumbs use, or 0 as long as nobody has chosen one. What has no room gets as large as there is room
        float clear = 0.5f;  // from hardly there to solid, 0 to 1. In the middle they are as on a page
    };
    void choose(const Choice& choice);
    const Choice& choice() const { return choice_; }
    float size() const;  // what the player has chosen, or what is right for the window as it is

    // What PAUSE, BAG and STATUS are called where the player lives. Until somebody has said it they have no words, but as much room as in English. A word that is
    // much longer than those gets smaller letters.
    using Words = std::array<TouchWord, 3>;
    void name(const Words& words);

    // Where the player has put them for the game, in a window that is higher than wide or in the other one. `at_once`: a finger carries them there.
    void put(bool upright, const TouchLayout& layout, bool at_once = false);
    const TouchLayout& layout(bool upright) const { return layouts_[upright]; }
    // Whether some of them lie somewhere else than always in the game, as the window is now, and whether the D-pad is on the right, on pages as well.
    bool is_own() const { return is_own_; }
    bool is_swapped() const { return is_swapped_; }

    // A finger touches the screen, moves or leaves. `finger` is any number that no other finger has at the time. True if it belongs
    // to the buttons. The finger that brings them up does too, but presses nothing.
    bool down(int64_t finger, float x, float y);
    bool move(int64_t finger, float x, float y);
    bool up(int64_t finger);
    // For the moments in which nobody tells how the fingers go on, as when the player looks at another app.
    void release_all();

    // Bits by GameMaker's numbers: bit 0 is gp_face1, bit 1 gp_face2 and so on up to bit 15 for gp_padr.
    struct Held {
        uint32_t now = 0;
        uint32_t begun = 0;   // pressed since the last take(), perhaps not held any more
        bool beside = false;  // since then a finger has come that lies on none of them. It may have brought them up
    };
    static constexpr uint32_t kUp = 1u << 12, kDown = 1u << 13, kLeft = 1u << 14, kRight = 1u << 15;
    static constexpr uint32_t kDirections = kUp | kDown | kLeft | kRight;
    static uint32_t all();  // of them. A controller has more
    Held take();
    // Whether a finger has come since then. It presses nothing as long as it stays.
    bool take_press();

    // The game's part of the window. It is all of it while the buttons are away.
    struct Part {
        int x = 0, y = 0, width = 0, height = 0;
    };
    Part game() const { return is_filled_ ? whole() : part(); }
    // So high something has to be that a finger is to meet, in pixels: 7 mm on a phone.
    float finger() const { return 44 * screen_.density; }
    // Held upright, the game is above, with 4:3, and the buttons are below it. Otherwise it has 16:9, and they lie over it and beside it.
    bool upright() const { return upright_; }
    // It may also have all of the window, for something that goes on behind the buttons. part() is its part without that.
    void fill(bool on) { is_filled_ = on; }
    bool is_filled() const { return is_filled_; }
    Part part() const { return shown() ? game_ : whole(); }

    // What to draw, one after the other: a place of touch/controls.png, or a part of it, and where it goes. That picture has eight
    // places in a row, all of them squares: the controls from kA to kStatus, the ring of the stick, the same ten pressed, then the D-pad
    // for up and left, up, up and right, left, nothing, right, down and left, down, down and right, at last the stick's knob, the
    // same pressed, and the light that shows on its ring where it goes. The letters of TouchLetters lie between the first of them.
    struct Piece {
        int place = 0;
        float x = 0, y = 0, width = 0, height = 0;
        float opacity = 0;                             // 0 to 1
        float left = 0, top = 0, right = 1, bottom = 1;  // the part of the place. Mirrored if left is larger than right
        bool light = false;                              // it only adds its light to what is below it, as letters do
    };
    // `time` is in seconds and must not go back. On a fast display a step has several pictures. Scripts draw only the first one, `is_new`, and what they said
    // then holds for all of them.
    const std::vector<Piece>& pieces(double time, bool is_new = true);

    // For one of the four round ones: in the next picture the thing that it uses lies on it instead of its letter, all of a surface with this number. It ends as the
    // others do. With light_up() a light around it says that this is new.
    void set_thing(Control control, int surface);
    void light_up(Control control);
    // Such a button in the picture for which pieces() has been called. What it has given lies below them.
    struct Disc {
        Control control = kA;
        int thing = 0;
        float x = 0, y = 0, radius = 0;  // the middle
        float opacity = 0;
        float held = 0;                  // how much of it is pressed, 0 to 1
        float light = 0;                 // how far the light has come, 0 to 1. There is none at both ends
    };
    const std::vector<Disc>& discs() const { return discs_; }

    // Where a control lies at rest, in the picture that is being made or that was the last one. A round one is a circle.
    struct Shape {
        float x = 0, y = 0, width = 0, height = 0;
        bool round = false;
        bool contains(float at_x, float at_y) const { return away(at_x, at_y) <= 0; }
        float away(float at_x, float at_y) const;  // so far outside of its edge, or less than 0
        bool touches(const Shape& other, float apart = 0) const;  // or comes nearer than that
        bool same(const Shape& other) const { return x == other.x && y == other.y && width == other.width && height == other.height; }
    };
    const Shape& shape(Control control) const { return shape(control, use()); }
    // Or where it lies in such a picture, whatever is open at the moment.
    const Shape& shape(Control control, Use use) const { return places(use).shapes[control]; }
    // Where it was in the last picture, for who wants to know what is behind it. The ring of the stick is where the thumb is.
    Shape seen(Control control) const;
    Shape at_rest(Control control, Use use) const { return visible_part(control, shape(control, use)); }  // in such a picture, while no finger is on it
    // Something in the next picture says there what this one does at the moment. A finger that comes down on it holds that button until it leaves, as if it lay on
    // the glass there, but only while the game is played. It ends as the others do.
    void set_sign(Control control, const Shape& shape);
    bool is_on_sign() const;  // whether there is such a finger
    // The nearest place to this one in that part of the window on which none of them lies in this picture, nor one of these other things, all of them so many pixels
    // away. False if there is none.
    bool find_free(Shape& place, const Part& within, float apart, std::initializer_list<Shape> others) const;

    // For who moves them. All of it is about the game.
    const TouchScreen& screen() const { return screen_; }
    using Shapes = Shape[kControls];
    const Shapes& shapes() const { return own_.shapes; }
    const Shape& home(Control control) const { return home_.shapes[control]; }  // where it would lie if nobody had moved it
    float usual_width(Control control) const { return usual_.shapes[control].width; }
    struct Edges {
        float left, top, right, bottom;
        void take_in(Shape& shape) const;
    };
    Edges safe_part() const;  // of the window: there nothing of the device hides them
    struct Limits {
        float least = 0, most = 0;
    };
    const Limits& limits(Control control) const { return limits_[control]; }  // how wide it may be
    Shape with_width(Control control, float width) const;                      // so large, at 0, 0
    // Goes on from `way` to the nearest one where none of these, a bit for each Control, lies on another one or outside. False if there is none.
    bool make_room(const Shapes& shapes, uint32_t group, Shift& way) const;
    static Shape around(const Shapes& shapes, uint32_t group);
    TouchLayout::Place place_of(const Shape& shape, float wide) const;
    float wide_of(Control control, float width) const;  // for such a place: 0 if that is as wide as always
    static constexpr uint32_t kRoundOnes = 1u << kA | 1u << kB | 1u << kX | 1u << kY;

private:
    struct Places {
        Shape shapes[kControls];
        float letters[3] = {}, after[3] = {};  // PAUSE, BAG and STATUS: size of letters, on which the rest depends, and room after the word, in pixels
        bool plain_status = false;             // it has only its word then, and no picture before it
        void take(int control, const Places& other);
    };
    struct Point {
        float x = 0, y = 0;
    };
    struct Finger {
        int64_t number = 0;
        int control = kControls;   // what it holds. On the D-pad it began and stays with it, wherever it goes
        uint32_t held = 0;
        bool is_new = true;        // since the last take()
        bool is_idle = false;      // it only looks as if it pressed something
        bool is_near = false;      // it was there while the game was played, so it need not lie right on a button
        bool is_beside = false;    // it steers, but has not come down on the D-pad
        bool stays = false;        // it goes on holding what it holds until it leaves
        bool on_sign = false;      // it came down on a sign and not on the button
        Point at{}, middle{};      // where it is, and what one that steers goes around
        Shape ring{};              // the place of the stick when it came, which it may press as a D-pad
        uint32_t last = 0;         // what it held a step ago,
        int steady = 0;            // and for how many steps
        int rests = 0;             // for how many steps it has lain on the stick without pushing it. More than kRests: it does not press the ring any more,
        bool presses_ring = false;  // or it does so now
    };
    struct Sign {
        int control = kControls;  // or none
        Shape shape{};
    };
    // The last thumb that has left the D-pad, unless that was in the game.
    struct Tap {
        bool is_there = false;
        Point at{}, middle{};
        Shape ring{};
    };
    // Like CSS's cubic-bezier(): from 0, 0 to 1, 1, drawn towards two points.
    struct Curve {
        float x1, y1, x2, y2;
        float at(float time) const;
    };
    static constexpr Curve kEaseOut = {0, 0, 0.58f, 1};
    static constexpr Curve kSpring = {0.2f, 1.65f, 0.4f, 1};  // goes a little too far and comes back
    static constexpr Curve kEven = {0, 0, 1, 1};
    // A value that moves to another one.
    struct Glide {
        float from = 0, to = 0;
        double begin = 0, seconds = 0;
        float at(double time, const Curve& curve = kEaseOut) const;
    };
    // How all of them look, whatever is pressed: where they lie, and how opaque they are at rest and pressed.
    struct Scene {
        Use use = kPage;
        Shape shapes[kControls];
        float there[kControls] = {};  // 0 to 1. One that goes far fades on the way
        float letters[3] = {}, after[3] = {};
        float resting = 0, pressed = 1;
    };
    struct Look {
        int place = 0, before = 0;           // in the picture. The one goes over into the other
        Glide change, opacity, size;         // 0 to 1: of the change itself, and how much of being pressed there is in the others
        bool aside = false, faint = false, has_thing = false;
        Glide away, clear, picture, light;   // 0 to 1
        int thing = 0;                       // the last one
    };

    Part whole() const { return {0, 0, screen_.width, screen_.height}; }
    struct Plan;
    void find_places();
    Plan plan_usual(bool swapped);
    void find_places_on_pages(const Plan& plan);
    bool find_places_around_pages();
    bool find_places_below_pages(const Plan& plan);
    void find_places_beside_words();
    bool settle(Plan& plan, const TouchLayout& layout, Places& places) const;
    bool make_room(const Shapes& shapes, uint32_t group, uint32_t others, const Edges& within, Shift& way) const;
    float apart(int one, int other, float wanted) const;
    uint32_t find_meeting(const Places& places, uint32_t of) const;
    Use use() const { return next_use_ >= 0 ? static_cast<Use>(next_use_) : use_; }
    bool in_game(int control) const { return has_shoulders_ || (control != kL && control != kR); }
    uint32_t in_game() const { return (1u << kControls) - 1 - (has_shoulders_ ? 0 : 1u << kL | 1u << kR); }  // a bit for each
    const Places& places() const { return places(use()); }
    const Places& places(Use use) const { return use == kPage ? on_pages_ : use == kMessage ? beside_words_ : own_; }
    // Whether they lie as in the game with nothing beside them that is to be touched. On an upright window that is so on every page, up to its lower edge.
    bool is_free() const { return use() == kPlay || (upright_ && use() != kMessage); }
    bool is_free(float y) const { return use() == kPlay || (is_free() && y >= page_end()); }
    float page_end() const { return usual_.shapes[kL].y; }
    bool stick_follows() const { return choice_.stick && is_free(); }

    int find(float x, float y) const;
    bool means_sign(float x, float y, int otherwise) const;
    bool is_again(float x, float y) const;
    int find_button(float x, float y, bool near, bool comes, int held) const;
    bool is_corner(float x, float y) const;
    void take_pad(float x, float y);
    void point(Finger& finger, float x, float y);
    void steer(Finger& finger, float x, float y);
    uint32_t direction(const Finger& finger) const;
    const Finger* thumb() const;
    void settle(Finger& finger);
    void rest_on_stick(Finger& finger);
    bool may_press_ring(const Finger& finger) const;
    void press_ring(Finger& finger);
    Shape visible_part(Control control, const Shape& shape) const;  // of its place. The ring of the stick is smaller than that
    void keep_held();
    void update();
    bool is_aside(int control) const { return aside_ >> control & 1; }
    bool is_faint(int control) const { return faint_ >> control & 1; }
    void begin_picture();
    int resting_place(Control control) const;
    int present_place(Control control) const;
    void rest();
    Scene scene() const;
    void glide(double time);
    void add(Control control, int place, float size, float opacity);
    void add_word(const TouchWord& word, Point from, float size, float opacity);
    void add_whole(int place, Point middle, float wide, float drawn, float side, float opacity);
    void add_knob(float held, float opacity);

    static constexpr float kEnglish[] = {3.435f, 2.247f, 3.926f};  // so wide PAUSE, BAG and STATUS are, in sizes of their letters
    static constexpr float kWidest = 4.4f;                         // no word takes more

    TouchScreen screen_;
    Choice choice_;
    Words words_ = {TouchWord{{}, kEnglish[0]}, TouchWord{{}, kEnglish[1]}, TouchWord{{}, kEnglish[2]}};
    bool upright_ = false;
    Part game_;
    TouchLayout layouts_[2];                 // for a window that is wider than high, and for the other one
    Places usual_, own_;                     // as always, and as the player wants them in the game
    Places on_pages_, beside_words_;         // and what becomes of both on a page and during a message
    Places home_;                            // own_ without what somebody has moved
    float whole_ = 1;                        // in a small window everything is smaller
    Limits limits_[kControls];
    bool is_own_ = false, is_swapped_ = false, has_shoulders_ = true;
    Use use_ = kPage;                        // of the last picture
    int next_use_ = -1;                      // or what somebody has said about the next one
    bool has_page_ = false, is_said_ = false;  // `is_said_`: since the last step
    bool turns_ = false;                     // with it a page has come or gone

    bool wanted_ = false, controller_ = false, never_ = false, is_filled_ = false;
    std::vector<Finger> fingers_;
    Tap tap_;
    bool knows_stick_ = false;               // a thumb has pushed it since the program began
    uint32_t held_ = 0, begun_ = 0, idle_ = 0;
    bool beside_ = false, came_ = false;
    uint32_t aside_ = 0, next_aside_ = 0;    // bits by Control, for the last picture and the next one
    uint32_t faint_ = 0, next_faint_ = 0;    // the same
    Sign sign_, next_sign_;                  // and again
    int things_[kY + 1], next_things_[kY + 1];  // less than 0 without one
    uint32_t lights_ = 0;                    // of the next picture

    Look looks_[kControls];
    bool drawn_ = false;                     // whether the last picture had them
    bool is_told_ = false;                   // since the program began a script has said what a picture is
    double time_ = 0;                        // of that picture
    Scene shown_, from_, to_;                // as they were in it, and the way that they are on when a page or a message opens or closes
    Glide way_;
    bool is_carried_ = false;                // they go there at once this time
    Point pad_, knob_;                       // so far the D-pad or the ring is from its place, and the knob from the middle of the ring
    std::vector<Piece> pieces_;
    std::vector<Disc> discs_;
};

}  // namespace beyond
