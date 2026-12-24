// All shaders of the view in all qualities, put together from the pieces in shaders.h and the other headers of shaders.
#pragma once

#include <deque>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/quality.h"
#include "view/shader_time.h"

namespace beyond {

class ShaderSet {
public:
    enum Kind {
        kRelief, kBody, kPlant, kMeadow, kCard,  // the scene: floors and walls, scenery, figures,
        kFigure, kGameFigure,                  // and those that are drawn normally or with the game's own shader,
        kPagedFigure,                          // which some take to the page of figures as well,
        kFall, kLava, kFlame, kTorch, kEmber, kParticle, kSign, kRain, kMist, kFog, kBack, kDistant, kRooms, kStars, kSunbeam, kGlow, kScreenLight, kFringe, kFringeThing, kStairwell,
        kShoreWide, kShoreAcross, kShoreDown, kShore,  // what the floors are like
        kTouch, kPrint, kRill, kWallShade, kBodyShade, kPlantShade, kShape,  // shadows
        kWindow, kSunPatch, kLampShade, kThrown, kSpread,              // light between walls,
        kBough,                                                        // and under trees
        kReliefLight, kFloorLight, kBodyMirrored, kPlantMirrored, kMeadowMirrored, kFineSkin, kWithoutLines,
        kFigureHeight, kFigureSlope, kFigurePaint,                     // the page of figures
        kSingleLeaves, kSingleBlades,                                  // and that of plants (plant_page.h), where kPlant shows only their pictures
        kWay,                                                          // what one sees through a door
        kReduced,                                                      // a large scene, before the lens blurs it
        kSoftAcross, kSoftDown, kWideAcross, kWideDown, kLens,         // the lens in the order in which it draws
        kStagedLens,                                                   // the same for a moment that is staged (stage.h),
        kFarLens,                                                      // and for a view that reaches to the horizon (valley.h)
        kKinds,
    };
    explicit ShaderSet(Graphics& graphics) : graphics_(graphics) {}

    // From now on those of this quality count. The picture that uses one first has to wait until it is translated, if nobody has asked for it
    // before. The game's own shaders must be there.
    void choose(Quality quality);

    // No picture should wait for a shader. So whoever draws says before every picture with which quality he does, `now`, and which one he would
    // rather have as soon as it is there, `next`, with shaders of his own in `more`. After the picture work() goes on with all of them and with
    // those of our pages, for a part of the time until the next one. False if they are there. Before anybody asks it prepares what every page
    // needs.
    void ask_for(Quality now, Quality next, ShaderTime::Moment moment, const std::vector<int>& more = {});
    bool work();
    // Whoever knows that this picture is a calmer moment says so.
    void rest(ShaderTime::Moment moment) { rest_ = std::min(rest_, moment); }
    // Whether everything is there that `now` needs.
    bool are_enough() const { return now_ >= 0 && are_there(static_cast<Quality>(now_), true); }
    // Whether a picture can be drawn with them: what the title, the menu and the first floor of the game need is there. Where a single one
    // takes long all have to be, because the player would see every one that comes later.
    bool ready(Quality quality) const { return are_there(quality, time_.takes_long()); }
    // Whether it takes too long to wait for those of another quality in the dark.
    bool are_slow() const { return waited_ > kSlow * translated_; }
    double waited() const { return waited_; }  // so many seconds somebody has waited for shaders so far

    int operator[](Kind kind) const { return numbers_[chosen_][kind]; }  // -1 if this quality has none
    bool has(Kind kind) const { return numbers_[chosen_][kind] >= 0; }
    // Puts another one in the place of one of them and gives that. For pictures that show something else (kinds.h).
    int exchange(Kind kind, int shader) { return std::exchange(numbers_[chosen_][kind], shader); }
    Quality quality() const { return static_cast<Quality>(chosen_); }
    // Whether that is another one than at the last question.
    bool take_change() { return is_chosen_ && std::exchange(told_, chosen_) != chosen_; }
    // Whether they work out all light for every pixel, which only those of the best qualities do.
    bool have_all() const { return is_full(static_cast<Quality>(chosen_)); }
    // Whether the lens looks for the row of everything in the alpha channel. In the smallest quality it takes that of the screen.
    bool has_rows() const { return chosen_ > 0; }

    // The textures that these shaders read again and again (made_pictures.h), once there is a quality that needs them.
    enum Pattern { kNoise, kGrain, kLeaves, kPatterns };
    int pattern(Pattern pattern) const { return patterns_[pattern]; }
    const Pixels& noise() const { return noise_; }  // the first of them, for who wants to know what the shaders see

private:
    using Pieces = std::initializer_list<const char*>;
    static constexpr double kSlow = 0.030;  // seconds for one of them, while somebody waits
    void add(Quality quality);
    void find_pages();
    void add_all(Quality quality);
    int add_shader(Kind kind, int original, const char* name, std::string vertex, std::string fragment);
    int add_game_figure(Kind kind, const char* name, Quality quality, const char* vertex, Pieces fragment);
    static bool needs(Quality quality, Pattern pattern) { return quality != Quality::kSmallest || pattern != kGrain; }
    bool make_part(Pattern pattern);
    bool prepare(int shader);
    bool prepare(const std::vector<int>& shaders);
    bool prepare(Quality quality);
    bool prepare_part();
    bool are_there(const std::vector<int>& shaders) const;
    bool are_there(Quality quality, bool with_later) const;

    Graphics& graphics_;
    std::deque<std::string> texts_;  // Graphics only keeps views of them
    int numbers_[kQualities][kKinds] = {};
    bool added_[kQualities] = {};
    int chosen_ = 0, told_ = -1;
    bool is_chosen_ = false;
    int patterns_[kPatterns] = {};
    int parts_[kPatterns] = {};      // so many of each are made
    Pixels making_[kPatterns];       // and look like this
    Pixels noise_;
    int now_ = -1, next_ = -1;       // the qualities that were asked for
    ShaderTime::Moment moment_ = ShaderTime::kHeldUp, rest_ = ShaderTime::kMoving;
    ShaderTime time_;
    std::vector<int> more_, first_pages_, pages_;
    int busy_ = 0;                   // so many the system translates on the side
    double waited_ = 0, waits_since_ = 0;  // so long somebody has waited, and since when now, 0 for not at all
    int translated_ = 0;             // so many were there after that
};

}  // namespace beyond
