// The pictures of several heroes who share one screen: one for all who are together, and a part of the window for each of these pictures.
//
// The scripts decide who that is (library/sight.h, NovaPartySight.gml), and where everything lies follows from it (library/window_parts.h). This draws the parts one after the
// other. Each hero has a view of his own that goes on from picture to picture: its rooms, its light and all that moves by itself there are his.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "system/seats.h"
#include "system/touch_controls.h"
#include "library/engine.h"
#include "view/hd_view.h"
#include "world/picture.h"

namespace beyond {

class Split {
public:
    explicit Split(Engine& engine);
    ~Split();

    bool is_on() const;     // whether there are several heroes
    // Each of them has a device of his own, and this one draws only the picture of `hero`, whole. It may be said before he is there. With -1 it ends, but not before
    // all but one of them have gone: that takes a second, and until then nobody wants to see parts of a window.
    void show_only(int hero) { if (hero >= 0 || !is_on()) engine_.sight.only = hero; }
    // In place of Picture::draw. The window is that of the program, before and after this. `part`: which one of a step it is (view/shown_part.h).
    void draw(int64_t time, const ShownPart& part);
    void rest();            // there is one hero again: what the others needed is gone
    // After that, when nothing that is drawn belongs to the picture any more: whoever is only seen in that of another gets his own rooms ready, so that they are
    // there when the window opens for him (HdView::get_ready).
    void get_ready();
    // For a display that is faster than the game: like the functions of HdView with these names, for all that lies beside each other in the last picture
    bool glides() const;
    bool draw_again(double much);
    void work_ahead(double seconds);
    size_t between_memory() const;
    std::vector<std::string> reports() const;  // like HdView::report, of the views of all but the first hero
    const QualityChoice& choice() const { return choice_ ? *choice_ : engine_.hd_view.choice; }  // what they are drawn with

private:
    struct Eye {                      // of one hero, as it was before the picture
        int hero = 0;
        Struct* camera = nullptr;     // his oCamera
        std::array<double, 6> kept = {};
        float x = 0, y = 0;
    };
    // The device's own view also answers between pictures. Only a shared window needs extra views.
    size_t slot(int hero) const { return online_ ? 0 : static_cast<size_t>(hero); }
    HdView& view(int hero) const { return slot(hero) == 0 ? engine_.hd_view : *views_[slot(hero)]; }
    struct Shown {                    // a part of the window
        int hero = 0;                 // in whose moment it is drawn
        uint32_t heroes = 1;          // a bit for each whose picture it is
        Pane pane;
    };
    using Pictures = std::vector<Shown>;
    void prepare(int hero);
    void call(const char* script, int hero = 0);
    void move_eyes();
    void move_back();
    void show(const Shown& one, const WindowPart& place, const ShownPart& part);
    void draw_under(bool is_kept);
    void turn_to(int hero);
    void begin();
    void enter(const Shown& one);
    void leave();
    static bool is_in(const Pictures& pictures, int hero) { return std::any_of(pictures.begin(), pictures.end(), [hero](const Shown& one) { return one.hero == hero; }); }
    static const Shown& picture_of(const Pictures& pictures, int hero);
    TiltedCamera::Sides most_beside() const;
    void tell_each_other();
    void go_on_from(const Pictures& before);

    Engine& engine_;
    std::array<std::unique_ptr<HdView>, Seats::kMost> views_;  // of all but the first one
    std::array<Picture::Other, Seats::kMost> others_;
    std::optional<QualityChoice> choice_;                      // Several pictures take longer than one. So those who play together have a verdict of their own,
                                                               // which begins with what was found for one of them and only goes down.
    std::vector<Eye> eyes_;
    Pictures shown_;                                           // all that has lain beside each other last time, in the order in which it was drawn,
    int changes_ = 0;                                          // since that change of the window (WindowParts::changes),
    int under_ = -1, over_ = -1;                               // and what lies below and over all of them, if it is kept (Graphics::keep_rest)
    bool online_ = false;
    bool is_drawn_ = false;                                    // whether there was one since the last get_ready()
    TouchControls::Part whole_;                                // the window that they share,
    Picture::Whole around_;                                    // and what is around it
};

}  // namespace beyond
