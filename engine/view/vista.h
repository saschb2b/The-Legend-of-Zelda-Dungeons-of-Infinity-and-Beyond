// The place of the title, which stays behind the main menu: the floor in front of the castle, where every adventure begins (kept_floor.h), and
// the valley around it (valley.h). It is lit, staged and drawn like the game's rooms, but it has a camera of its own, far behind the hero and
// low over the crowns, so that one sees the whole way up to the castle's wall. That camera can go all the way to the game's.
//
// The scripts say in every step how it looks. The hero is drawn by them, too.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "draw/drawing.h"
#include "view/between.h"
#include "view/effects.h"
#include "view/first_uses.h"
#include "view/fitting.h"
#include "view/grove.h"
#include "view/heights.h"
#include "view/kept_floor.h"
#include "view/lens.h"
#include "view/lighting.h"
#include "view/quality_choice.h"
#include "view/rooms.h"
#include "view/scene.h"
#include "view/shader_set.h"
#include "view/shown_part.h"
#include "view/staging.h"
#include "view/steady_time.h"
#include "view/things.h"
#include "view/title_time.h"
#include "view/weather.h"

namespace beyond {

class World;

class Vista {
public:
    // All of them have to stay as long as the place. It shares the shaders and the choice of a quality with the view of the rooms.
    Vista(World& world, Drawing& drawing, ShaderSet& shaders, QualityChoice& choice);
    ~Vista();
    Vista(const Vista&) = delete;
    Vista& operator=(const Vista&) = delete;

    struct View {
        double x = 908, y = 1446, z = 127;     // the point in the middle of the picture
        double tilt = 75.17, away = 792;       // as in TiltedCamera::Shot
        double width = 676, height = 507;      // so much of the place it shows there, in pixels of the game
        double up = 0;                         // and so much higher than the middle that point stands
        double play = 0;                       // how far it is on its way to the game's camera, from 0 to 1,
        double play_x = 768, play_y = 1296;    // whose picture has its corner there,
        double play_left = 0, play_top = 0;    // and in the window here, where it is so large. Around it the same place goes on
        double play_wide = 1, play_high = 1;
        bool full_view = false;                // the edges keep their light on the way to the game's picture
        double storm = 1;                      // how hard it rains, from 0 to 1
        double wait = -1;                      // steps until lightning strikes. Below 0 none is coming
        double strikes = 0;                    // whether it does now
        double clouds = 0;                     // how many hang between the castle's towers, from 0 to 1,
        double veil = 0;                       // and how much of them is before the camera
        double first = 0.2, last = 1;          // the rows that are sharp
        double blur = 0.5;                     // how much the others are not
        double swift = 0;                      // whether nobody looks closely, because everything flies by or the menu lies over it
        double time = 0;                       // in steps
        double name_x = 0, name_y = 0;         // the middle of our logo, in parts of the picture,
        double name_wide = 0, name_high = 0;   // and half its size: no window of the castle is lit right behind it
    };

    // Before every picture, with the size of the window, that in which the game will show its rooms there, because one choice of a quality counts for
    // both, and the player's own choice, 0 for none. The first time it makes everything, a portion in each picture, and again in another window.
    // False as long as something is missing.
    //
    // Nobody can act before the title begins, so all that takes long happens then, and nowhere else: the shaders are translated between the pictures,
    // the computer is measured, and if it has time for something better, that comes as well. From then on it stays as it is, until the player chooses
    // something else.
    bool open(const Size& window, const Size& rooms, int own);
    static constexpr double kLongest = 8;  // seconds. Nobody waits longer than that only for something better
#ifdef __APPLE__
    bool open_sky(const Size& window);
#endif
    void close();
    bool waits() const { return waits_; }  // whether that is so: nothing has been seen of the place yet
    // How much of all that is there by now, from 0 to 1, for whoever shows it. It never goes back, and it only stands still where one thing takes long.
    void helper(double share) { helper_ = share; }
    bool expired() const { return expired_; }
    bool measured() const { return measured_; }  // the helper can draw without changing the choice
    double loaded() const { return waits_ ? loaded_ : 1; }
    std::vector<std::string> take_news() { return std::exchange(news_, {}); }  // what was measured, for the log
    // The canvas for such a window: as many pixels as it has if there is time for them (`steps` out of `most`, as in fitting.h), fewer in the
    // lighter qualities, more in the best one.
    static Size canvas_for(const Size& window, Quality quality, int steps, int most);
    // What such a window shows beside the game's picture, above and below it, in pixels of that, where the way to the game's camera ends.
    static TiltedCamera::Sides around(const View& view, const Size& window);
    static double unit_of(const Size& window) { return std::min(window.width / 400.0, window.height / 300.0); }  // its pixels for one of the game's menus
    bool is_open() const { return is_open_; }
    bool is_ready() const { return is_ready_; }  // whether nothing is missing any more
    const Rain& rain() const { return weather_.rain(); }
    bool has_picture() const { return canvas_ && !graphics_.is_blank(canvas_); }  // the last one stays while something is made anew
    const KeptFloor& kept() const { return kept_; }
    const RoomModels& rooms() const { return rooms_; }
    const Scene& scene() const { return scene_; }
    Quality quality() const { return quality_; }

