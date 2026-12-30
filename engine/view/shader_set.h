// All shaders of the view in all qualities, put together from the pieces in shaders.h and the other headers of shaders.
#pragma once

#include <algorithm>
#include <deque>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/bed_pictures.h"
#include "view/close_pictures.h"
#include "view/quality.h"

namespace beyond {

class ShaderSet {
public:
    enum Kind {
        kOpenRelief, kOpenBody,                 // the title comes first: no window light, in either storey
        kRelief, kReliefFloorDry, kReliefWallDry, kReliefWall,  // floors and walls (in Low split by floor/wall and dry/wet+lava, four programs total)
        kBody, kPlant, kMeadow, kCard,          // the scene: scenery, figures,
        kStorey,                               // what rises over the walls, only in the lighter qualities: elsewhere it is scenery,
        kFigure, kGameFigure,                  // and those that are drawn normally or with the game's own shader,
        kPagedFigure,                          // which some take to the page of figures as well,
        kPaintedThing,                         // what one can take, open or break, the same in all qualities (painted_shaders.h),
        kPoolFlat, kPoolRound,                 // the pool table from near: what lies flat on it, and its balls and cues (pool_shaders.h),
        kIceTable,
        kTiles,                                // the game's floors and walls for the flat pictures (tile_light.h), only in the lighter qualities,
        kFall, kDrain, kLake, kSilt, kLava, kFlame, kTorch, kEmber, kParticle, kSign, kRain, kMist, kFog, kGroundFog, kBack, kDarkness, kDistant, kRooms, kStars, kSunbeam, kShaft, kGlow, kScreenLight, kSpot, kBodyOfLight, kFringe, kFringeThing, kStairwell,
        kShoreWide, kShoreAcross, kShoreDown, kShore,  // what the floors are like
        kFairyPool,                            // and the one with stones around it (fairy_pool.h),
        kTouch, kPrint, kRill, kWallShade, kBodyShade, kPlantShade, kShape, kMovingShade, kShadeInWindow, kFireShadowBox, kFireShadowRound, kFireShadowFigure, kFireShadowBoxWindow, kFireShadowRoundWindow, kFireShadowFigureWindow, kOutline, kRoamingShade, kSwayingShade, kMark, kShapeBelow, kPassing, kStillOnFloor, kStillInLight, kStillOnSkin,  // shadows
        kWindow, kTallWindow, kSunPatch, kLakePatch, kJewelPatch, kThrown, kSpread,             // light between walls,
        kBough,                                                        // and under trees
        kReliefLight, kFloorLight, kBodyMirrored, kPlantMirrored, kMeadowMirrored, kWallMirrored, kFineSkin, kWithoutLines,
        kFigureHeight, kFigureSlope, kFigurePaint,                     // the page of figures
        kSingleLeaves, kSingleBlades,                                  // and that of plants (plant_page.h), where kPlant shows only their pictures
        kAroundPlant, kAroundMeadow, kAroundPlantShade,                // and there the plants themselves, once somebody goes around them (see_around)
        kWay,                                                          // what one sees through a door
        kSoot,                                                         // and what lies on a wall that something burned at
        kThread,                                                       // dust and sand that run down (threads.h)
        kReduced, kBrightLight,                                        // a large scene, before the lens blurs it, and what of it is brighter than white
        kSoftAcross, kSoftDown, kWideAcross, kWideDown, kLens,         // the lens in the order in which it draws
        kStagedLens,                                                   // the same for a moment that is staged (stage.h),
        kFarLens, kFarReduced, kFarSoftAcross,                         // for a view that reaches to the horizon (valley.h),
        kAroundLens, kAroundStaged, kAroundAir,                        // and for an eye that goes around the player
        kEnlarged,                                                     // a small one that the lens has done with
        kKinds,
    };
    // Without `patterns` for who only has shaders translated that somebody else draws with (app/head_start.h).
    explicit ShaderSet(Graphics& graphics, bool patterns = true) : graphics_(graphics), has_patterns_(patterns) {}

