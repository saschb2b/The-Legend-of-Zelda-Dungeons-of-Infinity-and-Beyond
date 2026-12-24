// All shaders of the view in all qualities, put together from the pieces in shaders.h and the other headers of shaders.
#pragma once

#include <deque>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

#include "draw/graphics.h"
#include "view/quality.h"

namespace beyond {

class ShaderSet {
public:
    enum Kind {
        kRelief, kBody, kPlant, kMeadow, kCard,  // the scene: floors and walls, scenery, figures,
        kFigure, kGameFigure,                  // and those that are drawn normally or with the game's own shader
        kFall, kLava, kFlame, kTorch, kParticle, kRain, kMist, kFog, kBack, kStars, kSunbeam, kGlow, kFringe, kFringeThing, kStairwell,
        kShoreWide, kShoreAcross, kShoreDown, kShore,  // what the floors are like
        kTouch, kPrint, kRill, kWallShade, kBodyShade, kPlantShade, kShape, kShadeAcross, kShadeDown,  // shadows
        kOpening, kLampShade, kThrown, kSpread,                        // light between walls,
        kBough,                                                        // and under trees
        kReliefLight, kFloorLight, kBodyMirrored, kPlantMirrored, kMeadowMirrored, kFineSkin, kWithoutLines,
        kFigureHeight, kFigureSlope, kFigurePaint,                     // the page of figures
        kSingleLeaves, kSingleBlades,                                  // and that of plants (plant_page.h), where kPlant shows only their pictures
        kWay,                                                          // what one sees through a door
        kReduced,                                                      // a large scene, before the lens blurs it
        kSoftAcross, kSoftDown, kWideAcross, kWideDown, kLens,         // the lens in the order in which it draws
        kStagedLens,                                                   // the same for a moment that is staged (stage.h)
        kKinds,
    };
    explicit ShaderSet(Graphics& graphics) : graphics_(graphics) {}

    // From now on those of this quality count. They are translated now, which takes a while. The game's own shaders must be there.
    void choose(Quality quality) {
        chosen_ = static_cast<int>(quality);
        while (!prepare(quality)) {}
    }
    // Translates one more of them, so that no picture has to wait for all at once. True when nothing is left to do.
    bool prepare(Quality quality);
    bool prepared(Quality quality) const { return ready_[static_cast<int>(quality)] == kSteps; }
    int operator[](Kind kind) const { return numbers_[chosen_][kind]; }  // -1 if this quality has none
    bool has(Kind kind) const { return numbers_[chosen_][kind] >= 0; }
    // Puts another one in the place of one of them and gives that. For pictures that show something else (kinds.h).
    int exchange(Kind kind, int shader) { return std::exchange(numbers_[chosen_][kind], shader); }
    Quality quality() const { return static_cast<Quality>(chosen_); }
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
    static constexpr int kSteps = int{kKinds} + kPatterns;
    std::string_view join(Pieces pieces);
    void add_all(int quality);
    int add_game_figure(const char* define, Pieces fragment);
    void make(Pattern pattern, Quality quality);

    Graphics& graphics_;
    std::deque<std::string> texts_;  // Graphics only keeps views of them
    int numbers_[kQualities][kKinds] = {};
    bool added_[kQualities] = {};
    int ready_[kQualities] = {};     // so many are translated or made
    int chosen_ = 0;
    int patterns_[kPatterns] = {};
    Pixels noise_;
};

}  // namespace beyond
