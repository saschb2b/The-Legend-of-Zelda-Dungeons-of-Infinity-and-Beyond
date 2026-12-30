#include "view/torches.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/camera.h"
#include "view/flames.h"
#include "view/read.h"
#include "view/rooms.h"
#include "view/shader_tools.h"
#include "view/wind.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr float kOut = 1.5f;  // of the wall each stands

// The flame gets small when a gust arrives, and it takes a while until it burns as before.
float left_of(float x, float y, float time) { return 1 - 0.34f * std::max(Wind::gust(x, y, time), Wind::gust(x, y, time - 40) * 0.7f); }

}  // namespace

Torches::Torches(World& world, const RoomModels& rooms) : rooms_(rooms), gate_(find_object(world.game, "oCastleWallDoor")) {}

void Torches::update(bool there, float time, const Burning& burning) {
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
        torch.y = static_cast<float>(wall.y) + kOut;
        torch.z = static_cast<float>(wall.z + (wall.foot - y) * kPropRise + kUp);
        torch.blow = Wind::gust(torch.x, torch.y, time);
        torch.own = Burning::own_at(x, y);
        torch.now = burning.at(Burning::kInWind, torch.own, time, torch.blow);
        torch.left = burning.steady() ? 1 : left_of(torch.x, torch.y, time);
        torch.strength = std::clamp(torch.left * torch.now.light, 0.35f, 1.15f);
        torches_.push_back(torch);
    }
}

double Torches::row() const { return torches_.empty() ? std::numeric_limits<double>::infinity() : torches_.front().y; }

std::array<Lamp, 2> Torches::Torch::lamps() const {
    Lamp close;
    close.x = x;
    close.y = y + 6;
    close.z = z + 6;
    close.own = own;
    close.burns = strength;
    close.wander(now.across - 3 * blow, now.down, now.up);
    close.reach = 38 + 10 * strength;
    const Burning::Moment light{strength};
    close.colour = light.of({2.22f, 1.12f, 0.42f});
    // It is a little behind the face of the wall, which so gets hardly anything from it.
    Lamp wide = close;
    wide.y = y - 3;
    wide.reach = 96 + 14 * strength;
    wide.colour = light.of({2.32f, 1.26f, 0.52f});
    wide.halo = 0.28f;
    wide.flame = true;
    return {wide, close};
}

// Each is one upright picture.
void Torches::draw(Graphics& graphics, const ShaderSet& shaders, const TiltedCamera& camera, float time) const {
    if (torches_.empty()) return;
    constexpr double kLeft = 21, kRight = 15, kAbove = 32, kBelow = 10;
    constexpr float kTall = 17, kLeast = 0.52f;
    constexpr double kWide = 9, kStones = 2.5;  // half of the flame, and so far the stones around it stand out of the wall
    graphics.set_blend_factors(2, 6, 1, 2);
    graphics.set_shader(shaders[ShaderSet::kTorch]);
    put_texture(graphics, "Noise", shaders.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    for (const Torch& torch : torches_) {
        Spot spot;
        spot.y = torch.y;
        spot.z = torch.z;
        spot.foot = torch.y;
        graphics.set_matrix(Graphics::kView, camera.standing(spot, torch.x, camera.clear_of_wall(kWide, static_cast<double>(kOut) - kStones, 0, 1), true));
        graphics.set_matrix(Graphics::kProjection, camera.projection());
        graphics.set_matrix(Graphics::kWorld, {});
        // In a gust it lies over the rim, and its tip is torn away to the side. But it stays half as high at least: nobody shall think that these two go out.
        const float left = std::max(torch.left, kLeast / torch.now.high);
        const Flame flame = Flame::of(Burning::kInWind, torch.own, torch.now, kTall * left, time, -0.06f - 0.70f * torch.blow);
        put(graphics, "Shape", flame.shape);
        put(graphics, "Bent", flame.bent);
        put(graphics, "Flow", flame.flow);
        put(graphics, "How", {flame.tall, torch.strength, time, 0});
        put_picture(graphics, graphics.plain().texture, {static_cast<float>(torch.x - kLeft), static_cast<float>(torch.y - kAbove),
                                                         static_cast<float>(torch.x + kRight), static_cast<float>(torch.y + kBelow)});
    }
    graphics.set_shader(-1);
}

}  // namespace beyond
