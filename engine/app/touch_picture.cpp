#include "app/touch_picture.h"

#include <algorithm>
#include <cstddef>

#include "core/png.h"
#include "draw/shader.h"

namespace beyond {

namespace {

constexpr const char* kVertexShader = R"(
attribute vec2 in_Position;
attribute vec3 in_TextureCoord;
varying vec3 place;
void main() {
    gl_Position = vec4(in_Position, 0.0, 1.0);
    place = in_TextureCoord;
}
)";

// The colours of the picture are already multiplied by their alpha, so that nothing dark or bright gets in where it is made smaller.
// Half a step towards its larger versions keeps thin lines clear.
constexpr const char* kButtons = R"(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec3 place;
uniform sampler2D picture;
void main() {
    gl_FragColor = texture2D(picture, place.xy, -0.5) * place.z;
}
)";

// A dark blue that gets a little brighter towards the thumbs, with a golden line below the game's picture and its shadow, which lies
// 10 units lower and has edges 48 units wide. `place` and `game` (left, top, right, bottom) are in units. Without light it is black.
constexpr const char* kAround = R"(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec3 place;
uniform vec4 game;
uniform float height;
uniform float light;
void main() {
    const vec3 middle = vec3(17.0, 41.0, 53.0);
    float down = place.y / height;
    vec3 colour = down < 0.65 ? mix(vec3(2.0, 9.0, 14.0), middle, down / 0.65)
                              : mix(middle, vec3(7.0, 19.0, 28.0), (down - 0.65) / 0.35);
    vec2 shadow_place = place.xy - vec2(0.0, 10.0);
    vec2 shadow = smoothstep(-24.0, 24.0, shadow_place - game.xy) * smoothstep(-24.0, 24.0, game.zw - shadow_place);
    colour = mix(colour, vec3(2.0, 11.0, 20.0), 0.7 * shadow.x * shadow.y);
    if (place.x > game.x && place.x < game.z && place.y > game.w && place.y < game.w + 1.0) colour = vec3(181.0, 142.0, 80.0);
    gl_FragColor = vec4(colour * light / 255.0, 1.0);
}
)";

}  // namespace

bool TouchPicture::start(Bytes picture, std::string& error) {
    started_ = true;
    void(BEYOND_GL_CALL * make_smaller)(uint32_t target) = nullptr;
    make_smaller = reinterpret_cast<decltype(make_smaller)>(Window::find_function("glGenerateMipmap"));
    const char* missing = make_smaller ? gl_.load(Window::find_function) : "glGenerateMipmap";
    if (missing) {
        error = std::string("OpenGL has no ") + missing;
        return false;
    }
    gl_.GenBuffers(1, &buffer_);
    around_ = make_program(gl_, "around the game", kVertexShader, kAround);
    buttons_ = make_program(gl_, "of the buttons", kVertexShader, kButtons);
    if (!around_ || !buttons_) {
        error = "OpenGL cannot translate the shaders of the buttons";
        return false;
    }
    game_place_ = gl_.GetUniformLocation(around_, "game");
    height_place_ = gl_.GetUniformLocation(around_, "height");
    light_place_ = gl_.GetUniformLocation(around_, "light");

    Pixels pixels;
    if (!read_png(picture, pixels)) {
        error = "touch/controls.png is missing or cannot be read";
        return false;
    }
    for (size_t i = 0; i < pixels.rgba.size(); i += 4) {
        const int alpha = pixels.rgba[i + 3];
        for (size_t channel = i; channel < i + 3; channel++) {
            pixels.rgba[channel] = static_cast<uint8_t>((pixels.rgba[channel] * alpha + 127) / 255);
        }
    }
    row_height_ = static_cast<float>(pixels.width) / 8 / static_cast<float>(pixels.height);
    gl_.GenTextures(1, &texture_);
    gl_.ActiveTexture(gl::kTexture0);
    gl_.BindTexture(gl::kTexture2D, texture_);
    gl_.PixelStorei(gl::kUnpackAlignment, 1);
    gl_.TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgba), pixels.width, pixels.height, 0, gl::kRgba, gl::kByte,
                   pixels.rgba.data());
    make_smaller(gl::kTexture2D);
    constexpr int kLinearInSmallerOnes = 0x2703;  // GL_LINEAR_MIPMAP_LINEAR
    gl_.TexParameteri(gl::kTexture2D, gl::kMinFilter, kLinearInSmallerOnes);
    gl_.TexParameteri(gl::kTexture2D, gl::kMagFilter, gl::kLinear);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapS, gl::kClampToEdge);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapT, gl::kClampToEdge);
    return true;
}

void TouchPicture::stop() {
    if (texture_) gl_.DeleteTextures(1, &texture_);
    if (buffer_) gl_.DeleteBuffers(1, &buffer_);
    for (const uint32_t program : {buttons_, around_}) {
        if (program) gl_.DeleteProgram(program);
    }
    *this = {};
}

