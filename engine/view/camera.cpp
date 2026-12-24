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
    is_low_ = true;
    width_ = shot.width;
    height_ = shot.height;
    cosine_ = std::cos(shot.tilt * kDegree);
    sine_ = std::sin(shot.tilt * kDegree);
    x = shot.x - width_ / 2;
    y = shot.y - height_ / 2;
    north_ = shot.north - y;
    south_ = shot.south - y;
    away_ = shot.away + shot.z * cosine_;
    shift_ = -shot.z * sine_;
    across_ = 2 * shot.away / width_;
    down_ = 2 * shot.away / height_;
    upright_ = 1;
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
