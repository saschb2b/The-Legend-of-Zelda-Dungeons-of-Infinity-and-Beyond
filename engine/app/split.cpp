#include "app/split.h"

#include <algorithm>
#include <utility>

#include "library/engine.h"
#include "library/view.h"
#include "view/read.h"

namespace beyond {

namespace {
constexpr int kView = 1;  // the one that shows the room
constexpr const char* kCorners[] = {"X", "Y", "X2", "Y2", "TransitionEndX", "TransitionEndY"};  // of oCamera, across and down in turn
}  // namespace

Split::Split(Engine& engine) : engine_(engine) { others_[0] = engine.picture.other; }
Split::~Split() = default;

bool Split::is_on() const { return engine_.world.party.on(); }

// One more hero has a view of his own from his first picture on. Its rooms get ready while all of them still have one picture (get_ready).
void Split::prepare(int hero) {
    const size_t place = static_cast<size_t>(hero);
    if (views_[place]) return;
    Picture& picture = engine_.picture;
    const Picture::Other before = picture.other;
    views_[place] = std::make_unique<HdView>(engine_.world, engine_.drawing, picture, &engine_.hd_view);
    others_[place] = picture.other;
    picture.other = before;
}

// A view that goes takes its part in the picture with it, and what the first one was told last was meant for several
void Split::rest() {
    if (!engine_.input.plays_apart()) engine_.sight.only = -1;
    if (!choice_) return;
    online_ = false;
    shown_.clear();
    for (std::unique_ptr<HdView>& view : views_) view.reset();
    choice_.reset();
    engine_.picture.other = others_[0];
    engine_.hd_view.travel({});
    engine_.hd_view.reserve({});
    engine_.hd_view.settle();
    engine_.hd_view.set_shines({});
    engine_.hd_view.workshop().share_memory(1);
}

// In the moment of this hero
void Split::call(const char* script, int hero) {
    engine_.world.party.turn_to(hero);
    Scripts& scripts = engine_.scripts;
    const int number = scripts.find_function(script);
    if (number < 0) return;
    const Stopwatch::Lap lap(engine_.world.script_time);
    Struct* const globals = &scripts.globals();
    scripts.call(Value::reference(Thing::kScript, number), globals, globals, {});
    if (scripts.failed()) engine_.world.report_error();
}

// The eye is beside the camera of its hero while he shares a picture, and on the way from there. Everything that is drawn counts from the camera, so
// for so long that is there, too. The view asks how far the camera still has to go between two rooms, so the end of that way has a place of its own.
void Split::move_eyes() {
    World& world = engine_.world;
    const int object = find_object(world.game, "oCamera");
    eyes_.clear();
    for (int hero = 0; hero >= 0; hero = world.party.next(hero)) {
        world.party.turn_to(hero);
        const Sight::Look& look = engine_.sight.looks[static_cast<size_t>(hero)];
        Eye eye;
        eye.hero = hero;
        eye.camera = world.first(object);
        for (size_t n = 0; eye.camera && n < eye.kept.size(); n++) {
            Value* const corner = eye.camera->find(kCorners[n]);
            if (!corner || !corner->holds_real()) continue;
            eye.kept[n] = corner->real();
            const bool is_end = n >= 4;
            *corner = eye.kept[n] + (n % 2 ? (is_end ? look.end_y : look.y) : (is_end ? look.end_x : look.x));
        }
        if (Camera* const camera = world.cameras.find(world.room.views[kView].camera)) {
            eye.x = camera->x, eye.y = camera->y;
            camera->x += static_cast<float>(look.x), camera->y += static_cast<float>(look.y);
        }
        eyes_.push_back(eye);
    }
    world.party.turn_to(0);
}

void Split::move_back() {
    World& world = engine_.world;
    for (const Eye& eye : eyes_) {
        world.party.turn_to(eye.hero);
        for (size_t n = 0; eye.camera && n < eye.kept.size(); n++) {
            if (Value* const corner = eye.camera->find(kCorners[n])) *corner = eye.kept[n];
        }
        if (Camera* const camera = world.cameras.find(world.room.views[kView].camera)) camera->x = eye.x, camera->y = eye.y;
    }
    eyes_.clear();
    world.party.turn_to(0);
}

void Split::begin() {
    whole_ = engine_.window.game();
    around_ = engine_.picture.whole();
}

// Whose rooms get ready from here on
void Split::turn_to(int hero) {
    engine_.world.party.turn_to(hero);
    view(hero).take_up_shaders();
}

// From here on the window is this part of it, and the picture is that of its hero
void Split::enter(const Shown& one) {
    Picture& picture = engine_.picture;
    Window& window = engine_.window;
    const TouchControls::Part part{whole_.x + one.pane.left, whole_.y + one.pane.top, std::max(one.pane.width(), 1), std::max(one.pane.height(), 1)};
    window.show_game_in(part);
    engine_.drawing.graphics.set_window_place(part.x, window.whole_height() - part.y - part.height);
    picture.set_window(part.width, part.height);
    if (shown_.size() == 1) picture.set_whole(around_);
    picture.other = others_[slot(one.hero)];
    view(one.hero).take_up_shaders();
}

// All of the window is there again
void Split::leave() {
    Picture& picture = engine_.picture;
    Window& window = engine_.window;
    Graphics& graphics = engine_.drawing.graphics;
    picture.other = others_[0];
    engine_.hd_view.take_up_shaders();
    window.show_game_in(whole_);
    graphics.set_window_place(whole_.x, window.whole_height() - whole_.y - whole_.height);
    picture.set_window(whole_.width, whole_.height);
    picture.set_whole(around_);
    graphics.set_view(0, 0, static_cast<float>(whole_.width), static_cast<float>(whole_.height), {0, 0, whole_.width, whole_.height});
}

// One picture in its part of the window
void Split::show(const Shown& one, const WindowPart& place, const ShownPart& part) {
    enter(one);
    const WindowParts& parts = engine_.sight.parts;
    HdView& view = this->view(one.hero);
    shown_view = &view;
    if (slot(one.hero)) view.go_with(engine_.hd_view);
    view.set_shines(engine_.sight.shines);
    view.show_part(part);
    view.travel(parts.moves() ? std::optional(HdView::Travel{parts.placing(place), parts.at_begin(place), parts.at_end(place), parts.kept(place)}) : std::nullopt);
    engine_.world.party.draw_for(one.hero, one.heroes);
}

// Below all pictures: the map where no picture is, and black for the moment in which one is not there yet
void Split::draw_under(bool is_kept) {
    const WindowParts& parts = engine_.sight.parts;
    under_ = -1;
    if (!parts.moves() && parts.left_over().empty()) return;
    Graphics& graphics = engine_.drawing.graphics;
    leave();
    if (is_kept) under_ = graphics.keep_rest();
    call("NovaPartySight_Under");
    graphics.submit();
    graphics.end_rest();
}

// The most that any of them shows beside the game's picture, at both ends of all ways. Each view rounds that for its own pixels, so it is a little more.
TiltedCamera::Sides Split::most_beside() const {
    const TiltedCamera::Sides most = engine_.sight.parts.most_beside(engine_.world.party.size());
    const auto more = [](double side) { return side > 0 ? side + 1 : 0; };
    return {more(most.left), more(most.top), more(most.right), more(most.bottom)};
}

// What has come to lie on a floor in one of these pictures lies there for all of them (view/remembered.h).
void Split::tell_each_other() {
    for (int hero = 0; hero >= 0; hero = engine_.world.party.next(hero)) {
        for (const Shown& other : shown_) {
            if (other.hero != hero) view(hero).hear_from(view(other.hero), is_in(shown_, hero));
        }
    }
}

// In whose picture somebody is
const Split::Shown& Split::picture_of(const Pictures& pictures, int hero) {
    const auto found = std::find_if(pictures.begin(), pictures.end(), [hero](const Shown& one) { return (one.heroes >> hero & 1) != 0; });
    return found == pictures.end() ? pictures.front() : *found;
}

// Whoever is seen again begins where the picture ends in which he has been. And when several pictures become one, all that they have left on the ground belongs into it.
void Split::go_on_from(const Pictures& before) {
    for (const Shown& one : shown_) {
        if (!is_in(before, one.hero)) view(one.hero).come_back(view(picture_of(before, one.hero).hero));
        for (const Shown& other : before) {
            if (other.hero != one.hero && (one.heroes >> other.hero & 1) != 0) view(one.hero).take_ways(view(other.hero), other.hero);
        }
    }
}

void Split::draw(int64_t time, const ShownPart& part) {
    Picture& picture = engine_.picture;
    Party& party = engine_.world.party;
    Graphics& graphics = engine_.drawing.graphics;
    const WindowParts& parts = engine_.sight.parts;
    begin();
    engine_.hd_view.workshop().share_memory(party.size());
    engine_.sight.shines.clear();
    call("NovaPartySight_Look");
    online_ = engine_.sight.only >= 0;
    const int second = online_ ? -1 : party.next(0);
    for (int hero = second; hero >= 0; hero = party.next(hero)) prepare(hero);
    QualityChoice& choice = engine_.hd_view.choice;
    if (!choice_) choice_ = choice;
    std::swap(choice, *choice_);
    choice.share(static_cast<int>(parts.all().size()));
    Pictures before = std::exchange(shown_, {});
    if (before.empty()) before.emplace_back();  // He has been alone until now.
    for (const WindowPart& one : parts.all()) shown_.push_back({party.has(one.lead) ? one.lead : 0, one.heroes, parts.now(one)});
    const bool is_shared_anew = std::exchange(changes_, parts.changes()) != parts.changes();
    if (!online_) go_on_from(before);
    // All of them glide, or none: the window is drawn as a whole. While pictures open or close the scripts move them, and those run once for a step.
    const bool can_glide = !parts.moves() && std::all_of(shown_.begin(), shown_.end(), [&](const Shown& one) { return view(one.hero).shows_rooms(); });
    const TiltedCamera::Sides most = most_beside();
    engine_.hd_view.reserve(most);
    for (int hero = second; hero >= 0; hero = party.next(hero)) view(hero).reserve(most);
    move_eyes();
    draw_under(part.goes_on && can_glide);
    for (size_t place = 0; place < shown_.size(); place++) {
        const Shown& one = shown_[place];
        if (is_shared_anew) view(one.hero).settle();
        show(one, parts.all()[place], can_glide ? part : ShownPart{false, 1, false, part.waits});
        picture.draw(time);
        // What stands in it for each of those who share it
        party.draw_for(-1);
        graphics.set_view(0, 0, static_cast<float>(picture.window_width()), static_cast<float>(picture.window_height()), {0, 0, picture.window_width(), picture.window_height()});
        call("NovaPartySight_OverPart", one.hero);
        graphics.submit();
        if (shown_.size() > 1) graphics.end_rest();
        if (slot(one.hero)) engine_.hd_view.workshop().add(view(one.hero).workshop());
    }
    if (!online_) tell_each_other();
    std::swap(choice, *choice_);
    if (std::none_of(shown_.begin(), shown_.end(), [&](const Shown& one) { return view(one.hero).shows_water(); })) engine_.hd_view.shaders().lay_beds();
    leave();
    over_ = shown_.size() > 1 && part.goes_on && glides() ? graphics.keep_rest() : -1;
    shown_view = shown_.size() == 1 ? &view(shown_.front().hero) : nullptr;
    call("NovaPartySight_Over");
    graphics.submit();
    shown_view = nullptr;
    move_back();
    is_drawn_ = true;
}

// The time before the next picture belongs to whoever is seen. The others take what is left of it.
void Split::get_ready() {
    if (!std::exchange(is_drawn_, false) || online_) return;
    Party& party = engine_.world.party;
    Graphics& graphics = engine_.drawing.graphics;
    Workshop& all = engine_.hd_view.workshop();
    const WindowParts& parts = engine_.sight.parts;
    const Graphics::Settings before = graphics.settings();
    std::swap(engine_.hd_view.choice, *choice_);
    for (int hero = 0; hero >= 0; hero = party.next(hero)) {
        WindowPart way;
        if (is_in(shown_, hero) || !parts.ahead(hero, way)) continue;
        const HdView& first = this->view(picture_of(shown_, hero).hero);
        HdView& view = this->view(hero);
        turn_to(hero);
        if (hero > 0) view.go_with(engine_.hd_view);
        view.workshop().go_with(first.workshop(), all.last_portion());
        view.travel(HdView::Travel{parts.at_begin(way), parts.at_begin(way), parts.at_end(way), parts.kept(way)});
        view.get_ready(first, parts.at_end(way).shown);
        if (hero > 0) all.add(view.workshop());
    }
    turn_to(0);
    std::swap(engine_.hd_view.choice, *choice_);
    graphics.set_settings(before);
}

// --- Pictures between two steps --------------------------------------------------------------------------------------

bool Split::glides() const {
    return !shown_.empty() && std::all_of(shown_.begin(), shown_.end(), [&](const Shown& one) { return view(one.hero).can_glide(); });
}

bool Split::draw_again(double much) {
    if (!glides() || (shown_.size() > 1 && over_ < 0)) return false;
    bool is_drawn = true;
    begin();
    if (under_ >= 0) {
        leave();
        engine_.drawing.graphics.draw_rest(under_);
    }
    for (const Shown& one : shown_) {
        enter(one);
        engine_.picture.begin_again();
        if (!view(one.hero).draw_again(much)) is_drawn = false;
    }
    leave();
    if (over_ >= 0) engine_.drawing.graphics.draw_rest(over_);
    return is_drawn;
}

// Whoever is seen comes first, and all of these have as much of it as the others.
void Split::work_ahead(double seconds) {
    Party& party = engine_.world.party;
    const double until = Stopwatch::now() + seconds;
    const auto work = [&](int hero, size_t others) {
        const double left = until - Stopwatch::now();
        if (hero != shown_.front().hero && left < SpareTime::kLeast) return;
        turn_to(hero);
        view(hero).work_ahead(left / static_cast<double>(others + 1));
    };
    for (size_t place = 0; place < shown_.size(); place++) work(shown_[place].hero, shown_.size() - 1 - place);
    for (int hero = 0; hero >= 0; hero = party.next(hero)) {
        if (!is_in(shown_, hero) && engine_.sight.only < 0) work(hero, 0);
    }
    turn_to(0);
}

std::vector<std::string> Split::reports() const {
    std::vector<std::string> all;
    for (size_t hero = 0; hero < views_.size(); hero++) {
        if (views_[hero]) all.push_back("Hero " + std::to_string(hero + 1) + ", " + views_[hero]->report());
    }
    return all;
}

size_t Split::between_memory() const {
    size_t bytes = 0;
    for (const Shown& one : shown_) bytes += view(one.hero).between_memory();
    return bytes;
}

}  // namespace beyond
