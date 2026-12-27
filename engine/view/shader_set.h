// All shaders of the view in all qualities, put together from the pieces in shaders.h and the other headers of shaders.
#pragma once

#include <deque>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/bed_pictures.h"
#include "view/quality.h"

namespace beyond {

class ShaderSet {
public:
    enum Kind {
        kRelief, kBody, kPlant, kMeadow, kCard,  // the scene: floors and walls, scenery, figures,
        kStorey,                               // what rises over the walls, only in the lighter qualities: elsewhere it is scenery,
        kFigure, kGameFigure,                  // and those that are drawn normally or with the game's own shader,
        kPagedFigure,                          // which some take to the page of figures as well,
        kTiles,                                // the game's floors and walls for the flat pictures (tile_light.h), only in the lighter qualities,
        kFall, kLava, kFlame, kTorch, kEmber, kParticle, kSign, kRain, kMist, kFog, kBack, kDistant, kRooms, kStars, kSunbeam, kShaft, kGlow, kScreenLight, kBodyOfLight, kFringe, kFringeThing, kStairwell,
        kShoreWide, kShoreAcross, kShoreDown, kShore,  // what the floors are like
        kTouch, kPrint, kRill, kWallShade, kBodyShade, kPlantShade, kShape, kMovingShade, kFireShadow, kOutline, kRoamingShade, kSwayingShade, kMark, kStillOnFloor, kStillOnSkin,  // shadows
        kWindow, kTallWindow, kSunPatch, kThrown, kSpread,                          // light between walls,
        kBough,                                                        // and under trees
        kReliefLight, kFloorLight, kBodyMirrored, kPlantMirrored, kMeadowMirrored, kWallMirrored, kFineSkin, kWithoutLines,
        kFigureHeight, kFigureSlope, kFigurePaint,                     // the page of figures
        kSingleLeaves, kSingleBlades,                                  // and that of plants (plant_page.h), where kPlant shows only their pictures
        kWay,                                                          // what one sees through a door
        kReduced, kBrightLight,                                        // a large scene, before the lens blurs it, and what of it is brighter than white
        kSoftAcross, kSoftDown, kWideAcross, kWideDown, kLens,         // the lens in the order in which it draws
        kStagedLens,                                                   // the same for a moment that is staged (stage.h),
        kFarLens, kFarReduced, kFarSoftAcross,                         // and for a view that reaches to the horizon (valley.h)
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

    // From now on those of this quality count. The picture that uses one first has to wait until it is translated, if nobody has asked for it
    // before. The game's own shaders must be there.
    void choose(Quality quality);

    // Nothing may be translated in front of somebody who can act: a single shader can stop everything for a tenth of a second and longer. So whoever
    // draws says before every picture which quality he wants, with shaders of his own in `more`, and nothing goes on until all of it is there, and all
    // that our pages need: at the start behind the first page, later only if the player has chosen another one (Play::holds). Before anybody asks
    // this is about what every page needs.
    void ask_for(Quality quality, const std::vector<int>& more = {});
    bool is_asked() const { return asked_ >= 0; }  // whether anybody has
    bool are_missing() const { return !are_there(); }
    double asked_for() const;  // so many seconds that quality has been wanted
    // A portion of what is missing, between two pictures. False if nothing is any more.
    bool work();
    // Whether pictures can be drawn in this quality without waiting.
    bool ready(Quality quality) const;
    // How many seconds it probably takes until all is there that was asked for. 0 if nobody knows.
    double time_left() const;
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

    int operator[](Kind kind) const { return numbers_[chosen_][kind]; }  // -1 if this quality has none
    bool has(Kind kind) const { return numbers_[chosen_][kind] >= 0; }
    // Puts another one in the place of one of them and gives that. For pictures that show something else (kinds.h).
    int exchange(Kind kind, int shader) { return std::exchange(numbers_[chosen_][kind], shader); }
    Quality quality() const { return static_cast<Quality>(chosen_ % kQualities); }
    // Whether that is another one than at the last question.
    bool take_change() { return is_chosen_ && std::exchange(told_, chosen_) != chosen_; }
    // Whether they work out all light for every pixel, which only those of the best qualities do.
    bool have_all() const { return is_full(quality()); }
    // Whether the lens looks for the row of everything in the alpha channel. In the smallest quality it takes that of the screen.
    bool has_rows() const { return quality() != Quality::kSmallest; }

    // The textures that these shaders read again and again (made_pictures.h), once there is a quality that needs them.
    enum Pattern { kNoise, kGrain, kLeaves, kBark, kPatterns };
    int pattern(Pattern pattern) const { return patterns_[pattern]; }
    const Pixels& noise() const { return noise_; }  // the first of them, for who wants to know what the shaders see
    // A half of the second one is only for water, and nobody waits for it (bed_pictures.h). Whoever has time between two pictures paints a portion, which takes
    // so many thousandths of a millisecond on a PC. Gives how long it really takes there.
    bool lacks_beds() const { return patterns_[kGrain] && beds_state_ == kLacking; }
    float paint_beds(float time);
    // When all is painted it waits for a picture without water, because nobody shall see it change.
    void lay_beds();

private:
    using Pieces = std::initializer_list<const char*>;
    static constexpr double kSlow = 0.030;  // seconds for one of them, while somebody waits
    static constexpr int kSets = 2 * kQualities;  // Those for HDR come after the others.
    int set_of(Quality quality) const { return static_cast<int>(quality) + (wants_bright_ ? kQualities : 0); }
    void add(Quality quality);
    void find_pages();
    void add_all(Quality quality);
    int add_shader(Kind kind, int original, const char* name, std::string vertex, std::string fragment);
    int add_game_figure(Kind kind, const char* name, Quality quality, const char* vertex, Pieces fragment);
    bool needs(Quality quality, Pattern pattern) const { return has_patterns_ && (quality != Quality::kSmallest || pattern != kGrain); }
    bool make_part(Pattern pattern);
    bool prepare(int shader);
    bool prepare(const std::vector<int>& shaders);
    bool prepare(Quality quality);
    bool prepare_part();
    bool are_there() const;
    bool are_there(const std::vector<int>& shaders) const;
    int count_missing(Quality quality) const;
    void count(double until);

    Graphics& graphics_;
    const bool has_patterns_;
    std::deque<std::string> texts_;  // Graphics only keeps views of them
    int numbers_[kSets][kKinds] = {};
    bool added_[kSets] = {};
    int chosen_ = 0, told_ = -1;
    bool is_chosen_ = false, wants_bright_ = false;
    int patterns_[kPatterns] = {};
    int parts_[kPatterns] = {};      // so many of each are made
    Pixels making_[kPatterns];       // and look like this
    Pixels noise_;
    std::unique_ptr<BedPictures> beds_;
    enum { kLacking, kPainted, kLaid } beds_state_ = kLacking;
    int asked_ = -1;                 // the quality that somebody wants,
    double asked_since_ = 0;         // and since when
    std::vector<int> more_, first_pages_, pages_;
    int busy_ = 0;                   // so many the system translates on the side
    double waited_ = 0, waits_since_ = 0;  // so long somebody has waited, and since when now, 0 for not at all
    int translated_ = 0;             // so many are new, without those from the last start,
    double translating_ = 0;         // and so long somebody has waited for them
    bool is_translating_ = false;    // whether the last portion was for one of these
    Part longest_part_;
};

}  // namespace beyond
