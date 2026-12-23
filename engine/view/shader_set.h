// All shaders of the view in the three qualities, put together from the pieces in shaders.h, light_shaders.h and lens_shaders.h.
#pragma once

#include <deque>
#include <initializer_list>
#include <string>
#include <string_view>

#include "draw/graphics.h"
#include "view/quality.h"

namespace beyond {

class ShaderSet {
public:
    enum Kind {
        kRelief, kScenery, kFigure, kGameFigure,  // the scene: floors and walls, scenery, and things drawn normally or with the game's own shader
        kBack, kBeyond, kShaft, kRays,
        kShape, kSceneryShadow,                   // shadows
        kReliefLight, kSceneryLight, kMirrored,
        kSoftAcross, kSoftDown, kWideAcross, kWideDown, kLens,  // the lens in the order in which it draws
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
    bool prepared(Quality quality) const { return ready_[static_cast<int>(quality)] == kKinds; }
    int operator[](Kind kind) const { return numbers_[chosen_][kind]; }  // -1 if this quality has none
    int noise() const { return noise_; }  // the texture for kNoise in light_shaders.h, once there is a quality with light

private:
    std::string_view join(std::initializer_list<const char*> pieces);
    void add_all(int quality);
    int add_game_figure(const char* defines);

    Graphics& graphics_;
    std::deque<std::string> texts_;  // Graphics only keeps views of them
    int numbers_[kQualities][kKinds] = {};
    bool added_[kQualities] = {};
    int ready_[kQualities] = {};     // so many are translated
    int chosen_ = 0;
    int noise_ = 0;
};

}  // namespace beyond