    // For a display with HDR there are others, in which everything that gives light is brighter than white (brighter.h). From now on everything here
    // is about those, or not. The ones that are in use stay until somebody chooses again.
    void want_bright(bool is_bright);
    bool wants_bright() const { return wants_bright_; }
    bool are_bright() const { return chosen_ >= kQualities; }
    bool has_other_light() const { return are_bright() != wants_bright(); }  // Then somebody has to choose again.
    std::vector<int> of_other_light() const;  // all that are there for the one that nobody wants now

    // From now on those of this quality count. The picture that uses one first has to wait until it is translated, if nobody has asked for it
    // before. The game's own shaders must be there.
    void choose(Quality quality);

    // The view from behind the player is wanted. It has shaders of its own for the scene, which nobody else has to wait for, and which cost the game's own view
    // nothing. `more` are those that others need for it. Whether the next picture is one of those:
    void see_around(const std::vector<int>& more = {});
    bool is_seeing_around() const { return sees_around_; }
    void go_around(bool does);
    bool is_around() const { return is_around_; }

    // Nothing may be translated in front of somebody who can act: a single shader can stop everything for a tenth of a second and longer. So whoever
    // draws says before every picture which quality he wants, with shaders of his own in `more`, and nothing goes on until all of it is there, and all
    // that our pages need: at the start behind the first page, later only if the player has chosen another one (Play::holds). Before anybody asks
    // this is about what every page needs.
    // The title has no windows. HeadStart still prepares the rooms when there is time before play.
    void ask_for(Quality quality, const std::vector<int>& more = {}, bool title = false);
    void ask_for_forest(Quality quality, bool around);
    bool for_title() const { return title_; }
    // A separate context is getting the rest ready. The window needs only the title and menus until the flight.
    void leave_forest(bool later);
    bool leaves_forest() const { return title_ && !in_forest_ && is_asked() && first_set_ == set_of(requested()); }
    Quality requested() const { return static_cast<Quality>(asked_); }
    std::vector<int> for_first_picture();  // still to translate for the title
    std::vector<int> for_rooms() const;  // the ones that can be translated while the title goes on
    bool is_asked() const { return asked_ >= 0; }  // whether anybody has
    std::vector<int> all_asked_for(bool rooms = false) const;        // the shaders themselves
    bool are_missing() const { return !are_there(); }
    double asked_for() const;  // so many seconds that quality has been wanted
    // A portion of what is missing, between two pictures. False if nothing is any more.
    bool work(double on_side = -1);  // fraction prepared by another context, or -1 for the ordinary queue
    // Whether pictures can be drawn in this quality without waiting.
    bool ready(Quality quality) const;
    // How many seconds it probably takes until all is there that was asked for. 0 if nobody knows.
    double time_left() const;
    double share() const;  // of all that was asked for so much is there, from 0 to 1, and a long shader is more than a short one
    struct Progress {
        int done = 0;
        int all = 0;
    };
    Progress progress() const;  // how many asked-for shaders are prepared out of the total
    // Whether each of them means a long wait here. And so many seconds one takes in the mean, 0 if nobody knows.
    bool are_slow() const { return translating_ > kSlow * translated_; }
    double each() const { return translated_ > 0 ? translating_ / translated_ : 0; }
    // So many are new in this start, and so many seconds somebody has waited for them. know() is for those that came before this one was there.
    struct Translated {
        int count = 0;
        double seconds = 0;
    };
    Translated translated() const { return {translated_, translating_}; }
    void know(const Translated& before);
    double waited() const { return waited_; }  // so many seconds somebody has waited for shaders so far
    // Whoever has something else to do until the next work() says so. That time does not count.
    void pause();
    // For whom the last work() has needed most, for the log
    struct Part {
        std::string_view shader;
        double seconds = 0;
    };
    const Part& longest_part() const { return longest_part_; }

