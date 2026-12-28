// A fire whose thing dissolves before the eye behind the player (view/thinning.h) lets through what lies behind it, and never turns into a dark shape. No game.
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "system_checks.h"
#include "view/fires.h"
#include "view/flames.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"

using namespace beyond;

namespace {

constexpr int kSize = 48;
constexpr int kWall = 110;     // how light the wall behind it is
constexpr int kOnBowl = -1;    // beside those of RoomFire::Kind

class Fireplace {
public:
    Fireplace(Graphics& graphics, Quality quality) : graphics_(graphics), shaders_(graphics), target_(graphics.add_surface(kSize, kSize)) {
        shaders_.choose(quality);
        const Corner corners[4] = {{-1, -1, 0, 0xffffffff, 0, 0}, {1, -1, 0, 0xffffffff, 0, 0}, {1, 1, 0, 0xffffffff, 0, 0}, {-1, 1, 0, 0xffffffff, 0, 0}};
        plane_ = graphics.add_mesh(corners, 1);
    }

    // The picture of a fire before the wall, of which so much has dissolved
    std::vector<uint8_t> burn(int kind, float gone) {
        graphics_.set_target(target_);
        graphics_.clear(0xff000000u | static_cast<uint32_t>(kWall * 0x010101));
        graphics_.set_view(0, 0, kSize, kSize, {0, 0, kSize, kSize});
        graphics_.set_matrix(Graphics::kWorld, {});
        graphics_.set_blend_factors(2, 6, 1, 2);  // as FlameDrawing and FireDrawing do
        const Burning::Moment now;
        const Flame flame = Flame::of(Burning::kBowl, 7, now, 20, 3);
        graphics_.set_shader(shaders_[kind == kOnBowl ? ShaderSet::kFlame : ShaderSet::kEmber]);
        put(graphics_, "Shape", flame.shape);
        put(graphics_, "Flow", flame.flow);
        put(graphics_, "Gone", gone);
        put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
        if (kind == kOnBowl) {
            put(graphics_, "Bent", flame.bent);
            put(graphics_, "Quad", {-20, 36, 40, 44});
            put(graphics_, "How", {flame.tall, 1, 0.94f, 3});
            put(graphics_, "Level", {1, 0, 0, -1.5f});
            put(graphics_, "Bed", {6.1f, 4.8f, 0.8f, 1.2f});
            put(graphics_, "Lumps", {3, 5, 1, 0});
            put_picture(graphics_, graphics_.plain().texture, {4, 2, 44, 46});
        } else {
            RoomFire fire;
            fire.kind = static_cast<RoomFire::Kind>(kind);
            const RoomFire::Shape& shape = fire.shape();
            put(graphics_, "Middle", {kSize / 2.0f, kSize / 2.0f, 0});
            put(graphics_, "Along", {1, 0, 0});
            put(graphics_, "Down", {0, 1, 0});
            put(graphics_, "Reach", {shape.half, shape.tall});
            put(graphics_, "Edge", {shape.half, shape.tall});
            put(graphics_, "How", {3, 5, 0.94f, static_cast<float>(kind)});
            put(graphics_, "Bent", {flame.bent[0], flame.bent[1], flame.bent[2], now.high});
            graphics_.draw_mesh(plane_, 0, 1, graphics_.plain().texture);
        }
        graphics_.set_shader(-1);
        graphics_.reset_target();
        std::vector<uint8_t> pixels(kSize * kSize * 4);
        graphics_.read(target_, {0, 0, kSize, kSize}, pixels.data());
        return pixels;
    }

private:
    Graphics& graphics_;
    ShaderSet shaders_;
    int target_, plane_ = 0;
};

void test_dissolving(Graphics& graphics, Quality quality) {
    struct Fire { const char* name; int kind; };
    constexpr Fire kFires[] = {{"a bowl", kOnBowl}, {"a hearth", RoomFire::kHearth}, {"a stove", RoomFire::kStove}, {"a candle", RoomFire::kCandle}};
    Fireplace place(graphics, quality);
    for (const Fire& fire : kFires) {
        const std::vector<uint8_t> whole = place.burn(fire.kind, 0), half = place.burn(fire.kind, 0.5f), none = place.burn(fire.kind, 1);
        int bright = 0, off = 0, left = 0;
        for (size_t i = 0; i < whole.size(); i++) {
            if (i % 4 == 3) continue;
            bright += whole[i] > kWall + 60;
            off += std::abs(2 * half[i] - whole[i] - kWall) > 4;
            left += std::abs(none[i] - kWall) > 1;
        }
        const std::string where = std::string(" of ") + fire.name + " in quality " + std::to_string(static_cast<int>(quality) + 1);
        check(bright > 20, "the fire" + where + " shines: " + std::to_string(bright));
        check_same(off, 0, "colours that are not halfway between the wall and the fire" + where + " while it goes");
        check_same(left, 0, "colours that stay when the fire" + where + " has gone");
    }
}

}  // namespace

int main() {
    if (!test::open_context(64, 64, false)) return 1;
    {
        Graphics graphics;
        std::string error;
        if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
        for (int quality = 0; quality < kQualities; quality++) test_dissolving(graphics, static_cast<Quality>(quality));
        graphics.stop();
    }
    test::close_context();
    return result();
}
