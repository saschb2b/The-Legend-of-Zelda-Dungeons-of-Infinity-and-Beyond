#include "app/hdr_picture.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/log.h"
#include "core/stopwatch.h"
#include "draw/shader.h"
#include "system/platform.h"

namespace beyond {

namespace {

constexpr const char* kVertexShader = R"(
attribute vec2 in_Position;
uniform float Turn;     // -1 for a picture whose upper row comes first
varying highp vec2 place;
void main() {
    gl_Position = vec4(in_Position, 0.0, 1.0);
    place = vec2(in_Position.x, in_Position.y * Turn) * 0.5 + 0.5;
}
)";

// The curve of ordinary programs is a power of 2.2. That of the display is PQ, with the numbers of ITU-R BT.2100.
constexpr const char* kFragmentShader = R"(
precision highp float;
varying highp vec2 place;
uniform sampler2D picture;
uniform vec4 Rows[3];   // what makes red, green and blue those of ITU-R BT.2020
uniform vec4 Bend;      // how bright white is, from where on brighter light is bent, and how much more there is room for. All in ten thousand candelas
void main() {
    vec3 seen = texture2D(picture, place).rgb;
    seen = vec3(seen.r > 0.0 ? min(seen.r, 4.0) : 0.0, seen.g > 0.0 ? min(seen.g, 4.0) : 0.0, seen.b > 0.0 ? min(seen.b, 4.0) : 0.0);  // also what is no number
    vec3 light = pow(seen, vec3(2.2)) * Bend.x;
    float most = max(light.r, max(light.g, light.b));
    if (most > Bend.y) light *= (Bend.y + Bend.z * (1.0 - exp((Bend.y - most) / Bend.z))) / most;  // all three by as much, so that it keeps its colour
    vec3 wide = clamp(vec3(dot(light, Rows[0].rgb), dot(light, Rows[1].rgb), dot(light, Rows[2].rgb)), 0.0, 1.0);
    vec3 power = pow(wide, vec3(0.1593017578125));
    gl_FragColor = vec4(pow((0.8359375 + 18.8515625 * power) / (1.0 + 18.6875 * power), vec3(78.84375)), 1.0);
}
)";

constexpr float kMostOfAll = 10000;  // candelas that PQ knows

}  // namespace

// Only Steam's compositor tells of its display so far, and its programs have this name in their environment.
void HdrPicture::start(const OpenGL& gl, Window& window) {
    gl_ = &gl;
    window_ = &window;
    can_be_ = window.hdr.may_come = !environment("GAMESCOPE_WAYLAND_DISPLAY").empty() && !window.takes_copies();
}

void HdrPicture::stop() {
    if (!gl_) return;
    way_.close();
    if (framebuffer_) gl_->DeleteFramebuffers(1, &framebuffer_);
    if (target_) gl_->DeleteFramebuffers(1, &target_);
    if (texture_) gl_->DeleteTextures(1, &texture_);
    if (corners_) gl_->DeleteBuffers(1, &corners_);
    if (program_) gl_->DeleteProgram(program_);
    *this = {};
}

void HdrPicture::pretend(const HdrDisplay& display) {
    pretended_ = display;
    pretends_ = window_->hdr.may_come = true;
    next_look_ = 0;
    follow();
}

void HdrPicture::follow() {
    constexpr double kEvery = 1;  // seconds
    constexpr float kLeast = 80, kMost = 500;  // candelas, whatever stands in the player's settings
    HdrChoice& choice = window_->hdr;
    const bool chosen = choice.wanted != chosen_.wanted || choice.white != chosen_.white;
    chosen_ = choice;
    if (!can_be_ && !pretends_) return;
    const double now = Stopwatch::now();
    if (now < next_look_ && !chosen) return;
    next_look_ = now + kEvery;
    const HdrDisplay before = std::exchange(display_, pretends_ ? pretended_ : look_at_hdr_display(window_->handle()));
    if (choice.white > 0) display_.white = std::clamp(choice.white, kLeast, kMost);
    if (!display_.on) {
        gave_up_ = false;
        if (is_on_) log_line("The display shows no HDR any more");
        is_on_ = false;
    } else if (!choice.wanted) {
        if (is_on_) log_line("The player wants no HDR");
        is_on_ = false;
    } else if (!is_on_ && !gave_up_) {
        open();
    } else if (is_on_ && display_ != before) {
        announce();
    }
    choice.state = !display_.on || gave_up_ ? HdrChoice::kNowhere : is_on_ ? HdrChoice::kShown : HdrChoice::kPossible;
}

