#include "view/camera.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/relief.h"

namespace beyond {

namespace {
constexpr double kNearest = 100;  // to what is still told apart

Matrix matrix_of(const double (&numbers)[16]) {
    Matrix matrix;
    for (int i = 0; i < 16; i++) matrix.at[i] = static_cast<float>(numbers[i]);
    return matrix;
}
}  // namespace

void TiltedCamera::aim(double rim) {
    const Sides more = std::exchange(more_, Sides());
    x += more.left;
    y += more.top;
    width_ = kWidth;
    height_ = kHeight;
    off_x_ = off_y_ = north_ = west_ = east_ = 0;
    south_ = kHeight;
    const double high = kWallHeight * rim, half_width = width_ / 2, half_height = height_ / 2;
    const double top = -half_height * cosine_ - high * sine_, bottom = half_height * cosine_;
    const double far = away_ + half_height * sine_ - high * cosine_, near = away_ - half_height * sine_;
    rim_ = rim;
    down_ = (far + near) / (bottom - top);
    shift_ = top + far / down_;
    across_ = (far + (near - far) * 0.3) / half_width;
    upright_ = across_ * half_width / (down_ * half_height);
    widen(more);
}

void TiltedCamera::take(const Shot& shot) {
    constexpr double kDegree = 3.14159265358979323846 / 180;
    more_ = Sides();
    off_x_ = west_ = east_ = 0;
    low_ = 1;
    width_ = shot.width;
    height_ = shot.height;
    off_y_ = -2 * shot.up / height_;
    cosine_ = std::cos(shot.tilt * kDegree);
    sine_ = std::sin(shot.tilt * kDegree);
    x = shot.x - width_ / 2;
    y = shot.y + shot.up - height_ / 2;
    north_ = shot.north - y;
    south_ = shot.south - y;
    beyond_ = std::max(shot.crowns - shot.south, 0.0);
    away_ = shot.away + shot.z * cosine_;
    shift_ = -shot.z * sine_;
    across_ = 2 * shot.away / width_;
    down_ = 2 * shot.away / height_;
    upright_ = 1;
}

void TiltedCamera::widen(const Sides& more) {
    if (more == Sides()) return;
    more_ = {more_.left + more.left, more_.top + more.top, more_.right + more.right, more_.bottom + more.bottom};
    const double wide = width_ + more.left + more.right, high = height_ + more.top + more.bottom;
    off_x_ = (more.left + width_ / 2 * (1 + off_x_)) * 2 / wide - 1;
    off_y_ = (more.top + height_ / 2 * (1 + off_y_)) * 2 / high - 1;
    across_ *= width_ / wide;
    down_ *= height_ / high;
    x -= more.left;
    y -= more.top;
    width_ = wide;
    height_ = high;
    north_ = row_at(0) - y;
    south_ = row_at(height_) - y;
    const double far = away_ - (north() - axis()) * sine_;
    west_ = std::min(middle() - (1 + off_x_) * far / across_ - x, 0.0);
    east_ = std::max(middle() + (1 - off_x_) * far / across_ - x - width_, 0.0);
}

void TiltedCamera::show_beside(const Sides& more) {
    const double left = x + more_.left, top = y + more_.top;
    more_ = more;
    aim(rim_);
    look_at(left, top);
}

// At the far end one sees the most, and over the rim of a room more than elsewhere.
TiltedCamera::Sides TiltedCamera::reach_of(const Sides& more) {
    if (more == Sides()) return {};
    TiltedCamera camera;
    camera.show_beside(more);
    return {-camera.west(), -camera.north(), camera.east() - kWidth, camera.floor() - kHeight};
}

void TiltedCamera::widen(double across, double down) {
    const double beside = width_ * (across - 1) / 2, above = height_ * (down - 1) / 2;
    widen({beside, above, beside, above});
}

Rectangle TiltedCamera::own_part() const {
    const float across = 1 / static_cast<float>(width_), down = 1 / static_cast<float>(height_);
    return {static_cast<float>(more_.left) * across, static_cast<float>(more_.top) * down, 1 - static_cast<float>(more_.right) * across, 1 - static_cast<float>(more_.bottom) * down};
}

double TiltedCamera::row_at(double down) const {
    const double below = down * 2 / height_ - 1 - off_y_;
    return axis() + (below * away_ + shift_ * down_) / (cosine_ * down_ + below * sine_);
}

TiltedCamera::Place TiltedCamera::place_at(double across, double down, double height) const {
    const double below = (down * 2 / height_ - 1 - off_y_) / down_, aside = (across * 2 / width_ - 1 - off_x_) / across_;
    const double row = (below * (away_ - height * cosine_) + shift_ + height * sine_) / (cosine_ + below * sine_);
    return {middle() + aside * (away_ - row * sine_ - height * cosine_), axis() + row};
}

double TiltedCamera::top_over(double at_x, double at_y) const {
    const double down = at_y - axis(), right = at_x - middle(), far = away_ - down * sine_;
    const double top = (1 + off_y_) / down_, side = (right < 0 ? 1 + off_x_ : 1 - off_x_) / across_;
    const double over = (down * cosine_ - shift_ + top * far) / (sine_ + top * cosine_), beside = (far - std::fabs(right) / side) / cosine_;
    return std::max(std::min(over, beside), 0.0);
}

// The eye goes straight there while it turns, and the lens changes evenly.
TiltedCamera TiltedCamera::between(const TiltedCamera& from, const TiltedCamera& to, double part) {
    const auto even = [part](double a, double b) { return a + (b - a) * part; };
    const auto times = [part](double a, double b) { return a * std::pow(b / a, part); };
    TiltedCamera camera;
    const double tilt = even(std::atan2(from.sine_, from.cosine_), std::atan2(to.sine_, to.cosine_));
    const double middle = even(from.axis(), to.axis());
    camera.cosine_ = std::cos(tilt);
    camera.sine_ = std::sin(tilt);
    camera.width_ = times(from.width_, to.width_);
    camera.height_ = times(from.height_, to.height_);
    camera.off_x_ = even(from.off_x_, to.off_x_);
    camera.off_y_ = even(from.off_y_, to.off_y_);
    camera.x = even(from.middle(), to.middle()) - camera.width_ / 2 * (1 + camera.off_x_);
    camera.y = middle - camera.height_ / 2 * (1 + camera.off_y_);
    const Way a = from.eye(), b = to.eye();
    const double eye_y = even(a.y, b.y) - middle, eye_z = even(a.z, b.z);
    camera.away_ = eye_y * camera.sine_ + eye_z * camera.cosine_;
    camera.shift_ = eye_y * camera.cosine_ - eye_z * camera.sine_;
    camera.across_ = times(from.across_, to.across_);
    camera.down_ = times(from.down_, to.down_);
    camera.upright_ = even(from.upright_, to.upright_);
    camera.north_ = std::min(from.north(), to.north()) - camera.y;
    camera.south_ = std::max(from.floor(), to.floor()) - camera.y;
    camera.beyond_ = std::max(from.south(), to.south()) - camera.floor();
    camera.rim_ = to.rim_;
    camera.low_ = std::max(1 - part, 0.0) * from.low_;
    return camera;
}

TiltedCamera TiltedCamera::on_the_way(const TiltedCamera& from, const TiltedCamera& to, double part) {
    const auto even = [part](double a, double b) { return a + (b - a) * part; };
    TiltedCamera camera = to;
    camera.x = even(from.x, to.x);
    camera.y = even(from.y, to.y);
    if (from.rim_ != to.rim_) camera.aim(even(from.rim_, to.rim_));
    camera.near_ = even(from.near_, to.near_);
    // Where it is not near, that point says nothing.
    const TiltedCamera &first = from.near_ > 1 ? from : to, &last = to.near_ > 1 ? to : from;
    camera.near_x_ = even(first.near_x_, last.near_x_);
    camera.near_y_ = even(first.near_y_, last.near_y_);
    return camera;
}

void TiltedCamera::come_near(const Point& around, double size) {
    near_ = std::max(size, 1.0);
    near_x_ = around.x * 2 / width_ - 1;
    near_y_ = around.y * 2 / height_ - 1;
}

Matrix TiltedCamera::projection() const {
    return matrix_of({across_ * near_, 0, 0, 0,
                      0, down_ * near_, 0, 0,
                      off_x_ * near_ + near_x_ * (1 - near_), off_y_ * near_ + near_y_ * (1 - near_), 0.5, 1,
                      0, 0, 0, 0});
}

Matrix TiltedCamera::ground(double height) const {
    const double row = axis();
    return matrix_of({1, 0, 0, 0,
                      0, cosine_, -sine_, 0,
                      0, -sine_, -cosine_, 0,
                      -middle(), -row * cosine_ - shift_ - height * sine_, away_ + row * sine_ - height * cosine_, 1});
}

Matrix TiltedCamera::standing(const Spot& spot) const {
    const double down = spot.y - axis();
    return matrix_of({1, 0, 0, 0,
                      0, upright_, 0, 0,
                      0, 0, 0, 0,
                      spot.aside - middle(), down * cosine_ - spot.z * sine_ - shift_ - spot.foot * upright_,
                      away_ - down * sine_ - spot.z * cosine_, 1});
}

Matrix TiltedCamera::mirrored(const Spot& spot, double below) const {
    Matrix matrix = standing(spot);
    matrix.at[5] = -matrix.at[5];
    matrix.at[13] += static_cast<float>((spot.foot + below) * 2 * upright_);
    return matrix;
}

Matrix TiltedCamera::flat() const {
    return matrix_of({1, 0, 0, 0,
                      0, upright_, 0, 0,
                      0, 0, 0, 0,
                      -middle(), -axis() * upright_, across_ * width_ / 2, 1});
}

TiltedCamera::Moved TiltedCamera::moved(const Spot& spot, double middle) const {
    const Point foot = project(middle + spot.aside, spot.y, spot.z);
    return {foot.x - (middle - x), foot.y - (spot.foot - y)};
}

Matrix TiltedCamera::in_pixels(const Moved& by, double left, double top) const {
    const auto way = [](double place, double by_much) { return std::round(place + by_much) - place; };
    Matrix matrix = flat();
    matrix.at[12] += static_cast<float>(way(left - x, by.x));
    matrix.at[13] += static_cast<float>(way(top - y, by.y) * upright_);
    return matrix;
}

TiltedCamera::Rows TiltedCamera::rows() const {
    const double row = axis(), far = away_ + row * sine_, half = 1 + off_y_;
    return {{static_cast<float>((down_ * cosine_ - half * sine_) / 2), static_cast<float>((half * far - down_ * (row * cosine_ + shift_)) / 2), static_cast<float>(-sine_), static_cast<float>(far)}};
}

TiltedCamera::Way TiltedCamera::lean() const {
    return {0, static_cast<float>(-cosine_ * upright_), static_cast<float>(sine_ * upright_)};
}

TiltedCamera::Way TiltedCamera::eye() const {
    return {static_cast<float>(middle()), static_cast<float>(axis() + away_ * sine_ + shift_ * cosine_),
            static_cast<float>(away_ * cosine_ - shift_ * sine_)};
}

TiltedCamera::Above TiltedCamera::above(double at_x, double at_y, double height, double up) const {
    constexpr double kLeast = 0.05;  // against a view from straight above
    const double down = at_y - axis(), far = std::max(away_ - down * sine_ - height * cosine_, kNearest);
    const double below = (down * cosine_ - height * sine_ - shift_ - up * upright_) / far;  // of the line from the eye through that pixel
    const double rise = up * upright_ / std::max(sine_ - below * cosine_, kLeast);
    return {middle() + (at_x - middle()) * (far - rise * cosine_) / far, height + rise};
}

TiltedCamera::Point TiltedCamera::project(double camera_x, double camera_y, double at_x, double at_y, double height) const {
    const double right = at_x - camera_x - width_ / 2 * (1 + off_x_), down = at_y - camera_y - height_ / 2 * (1 + off_y_);
    // What lies behind the eye is far below the picture.
    const double far = std::max(away_ - down * sine_ - height * cosine_, kNearest);
    const double across = off_x_ + right * across_ / far, below = off_y_ + (down * cosine_ - height * sine_ - shift_) * down_ / far;
    return {width_ / 2 * (1 + across * near_ + near_x_ * (1 - near_)), height_ / 2 * (1 + below * near_ + near_y_ * (1 - near_)),
            across_ * near_ * width_ / 2 / far};
}

TiltedCamera::Point TiltedCamera::in_game(double camera_x, double camera_y, double at_x, double at_y, double height) const {
    const Point at = project(camera_x - more_.left, camera_y - more_.top, at_x, at_y, height);
    return {at.x - more_.left, at.y - more_.top, at.size};
}

}  // namespace beyond
