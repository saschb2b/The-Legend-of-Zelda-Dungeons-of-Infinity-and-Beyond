#include "view/camera.h"

#include <algorithm>

#include "view/relief.h"

namespace beyond {

namespace {
constexpr double kAway = 460, kNearest = 100;  // from the eye to the middle of the picture, and to what is still told apart
constexpr double kHalfWidth = TiltedCamera::kWidth / 2, kHalfHeight = TiltedCamera::kHeight / 2;

Matrix matrix_of(const double (&numbers)[16]) {
    Matrix matrix;
    for (int i = 0; i < 16; i++) matrix.at[i] = static_cast<float>(numbers[i]);
    return matrix;
}
}  // namespace

void TiltedCamera::aim(double rim) {
    const double high = kWallHeight * rim;
    const double top = -kHalfHeight * kCosine - high * kSine, bottom = kHalfHeight * kCosine;
    const double far = kAway + kHalfHeight * kSine - high * kCosine, near = kAway - kHalfHeight * kSine;
    rim_ = rim;
    down_ = (far + near) / (bottom - top);
    shift_ = top + far / down_;
    across_ = (far + (near - far) * 0.3) / kHalfWidth;
    upright_ = across_ * kHalfWidth / (down_ * kHalfHeight);
}

void TiltedCamera::follow(double across, double down, double part) {
    constexpr double kMuch = 0.12;
    eye_x_ += (-across * kMuch - eye_x_) * part;
    eye_y_ += (-down * kMuch - eye_y_) * part;
}

Matrix TiltedCamera::projection() const { return matrix_of({across_, 0, 0, 0, 0, down_, 0, 0, 0, 0, 0.5, 1, 0, 0, 0, 0}); }

Matrix TiltedCamera::ground(double height) const {
    const double middle = y + kHalfHeight - height * eye_y_;
    return matrix_of({1, 0, 0, 0,
                      0, kCosine, -kSine, 0,
                      eye_x_, eye_y_ * kCosine - kSine, -eye_y_ * kSine - kCosine, 0,
                      height * eye_x_ - (x + kHalfWidth), -middle * kCosine - shift_ - height * kSine, kAway + middle * kSine - height * kCosine, 1});
}

Matrix TiltedCamera::standing(const Spot& spot) const {
    const double down = spot.y + spot.z * eye_y_ - y - kHalfHeight;
    return matrix_of({1, 0, 0, 0,
                      0, upright_, 0, 0,
                      0, 0, 0, 0,
                      spot.z * eye_x_ - (x + kHalfWidth), down * kCosine - spot.z * kSine - shift_ - spot.foot * upright_,
                      kAway - down * kSine - spot.z * kCosine, 1});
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
                      -(x + kHalfWidth), -(y + kHalfHeight) * upright_, across_ * kHalfWidth, 1});
}

TiltedCamera::Point TiltedCamera::project(double camera_x, double camera_y, double at_x, double at_y, double height) const {
    const double right = at_x + height * eye_x_ - camera_x - kHalfWidth, down = at_y + height * eye_y_ - camera_y - kHalfHeight;
    // What lies behind the eye is far below the picture.
    const double far = std::max(kAway - down * kSine - height * kCosine, kNearest);
    return {kHalfWidth + right * across_ * kHalfWidth / far,
            kHalfHeight + (down * kCosine - height * kSine - shift_) * down_ * kHalfHeight / far, across_ * kHalfWidth / far};
}

}  // namespace beyond
