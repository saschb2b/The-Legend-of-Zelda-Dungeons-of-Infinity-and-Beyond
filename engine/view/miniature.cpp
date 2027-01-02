#include "view/miniature.h"

#if defined(__3DS__)

#include <algorithm>
#include <cmath>
#include <utility>

#if defined(BEYOND_CTR_GRAPHICS)
#include "../platforms/3ds/accelerator.h"
#endif
#include "draw/sdl_flat.h"
#include "view/lighting.h"
#include "view/read.h"
#include "view/rooms.h"
#include "view/things.h"
#include "view/wall_pictures.h"
#include "world/world.h"

namespace beyond {

namespace {

using Light = MiniatureLight;
using Tiles = RoomTiles;

constexpr int kFlameFrames = 8, kFlameW = 16, kFlameH = 24;

void quad(Vertex* to, float left, float top, float right, float bottom, uint32_t ink, const float* u, const float* v) {
    to[0] = {left, top, ink, u[0], v[0]};
    to[1] = {right, top, ink, u[1], v[1]};
    to[2] = {right, bottom, ink, u[2], v[2]};
    to[3] = {left, bottom, ink, u[3], v[3]};
}

void picture(Graphics& graphics, int texture, float left, float top, float width, float height, uint32_t ink) {
    constexpr float u[] = {0, 1, 1, 0}, v[] = {0, 0, 1, 1};
    quad(graphics.quads(1, texture), left, top, left + width, top + height, ink, u, v);
}

int soft_spot(Graphics& graphics) {
    constexpr int kSide = 16;
    uint32_t pixels[kSide][kSide];
    for (int row = 0; row < kSide; ++row) {
        const int y = row * 2 + 1 - kSide;
        for (int column = 0; column < kSide; ++column) {
            const int x = column * 2 + 1 - kSide, light = std::max(0, 256 - x * x - y * y);
            const auto alpha = static_cast<uint32_t>(light * light / 256);
            pixels[row][column] = 0xffffffu | (alpha << 24);
        }
    }
    const int page = graphics.add_empty_texture(kSide, kSide, false);
    if (page) graphics.fill_texture(page, 0, kSide, pixels);
    return page;
}

float smoothstep(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// 8-frame upright fire atlas using the shared kBurning + kRisingFlame rules (fire_shaders.h).
int rising_flames(Graphics& graphics) {
    constexpr int kAtlasW = kFlameFrames * kFlameW;
    constexpr float kTwoPi = 6.2831853f;
    uint32_t pixels[kFlameH][kAtlasW]{};
    for (int f = 0; f < kFlameFrames; ++f) {
        const float phase = static_cast<float>(f) * (kTwoPi / static_cast<float>(kFlameFrames));
        for (int py = 0; py < kFlameH; ++py) {
            const float at_y = (20.2f - (static_cast<float>(py) + 0.5f)) / 17.0f;
            const float up = std::max(at_y, 0.0f);
            const float way = std::log(1.0f + 2.4f * up);
            const float foot = std::clamp((at_y + 0.10f) / 0.26f, 0.0f, 1.0f);
            const float above = std::max(up - 0.72f, 0.0f);
            for (int px = 0; px < kFlameW; ++px) {
                const float at_x = (static_cast<float>(px) + 0.5f - static_cast<float>(kFlameW) * 0.5f) / (static_cast<float>(kFlameW) * 0.5f) * 0.88f;
                const float n1 = 0.5f + 0.5f * std::sin(at_x * 2.1f + way * 3.8f - phase) * std::cos(way * 2.4f - phase + 0.7f);
                const float n2 = 0.5f + 0.5f * std::sin(at_x * 5.2f - way * 7.6f + phase * 2.0f + 1.1f);
                const float n3 = 0.5f + 0.5f * std::sin(at_x * 3.7f + way * 5.5f - phase * 2.0f + 2.2f);
                const float aside = up * ((n1 - 0.5f) * 0.34f + (n2 - 0.5f) * 0.16f);
                const float calm = std::sqrt(foot * (2.0f - foot)) * (1.0f - 1.00f * smoothstep(0.02f, 1.22f, up)) -
                                   above * (0.30f + 0.40f * above) - std::fabs(at_x - aside) / 0.47f;
                const float licks = 0.32f * smoothstep(0.05f, 0.85f, up) * (n3 - 0.50f) + 0.16f * smoothstep(0.10f, 0.60f, up) * (n1 - 0.52f);
                const float ix = calm + licks, iy = calm + 0.35f * licks;
                const float cool_streak = smoothstep(0.08f, 0.50f, up) * smoothstep(0.40f, 0.72f, n2);
                const float there = smoothstep(0.0f, 0.08f, ix) * (at_y >= -0.11f ? 1.0f : 0.0f);
                if (there <= 0.004f) continue;
                const float cooler = 0.16f * smoothstep(0.35f, 1.10f, up);
                const float body = std::min(1.30f * ix - cooler, 0.42f - 0.14f * cool_streak);
                const float heat = std::max(0.0f, body + std::max(std::min(ix, iy) - 0.34f - 0.52f * up - 0.10f * cool_streak, 0.0f));
                // kBurning with base colour (1.0, 0.55, 0.14)
                const auto lerp3 = [](float a, float b, float t) { return a + (b - a) * t; };
                const float t1 = smoothstep(0.03f, 0.13f, heat), t2 = smoothstep(0.16f, 0.30f, heat);
                const float t3 = smoothstep(0.24f, 0.36f, heat), t4 = smoothstep(0.50f, 0.66f, heat);
                float r = lerp3(0.71f, 1.00f, t1), g = lerp3(0.1375f, 0.3575f, t1), b = lerp3(0.0308f, 0.0574f, t1);
                r = lerp3(r, 1.00f, t2);
                g = lerp3(g, 0.5335f, t2);
                b = lerp3(b, 0.1232f, t2);
                const float gr = 1.00f, gg = 0.783f, gb = 0.323f;
                r = lerp3(r, gr, t3);
                g = lerp3(g, gg, t3);
                b = lerp3(b, gb, t3);
                r = lerp3(r, lerp3(gr, 1.0f, 0.74f), t4);
                g = lerp3(g, lerp3(gg, 1.0f, 0.74f), t4);
                b = lerp3(b, lerp3(gb, 1.0f, 0.74f), t4);
                const float boost = 1.0f + 0.36f * smoothstep(0.36f, 0.80f, heat);
                const auto byte = [](float v) { return static_cast<uint32_t>(std::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f)); };
                pixels[py][f * kFlameW + px] = byte(r * boost) | (byte(g * boost) << 8) | (byte(b * boost) << 16) | (byte(there) << 24);
            }
        }
    }
    const int page = graphics.add_empty_texture(kAtlasW, kFlameH, false);
    if (page) graphics.fill_texture(page, 0, kFlameH, pixels);
    return page;
}

}  // namespace

Miniature::Miniature(World& world, Graphics& graphics, Picture& picture, RoomModels& rooms, Things& things, TiltedCamera& camera, Lighting& lighting)
    : world_(world), graphics_(graphics), picture_(picture), rooms_(rooms), things_(things), eye_(camera), lighting_(lighting) {}

Miniature::~Miniature() { release(false); }

void Miniature::release(bool flush) {
    rooms_.clear();
    room_ = nullptr;
    if (land_) graphics_.remove_texture(std::exchange(land_, 0));
    baked_ = -1;
    passages_.clear();
    bake_state_ = 0;
    width_ = 0;
    rows_ = 0;
    strip_count_ = 0;
    strip_serial_ = -1;
    if (strip_page_) graphics_.remove_texture(std::exchange(strip_page_, 0));
    if (spot_) graphics_.remove_texture(std::exchange(spot_, 0));
    if (flame_page_) graphics_.remove_texture(std::exchange(flame_page_, 0));
    if (flush) SdlFlat::before_room(graphics_);
}

bool Miniature::begin() {
    if (world_.room.current_view != 1) return false;
    auto& globals = world_.scripts.globals();
    const Level& level = rooms_.level();
    const Camera* camera = world_.cameras.find(world_.room.views[1].camera);
    const Area port = graphics_.detail(graphics_.target()).pixels(graphics_.port());
    if (port.width != Light::kWidth || port.height != Light::kHeight || !camera || camera->width != Light::kWidth || camera->height != Light::kHeight || level.here() < 0 ||
        !things_.complete() || !world_.first(things_.camera()) || read_whole(globals.find("NovaHDView"), 0) != 1) {
        if (strip_page_) release();
        return false;
    }
    if (!strip_page_) {
        strip_page_ = graphics_.add_empty_texture(Light::kWidth, kRows, false);
        spot_ = soft_spot(graphics_);
        flame_page_ = rising_flames(graphics_);
        if (!strip_page_ || !spot_ || !flame_page_) {
            release();
            return false;
        }
    }
    if (wall_light_obj_ == -2) wall_light_obj_ = find_object(world_.game, "oWallLight");
    if (!world_.room.drawn || !rooms_.has_current_outline()) {
        if (land_) graphics_.remove_texture(std::exchange(land_, 0));
        baked_ = -1;
        passages_.clear();
        bake_state_ = 0;
        width_ = 0;
        rows_ = 0;
        rooms_.clear();
        for (Layer* layer : world_.layers.all()) {
            if (auto* tiles = world_.layers.tile_map_of(*layer)) tiles->map.clear_blocks();
        }
    }
    room_ = rooms_.outline();
    if (!room_) return false;
    eye_.aim(RoomModels::rim(*room_));
    eye_.look_at(0, 0);
    light_.aim(eye_);
#if defined(BEYOND_CTR_GRAPHICS)
    ctr::begin_room(graphics_.open_gl_framebuffer(graphics_.target()));
#endif
    things_.begin();
    left_ = camera->x;
    top_ = camera->y;
    for (int map = 0; map < Tiles::kMaps; ++map) maps_[map] = level.find_map(map);
    count_ = 0;
    flame_count_ = 0;
    drawn_ = false;
    fade_ = 0;
    margin_ = 0;
    finished_ = false;
    const bool rain = level.first(things_.intro()) != nullptr;
    if (serial_ != room_->serial || rain_ != rain) {
        serial_ = room_->serial;
        floor_ = level.floor();
    }
    if (rain || rain_) {
        // The storm and the player's flash setting come from the same clock as the full view.
        const int passed = static_cast<int>(std::clamp<int64_t>(world_.steps_taken - last_, 0, 1000));
        lighting_.look_at_sky(world_.steps_taken, passed);
        last_ = world_.steps_taken;
    }
    rain_ = rain;
    dark_ = level.is_dark(level.here()) && read_whole(globals.find("GlobalLighting"), 1);
    light_.begin(floor_, rain_, dark_, read_whole(globals.find("NovaDarkRooms"), 0), lighting_.night().flash(), room_->snows, room_->is_house);
    daylight();
    // The pair by the bomb crack have no oWallLight instances. Lighting places them on the actual rampart.
    if (rain_) {
        for (const auto& torch : lighting_.torches().all()) {
            float x, y;
            land_point(torch.x, torch.y, torch.z, x, y);
            const float heat = torch.strength;
            light_.lamp(static_cast<int>(x), static_cast<int>(y), 51, static_cast<int>(243 * heat), static_cast<int>(139 * heat), static_cast<int>(58 * heat));
            if (count_ < glows_.size()) glows_[count_++] = {x, y - 3, 25, 0xff123e8au};
            if (flame_count_ < flames_.size()) flames_[flame_count_++] = {x, y, 15 * heat, torch.own & 7};
        }
    }
    lights(level.here());
    if (level.next() >= 0) lights(level.next());
    if (Instance* hero = level.first(things_.link()); hero && !dark_) {
        const float x = hero->x - left_, foot = hero->y - top_;
        const float y = down(foot, standing(x, foot, things_.is_on_lower(*hero))) - 5;
        if (rain_) {
            light_.lamp(static_cast<int>(x), static_cast<int>(y), 70, 141, 98, 36);
            if (count_ < glows_.size()) glows_[count_++] = {x, y, 38, 0xff061534u};
        } else light_.lamp(static_cast<int>(x), static_cast<int>(y), 37, 22, 20, 16);
    }
    if (dark_) lamp(globals.find("LinkLight_Pos"), globals.find("LinkLight_RGB"), 0, true);
    return true;
}

void Miniature::lights(int room) {
    const auto member = [&](const Value* owner, const char* name) { return read_member(owner, world_.memory.names.number(name)); };
    const Value* data = read_item(member(world_.scripts.globals().find("Level"), "Rooms"), room);
    const Value *at = member(data, "Lights_Pos"), *colour = member(data, "Lights_RGB");
    const int last = std::min(47, read_whole(member(data, "Lights_LastIndex"), -1));
    for (int i = 0; i <= last; ++i) lamp(at, colour, i * 3, false);
}

void Miniature::lamp(const Value* at, const Value* colour, int first, bool carried) {
    const auto number = [first](const Value* from, int index) { return static_cast<float>(read_number(read_item(from, first + index), 0)); };
    const float r = number(colour, 0), g = number(colour, 1), b = number(colour, 2), strength = std::max({r, g, b});
    const float width = number(at, 2);
    if (strength < 0.02f || width < 0.02f) return;
    const float at_x = number(at, 0), at_y = number(at, 1);
    float x = at_x - left_, y = down(at_y - top_, carried ? standing(x, at_y - top_, false) : 0);
    Vector flame;
    const bool torch = !carried && width > 1.2f && rooms_.find_flames(*room_, at_x, at_y, flame);
    if (torch) {
        land_point(flame.x, flame.y, flame.z + 3.0, x, y);
    }
    const float reach = std::min(128.0f, width * (dark_ ? 41 : 30));
    if (x + reach < -Light::kPad || x - reach >= Light::kWidth + Light::kPad || y + reach < 0 || y - reach >= Light::kHeight) return;
    const bool warm = carried || torch || (strength - std::min({r, g, b}) < 0.1f && width > 1.2f);
    const float power = carried ? (dark_ ? 235.0f : 170.0f) : dark_ ? 280.0f : (torch ? 154.0f : 152.0f);
    const auto scale = [power](float value) { return static_cast<int>(std::clamp(power * value, 0.0f, 320.0f)); };
    light_.lamp(static_cast<int>(x), static_cast<int>(y), static_cast<int>(reach), scale(r), scale(g * (warm ? 0.72f : 1)), scale(b * (warm ? 0.34f : 1)));
    if (!carried && warm) {
        const int side_push = x < 96.0f ? 12 : x > 160.0f ? -12 : 0;
        light_.lamp(static_cast<int>(x) + side_push, static_cast<int>(y) + 18, 48, 72, 42, 12);
    }
    if (count_ < glows_.size()) {
        const auto channel = [carried, torch](float value) {
            return static_cast<uint32_t>(std::clamp(value * (carried ? 43.0f : torch ? 132.0f : 138.0f), 0.0f, 146.0f));
        };
        const uint32_t ink = channel(r) | (channel(g * (warm ? 0.52f : 1)) << 8) | (channel(b * (warm ? 0.14f : 1)) << 16);
        glows_[count_++] = {x, y, std::min(torch ? 24.0f : 25.0f, reach * 0.44f), ink | 0xff000000u};
    }
}

float Miniature::down(float y, float height) const {
    return static_cast<float>(eye_.project(128, y, height).y);
}

float Miniature::standing(float x, float y, bool low) const {
    const Relief& relief = room_->relief;
    if (!relief.walls) return low && !room_->place.is_outdoors ? kLowerFloor : 0;
    return static_cast<float>(relief.height_at(left_ + x, top_ + y, low));
}

// Let the original Draw event run once. As on the other surfaces, keep its opening fade and light the storm in the view.
void Miniature::curtain(Layer& layer, const Element& element) {
    inside_ = true;
    graphics_.begin_recording();
    picture_.draw_element(layer, element);
    graphics_.end_recording();
    inside_ = false;
    const auto alpha = static_cast<uint32_t>(std::clamp(read_number(element.instance->find(world_.memory.names.number("DarkScreenAlpha")), 0), 0.0, 1.0) * 255);
    fade_ = static_cast<int>(alpha);
    if (!alpha) return;
    const auto plain = graphics_.plain();
    const float u[] = {plain.u, plain.u, plain.u, plain.u}, v[] = {plain.v, plain.v, plain.v, plain.v};
    quad(graphics_.quads(1, plain.texture), left_, top_, left_ + Light::kWidth, top_ + Light::kHeight, alpha << 24, u, v);
}

void Miniature::spot(float x, float y, float width, float height, uint32_t ink) {
    picture(graphics_, spot_, x - width / 2, y - height / 2, width, height, ink);
}

void Miniature::draw_flame(float sx, float sy, float tall, int frame_idx, float scale_x, float scale_y, uint32_t tint) {
    if (!flame_page_) return;
    const int f = ((frame_idx % kFlameFrames) + kFlameFrames) % kFlameFrames;
    const float u0 = static_cast<float>(f) / static_cast<float>(kFlameFrames);
    const float u1 = static_cast<float>(f + 1) / static_cast<float>(kFlameFrames);
    const float u[] = {u0, u1, u1, u0}, v[] = {0.0f, 0.0f, 1.0f, 1.0f};
    const float h = tall * scale_y;
    const float w = tall * (static_cast<float>(kFlameW) / static_cast<float>(kFlameH)) * 0.96f * scale_x;
    // Foot sits at py = 20.2 / 24 = 0.842 of the sprite height.
    const float top = sy - h * 0.84f;
    quad(graphics_.quads(1, flame_page_), sx - w * 0.5f, top, sx + w * 0.5f, top + h, tint, u, v);
}

void Miniature::finish() {
    if (finished_) return;
    finished_ = true;
    const auto saved = graphics_.settings();
    graphics_.set_view(0, 0, Light::kWidth, Light::kHeight, graphics_.port());
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_blending(false);
    light_.edges();
    const int target = graphics_.target();
    const Area port = graphics_.detail(target).pixels(graphics_.port());
    const auto draw_all_flames = [&]() {
        if (!flame_count_ || !flame_page_) return;
        const int step = static_cast<int>((world_.steps_taken / 4) & 63);
        graphics_.set_blending(true);
        graphics_.set_blend_mode(0);
        graphics_.set_filter(true);
        for (size_t i = 0; i < flame_count_; ++i) {
            const FlameSpot& f = flames_[i];
            const float w_scale = light_.width_at(f.y);
            const float sx = 128.0f + (f.pre_x - 128.0f) * w_scale;
            if (sx < -12.0f || sx > static_cast<float>(Light::kWidth) + 12.0f) continue;
            draw_flame(sx, f.y, f.tall, step + f.seed, w_scale, 1.0f, 0xffffffffu);
        }
    };
#if defined(BEYOND_CTR_GRAPHICS)
    graphics_.submit();
    ctr::Lens lens{port.x, port.y, light_.scale, light_.step, light_.light};
    lens.margin = margin_;
    lens.left_lights = light_.wings[0];
    lens.right_lights = light_.wings[1];
    for (int y = 0; y < Light::kHeight; ++y) lens.haze[y] = haze(y);
    if (openings_) {
        int top = Light::kHeight, bottom = 0;
        for (size_t i = 0; i < openings_; ++i) {
            if (beams_[i].far_y <= beams_[i].sill) continue;
            top = std::min(top, std::max(0, beams_[i].sill - 10));
            bottom = std::max(bottom, std::min(Light::kHeight, beams_[i].far_y + 1));
        }
        if (bottom > top) {
            lens.serial = serial_;
            lens.camera_x = left_;
            lens.camera_y = top_;
            lens.window_top = top;
            lens.window_bottom = bottom;
            lens.owner = this;
            lens.windows = [](const void* frame, int y, uint32_t* line) { static_cast<const Miniature*>(frame)->windows(y, line, true); };
        }
    }
    if (ctr::project_room(lens)) {
        draw_all_flames();
        graphics_.set_blending(true);
        graphics_.set_blend_mode(1);
        graphics_.set_filter(true);
        for (size_t i = 0; i < count_; ++i) {
            const Glow& glow = glows_[i];
            const float size = glow.radius * 2;
            spot(128 + (glow.x - 128) * light_.width_at(glow.y), glow.y, size, size, glow.ink);
        }
        graphics_.set_settings(saved);
        return;
    }
#endif
    // SDL already holds the room in system memory. Light sixteen physical rows at a time.
    // Send the previous strip before refilling its texture.
    const int margin = std::clamp(margin_, 0, Light::kPad);
    const int read_width = Light::kWidth + 2 * margin;
    for (int first = 0; first < Light::kHeight; first += kRows) {
        graphics_.submit();
        graphics_.read_sent(target, {port.x - margin, port.y + first, read_width, kRows}, reinterpret_cast<uint8_t*>(strip_));
        for (int row = 0; row < kRows; ++row) {
            uint32_t* src = reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(strip_) + static_cast<size_t>(row * read_width) * sizeof(uint32_t));
            uint32_t* out = out_strip_[row];
            light_.illuminate(first + row, src, margin);
            light_.project(first + row, src, margin, out);
            shine(first + row, out);
        }
        graphics_.fill_texture(strip_page_, 0, kRows, out_strip_);
        picture(graphics_, strip_page_, 0, static_cast<float>(first), Light::kWidth, kRows, 0xffffffffu);
    }
    draw_all_flames();
    graphics_.set_settings(saved);
}

