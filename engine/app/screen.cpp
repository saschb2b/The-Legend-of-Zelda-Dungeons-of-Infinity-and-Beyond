#include "app/screen.h"

#include <algorithm>
#include <cstddef>

#include "system/platform.h"

namespace beyond {

namespace {

// A square over the whole window. The place in the picture is turned around its middle.
constexpr const char* kVertexShader = R"(
attribute vec2 corner;
uniform mat4 turn;
varying vec2 place;
void main() {
    gl_Position = vec4(corner, 0.0, 1.0);
    place = (turn * vec4(corner, 0.0, 1.0)).xy * 0.5 + 0.5;
}
)";
constexpr const char* kFragmentShader = R"(
#ifdef GL_ES
precision mediump float;
#endif
varying vec2 place;
uniform sampler2D picture;
void main() {
    gl_FragColor = vec4(texture2D(picture, place).rgb, 1.0);
}
)";

}  // namespace

bool Screen::start(Window& window, std::string& error) {
    window_ = &window;
    if (const char* missing = gl_.load(Window::find_function)) {
        error = std::string("OpenGL has no ") + missing;
        return false;
    }
    void* copy = Window::find_function("glCopyTexSubImage2D");
    copy_ = reinterpret_cast<decltype(copy_)>(copy);
    finish_ = reinterpret_cast<decltype(finish_)>(Window::find_function("glFinish"));
    int framebuffer = 0;
    gl_.GetIntegerv(gl::kFramebufferBinding, &framebuffer);
    window_framebuffer_ = static_cast<uint32_t>(framebuffer);

    program_ = gl_.CreateProgram();
    for (const bool vertex : {true, false}) {
        const uint32_t shader = gl_.CreateShader(vertex ? gl::kVertexShader : gl::kFragmentShader);
        gl_.ShaderSource(shader, 1, vertex ? &kVertexShader : &kFragmentShader, nullptr);
        gl_.CompileShader(shader);
        gl_.AttachShader(program_, shader);
        gl_.DeleteShader(shader);
    }
    gl_.BindAttribLocation(program_, 0, "corner");
    gl_.LinkProgram(program_);
    int linked = 0;
    gl_.GetProgramiv(program_, gl::kLinkStatus, &linked);
    if (!linked || !copy_) {
        char text[500] = "";
        gl_.GetProgramInfoLog(program_, sizeof text, nullptr, text);
        error = std::string("OpenGL cannot translate a shader: ") + text;
        return false;
    }
    turn_place_ = gl_.GetUniformLocation(program_, "turn");
    constexpr float kCorners[] = {-1, -1, 1, -1, -1, 1, 1, 1};
    gl_.GenBuffers(1, &corners_);
    gl_.BindBuffer(gl::kArrayBuffer, corners_);
    gl_.BufferData(gl::kArrayBuffer, sizeof kCorners, kCorners, gl::kStaticDraw);
    gl_.BindBuffer(gl::kArrayBuffer, 0);

    gl_.GenTextures(1, &texture_);
    if (window.takes_copies()) {
        turned_ = true;
        gl_.GenFramebuffers(1, &framebuffer_);
        begin();
        if (gl_.CheckFramebufferStatus(gl::kFramebuffer) != gl::kFramebufferComplete) {
            error = "OpenGL cannot draw into a texture of the window's size";
            return false;
        }
    }
    return true;
}

void Screen::stop() {
    if (!program_) return;
    gl_.BindFramebuffer(gl::kFramebuffer, window_framebuffer_);
    if (framebuffer_) gl_.DeleteFramebuffers(1, &framebuffer_);
    gl_.DeleteTextures(1, &texture_);
    gl_.DeleteBuffers(1, &corners_);
    gl_.DeleteProgram(program_);
    *this = {};
}

std::string Screen::text(uint32_t what) const {
    const GlText letters = gl_.GetString(what);
    return letters ? reinterpret_cast<const char*>(letters) : "";
}

std::string Screen::chip() const {
    const std::string hidden = hidden_chip_name();
    return hidden.empty() ? text(gl::kRenderer) : hidden;
}

