#include "view/torches.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/camera.h"
#include "view/read.h"
#include "view/rooms.h"
#include "view/shader_tools.h"
#include "view/wind.h"
#include "world/world.h"

namespace beyond {

namespace {

// The flame gets small when a gust arrives, and it takes a while until it burns as before. The rain hisses in it all the time.
float strength_of(float x, float y, float time, float own) {
    const float blow = Wind::gust(x, y, time), before = Wind::gust(x, y, time - 40);
    const float restless = 0.10f + 0.16f * blow;
    const float flicker = 0.5f * std::sin(time * 0.31f + own) + 0.3f * std::sin(time * 0.73f + own * 1.7f) + 0.2f * std::sin(time * 1.37f + own * 2.9f);
    return std::clamp(1 - 0.34f * std::max(blow, before * 0.7f) + restless * flicker, 0.35f, 1.15f);
}

}  // namespace

Torches::Torches(World& world, const RoomModels& rooms) : rooms_(rooms), gate_(find_object(world.game, "oCastleWallDoor")) {}

void Torches::update(bool there, float time) {
    torches_.clear();
    const Instance* const gate = there ? rooms_.level().first(gate_) : nullptr;
    if (!gate) return;
    constexpr double kMiddle = 16, kApart = 25, kDown = 13;  // from its corner in the flat picture
    constexpr double kUp = 25;  // so much higher they hang on the wall, so that one sees them past the trees before it
    for (const double side : {-kApart, kApart}) {
        const double x = gate->x + kMiddle + side, y = gate->y + kDown;
        Spot wall;
        if (!rooms_.find_spot(x, y, false, wall) || !wall.wall) continue;
        Torch torch;
        torch.x = static_cast<float>(x);
        torch.y = static_cast<float>(wall.y) + 1.5f;
        torch.z = static_cast<float>(wall.z + (wall.foot - y) * kPropRise + kUp);
        torch.blow = Wind::gust(torch.x, torch.y, time);
        torch.strength = strength_of(torch.x, torch.y, time, static_cast<float>(side) + 40);
        torches_.push_back(torch);
    }
}

double Torches::row() const { return torches_.empty() ? std::numeric_limits<double>::infinity() : torches_.front().y; }

std::array<Lamp, 2> Torches::Torch::lamps() const {
    Lamp close;
    close.x = x - 3 * blow;
    close.y = y + 6;
    close.z = z + 6;
    close.reach = 38 + 10 * strength;
    close.colour = Colour{2.10f, 1.04f, 0.38f} * strength;
    // It is a little behind the face of the wall, which so gets hardly anything from it.
    Lamp wide = close;
    wide.y = y - 3;
    wide.reach = 96 + 14 * strength;
    wide.colour = Colour{2.20f, 1.16f, 0.46f} * strength;
    wide.halo = 0.28f;
    wide.flame = true;
    return {wide, close};
}

// Each is one upright picture.
void Torches::draw(Graphics& graphics, const ShaderSet& shaders, const TiltedCamera& camera, float time) const {
    if (torches_.empty()) return;
    constexpr double kHalf = 12, kAbove = 24, kBelow = 10;
    graphics.set_blend_factors(2, 6, 1, 2);
    graphics.set_shader(shaders[ShaderSet::kTorch]);
    for (const Torch& torch : torches_) {
        Spot spot;
        spot.y = torch.y;
        spot.z = torch.z;
        spot.foot = torch.y;
        graphics.set_matrix(Graphics::kView, camera.standing(spot));
        graphics.set_matrix(Graphics::kProjection, camera.projection());
        graphics.set_matrix(Graphics::kWorld, {});
        put(graphics, "How", {time, std::fmod(torch.x * 0.37f, 40.0f), torch.strength, torch.blow});
        put_picture(graphics, graphics.plain().texture, {static_cast<float>(torch.x - kHalf), static_cast<float>(torch.y - kAbove),
                                                         static_cast<float>(torch.x + kHalf), static_cast<float>(torch.y + kBelow)});
    }
    graphics.set_shader(-1);
}

}  // namespace beyond
