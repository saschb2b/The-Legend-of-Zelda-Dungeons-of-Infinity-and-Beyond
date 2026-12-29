// What the view does in a window that shows more than the game's picture (window_picture.h): where that lies in it, how much more the camera shows, and
// what of the game leaves it softly.
#include <algorithm>
#include <cmath>
#include <utility>

#include "view/hd_view.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

bool HdView::is_told() const { return !told_in_ || (told_in_->width == picture_.whole().width && told_in_->height == picture_.whole().height); }

// Where the finished picture of the game lies. Before its script has said so for this window that is where one expects it, or the middle. What it says counts from
// its own part of the window, and on a phone that may have been another one in the last picture.
Placing HdView::placing(const Size& shown) const {
    if (travel_) return travel_->now;
    Instance* const renderer = world_.first(things_.renderer());
    const auto told = [&](Name name) { return read_whole(renderer ? renderer->find(name) : nullptr, -1); };
    const Picture::Whole& whole = picture_.whole();
    const Size window{whole.width, whole.height};
    const Picture::Whole& from = told_in_ ? *told_in_ : whole;
    if (is_told() && told(shown_width_) > 0 && told(shown_left_) >= 0) return {window, from.left + told(shown_left_), from.top + told(shown_top_), shown};
    if (expected_.left >= 0 && expected_.window == window && expected_.shown == shown) return expected_;
    return {window, whole.left + std::max(picture_.window_width() - shown.width, 0) / 2, whole.top + std::max(picture_.window_height() - shown.height, 0) / 2, shown};
}

// What the window shows around the game's picture. Like the quality that comes and goes while nobody can act, or with another window. While somebody pulls at
// its edges it stays as it is: each time it is another one there are new canvases, and until then all is black where the camera has not looked. A phone is
// turned once.
TiltedCamera::Sides HdView::beside(const Size& shown) {
    constexpr int kSteady = 12;  // pictures
    const Size window{picture_.whole().width, picture_.whole().height};
    unchanged_ = std::exchange(is_settled_, false) || !on_ || was_turned(window_size_, window) ? kSteady : window != window_size_ ? 0 : std::min(unchanged_ + 1, kSteady + 1);
    window_size_ = window;
    if (from_behind_) return {};  // whose picture is as wide as the window
    if (choice.on() && unchanged_ < kSteady && !travel_) return scene_.camera.sides();
    const TiltedCamera::Sides more = travel_ ? sides_of(travel_->from, fitting_.scene).with(sides_of(travel_->to, fitting_.scene)) : sides_of(placing(shown), fitting_.scene);
    if (!choice.on() || is_black() || unchanged_ == kSteady) shows_around_ = wants_around();
    shows_around_ = shows_around_ && has_room_for(more);
    return shows_around_ ? more : TiltedCamera::Sides();
}

// Its part of the window may have another size in each picture then. What lies around the game's picture is drawn for one that has room for all of that, and only
// shown somewhere else (WindowPicture::show).
void HdView::travel(const std::optional<Travel>& travel) {
    travel_ = travel;
    if (!travel_) return;
    const Placing &from = travel_->from, &to = travel_->to;
    const Size& kept = travel_->kept;
    const auto side = [](int before, int own_before, int after, int own_after, int own) {
        const auto part = [](int bar, int shown) { return static_cast<double>(std::max(bar, 0)) / std::max(shown, 1); };
        return static_cast<int>(std::ceil(std::max(part(before, own_before), part(after, own_after)) * own));
    };
    const auto rest = [](const Placing& one, bool is_across) { return is_across ? one.window.width - one.left - one.shown.width : one.window.height - one.top - one.shown.height; };
    const int left = side(from.left, from.shown.width, to.left, to.shown.width, kept.width), right = side(rest(from, true), from.shown.width, rest(to, true), to.shown.width, kept.width);
    const int top = side(from.top, from.shown.height, to.top, to.shown.height, kept.height), bottom = side(rest(from, false), from.shown.height, rest(to, false), to.shown.height, kept.height);
    all_the_way_ = {{left + kept.width + right, top + kept.height + bottom}, left, top, kept};
}