// Gives the texture the size of the picture.
void Screen::resize() {
    if (width_ == window_->whole_width() && height_ == window_->whole_height()) return;
    width_ = window_->whole_width();
    height_ = window_->whole_height();
    // Every device can draw into a texture with alpha. But OpenGL ES does not copy a window into one that has more colours than
    // the window itself, and that usually has no alpha.
    constexpr uint32_t kRgb = 0x1907;
    const uint32_t format = turned_ ? gl::kRgba : kRgb;
    gl_.ActiveTexture(gl::kTexture0);
    gl_.BindTexture(gl::kTexture2D, texture_);
    gl_.TexImage2D(gl::kTexture2D, 0, static_cast<int>(format), width_, height_, 0, format, gl::kByte, nullptr);
    gl_.TexParameteri(gl::kTexture2D, gl::kMinFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kMagFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapS, gl::kClampToEdge);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapT, gl::kClampToEdge);
    kept_ = false;
}

void Screen::begin() {
    if (!turned_) {
        gl_.BindFramebuffer(gl::kFramebuffer, window_framebuffer_);
        return;
    }
    resize();
    gl_.BindFramebuffer(gl::kFramebuffer, framebuffer_);
    gl_.FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, texture_, 0);
}

Pixels Screen::read() {
    Pixels pixels{window_->whole_width(), window_->whole_height(), {}};
    const size_t row = 4 * static_cast<size_t>(pixels.width), rows = static_cast<size_t>(pixels.height);
    pixels.rgba.resize(row * rows);
    gl_.BindFramebuffer(gl::kFramebuffer, turned_ ? framebuffer_ : window_framebuffer_);
    gl_.PixelStorei(gl::kPackAlignment, 1);
    gl_.ReadPixels(0, 0, pixels.width, pixels.height, gl::kRgba, gl::kByte, pixels.rgba.data());
    // OpenGL begins at the bottom. The display does not know transparency.
    for (size_t y = 0; y < rows / 2; y++) {
        const auto upper = pixels.rgba.begin() + static_cast<std::ptrdiff_t>(y * row);
        std::swap_ranges(upper, upper + static_cast<std::ptrdiff_t>(row), pixels.rgba.end() - static_cast<std::ptrdiff_t>((y + 1) * row));
    }
    for (size_t i = 3; i < pixels.rgba.size(); i += 4) pixels.rgba[i] = 255;
    return pixels;
}

// Draws the texture over the whole window.
void Screen::paint() {
    gl_.BindFramebuffer(gl::kFramebuffer, window_framebuffer_);
    gl_.Viewport(0, 0, window_->pixel_width(), window_->pixel_height());
    for (const uint32_t state : {gl::kBlend, gl::kScissorTest, gl::kCullFace, gl::kDepthTest, gl::kStencilTest}) gl_.Disable(state);
    gl_.ColorMask(1, 1, 1, 1);
    gl_.UseProgram(program_);
    // Where a corner of the window finds its colour: turning the picture clockwise means to look the other way round.
    const int turn = window_->turn();
    const float cosine = turn == 0 ? 1.0f : turn == 180 ? -1.0f : 0.0f, sine = turn == 90 ? 1.0f : turn == 270 ? -1.0f : 0.0f;
    const float matrix[16] = {cosine, sine, 0, 0, -sine, cosine, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    gl_.UniformMatrix4fv(turn_place_, 1, 0, matrix);
    gl_.ActiveTexture(gl::kTexture0);
    gl_.BindTexture(gl::kTexture2D, texture_);
    gl_.BindBuffer(gl::kArrayBuffer, corners_);
    gl_.EnableVertexAttribArray(0);
    gl_.VertexAttribPointer(0, 2, gl::kFloat, 0, 0, nullptr);
    constexpr uint32_t kTriangleStrip = 5;
    gl_.DrawArrays(kTriangleStrip, 0, 4);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
}

void Screen::show(bool keep) {
    kept_ = keep || turned_;
    if (turned_) {
        paint();
    } else if (keep) {
        resize();
        kept_ = true;
        gl_.BindFramebuffer(gl::kFramebuffer, window_framebuffer_);
        gl_.ActiveTexture(gl::kTexture0);
        gl_.BindTexture(gl::kTexture2D, texture_);
        copy_(gl::kTexture2D, 0, 0, 0, 0, 0, width_, height_);
    }
    window_->swap();
}

bool Screen::show_again() {
    if (!kept_ || width_ != window_->whole_width() || height_ != window_->whole_height()) return false;
    paint();
    window_->swap();
    return true;
}

void Screen::wait() {
    if (finish_) finish_();
}

}  // namespace beyond