bool Miniature::take(Layer& layer, const Element& element) {
    if (inside_) return false;
    if (rain_ && element.kind == Element::kInstance && element.instance->object == things_.intro()) {
        curtain(layer, element);
        return true;
    }
    if (finished_) return false;
    if (element.kind == Element::kTileMap) {
        TileMapThing& map = *element.tile_map;
        if (map.tile_width != kTile || map.tile_height != kTile) return false;
        int which = 0;
        while (which < Tiles::kMaps && maps_[which] != &map) ++which;
        if (which == Tiles::kMaps && layer.name != "Tiles_Pit") return false;
        if (!drawn_) {
            background();
            drawn_ = true;
        }
        return true;
    }
    if (element.kind != Element::kInstance) return false;
    Instance& instance = *element.instance;
    const ThingType& type = things_.type_of(instance);
    // The sorter calls back for each figure. Keep nested drawings by a figure together at its feet.
    if (type.kind == ThingType::kSorter || type.kind == ThingType::kSky || type.kind == ThingType::kCover) return false;
    const DrawnFor moment(world_.party, instance);
    const float x = instance.x - left_, y = instance.y - top_;
    if (x < -64 || x > 320 || y < -64 || y > 288) return false;
    // The shared rampart already shows both states. Still run the draw event for its side effects.
    const bool built = type.built && !passages_.empty() && passages_.front().id < 0;
    // Only one room fits in the fixed-eye bake. During the scroll the game already draws its neighbours.
    const bool waiting = type.kind == ThingType::kStanding && !type.hero && !type.held && !type.follows && !type.flies &&
                         (instance.x < room_->left || instance.x >= room_->right || instance.y < room_->top || instance.y >= room_->bottom) &&
                         rooms_.level().next() >= 0;
    if (waiting || built || type.kind == ThingType::kHidden || things_.is_out_of_sight(instance, layer)) {
        inside_ = true;
        graphics_.begin_recording();
        picture_.draw_element(layer, element);
        graphics_.end_recording();
        inside_ = false;
        return true;
    }
    const auto* const own = world_.layers.find(instance.lies_on);
    // Wall sconces have their 3D stone plate and iron bowls baked into Land; draw upright animated flames instead of the flat 2D wall sprite.
    if (type.kind == ThingType::kPainted && own) {
        Stand hung;
        if (things_.find_stand(instance, *own, hung) && hung.hung && hung.hung->is_light()) {
            const Things::Size sz = things_.size_of(instance);
            WallFrame frame;
            if (rooms_.find_hung(*hung.hung, instance.x - sz.left, instance.y - sz.top, frame) == room_) {
                inside_ = true;
                graphics_.begin_recording();
                picture_.draw_element(layer, element);
                graphics_.end_recording();
                inside_ = false;
                if (hung.hung->kind == WallPicture::kLit && instance.visible && instance.image_alpha > 0.05f) {
                    const float tall = static_cast<float>(WallPicture::flame_height(frame)) * 1.10f;
                    for (int n = 0; n < WallPicture::kFlames; ++n) {
                        if (!WallPicture::has_flame(frame, n) || flame_count_ >= flames_.size()) continue;
                        const Vector at = WallPicture::flame(frame, n);
                        float pre_x = 0, sy = 0;
                        land_point(at.x, at.y, at.z, pre_x, sy);
                        flames_[flame_count_++] = {pre_x, sy, tall, (instance.id * 3 + n * 5) & 7};
                    }
                }
                return true;
            }
        }
    }
    // The usual engine placement accounts for what the figure is carrying, steps, bridges and furniture.
    Stand stand;
    const bool placed = type.kind == ThingType::kStanding && own && things_.find_stand(instance, *own, stand);
    const float middle = placed ? static_cast<float>(stand.middle) - left_ : x;
    const float foot = placed ? static_cast<float>(stand.spot.foot) : instance.y;
    const float to = placed ? down(static_cast<float>(stand.spot.y) - top_, static_cast<float>(stand.spot.z)) :
                              down(y, standing(x, y, things_.is_on_lower(instance)));
    if (type.casts && type.kind == ThingType::kStanding && instance.image_alpha > 0 && x > -16 && x < 272 && y > -16 && y < 240) {
        const auto saved = graphics_.settings();
        graphics_.set_shader(-1);
        graphics_.set_blend_mode(0);
        graphics_.set_filter(true);
        // The soft end falls away from the closest flame. The dark end stays at the foot.
        float side = 5, reach = 3, nearest = 84 * 84;
        for (size_t i = 0; i < count_; ++i) {
            const float dx = x - glows_[i].x, dy = to - glows_[i].y;
            const float distance = dx * dx + dy * dy;
            if (distance >= nearest || distance < 10 * 10) continue;
            nearest = distance;
            side = std::clamp(dx * 0.18f, -7.0f, 7.0f);
            reach = std::clamp(dy * 0.11f, -4.0f, 4.0f);
        }
        spot(left_ + middle + side, top_ + to + reach, 34, 15, 0xa62c130du);
        spot(left_ + middle, top_ + to, 21, 8, 0xd0180e09u);
        graphics_.set_settings(saved);
    }
    const auto before = graphics_.matrix(Graphics::kView);
    auto view = before;
    // A card sees just the scale at its feet. Undo the sideways lean of the rows above them.
    if (type.kind == ThingType::kStanding) {
        const float scale = light_.width_at(to);
        const float lean = (128 - middle) * light_.step;
        view.at[4] += lean;
        view.at[12] -= lean * foot;
        if (placed) view.at[12] += static_cast<float>(stand.spot.aside);
        view.at[5] *= scale;
        view.at[13] -= (scale - 1) * foot;
    }
    view.at[13] += to - (foot - top_);
    graphics_.set_matrix(Graphics::kView, view);
    inside_ = true;
    picture_.draw_element(layer, element);
    inside_ = false;
    graphics_.set_matrix(Graphics::kView, before);
    return true;
}

}  // namespace beyond
#endif
