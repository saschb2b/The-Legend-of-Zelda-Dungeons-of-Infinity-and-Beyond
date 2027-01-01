#include "view/camera.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "view/relief.h"

namespace beyond {

namespace {
constexpr double kNearest = 100;  // to what is still told apart
constexpr double kDegree = 3.14159265358979323846 / 180;
constexpr double kBegins = 6, kEnds = 6000;  // so far from an eye behind the player something can be seen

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

void TiltedCamera::take(const Follow& follow) {
    const double tilt = (90 - follow.down) * kDegree, wide = 1 / std::tan(follow.view / 2 * kDegree);
    more_ = Sides();
    off_x_ = off_y_ = low_ = beyond_ = 0;
    around_ = 1;
    turn_ = follow.turn;
    turned_cosine_ = std::cos(turn_ * kDegree);
    turned_sine_ = std::sin(turn_ * kDegree);
    height_ = kHeight;
    width_ = kHeight * follow.aspect;
    cosine_ = std::cos(tilt);
    sine_ = std::sin(tilt);
    x = follow.x - width_ / 2;
    y = follow.y - height_ / 2;
    north_ = follow.north - y;
    south_ = follow.south - y;
    west_ = follow.west - x;
    east_ = follow.east - x - width_;
    away_ = follow.away + follow.z * cosine_;
    shift_ = -follow.z * sine_;
    across_ = wide * follow.wide / follow.aspect;
    down_ = wide;
    upright_ = near_ = 1;
    rim_ = 0;
}

TiltedCamera::Follow TiltedCamera::as_follow(double aspect) const {
    constexpr double kPicture = 4 / 3.0;  // as wide as the game's picture is shown, for one as high
    Follow follow;
    follow.x = middle();
    follow.y = axis();
    follow.z = -shift_ / sine_;
    follow.away = away_ - follow.z * cosine_;
    follow.down = 90 - std::atan2(sine_, cosine_) / kDegree;
    follow.view = 2 * std::atan(1 / down_) / kDegree;
    follow.aspect = aspect;
    follow.wide = across_ * width_ / own_width() * kPicture / (down_ * height_ / own_height());
    follow.west = west();
    follow.north = north();
    follow.east = east();
    follow.south = south();
    return follow;
}

TiltedCamera::Follow TiltedCamera::between(const Follow& from, const Follow& to, double part) {
    const auto even = [part](double a, double b) { return a + (b - a) * part; };
    const auto times = [part](double a, double b) { return a * std::pow(b / a, part); };
    const double turn = to.turn - from.turn;
    Follow follow;
    follow.x = even(from.x, to.x);
    follow.y = even(from.y, to.y);
    follow.z = even(from.z, to.z);
    follow.away = times(from.away, to.away);
    follow.down = even(from.down, to.down);
    follow.turn = from.turn + (turn - 360 * std::round(turn / 360)) * part;
    follow.view = times(from.view, to.view);
    follow.aspect = to.aspect;
    follow.wide = even(from.wide, to.wide);
    follow.west = std::min(from.west, to.west);
    follow.north = std::min(from.north, to.north);
    follow.east = std::max(from.east, to.east);
    follow.south = std::max(from.south, to.south);
    return follow;
}

TiltedCamera::Places TiltedCamera::places(double wide, double high) const {
    const double column = 2 / (wide * across_), row = 2 / (high * down_), out = shift_ * cosine_ + away_ * sine_;
    const auto line = [&](double middle, double across, double down) {  // what a step to the right and one to the eye add
        const double by_column = across * column, by_row = down * cosine_ * row;
        return std::array<double, 4>{middle + down * out, -down * sine_ - across / across_ - down * cosine_ / down_, by_column, by_row};
    };
    const std::array<double, 4> all[] = {line(middle(), turned_cosine_, -turned_sine_), line(axis(), turned_sine_, turned_cosine_)};
    Places places;
    for (int i = 0; i < 2; i++) std::copy(all[i].begin(), all[i].end(), places.at[i]);
    const double height[] = {away_ * cosine_ - shift_ * sine_, sine_ / down_ - cosine_, 0, -sine_ * row};
    std::copy(std::begin(height), std::end(height), places.at[2]);
    return places;
}

Rectangle TiltedCamera::floor_seen(double height, const Rectangle& all) const {
    constexpr double kFar = 20000;
    const Places rays = places(1, 1);
    const float from_x = static_cast<float>(rays.at[0][0]), from_y = static_cast<float>(rays.at[1][0]);
    Rectangle seen{from_x, from_y, from_x, from_y};
    for (const double column : {0.0, 1.0}) {
        const auto way = [&](int line, double row) { return rays.at[line][1] + rays.at[line][2] * column + rays.at[line][3] * row; };
        // Above this row of the picture one looks over the floor.
        const double level = -way(2, 0) / rays.at[2][3];
        for (const double end : {0.0, 1.0}) {
            const double row = std::clamp(level, end, 1.0), falls = -way(2, row), above = rays.at[2][0] - height;
            const double far = above > 0 && falls * kFar > above ? above / falls : kFar;
            const float at_x = static_cast<float>(rays.at[0][0] + far * way(0, row)), at_y = static_cast<float>(rays.at[1][0] + far * way(1, row));
            seen = {std::min(seen.left, at_x), std::min(seen.top, at_y), std::max(seen.right, at_x), std::max(seen.bottom, at_y)};
        }
    }
    return {std::max(seen.left, all.left), std::max(seen.top, all.top), std::min(seen.right, all.right), std::min(seen.bottom, all.bottom)};
}

bool TiltedCamera::sees(const Rectangle& part, double low, double high) const { return sees(to_picture(), part, low, high); }

bool TiltedCamera::sees(const Matrix& to, const Rectangle& part, double low, double high) {
    int beyond[5] = {};  // so many of its corners are too far to one side, or behind the eye
    for (int i = 0; i < 8; i++) {
        const float corner[4] = {i & 1 ? part.right : part.left, i & 2 ? part.bottom : part.top, static_cast<float>(i & 4 ? high : low), 1};
        float at[4] = {};
        for (int from = 0; from < 4; from++) {
            for (int axis = 0; axis < 4; axis++) at[axis] += corner[from] * to.at[4 * from + axis];
        }
        beyond[0] += at[0] < -at[3];
        beyond[1] += at[0] > at[3];
        beyond[2] += at[1] < -at[3];
        beyond[3] += at[1] > at[3];
        beyond[4] += at[2] < -at[3];
    }
    return *std::max_element(std::begin(beyond), std::end(beyond)) < 8;
}

TiltedCamera::Depths TiltedCamera::depths() {
    // A depth d is (A + B / far + 1) / 2
    const double a = (kEnds + kBegins) / (kEnds - kBegins), b = -2 * kEnds * kBegins / (kEnds - kBegins);
    return {{static_cast<float>(b / 2), static_cast<float>(-(a + 1) / 2)}};
}

double TiltedCamera::far_of(double at_x, double at_y, double height) const { return away_ - turned(at_x, at_y).down * sine_ - height * cosine_; }

double TiltedCamera::depth_at(double far) {
    const Depths all = depths();
    return static_cast<double>(all.at[0]) / std::max(far, kBegins) - static_cast<double>(all.at[1]);
}

TiltedCamera::FloorDepths TiltedCamera::depths_of_floor(double height) const {
    constexpr double kPlaces[] = {40, 240};  // two of it before the eye, so far away
    const Way from = eye(), way = ahead();
    double row[2], depth[2];
    for (int i = 0; i < 2; i++) {
        const double at_x = static_cast<double>(from.x) + static_cast<double>(way.x) * kPlaces[i], at_y = static_cast<double>(from.y) + static_cast<double>(way.y) * kPlaces[i];
        row[i] = project(at_x, at_y, height).y;
        depth[i] = depth_of(at_x, at_y, height);
    }
    const double each = (depth[1] - depth[0]) / (row[1] - row[0]);
    return {{depth[0] - each * row[0], each}};
}

float TiltedCamera::before(double at_x, double at_y, double height) const {
    constexpr double kFades = 80;  // The glow of a lamp right before it would lie over the whole picture.
    if (!is_around()) return 1;
    return static_cast<float>(std::clamp((far_of(at_x, at_y, height) - kBegins) / kFades, 0.0, 1.0));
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

void TiltedCamera::slide(double across, double down) {
    // middle() and axis() stay where they were. Move both the projection and the centre of any close-up.
    x -= across;
    y -= down;
    off_x_ += 2 * across / width_;
    off_y_ += 2 * down / height_;
    near_x_ += 2 * across / width_;
    near_y_ += 2 * down / height_;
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
    const double row = (below * (away_ - height * cosine_) + shift_ + height * sine_) / (cosine_ + below * sine_), right = aside * (away_ - row * sine_ - height * cosine_);
    return {middle() + right * turned_cosine_ - row * turned_sine_, axis() + row * turned_cosine_ + right * turned_sine_};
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
    double turn = to.turn_ - from.turn_;
    turn -= 360 * std::round(turn / 360);
    camera.around_ = even(from.around_, to.around_);
    camera.turn_ = from.turn_ + turn * part;
    camera.turned_cosine_ = std::cos(camera.turn_ * kDegree);
    camera.turned_sine_ = std::sin(camera.turn_ * kDegree);
    camera.cosine_ = std::cos(tilt);
    camera.sine_ = std::sin(tilt);
    camera.width_ = times(from.width_, to.width_);
    camera.height_ = times(from.height_, to.height_);
    camera.off_x_ = even(from.off_x_, to.off_x_);
    camera.off_y_ = even(from.off_y_, to.off_y_);
    const Way a = from.eye(), b = to.eye();
    const double eye_x = even(a.x, b.x), eye_y = even(a.y, b.y), eye_z = even(a.z, b.z);
    double middle_x = even(from.middle(), to.middle()), middle_y = even(from.axis(), to.axis());
    if (camera.around_ > 0) {
        // Whatever it turns around lies straight before the eye.
        const double before = (middle_x - eye_x) * camera.turned_sine_ - (middle_y - eye_y) * camera.turned_cosine_;
        middle_x = eye_x + before * camera.turned_sine_;
        middle_y = eye_y - before * camera.turned_cosine_;
    }
    camera.x = middle_x - camera.width_ / 2 * (1 + camera.off_x_);
    camera.y = middle_y - camera.height_ / 2 * (1 + camera.off_y_);
    const double back = (eye_y - middle_y) * camera.turned_cosine_ - (eye_x - middle_x) * camera.turned_sine_;
    camera.away_ = back * camera.sine_ + eye_z * camera.cosine_;
    camera.shift_ = back * camera.cosine_ - eye_z * camera.sine_;
    camera.across_ = times(from.across_, to.across_);
    camera.down_ = times(from.down_, to.down_);
    camera.upright_ = even(from.upright_, to.upright_);
    camera.north_ = std::min(from.north(), to.north()) - camera.y;
    if (camera.around_ > 0) {
        camera.west_ = std::min(from.west(), to.west()) - camera.x;
        camera.east_ = std::max(from.east(), to.east()) - camera.x - camera.width_;
    }
    camera.south_ = std::max(from.floor(), to.floor()) - camera.y;
    camera.beyond_ = std::max(from.south(), to.south()) - camera.floor();
    camera.rim_ = to.rim_;
    camera.leaning_ = to.leaning_;
    for (int side = 0; side < Leaning::kSides; side++) {
        camera.leaning_.sides[side] = even(from.leaning_.sides[side], to.leaning_.sides[side]);
        camera.leaning_.above[side] = even(from.leaning_.above[side], to.leaning_.above[side]);
    }
    camera.low_ = std::max(1 - part, 0.0) * from.low_;
    return camera;
}

TiltedCamera TiltedCamera::on_the_way(const TiltedCamera& from, const TiltedCamera& to, double part) {
    if (from.is_low() || to.is_low()) {
        TiltedCamera camera = between(from, to, part);
        camera.low_ = from.low_ + part * (to.low_ - from.low_);
        return camera;
    }
    if (from.is_around() || to.is_around()) return between(from, to, part);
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

void TiltedCamera::go_before(double at_x, double at_y, double part) {
    off_x_ += ((at_x - x) * 2 / width_ - 1 - off_x_) * part;
    off_y_ += ((at_y - y) * 2 / height_ - 1 - off_y_) * part;
}

Matrix TiltedCamera::projection() const {
    if (is_around()) {
        const double far = (kEnds + kBegins) / (kEnds - kBegins), from = -2 * kEnds * kBegins / (kEnds - kBegins);
        return matrix_of({across_ * near_, 0, 0, 0, 0, down_ * near_, 0, 0, near_x_ * (1 - near_), near_y_ * (1 - near_), far, 1, 0, 0, from, 0});
    }
    return matrix_of({across_ * near_, 0, 0, 0,
                      0, down_ * near_, 0, 0,
                      off_x_ * near_ + near_x_ * (1 - near_), off_y_ * near_ + near_y_ * (1 - near_), 0.5, 1,
                      0, 0, 0, 0});
}

Matrix TiltedCamera::on_floor(double height) const {
    Matrix matrix = projection();
    const FloorDepths depths = depths_of_floor(height);
    // OpenGL counts both the rows and the depths from -1 to 1.
    const double each = depths.at[1] * height_, first = 2 * depths.at[0] - 1 + each;
    for (size_t column = 0; column < 16; column += 4) {
        matrix.at[column + 2] = static_cast<float>(first * static_cast<double>(matrix.at[column + 3]) + each * static_cast<double>(matrix.at[column + 1]));
    }
    return matrix;
}

void TiltedCamera::put_on_floor(Matrix& picture, double height) const {
    const FloorDepths depths = depths_of_floor(height);
    picture.at[6] = static_cast<float>(2 * depths.at[1]);
    picture.at[14] = static_cast<float>(2 * (depths.at[0] + depths.at[1] * height_ / 2) - 1);
}

Matrix TiltedCamera::ground(double height) const {
    const double across = middle() * turned_cosine_ + axis() * turned_sine_, row = axis() * turned_cosine_ - middle() * turned_sine_;
    return matrix_of({turned_cosine_, -turned_sine_ * cosine_, turned_sine_ * sine_, 0,
                      turned_sine_, turned_cosine_ * cosine_, -turned_cosine_ * sine_, 0,
                      0, -sine_, -cosine_, 0,
                      -across, -row * cosine_ - shift_ - height * sine_, away_ + row * sine_ - height * cosine_, 1});
}

// For an eye behind the player its depth is that of something upright, however the card leans in the picture. Else heads would be in the walls behind them.
Matrix TiltedCamera::standing(const Spot& spot, double middle, double before, bool leans) const {
    if (!is_around()) {
        const double down = spot.y - axis();
        return matrix_of({1, 0, 0, 0,
                          0, upright_, 0, 0,
                          0, 0, 0, 0,
                          spot.aside - this->middle(), down * cosine_ - spot.z * sine_ - shift_ - spot.foot * upright_, away_ - down * sine_ - spot.z * cosine_, 1});
    }
    const Leaning::Point there = leans ? leaning_.at(middle + spot.aside, spot.y, spot.z) : Leaning::Point{middle + spot.aside, spot.y, spot.z};
    const Turned at = turned(there.x, there.y);
    const double far = away_ - at.down * sine_ - there.z * cosine_, steep = upright_ * cosine_ / (std::max(sine_, 0.3) * std::max(far, 1.0));
    return matrix_of({1, 0, 0, 0,
                      0, upright_, 0, -steep,
                      0, 0, 0, 0,
                      at.across - middle, at.down * cosine_ - there.z * sine_ - shift_ - spot.foot * upright_, far,
                      1 + spot.foot * steep + before / std::max(far - before, 1.0)});
}

double TiltedCamera::clear_of_wall(double half, double out, double across, double down) const {
    constexpr double kMost = 12, kSteepest = 0.25;
    if (!is_around()) return 0;
    const double straight = turned_cosine_ * down - turned_sine_ * across, aside = std::sqrt(std::max(1 - straight * straight, 0.0));
    return std::clamp((half * aside - out) / std::max(straight, kSteepest), 0.0, kMost);
}

Matrix TiltedCamera::mirrored(const Spot& spot, double middle, double below) const {
    Matrix matrix = standing(spot, middle);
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
    return {static_cast<float>(turned_sine_ * cosine_ * upright_), static_cast<float>(-turned_cosine_ * cosine_ * upright_), static_cast<float>(sine_ * upright_)};
}

TiltedCamera::Way TiltedCamera::eye() const {
    const double back = away_ * sine_ + shift_ * cosine_, high = away_ * cosine_ - shift_ * sine_;
    if (!is_around()) return {static_cast<float>(middle()), static_cast<float>(axis() + away_ * sine_ + shift_ * cosine_), static_cast<float>(high)};
    return {static_cast<float>(middle() - back * turned_sine_), static_cast<float>(axis() + back * turned_cosine_), static_cast<float>(high)};
}

TiltedCamera::Above TiltedCamera::above(double at_x, double at_y, double height, double up) const {
    constexpr double kLeast = 0.05;  // against a view from straight above
    if (is_around()) return {at_x, at_y, height + up * upright_ / std::max(sine_, 0.3)};
    const double down = at_y - axis(), far = std::max(away_ - down * sine_ - height * cosine_, kNearest);
    const double below = (down * cosine_ - height * sine_ - shift_ - up * upright_) / far;  // of the line from the eye through that pixel
    const double rise = up * upright_ / std::max(sine_ - below * cosine_, kLeast);
    return {middle() + (at_x - middle()) * (far - rise * cosine_) / far, at_y, height + rise};
}

bool TiltedCamera::same_projection(const TiltedCamera& b) const {
    const auto& l = leaning_;
    const auto& r = b.leaning_;
    const auto same_leaning = [&] {
        if (l.west != r.west || l.north != r.north || l.east != r.east || l.south != r.south || l.foot != r.foot) return false;
        for (int side = 0; side < Leaning::kSides; side++) {
            if (l.sides[side] != r.sides[side] || l.above[side] != r.above[side]) return false;
        }
        return true;
    };
    return x == b.x && y == b.y && width_ == b.width_ && height_ == b.height_ && away_ == b.away_ &&
           is_around() == b.is_around() && sine_ == b.sine_ && cosine_ == b.cosine_ &&
           turned_cosine_ == b.turned_cosine_ && turned_sine_ == b.turned_sine_ &&
           shift_ == b.shift_ && across_ == b.across_ && down_ == b.down_ && off_x_ == b.off_x_ && off_y_ == b.off_y_ &&
           near_ == b.near_ && near_x_ == b.near_x_ && near_y_ == b.near_y_ &&
           (!is_around() || same_leaning());
}

TiltedCamera::Point TiltedCamera::project(double camera_x, double camera_y, double at_x, double at_y, double height) const {
    double right = at_x - camera_x - width_ / 2 * (1 + off_x_), down = at_y - camera_y - height_ / 2 * (1 + off_y_);
    if (is_around()) {
        const Leaning::Point there = leaning_.at(at_x, at_y, height);
        const Turned at = turned(there.x - camera_x + x, there.y - camera_y + y);
        right = at.across;
        down = at.down;
        height = there.z;
    }
    return on_screen(right, down, height);
}

TiltedCamera::Point TiltedCamera::on_screen(double right, double down, double height) const {
    // What lies behind the eye is far below the picture.
    const double far = std::max(away_ - down * sine_ - height * cosine_, is_around() ? kBegins : kNearest);
    const double across = off_x_ + right * across_ / far, below = off_y_ + (down * cosine_ - height * sine_ - shift_) * down_ / far;
    return {width_ / 2 * (1 + across * near_ + near_x_ * (1 - near_)), height_ / 2 * (1 + below * near_ + near_y_ * (1 - near_)),
            across_ * near_ * width_ / 2 / far};
}

void TiltedCamera::project_corners(const Position* from, Projected* to, size_t count, double near) const {
    const bool around = is_around();
    for (size_t i = 0; i < count; ++i) {
        const auto& p = from[i];
        const double depth = far_of(p.x, p.y, p.z);
        if (depth < near) {
            to[i] = {depth, 0, 0, 16};
            continue;
        }
        Point at;
        // Below the foot of a wall the model never leans. Keep the same rounding
        // as project() even when the centre is far from the origin of the room.
        if (around && (leaning_.most() <= 0 || p.z <= leaning_.foot)) {
            const Turned seen = turned(p.x - x + x, p.y - y + y);
            at = on_screen(seen.across, seen.down, p.z);
        } else at = project(p.x, p.y, p.z);
        const float left = static_cast<float>(at.x), top = static_cast<float>(at.y);
        const unsigned edges = (left < 0 ? 1u : 0u) | (left > width_ ? 2u : 0u) | (top < 0 ? 4u : 0u) | (top > height_ ? 8u : 0u);
        to[i] = {depth, left, top, edges};
    }
}

TiltedCamera::Point TiltedCamera::in_game(double camera_x, double camera_y, double at_x, double at_y, double height) const {
    const Point at = project(camera_x - more_.left, camera_y - more_.top, at_x, at_y, height);
    return {at.x - more_.left, at.y - more_.top, at.size};
}

bool TiltedCamera::may_show(const float (&low)[3], const float (&high)[3]) const {
    constexpr double kMore = 2;  // Its lens takes what is close to an edge, too.
    int left = 0, above = 0, right = 0, below = 0;
    for (int i = 0; i < 8; i++) {
        const Point at = project(static_cast<double>(i & 1 ? high[0] : low[0]), static_cast<double>(i & 2 ? high[1] : low[1]), static_cast<double>(i & 4 ? high[2] : low[2]));
        left += at.x < -kMore, above += at.y < -kMore, right += at.x > width_ + kMore, below += at.y > height_ + kMore;
    }
    return std::max({left, above, right, below}) < 8;
}

}  // namespace beyond