    // All rooms of a picture share the uniforms that are set just once per pass. Only when none has a window may the short programs stand in.
    void without_windows(bool none) { without_windows_ = none && have_all(); }
    int operator[](Kind kind) const {
        if (without_windows_) {
            if (kind == kRelief) kind = kOpenRelief;
            else if (kind == kBody) kind = kOpenBody;
        }
        return (uses_around() ? around_ : numbers_)[chosen_][kind];  // -1 if this quality has none
    }
    bool has(Kind kind) const { return (*this)[kind] >= 0; }
    // What stands in the rooms. An eye that goes around the player has others of these, which are cut away before it and lean with the walls (Scene::put_cut).
    static bool is_in_depth(Kind kind);
    static bool leans(Kind kind);  // all of these, and what lies in one of them
    // Several views may draw with these, and not all of them in the same quality. Whoever goes on after another one takes up what he had chosen.
    int chosen() const { return chosen_; }
    void take_up(int chosen) { chosen_ = chosen; }
    // Puts another one in the place of one of them and gives that. For pictures that show something else (kinds.h).
    int exchange(Kind kind, int shader) { return std::exchange((uses_around() ? around_ : numbers_)[chosen_][kind], shader); }
    Quality quality() const { return static_cast<Quality>(chosen_ % kQualities); }
    // Whether that is another one than at the last question.
    bool take_change() { return is_chosen_ && std::exchange(told_, chosen_) != chosen_; }
    // Whether they work out all light for every pixel, which only those of the best qualities do.
    bool have_all() const { return is_full(quality()); }
    // Whether the lens looks for the row of everything in the alpha channel. In the smallest quality it takes that of the screen.
    bool has_rows() const { return quality() != Quality::kSmallest; }

    // The textures that these shaders read again and again (made_pictures.h), once there is a quality that needs them.
    enum Pattern { kNoise, kGrain, kLeaves, kBark, kPatterns };
#ifdef __APPLE__
    void prepare_noise() { while (make_part(kNoise)) {} }  // just the clouds, without the patterns of the rooms
#endif
    int pattern(Pattern pattern) const { return patterns_[pattern]; }
    const Pixels& noise() const { return noise_; }  // the first of them, for who wants to know what the shaders see
    // A half of the second one is only for water, and nobody waits for it (bed_pictures.h). Whoever has time between two pictures paints a portion, which takes
    // so many thousandths of a millisecond on a PC. Gives how long it really takes there.
    bool lacks_beds() const { return patterns_[kGrain] && beds_state_ == kLacking; }
    float paint_beds(float time);
    // When all is painted it waits for a picture without water, because nobody shall see it change.
    void lay_beds();
    // What an eye close to the ground sees of it (close_pictures.h). It is painted in the same way, once there is such an eye. 0: it is not there yet
    int close(ClosePicture::Matter matter) const { return close_[matter]; }
    bool lacks_close() const { return is_around_ && missing_close() < ClosePicture::kMatters; }
    float paint_close(float time);
    // Once all of them are there they come up softly, a little with every picture. How far that is, from 0 to 1. Where snow lies on this floor it takes the place of the earth.
    void show_close(bool snows, bool sands) {
        snows_ = snows, sands_ = sands;
        const bool is_there = !lacks_close() || missing_close() == ClosePicture::kSand;  // Sand comes later, and nothing else waits for it.
        shown_ = is_there ? std::min(shown_ + 1.0f / 40, 1.0f) : 0;
    }
    float close_shown() const { return shown_; }

private:
    static constexpr Kind kInRooms[] = {kRelief, kBody, kFairyPool, kWindow, kTallWindow};
    static constexpr Kind kInSmallRooms[] = {kReliefFloorDry, kReliefWallDry, kReliefWall};
    using Pieces = std::initializer_list<const char*>;
    static constexpr double kSlow = 0.030;  // seconds for one of them, while somebody waits
    static constexpr int kSets = 2 * kQualities;  // Those for HDR come after the others.
    int set_of(Quality quality) const { return static_cast<int>(quality) + (wants_bright_ ? kQualities : 0); }
    bool uses_around() const { return is_around_ && goes_around_[chosen_]; }
    void add(Quality quality);
    void find_pages();
    void add_all(Quality quality, bool around);
    void add_around(Quality quality);
    void add(Quality quality, bool around, Kind kind, const char* name, Pieces vertex, Pieces fragment);
    bool is_added(Quality quality) const { return added_[set_of(quality)] && (!sees_around_ || goes_around_[set_of(quality)]); }
    int add_shader(Kind kind, int original, const char* name, std::string vertex, std::string fragment);
    int add_game_figure(Kind kind, const char* name, Quality quality, bool around, const char* vertex, Pieces fragment);
    bool needs(Quality quality, Pattern pattern) const { return has_patterns_ && (quality != Quality::kSmallest || pattern != kGrain); }
    bool make_part(Pattern pattern);
    void lay_bark();
    bool prepare(int shader);
    bool prepare(const std::vector<int>& shaders);
    bool prepare(Quality quality);
    bool prepare_part();
    // What this floor still needs of them, and kMatters if it has all
    ClosePicture::Matter missing_close() const {
        const ClosePicture::Matter ground = snows_ ? ClosePicture::kSnow : ClosePicture::kSoil;
        if (!close_[ground]) return ground;
        if (!close_[ClosePicture::kStone]) return ClosePicture::kStone;
        return sands_ && !snows_ && !close_[ClosePicture::kSand] ? ClosePicture::kSand : ClosePicture::kMatters;
    }
    bool are_there() const;
    bool are_there(const std::vector<int>& shaders) const;
    const std::vector<int>& wanted(Quality quality) const {
        if (leaves_forest() && first_set_ == set_of(quality)) return first_;
        return (forest_around_ ? forest_ : title_ ? outside_ : all_)[set_of(quality)];
    }
    int count_missing(Quality quality) const;
    void count(double until);