bool HdView::has_time_around() const {
    const Size shown = shown_size();
    const Picture::Whole& whole = picture_.whole();
    return choice.has_time_around(static_cast<double>(whole.width) * whole.height / std::max(static_cast<double>(shown.width) * shown.height, 1.0));
}

// Whether the chip can have canvases as large as that takes. Of all windows only one of 32:9 in the better qualities needs more than 4096 pixels in a row.
bool HdView::has_room_for(const TiltedCamera::Sides& more) const {
    Atlas atlas;
    atlas.show_beside(more);
    const Size largest = Structure::size_for(quality_, atlas), &scene = fitting_.scene;
    const double wide = scene.width * (1 + (more.left + more.right) / TiltedCamera::kWidth), high = scene.height * (1 + (more.top + more.bottom) / TiltedCamera::kHeight);
    return std::max({static_cast<double>(largest.width), static_cast<double>(largest.height), wide, high}) <= graphics_.largest_texture();
}

// The camera shows so much more around the game's picture. True if other canvases are needed for that.
bool HdView::look_around(const TiltedCamera::Sides& more) {
    rooms_.reserve(shows_around_ ? reserved_ : TiltedCamera::Sides());
    if (more == scene_.camera.sides()) return false;
    const Size before = scene_.atlas.part;
    scene_.camera.show_beside(more);
    scene_.atlas.show_beside(more);
    rooms_.see_beside(more);
    return scene_.atlas.part != before;
}

// The pixels of the whole scene, of which the game's picture has as many as before.
void HdView::fit_scene(const Size& shown) {
    const TiltedCamera& camera = scene_.camera;
    const auto pixels = [](double all, int own, double game) { return static_cast<int>(std::lround(all * own / game)); };
    scene_.set_size({pixels(camera.width(), fitting_.scene.width, TiltedCamera::kWidth), pixels(camera.height(), fitting_.scene.height, TiltedCamera::kHeight)}, rooms_.floor() == 13);
    window_.fit(travel_ ? all_the_way_ : placing(shown), fitting_.finished, camera.sides() != TiltedCamera::Sides(), graphics_.is_bright(picture_.application_surface()));
}

void HdView::open_forest(int floor) {
    forest_.open(floor, quality_, static_cast<double>(fitting_.finished.height) / Scene::kHeight, scene_.camera.sides(), shows_around_ ? reserved_ : TiltedCamera::Sides());
}

// The game takes some shots away as soon as they are so far outside of its picture. In a window that shows more they fade on their way there.
float HdView::staying(Instance& instance, const ThingType& type) const {
    constexpr double kGone = 16;
    if (!type.follows && read_number(instance.find(leaves_), 0) < 0.5) return 1;
    const double across = std::max(left_ - instance.x, instance.x - left_ - Scene::kWidth), down = std::max(top_ - instance.y, instance.y - top_ - Scene::kHeight);
    return static_cast<float>(1 - std::clamp(std::max(across, down) / kGone, 0.0, 1.0));
}

bool HdView::draw_around(const Rectangle& window) {
    is_drawn_around_ = on_ && window_.is_there();
    const Picture::Whole& whole = picture_.whole();
    if (on_) told_in_ = whole;
    if (!is_drawn_around_) return false;
    const Placing now = placing(shown_size());  // The script has just said so.
    if (whole.width == picture_.window_width() && whole.height == picture_.window_height()) {
        window_.show(window, now);
        return true;
    }
    // Behind the buttons of a touch screen, where no script draws anything
    const Graphics::Settings before = graphics_.settings();
    const Rectangle all{0, 0, static_cast<float>(whole.width), static_cast<float>(whole.height)};
    graphics_.set_view(0, 0, all.right, all.bottom, {-whole.left, -whole.top, whole.width, whole.height});
    window_.show(all, now);
    graphics_.set_settings(before);
    return true;
}

}  // namespace beyond