void HdrPicture::open() {
    if (pretends_) {
        is_on_ = make_programs();
        return;
    }
    const double begun = Stopwatch::now();
    std::string reason = "OpenGL cannot translate the shader for it";
    if (!make_programs() || (!way_.is_open() && !way_.open(window_->handle(), false, reason))) return close(reason);
    begin();
    if (gl_->CheckFramebufferStatus(gl::kFramebuffer) != gl::kFramebufferComplete) return close("OpenGL cannot draw with colours brighter than white");
    is_on_ = true;
    log_line("The display shows HDR: %s, ready after %.0f ms", way_.description().c_str(), (Stopwatch::now() - begun) * 1000);
    announce();
}

void HdrPicture::close(const std::string& why) {
    log_line("The display has HDR, but the picture goes there without it: %s", why.c_str());
    is_on_ = false;
    gave_up_ = true;
    window_->hdr.state = HdrChoice::kNowhere;
}

void HdrPicture::leave() {
    if (!is_on_ && way_.is_open()) way_.close();
}

bool HdrPicture::make_programs() {
    if (program_) return true;
    program_ = make_program(*gl_, "of HDR", kVertexShader, kFragmentShader);
    if (!program_) return false;
    turn_place_ = gl_->GetUniformLocation(program_, "Turn");
    rows_place_ = gl_->GetUniformLocation(program_, "Rows");
    bend_place_ = gl_->GetUniformLocation(program_, "Bend");
    constexpr float kCorners[] = {-1, -1, 1, -1, -1, 1, 1, 1};
    gl_->GenBuffers(1, &corners_);
    gl_->BindBuffer(gl::kArrayBuffer, corners_);
    gl_->BufferData(gl::kArrayBuffer, sizeof kCorners, kCorners, gl::kStaticDraw);
    gl_->BindBuffer(gl::kArrayBuffer, 0);
    gl_->GenTextures(1, &texture_);
    gl_->GenFramebuffers(1, &framebuffer_);
    gl_->GenFramebuffers(1, &target_);
    return true;
}

// Candelas of the brightest light, above white also where the display does not know it.
float HdrPicture::brightest() const { return std::max(std::min(display_.white * kBrightest, display_.brightest), display_.white * 1.02f); }

// Says how bright the picture really becomes, and what the display said of itself. One that cannot do all of that fits it in by itself, and this tells it
// how much there is to fit in.
void HdrPicture::announce() {
    // Bright rooms and pages of parchment are far below white in the middle. Only lightning makes all of the picture bright, for a moment.
    constexpr float kMean = 1.5f;  // times white
    const float white = display_.white, most = brightest();
    vulkan::HdrMetadata metadata;
    metadata.red = {display_.red.x, display_.red.y};
    metadata.green = {display_.green.x, display_.green.y};
    metadata.blue = {display_.blue.x, display_.blue.y};
    metadata.white = {display_.neutral.x, display_.neutral.y};
    metadata.brightest = metadata.brightest_content = most;
    metadata.brightest_mean = std::min(white * kMean, most);
    if (way_.is_open()) way_.announce(metadata);
    const auto number = [](float value) { return static_cast<double>(value); };
    log_line("HDR: white has %.0f candelas, the brightest light %.0f. The display can do %.0f, and %.0f all over%s", number(white), number(most), number(display_.brightest),
             number(display_.whole), display_.measured ? "" : ", as far as anybody knows");
}

// Gives the canvas the size of the window.
void HdrPicture::resize() {
    if (width_ == window_->whole_width() && height_ == window_->whole_height()) return;
    width_ = window_->whole_width();
    height_ = window_->whole_height();
    gl_->ActiveTexture(gl::kTexture0);
    gl_->BindTexture(gl::kTexture2D, texture_);
    gl_->TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgbaHalfFloats), width_, height_, 0, gl::kRgba, gl::kHalfFloat, nullptr);
    for (const uint32_t filter : {gl::kMinFilter, gl::kMagFilter}) gl_->TexParameteri(gl::kTexture2D, filter, gl::kNearest);
    for (const uint32_t wrap : {gl::kWrapS, gl::kWrapT}) gl_->TexParameteri(gl::kTexture2D, wrap, gl::kClampToEdge);
}

