#include "view/camera.h"

#include <algorithm>
#include <cmath>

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
    const double high = kWallHeight * rim, half_width = width_ / 2, half_height = height_ / 2;
    const double top = -half_height * cosine_ - high * sine_, bottom = half_height * cosine_;
    const double far = away_ + half_height * sine_ - high * cosine_, near = away_ - half_height * sine_;
    rim_ = rim;
    down_ = (far + near) / (bottom - top);
    shift_ = top + far / down_;
    across_ = (far + (near - far) * 0.3) / half_width;
    upright_ = across_ * half_width / (down_ * half_height);
}

void TiltedCamera::take(const Shot& shot) {
    constexpr double kDegree = 3.14159265358979323846 / 180;
    low_ = 1;
    width_ = shot.width;
    height_ = shot.height;
    cosine_ = std::cos(shot.tilt * kDegree);
    sine_ = std::sin(shot.tilt * kDegree);
    x = shot.x - width_ / 2;
    y = shot.y - height_ / 2;
    north_ = shot.north - y;
    south_ = shot.south - y;
    beyond_ = std::max(shot.crowns - shot.south, 0.0);
    away_ = shot.away + shot.z * cosine_;
    shift_ = -shot.z * sine_;
    across_ = 2 * shot.away / width_;
    down_ = 2 * shot.away / height_;
    upright_ = 1;
}

void TiltedCamera::widen(double across, double down) {
    x -= width_ * (across - 1) / 2;
    y -= height_ * (down - 1) / 2;
    width_ *= across;
    height_ *= down;
    south_ = north_ + (south_ - north_) * down;
    across_ /= across;
    down_ /= down;
}

// The eye goes straight there while it turns, and the lens changes evenly.
TiltedCamera TiltedCamera::between(const TiltedCamera& from, const TiltedCamera& to, double part) {
    const auto even = [part](double a, double b) { return a + (b - a) * part; };
    const auto times = [part](double a, double b) { return a * std::pow(b / a, part); };
    TiltedCamera camera;
    const double tilt = even(std::atan2(from.sine_, from.cosine_), std::atan2(to.sine_, to.cosine_));
    const double middle = even(from.y + from.height_ / 2, to.y + to.height_ / 2);
    camera.cosine_ = std::cos(tilt);
    camera.sine_ = std::sin(tilt);
    camera.width_ = times(from.width_, to.width_);
    camera.height_ = times(from.height_, to.height_);
    camera.x = even(from.x + from.width_ / 2, to.x + to.width_ / 2) - camera.width_ / 2;
    camera.y = middle - camera.height_ / 2;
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
    return matrix_of({across_ * near_, 0, 0, 0, 0, down_ * near_, 0, 0, near_x_ * (1 - near_), near_y_ * (1 - near_), 0.5, 1, 0, 0, 0, 0});
}

Matrix TiltedCamera::ground(double height) const {
    const double middle = y + height_ / 2;
    return matrix_of({1, 0, 0, 0,
                      0, cosine_, -sine_, 0,
                      0, -sine_, -cosine_, 0,
                      -(x + width_ / 2), -middle * cosine_ - shift_ - height * sine_, away_ + middle * sine_ - height * cosine_, 1});
}

Matrix TiltedCamera::standing(const Spot& spot) const {
    const double down = spot.y - y - height_ / 2;
    return matrix_of({1, 0, 0, 0,
                      0, upright_, 0, 0,
                      0, 0, 0, 0,
                      spot.aside - (x + width_ / 2), down * cosine_ - spot.z * sine_ - shift_ - spot.foot * upright_,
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
                      -(x + width_ / 2), -(y + height_ / 2) * upright_, across_ * width_ / 2, 1});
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
    const double middle = y + height_ / 2, far = away_ + middle * sine_;
    return {{static_cast<float>((down_ * cosine_ - sine_) / 2), static_cast<float>((far - down_ * (middle * cosine_ + shift_)) / 2), static_cast<float>(-sine_), static_cast<float>(far)}};
}

TiltedCamera::Way TiltedCamera::lean() const {
    return {0, static_cast<float>(-cosine_ * upright_), static_cast<float>(sine_ * upright_)};
}

TiltedCamera::Way TiltedCamera::eye() const {
    return {static_cast<float>(x + width_ / 2), static_cast<float>(y + height_ / 2 + away_ * sine_ + shift_ * cosine_),
            static_cast<float>(away_ * cosine_ - shift_ * sine_)};
}

TiltedCamera::Above TiltedCamera::above(double at_x, double at_y, double height, double up) const {
    constexpr double kLeast = 0.05;  // against a view from straight above
    const double middle = x + width_ / 2, down = at_y - y - height_ / 2, far = std::max(away_ - down * sine_ - height * cosine_, kNearest);
    const double below = (down * cosine_ - height * sine_ - shift_ - up * upright_) / far;  // of the line from the eye through that pixel
    const double rise = up * upright_ / std::max(sine_ - below * cosine_, kLeast);
    return {middle + (at_x - middle) * (far - rise * cosine_) / far, height + rise};
}

TiltedCamera::Point TiltedCamera::project(double camera_x, double camera_y, double at_x, double at_y, double height) const {
    const double right = at_x - camera_x - width_ / 2, down = at_y - camera_y - height_ / 2;
    // What lies behind the eye is far below the picture.
    const double far = std::max(away_ - down * sine_ - height * cosine_, kNearest);
    const double across = right * across_ / far, below = (down * cosine_ - height * sine_ - shift_) * down_ / far;
    return {width_ / 2 * (1 + across * near_ + near_x_ * (1 - near_)), height_ / 2 * (1 + below * near_ + near_y_ * (1 - near_)),
            across_ * near_ * width_ / 2 / far};
}

}  // namespace beyond
