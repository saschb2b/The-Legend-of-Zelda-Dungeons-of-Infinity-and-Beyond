#include "app/first_page.h"

#include <algorithm>
#include <cmath>

#include "app/shrink.h"
#include "core/log.h"
#include "system/window.h"

namespace beyond {

// How a piece of glass looks, as in game/scripts/NovaUI.gml. All sizes are units.
struct Glass {
    float glass[4], line[4];  // colour and opacity
    float shape[4];           // cut of the corners, distance of the line from the edge, its width, reach of the shade
    float shade[4];           // opacity, how far down it falls, opacity of the weave, light along the line
    float sheen;              // light from above
};

namespace {

constexpr Glass kTrack = {{0.045f, 0.035f, 0.065f, 0.78f}, {0.85f, 0.78f, 0.90f, 0.55f}, {1.2f, 0, 0.35f, 2}, {0.45f, 0.6f, 0, 0}, 0};
constexpr Glass kGold = {{0.973f, 0.816f, 0.376f, 1}, {0, 0, 0, 0}, {0.6f, -9, 0, 0}, {0, 0, 0, 0}, 0.3f};
constexpr uint32_t kCream = 0xe0eef4, kQuiet = 0xcec6ce;  // NovaCream and NovaQuiet. The lowest byte is red
constexpr uint32_t kFire = 0x50a0ff, kSparkColour = 0x60c0ff, kNight = 0x120a06, kRain = 0xffd8c0;

// The torches in the scene, in parts of its width and height. When the picture is made anew (tools/title_pictures.py) they have to be
// looked up there.
constexpr float kTorches[][2] = {{0.6209f, 0.569f}, {0.7445f, 0.581f}, {0.8015f, 0.581f}, {0.9162f, 0.569f}};

// The ring in the name: its middle in parts of the picture, and the size of its way in parts of its width (NovaTitle_RingAt).
constexpr float kRingX = 0.5f, kRingY = 0.684f, kRingWide = 118.0f / 1600, kRingHigh = 128.0f / 1600;

constexpr float kTurn = 6.2831853f;

uint32_t with_opacity(uint32_t colour, float opacity) {
    return colour | static_cast<uint32_t>(std::clamp(opacity, 0.0f, 1.0f) * 255 + 0.5f) << 24;
}
// For light that is added: the colour itself is weaker.
uint32_t dimmed(uint32_t colour, float strength) {
    uint32_t result = 0xff000000;
    for (int shift = 0; shift < 24; shift += 8) {
        const float channel = static_cast<float>(colour >> shift & 255) * std::clamp(strength, 0.0f, 1.0f);
        result |= static_cast<uint32_t>(channel + 0.5f) << shift;
    }
    return result;
}

float wave(double seconds, double speed, double begin) { return static_cast<float>(std::sin(seconds * speed + begin)); }

// A number from 0 to 1 that looks like chance and is always the same.
float chance(int number, int which) {
    const double wild = std::sin(number * 12.9898 + which * 78.233) * 43758.5453;
    return static_cast<float>(wild - std::floor(wild));
}

Pixels make_light() {
    constexpr int kSide = 64;
    Pixels light{kSide, kSide, std::vector<uint8_t>(4 * kSide * kSide, 255)};
    for (int i = 0; i < kSide * kSide; i++) {
        const float x = (static_cast<float>(i % kSide) + 0.5f) / kSide * 2 - 1, y = (static_cast<float>(i / kSide) + 0.5f) / kSide * 2 - 1;
        const float near = std::max(0.0f, 1 - std::sqrt(x * x + y * y));
        const uint8_t value = static_cast<uint8_t>(255 * near * near * (3 - 2 * near) + 0.5f);
        std::fill_n(light.rgba.begin() + 4 * i, 3, value);
    }
    return light;
}

}  // namespace

// --- Beginning and end --------------------------------------------------------------------------------------------------------------

bool FirstPage::start(Bytes pack, std::string& error) {
    started_ = archive_.open(pack, error) && read_picture("setup/scene.png", scene_, error) && read_picture("setup/title.png", title_, error) &&
               graphics_.start(Window::find_function, error);
    if (!started_) return false;
    light_ = graphics_.add_texture(make_light());
    graphics_.suspend();
    return true;
}

void FirstPage::stop() {
    if (!started_) return;
    graphics_.resume();
    graphics_.stop();
    *this = {};
}

bool FirstPage::read_picture(const char* name, Picture& picture, std::string& error) {
    const ArchiveEntry* const entry = archive_.find(name);
    std::vector<uint8_t> file;
    if (entry && archive_.read(*entry, file, error) && read_png({file.data(), file.size()}, picture.pixels) && picture.pixels.width > 0) {
        multiply_opacity(picture.pixels);
        return true;
    }
    error = std::string(name) + " is missing or cannot be read";
    return false;
}

// Letters and glass are only needed if there is something to say, and translating shaders takes a while.
bool FirstPage::start_text() {
    std::string error;
    for (const bool vertex : {true, false}) {
        panel_texts_[vertex ? 0 : 1] = read_shader(archive_, "shd_NovaPanel", vertex);
        spark_texts_[vertex ? 0 : 1] = read_shader(archive_, "shd_NovaSpark", vertex);
    }
    if (!letters_.start(graphics_, archive_, error)) {
        log_line("beyond: the first page has no text: %s", error.c_str());
        return false;
    }
    panel_ = graphics_.add_shader("shd_NovaPanel", panel_texts_[0], panel_texts_[1]);
    spark_ = graphics_.add_shader("shd_NovaSpark", spark_texts_[0], spark_texts_[1]);
    panel_box_ = graphics_.find_uniform(panel_, "u_Box");
    panel_scale_ = graphics_.find_uniform(panel_, "u_Scale");
    panel_look_ = graphics_.find_uniform(panel_, "u_Look");
    panel_glass_ = graphics_.find_uniform(panel_, "u_Glass");
    panel_line_ = graphics_.find_uniform(panel_, "u_Line");
    panel_shape_ = graphics_.find_uniform(panel_, "u_Shape");
    panel_shade_ = graphics_.find_uniform(panel_, "u_Shade");
    return true;
}

// A texture of a picture for this size. OpenGL's filter only looks at four pixels, so a picture that is drawn much smaller would break up.
void FirstPage::fit(Picture& picture, int width, int height) {
    if (picture.texture) graphics_.remove_texture(picture.texture);
    const bool smaller = width < picture.pixels.width && height < picture.pixels.height;
    picture.texture = graphics_.add_texture(smaller ? shrink(picture.pixels, width, height) : picture.pixels);
}

// --- What moves -----------------------------------------------------------------------------------------------------------------------

void FirstPage::show(const FirstStart::Page& text) {
    text_ = text;
    shown_ = true;
    finishes_ = false;
}

// Everything goes softly to where it belongs, whatever the network does.
void FirstPage::move(double seconds) {
    const float passed = static_cast<float>(std::clamp(seconds, 0.0, 0.1));
    const auto towards = [passed](float& part, float goal, float speed) {
        part += (goal - part) * (1 - std::exp(-speed * passed));
        if (std::abs(goal - part) < 0.002f) part = goal;
    };
    if (!shown_) return;
    const float before = progress_;
    towards(progress_, finishes_ ? 1.0f : static_cast<float>(std::max(0.0, text_.progress)), finishes_ ? 9.0f : 5.0f);
    towards(spark_part_, finishes_ || !text_.stands ? 1.0f : 0.3f, 5);
    if (progress_ >= 1 && before < 1) flash_ = 1;
    flash_ = std::max(0.0f, flash_ - passed / 0.6f);
    const bool goes = finishes_ && progress_ >= 1;
    text_part_ = std::clamp(text_part_ + (goes ? -passed / 0.45f : passed / 0.25f), 0.0f, 1.0f);
}

// --- Drawing ------------------------------------------------------------------------------------------------------------------------

void FirstPage::draw(Size window, const Area& safe, double now, float darkness) {
    move(last_ < 0 ? 0 : now - last_);
    last_ = now;
    graphics_.resume();
    graphics_.set_window(window.width, window.height);
    if (window.width != window_.width || window.height != window_.height || safe.x != safe_.x || safe.y != safe_.y || safe.width != safe_.width ||
        safe.height != safe_.height) {
        window_ = window;
        safe_ = safe;
        layout_ = lay_out_page(window, safe, {scene_.pixels.width, scene_.pixels.height}, {title_.pixels.width, title_.pixels.height});
        const auto scaled = [this](int size) { return static_cast<int>(std::lround(static_cast<float>(size) * layout_.scene_scale)); };
        fit(scene_, scaled(scene_.pixels.width), scaled(scene_.pixels.height));
        fit(title_, layout_.title.width, layout_.title.height);
    }
    if (shown_ && !has_text_) has_text_ = start_text(), shown_ = has_text_;

    graphics_.set_filter(true);
    draw_scene(now);
    draw_drops(now, window);
    draw_shades(window);
    constexpr int kOne = 2, kInverseAlpha = 6;
    graphics_.set_blend_factors(kOne, kInverseAlpha, kOne, kInverseAlpha);  // its colours are multiplied with its opacity already
    const Area& title = layout_.title;
    draw_quad(title_.texture, static_cast<float>(title.x), static_cast<float>(title.y), static_cast<float>(title.x + title.width),
              static_cast<float>(title.y + title.height));
    graphics_.set_blend_mode(0);
    if (shown_) draw_text();
    graphics_.suspend();
    if (darkness > 0) draw_dark(window, darkness);
}

void FirstPage::draw_dark(Size window, float darkness) {
    graphics_.resume();
    graphics_.set_window(window.width, window.height);
    draw_quad(0, 0, 0, static_cast<float>(window.width), static_cast<float>(window.height), with_opacity(0, darkness));
    graphics_.suspend();
}

// Without a texture it is a plain colour.
void FirstPage::draw_quad(int texture, float left, float top, float right, float bottom, uint32_t colour) {
    const Graphics::Plain plain = graphics_.plain();
    const bool whole = texture != 0;
    const float u1 = whole ? 0 : plain.u, v1 = whole ? 0 : plain.v, u2 = whole ? 1 : plain.u, v2 = whole ? 1 : plain.v;
    Vertex* const corners = graphics_.quads(1, whole ? texture : plain.texture);
    corners[0] = {left, top, colour, u1, v1};
    corners[1] = {right, top, colour, u2, v1};
    corners[2] = {right, bottom, colour, u2, v2};
    corners[3] = {left, bottom, colour, u1, v2};
}

// The place, and the light of its torches on the walls.
void FirstPage::draw_scene(double now) {
    const float wide = static_cast<float>(scene_.pixels.width) * layout_.scene_scale, high = static_cast<float>(scene_.pixels.height) * layout_.scene_scale;
    graphics_.set_blending(false);
    draw_quad(scene_.texture, layout_.scene_x, layout_.scene_y, layout_.scene_x + wide, layout_.scene_y + high);
    graphics_.set_blending(true);
    graphics_.set_blend_mode(1);
    int number = 0;
    for (const auto& [across, down] : kTorches) {
        const float x = layout_.scene_x + across * wide, y = layout_.scene_y + down * high;
        const double begin = 1.7 * number++;
        const float flicker = 0.5f + 0.22f * wave(now, 5.3, begin) + 0.16f * wave(now, 8.9, 2 * begin) + 0.12f * wave(now, 14.3, 3 * begin);
        for (const auto& [reach, strength] : {std::pair{0.30f, 0.16f}, std::pair{0.055f, 0.42f}}) {
            const float size = reach * high * (0.94f + 0.12f * flicker);
            draw_quad(light_, x - size, y - size, x + size, y + size, dimmed(kFire, strength * flicker));
        }
    }
    graphics_.set_blend_mode(0);
}

// The rain is nearly over, as on the title: now and then a drop, slanted by the wind.
void FirstPage::draw_drops(double now, Size window) {
    constexpr int kDrops = 18;
    constexpr double kFall = 0.75;  // seconds from the top to the bottom
    const float wide = static_cast<float>(window.width), high = static_cast<float>(window.height);
    graphics_.set_blend_mode(1);
    for (int i = 0; i < kDrops; i++) {
        const double pause = 1.1 + 1.6 * chance(i, 1), time = now / pause + chance(i, 2);
        const int fall = static_cast<int>(std::floor(time));
        const float part = static_cast<float>((time - std::floor(time)) * pause / kFall);
        if (part > 1) continue;
        const float near = 0.5f + 0.5f * chance(i, 3), length = 0.055f * high * near, thick = std::max(1.2f, 0.0028f * high * near);
        const float slant = -0.20f, y = (part * 1.2f - 0.1f) * high, x = chance(fall % 1000 + 100 * i, 4) * 1.2f * wide + slant * y;
        const uint32_t colour = dimmed(kRain, 0.8f * near);
        Vertex* const corners = graphics_.quads(1, light_);
        corners[0] = {x - thick, y, colour, 0, 0};
        corners[1] = {x + thick, y, colour, 1, 0};
        corners[2] = {x + slant * length + thick, y + length, colour, 1, 1};
        corners[3] = {x + slant * length - thick, y + length, colour, 0, 1};
    }
    graphics_.set_blend_mode(0);
}

// It is darker where the name and the text are.
void FirstPage::draw_shades(Size window) {
    const float wide = static_cast<float>(window.width), high = static_cast<float>(window.height);
    const auto shade = [this](float x1, float y1, float x2, float y2, float upper_left, float upper_right, float lower_left, float lower_right) {
        const Graphics::Plain plain = graphics_.plain();
        Vertex* const corners = graphics_.quads(1, plain.texture);
        corners[0] = {x1, y1, with_opacity(kNight, upper_left), plain.u, plain.v};
        corners[1] = {x2, y1, with_opacity(kNight, upper_right), plain.u, plain.v};
        corners[2] = {x2, y2, with_opacity(kNight, lower_right), plain.u, plain.v};
        corners[3] = {x1, y2, with_opacity(kNight, lower_left), plain.u, plain.v};
    };
    if (layout_.beside) {
        shade(0, 0, wide * 0.30f, high, 0.62f, 0.50f, 0.62f, 0.50f);
        shade(wide * 0.30f, 0, wide * 0.68f, high, 0.50f, 0, 0.50f, 0);
        shade(0, high * 0.75f, wide, high, 0, 0, 0.45f, 0.45f);
    } else {
        shade(0, 0, wide, high * 0.45f, 0.45f, 0.45f, 0, 0);
        shade(0, high * 0.74f, wide, high * 0.90f, 0, 0, 0.45f, 0.40f);
        shade(0, high * 0.90f, wide, high, 0.45f, 0.40f, 0.70f, 0.70f);
    }
}

void FirstPage::draw_glass(const Area& box, const Glass& glass, float opacity) {
    const float left = static_cast<float>(box.x), top = static_cast<float>(box.y);
    const float right = left + static_cast<float>(box.width), bottom = top + static_cast<float>(box.height);
    constexpr float kDiamond = 5.5f;  // units
    const float unit = layout_.unit, reach = (glass.shape[3] + 1) * unit;
    const float box_values[4] = {left, top, right, bottom}, scale[2] = {1, kDiamond * unit}, look[4] = {unit, opacity, kDiamond, glass.sheen};
    graphics_.set_shader(panel_);
    graphics_.set_uniform(panel_box_, box_values, 4);
    graphics_.set_uniform(panel_scale_, scale, 2);
    graphics_.set_uniform(panel_look_, look, 4);
    graphics_.set_uniform(panel_glass_, glass.glass, 4);
    graphics_.set_uniform(panel_line_, glass.line, 4);
    graphics_.set_uniform(panel_shape_, glass.shape, 4);
    graphics_.set_uniform(panel_shade_, glass.shade, 4);
    draw_quad(0, left - reach, top - reach, right + reach, bottom + reach + glass.shade[1] * unit);
    graphics_.set_shader(-1);
}

// What happens above the bar, and below it how much of how much. If there is no room for all of it, everything moves up.
void FirstPage::draw_text() {
    const float opacity = text_part_ * text_part_ * (3 - 2 * text_part_);
    const int line_scale = layout_.line_scale, detail_scale = layout_.detail_scale;
    const std::vector<std::string> lines = letters_.lines(text_.line, layout_.column / line_scale);
    std::vector<std::string> details = letters_.lines(text_.detail, layout_.column / detail_scale);
    const size_t last = text_.detail.rfind(". ");
    if (details.size() > 1 && last != std::string::npos) {  // what the player can do gets a line of its own
        details = letters_.lines(text_.detail.substr(0, last + 1), layout_.column / detail_scale);
        details.push_back(text_.detail.substr(last + 2));
    }
    const auto height = [](size_t count, int scale) { return static_cast<int>(count) * PageLetters::kLineHeight * scale; };

    Area bar = layout_.bar;
    const int below = bar.y + bar.height + layout_.gap + height(details.size(), detail_scale);
    bar.y -= std::max(0, below - layout_.bottom);
    const auto write = [&](const std::vector<std::string>& texts, int y, int scale, uint32_t colour) {
        for (const std::string& text : texts) {
            letters_.write(graphics_, layout_.middle - letters_.width(text) * scale / 2, y, text, scale, colour, opacity);
            y += PageLetters::kLineHeight * scale;
        }
    };
    write(lines, bar.y - layout_.gap - height(lines.size(), line_scale), line_scale, kCream);
    write(details, bar.y + bar.height + layout_.gap, detail_scale, kQuiet);
    if (text_.progress < 0) return;

    draw_glass(bar, kTrack, opacity);
    const int edge = std::max(1, static_cast<int>(std::lround(layout_.unit)));
    Area full = {bar.x + edge, bar.y + edge, bar.width - 2 * edge, bar.height - 2 * edge};
    // Parts of a pixel at its end, so that it moves evenly
    const float length = static_cast<float>(full.width) * progress_;
    full.width = static_cast<int>(length);
    if (full.width > 0) draw_glass(full, kGold, opacity);
    const float rest = length - static_cast<float>(full.width);
    if (rest > 0) {
        draw_quad(0, static_cast<float>(full.x + full.width), static_cast<float>(full.y), static_cast<float>(full.x + full.width + 1),
                  static_cast<float>(full.y + full.height), with_opacity(0x60d0f8, rest * opacity));
    }
    draw_spark(last_);
}

// As the bar grows, a spark goes once around the ring in the name. The game's title begins with it.
void FirstPage::draw_spark(double now) {
    if (!graphics_.shader_works(spark_)) return;
    const float wide = static_cast<float>(layout_.title.width);
    const float x = static_cast<float>(layout_.title.x) + kRingX * wide;
    const float y = static_cast<float>(layout_.title.y) + kRingY * static_cast<float>(layout_.title.height);
    const auto light = [this](float at_x, float at_y, float size, float strength) {
        draw_quad(light_, at_x - size / 2, at_y - size / 2, at_x + size / 2, at_y + size / 2, with_opacity(kSparkColour, strength));
    };
    constexpr int kOne = 2, kInverseAlpha = 6;
    graphics_.set_blend_factors(kOne, kInverseAlpha, kOne, kInverseAlpha);
    graphics_.set_shader(spark_);
    const float turn = (0.25f - progress_) * kTurn, across = std::cos(turn) / (1 + std::sin(turn) * std::sin(turn));
    const float pulse = 1 + 0.08f * wave(now, 4.1, 0) + 0.05f * wave(now, 9.7, 1);
    if (progress_ < 1) light(x + kRingWide * wide * across, y + kRingHigh * wide * std::sin(turn) * across, 0.17f * wide * pulse, spark_part_ * text_part_);
    if (flash_ > 0) light(x, y, (0.24f + 0.24f * (1 - flash_)) * wide, flash_ * flash_);
    graphics_.set_shader(-1);
    graphics_.set_blend_mode(0);
}

}  // namespace beyond