uint32_t HdrPicture::begin() {
    resize();
    gl_->BindFramebuffer(gl::kFramebuffer, framebuffer_);
    gl_->FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, texture_, 0);
    return framebuffer_;
}

// Into the framebuffer that is bound.
void HdrPicture::draw_light(int width, int height, bool upside_down) {
    gl_->Viewport(0, 0, width, height);
    for (const uint32_t state : {gl::kBlend, gl::kScissorTest, gl::kCullFace, gl::kDepthTest, gl::kStencilTest, gl::kDither}) gl_->Disable(state);
    gl_->ColorMask(1, 1, 1, 1);
    gl_->UseProgram(program_);
    const float turn = upside_down ? -1.0f : 1.0f;
    gl_->Uniform1fv(turn_place_, 1, &turn);
    const ColourChange change = ordinary_colours(display_);
    float rows[12] = {};
    for (int i = 0; i < 9; i++) rows[i / 3 * 4 + i % 3] = change.rows[i];
    gl_->Uniform4fv(rows_place_, 3, rows);
    // Nothing is brighter than what was announced, and that is reached softly.
    constexpr float kStraight = 0.7f;
    const float most = brightest(), from = std::max(display_.white, most * kStraight);
    const float bend[4] = {display_.white / kMostOfAll, from / kMostOfAll, (most - from) / kMostOfAll, 0};
    gl_->Uniform4fv(bend_place_, 1, bend);
    gl_->ActiveTexture(gl::kTexture0);
    gl_->BindTexture(gl::kTexture2D, texture_);
    gl_->BindBuffer(gl::kArrayBuffer, corners_);
    gl_->EnableVertexAttribArray(0);
    gl_->VertexAttribPointer(0, 2, gl::kFloat, 0, 0, nullptr);
    constexpr uint32_t kTriangleStrip = 5;
    gl_->DrawArrays(kTriangleStrip, 0, 4);
    gl_->BindBuffer(gl::kArrayBuffer, 0);
}

bool HdrPicture::show() {
    if (pretends_) return false;
    const uint32_t picture = way_.begin();
    if (picture) {
        gl_->BindFramebuffer(gl::kFramebuffer, target_);
        gl_->FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, picture, 0);
        draw_light(way_.width(), way_.height(), true);
        if (way_.show()) return true;
    }
    close(way_.reason());
    return false;
}

WidePixels HdrPicture::read_light() {
    WidePixels pixels{width_, height_, {}};
    uint32_t texture = 0;
    gl_->GenTextures(1, &texture);
    gl_->ActiveTexture(gl::kTexture0);
    gl_->BindTexture(gl::kTexture2D, texture);
    gl_->TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgbaHalfFloats), width_, height_, 0, gl::kRgba, gl::kHalfFloat, nullptr);
    gl_->BindFramebuffer(gl::kFramebuffer, target_);
    gl_->FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, texture, 0);
    draw_light(width_, height_, true);
    const size_t count = static_cast<size_t>(width_) * static_cast<size_t>(height_);
    std::vector<float> numbers(4 * count);
    gl_->ReadPixels(0, 0, width_, height_, gl::kRgba, gl::kFloat, numbers.data());
    pixels.rgb.reserve(3 * count);
    for (size_t i = 0; i < numbers.size(); i++) {
        if (i % 4 < 3) pixels.rgb.push_back(static_cast<uint16_t>(std::lround(std::clamp(numbers[i], 0.0f, 1.0f) * 65535)));
    }
    gl_->DeleteTextures(1, &texture);
    gl_->BindFramebuffer(gl::kFramebuffer, framebuffer_);
    return pixels;
}

int HdrPicture::count_wrong() const {
    constexpr float kMost = 60000, kOpaque = 1.004f;  // Adding with 16 bits can end one step above 1.
    std::vector<float> numbers(4 * static_cast<size_t>(width_) * static_cast<size_t>(height_));
    gl_->BindFramebuffer(gl::kFramebuffer, framebuffer_);
    gl_->ReadPixels(0, 0, width_, height_, gl::kRgba, gl::kFloat, numbers.data());
    int wrong = 0;
    for (size_t i = 0; i < numbers.size(); i += 4) {
        const auto is_right = [&](size_t part, float most) { return numbers[i + part] >= 0 && numbers[i + part] <= most; };  // which nothing is that is no number
        wrong += !is_right(0, kMost) || !is_right(1, kMost) || !is_right(2, kMost) || !is_right(3, kOpaque);
    }
    return wrong;
}

}  // namespace beyond