    Graphics& graphics_;
    const bool has_patterns_;
    std::deque<std::string> texts_;  // Graphics only keeps views of them
    int numbers_[kSets][kKinds] = {};
    int around_[kSets][kKinds] = {};                    // for an eye behind the player: others for the scene, and the same for all the rest
    bool added_[kSets] = {}, goes_around_[kSets] = {};  // whether these are there
    std::vector<int> all_[kSets];                       // each of them once
    int chosen_ = 0, told_ = -1;
    std::vector<int> outside_[kSets];  // from above, without windows
    std::vector<int> forest_[kSets];   // also from behind, still without windows
    bool without_windows_ = false, title_ = false, forest_around_ = false, in_forest_ = false;
    int first_set_ = -1;
    std::vector<int> first_;
    bool is_chosen_ = false, wants_bright_ = false, sees_around_ = false, is_around_ = false;
    int patterns_[kPatterns] = {};
    int parts_[kPatterns] = {};      // so many of each are made
    Pixels making_[kPatterns];       // and look like this
    Pixels noise_;
    Pixels small_bark_;              // until there is a grain in which it can lie
    std::unique_ptr<BedPictures> beds_;
    enum { kLacking, kPainted, kLaid } beds_state_ = kLacking;
    std::unique_ptr<ClosePicture> painting_;
    int close_[ClosePicture::kMatters] = {};
    float shown_ = 0;
    bool snows_ = false, sands_ = false;
    double on_side_ = -1;
    int asked_ = -1;                 // the quality that somebody wants,
    double asked_since_ = 0;         // and since when
    std::vector<int> more_, more_around_, first_pages_, pages_;
    int busy_ = 0;                   // so many the system translates on the side
    double waited_ = 0, waits_since_ = 0;  // so long somebody has waited, and since when now, 0 for not at all
    int translated_ = 0;             // so many are new, without those from the last start,
    double translating_ = 0;         // and so long somebody has waited for them
    bool is_translating_ = false;    // whether the last portion was for one of these
    Part longest_part_;
};

}  // namespace beyond