// Two triangles for a rectangle of the window.
void TouchPicture::add(float x, float y, float width, float height, float u, float v, float u_width, float v_height, float opacity) {
    for (const int corner : {0, 1, 2, 2, 1, 3}) {
        const float across = static_cast<float>(corner % 2), down = static_cast<float>(corner / 2);
        corners_.push_back({2 * (x + across * width) / width_ - 1, 1 - 2 * (y + down * height) / height_, u + across * u_width,
                            v + down * v_height, opacity});
    }
}

void TouchPicture::draw_corners(uint32_t program, size_t first, size_t end) {
    if (first == end) return;
    gl_.UseProgram(program);
    gl_.DrawArrays(gl::kTriangles, static_cast<int>(first), static_cast<int>(end - first));
}

void TouchPicture::draw(TouchControls& touch, Window& window, double time, bool is_full, bool is_new) {
    if (!buttons_ || !around_) return;
    width_ = static_cast<float>(window.whole_width());
    height_ = static_cast<float>(window.whole_height());
    const float unit = window.touch_screen().density;
    corners_.clear();

    // Above, below, left and right of the game.
    const float left = static_cast<float>(window.game().x), top = static_cast<float>(window.game().y);
    const float right = left + static_cast<float>(window.width()), bottom = top + static_cast<float>(window.height());
    const float parts[4][4] = {{0, 0, width_, top}, {0, bottom, width_, height_}, {0, top, left, bottom}, {right, top, width_, bottom}};
    for (const auto& [x1, y1, x2, y2] : parts) {
        if (!is_full && x1 < x2 && y1 < y2) add(x1, y1, x2 - x1, y2 - y1, x1 / unit, y1 / unit, (x2 - x1) / unit, (y2 - y1) / unit, 1);
    }
    const size_t buttons = corners_.size();
    for (const TouchControls::Piece& piece : touch.pieces(time, is_new)) {
        const float column = static_cast<float>(piece.place % 8), row = static_cast<float>(piece.place / 8);
        if (!texture_) break;
        add(piece.x, piece.y, piece.width, piece.height, (column + piece.left) / 8, (row + piece.top) * row_height_,
            (piece.right - piece.left) / 8, (piece.bottom - piece.top) * row_height_, piece.opacity);
    }

    gl_.Viewport(0, 0, window.whole_width(), window.whole_height());
    for (const uint32_t state : {gl::kBlend, gl::kScissorTest, gl::kCullFace, gl::kDepthTest, gl::kStencilTest}) gl_.Disable(state);
    gl_.ColorMask(1, 1, 1, 1);
    gl_.BindBuffer(gl::kArrayBuffer, buffer_);
    gl_.BufferData(gl::kArrayBuffer, static_cast<ptrdiff_t>(corners_.size() * sizeof(Corner)), corners_.data(), gl::kStreamDraw);
    constexpr uint32_t kPosition = 0, kPlace = 2;  // as make_program gives them out
    gl_.EnableVertexAttribArray(kPosition);
    gl_.EnableVertexAttribArray(kPlace);
    gl_.VertexAttribPointer(kPosition, 2, gl::kFloat, 0, sizeof(Corner), nullptr);
    gl_.VertexAttribPointer(kPlace, 3, gl::kFloat, 0, sizeof(Corner), reinterpret_cast<const void*>(offsetof(Corner, u)));

    gl_.UseProgram(around_);
    const float game[4] = {left / unit, top / unit, right / unit, bottom / unit};
    // After a picture that went on behind the buttons it comes out of the dark.
    constexpr double kComes = 0.6;  // seconds
    if (touch.is_filled() || is_full) filled_ = time;
    const float part = static_cast<float>(std::clamp((time - filled_) / kComes, 0.0, 1.0));
    const float high = height_ / unit, light = touch.upright() ? part * part * (3 - 2 * part) : 0;
    gl_.Uniform4fv(game_place_, 1, game);
    gl_.Uniform1fv(height_place_, 1, &high);
    gl_.Uniform1fv(light_place_, 1, &light);
    draw_corners(around_, 0, buttons);

    gl_.Enable(gl::kBlend);
    gl_.BlendEquation(gl::kAdd);
    gl_.BlendFuncSeparate(gl::kOne, gl::kOneMinusSourceAlpha, gl::kOne, gl::kOneMinusSourceAlpha);
    gl_.ActiveTexture(gl::kTexture0);
    gl_.BindTexture(gl::kTexture2D, texture_);
    draw_corners(buttons_, buttons, corners_.size());

    gl_.Disable(gl::kBlend);
    gl_.DisableVertexAttribArray(kPosition);
    gl_.DisableVertexAttribArray(kPlace);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
}

}  // namespace beyond