    // Whether the wall is open already, as in a game that goes on.
    void open_wall(bool is_open);
    void keep_still(bool still) { lighting_.keep_still(still); }  // as HdView's
    // Between these two the hero is drawn as in a flat picture, where the game has him at this place, with his light there (Lighting::hang_on_player).
    void begin_hero();
    void end_hero(double x, double y, const Value& light);
    float lantern() const { return lighting_.lantern(); }  // how large the flame in his lantern is, from 0 to 1

    // Draws the scene on its canvas. Not while a surface is being drawn that is shown in this picture.
    void draw(const View& view);
    // Brings it to a part of what is being drawn now.
    void show(const Rectangle& to);
    // Extra pictures of a moving title. A page may also keep the last canvas without drawing the place again.
    void show_part(const ShownPart& part);
    bool moving() const { return shown_ && moves_; }
    bool can_glide() const { return moving() && part_.glides; }
    bool draw_again(double much);
    double picture_takes() const { return choice_.takes(quality_, scale_); }
    size_t between_memory() const { return between_.memory(); }
    // Draws the last picture again and again for a moment, where nobody sees it, and says how long each took.
    void time_pictures(SteadyTime& times);

    // The shaders of the parts that only this place has
    static std::vector<int> shaders_of(Heights& heights, Grove& grove, Quality quality);

private:
    void fit(const Size& window, Quality quality, int scale);
    Size canvas() const;
    bool prepare();
    void clear();
    void put_off();
    bool try_out();
    void measure();
    bool go_on(const Size& window, const Size& rooms, int own);
    void count_loaded();
    void draw_on(int canvas);
    double time_of(int pictures, int canvas);
    double without_waits(double seconds);
    void draw_scene();
    void draw_part(bool same_flat, bool again);
    void look_back(float early);
    void project(const Rectangle& to);
    void lay_board();
    void turn_to(int sprite);
    void set_things();
    void look(const View& view);
    void draw_behind();
    Colour air() const { return Heights::air(lighting_.night(), lighting_.fireworks()); }

    Drawing& drawing_;
    Graphics& graphics_;
    ShaderSet& shaders_;
    QualityChoice& choice_;
    KeptFloor kept_;
    RoomModels rooms_;
    ArcadeScenes games_;  // things ask for them. Here is no arcade
    Things things_;
    Lighting lighting_;
    Staging staging_;
    Effects effects_;
    Weather weather_;
    Heights heights_;
    Grove grove_;
    Scene scene_;
    Lens lens_;
#ifdef __APPLE__
    void draw_sky(const View& view);
    Night night_;
    bool only_sky_ = false;
#endif
    bool is_open_ = false, is_ready_ = false, has_board_ = false;
    bool waits_ = false, measured_ = false, expired_ = false;
    struct {
        bool is_through = false;          // the first picture in this quality,
        size_t drawings = 0;              // that has so many,
        int portions = 0;                 // of which so many have gone out so far,
        double seconds = 0, longest = 0;  // and all of them took so long, and one of them
    } first_;
    FirstUses forest_{graphics_};
    Quality wanted_ = Quality::kSmallest;    // for the next picture. Its shaders may still be missing
    double helper_ = 1, helper_since_ = -1;
    double loaded_ = 0, loaded_before_ = 0;  // of all that is waited for, and what of that was for another quality
    Quality quality_ = Quality::kSmallest;
    int own_ = 0, scale_ = 0;           // the player's choice, and the scale that size_ comes from
    Size window_, size_;                // and that of the canvas
    int most_ = 0;                      // steps in the rooms of the game
    bool is_deep_ = false;              // it shows more of the ground before the hero than others
    SteadyTime time_;                   // of a picture in this quality
    TitleTime title_time_;              // and what that says about the rooms, and about other sizes
    std::vector<std::string> news_;
    View view_;
    ShownPart part_;
    Between between_{graphics_};
    bool moves_ = false, shown_ = false;
    float early_ = 0;
    std::optional<Graphics::Settings> place_;
    Rectangle to_;
    int rest_ = 0;
    int canvas_ = 0;                    // of the last picture
    std::vector<Stand> stands_, scenery_;
    const std::vector<Fall> falls_;
    struct Drawn {
        Graphics::Recording drawing;
        Things::Piece piece = Things::kItself;
    };
    std::vector<Drawn> hero_;           // himself and what he has on him,
    Things::Piece piece_ = Things::kItself;  // and which of these is being drawn
};

}  // namespace beyond
