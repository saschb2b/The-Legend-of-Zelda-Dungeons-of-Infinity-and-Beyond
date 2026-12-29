#include "view/flat_hero.h"

#include <algorithm>
#include <cmath>

#include "view/camera.h"
#include "world/world.h"

namespace beyond {

bool FlatHero::draw(int surface, int hero, const char* name, int sprite, double picture, double x, double y, bool is_lit, int passed) {
    std::unique_ptr<One>& one = ones_[static_cast<size_t>(std::clamp(hero, 0, Heroes::kMost - 1))];
    if (!*name) {
        one = nullptr;
        return false;
    }
    const SpriteFacts* const facts = world_.sprites.find(sprite);
    HeroMoment moment;
    if (!facts || !sprites_.find(world_.scripts.globals(), sprite, moment)) return false;
    if (!one) one = std::make_unique<One>(graphics_);
    if (!one->figure.choose(name, 0)) return false;
    moment.picture = static_cast<float>(picture);
    moment.pictures = std::max(facts->pictures, 1);
    moment.x = x, moment.y = y;
    moment.gear = sprites_.gear(world_.scripts.globals(), world_.party);
    moment.gear.is_lit = is_lit;
    one->figure.step(moment, passed);

    // Pictures of pixels do not flow: he has a new one when the game has, and else a few in a second.
    constexpr int kWaits = 10;
    const HeroMoment& last = one->shown;
    const bool is_same = surface == one->surface && !graphics_.is_blank(surface) && last.act == moment.act && last.way == moment.way && last.gear.sword == moment.gear.sword &&
                         last.gear.shield == moment.gear.shield && last.gear.is_lit == is_lit && std::floor(last.picture) == std::floor(moment.picture) && one->shut_eyes == one->figure.shut_eyes();
    one->waits -= passed;
    if (is_same && (one->waits > 0 || passed == 0)) return true;
    one->waits = kWaits;
    one->shown = moment;
    one->shut_eyes = one->figure.shut_eyes();
    one->surface = surface;
    one->figure.look(TiltedCamera(), {}, HeroFigure::kSamples);
    one->figure.draw_flat(surface);
    return true;
}

}  // namespace beyond
