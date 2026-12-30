#include "world/picture.h"

#include <algorithm>
#include <cmath>

#include "world/world.h"

namespace beyond {

namespace {

constexpr uint32_t kBlack = 0xff000000;

// The place of a drawing event in Picture::objects_.
size_t place_of(int number) {
    if (number == kDraw) return 0;
    return number == kDrawGui ? 1 : static_cast<size_t>(number - kDrawBegin) + 2;
}

}  // namespace

Picture::Picture(World& world, Scripts& scripts, Drawing& drawing)
    : shapes(drawing, world.sprites), world_(world), scripts_(scripts), drawing_(drawing) {}

void Picture::start(int window_width, int window_height) {
    set_window(window_width, window_height);
    add_application_surface();
    const int count = static_cast<int>(world_.game.objects.size());
    draws_itself_.assign(world_.game.objects.size(), false);
    for (int object = 0; object < count; object++) {
        for (const int number : {kDraw, kDrawGui, kDrawBegin, kDrawEnd, kDrawGuiBegin, kDrawGuiEnd, kPreDraw, kPostDraw}) {
            if (world_.has_event(object, kDrawEvent, number)) objects_[place_of(number)].push_back(object);
        }
        draws_itself_[static_cast<size_t>(object)] = world_.has_event(object, kDrawEvent, kDraw);
    }
}

void Picture::add_application_surface() {
    application_surface_ = drawing_.graphics.add_surface(window_width_, window_height_);
    drawing_.graphics.set_fleeting(application_surface_);
}

void Picture::stop() {
    drawing_.graphics.remove_texture(application_surface_);
    application_surface_ = 0;
}

void Picture::set_window(int width, int height) {
    window_width_ = std::max(1, width);
    window_height_ = std::max(1, height);
    whole_ = {window_width_, window_height_, 0, 0};
    drawing_.graphics.set_window(window_width_, window_height_);
}

// --- The frame -------------------------------------------------------------------------------------------------------

void Picture::draw(int64_t time) {
    if (!world_.room.drawn) {
        began_ = time;
        world_.room.drawn = true;
        has_began_ = true;
    } else if (!has_began_) {
        began_ = time - std::max<int64_t>(time_, 0);
        has_began_ = true;
    }
    if (time < began_) began_ = time;
    time_ = time - began_;
    view_window();
    drawing_.graphics.clear(kBlack);
    draw_frame();
    view_window();
    drawing_.graphics.end_picture();
}

void Picture::begin_again() {
    view_window();
    drawing_.graphics.clear(kBlack);
}

void Picture::draw_frame() {
    if (!run_events(kPreDraw) || !draw_views()) return;
    view_window();
    if (!run_events(kPostDraw)) return;
    if (shows_application_surface) copy_application_surface();
    view_gui();
    for (const int number : {kDrawGuiBegin, kDrawGui, kDrawGuiEnd}) {
        if (!run_events(number)) return;
    }
}

void Picture::view_window() {
    const float width = static_cast<float>(window_width_), height = static_cast<float>(window_height_);
    drawing_.graphics.set_view(0, 0, width, height, {0, 0, window_width_, window_height_});
}

void Picture::view_gui(bool all) {
    const GuiPlace place = gui_place();
    if (all) {
        const double x = -(place.x + whole_.left) / place.across, y = -(place.y + whole_.top) / place.down;
        drawing_.graphics.set_view(static_cast<float>(x), static_cast<float>(y), static_cast<float>(whole_.width / place.across),
                                   static_cast<float>(whole_.height / place.down), {-whole_.left, -whole_.top, whole_.width, whole_.height});
        return;
    }
    if (gui_is_maximised_) {
        const double x = -place.x / place.across, y = -place.y / place.down;
        drawing_.graphics.set_view(static_cast<float>(x), static_cast<float>(y), static_cast<float>(gui_width()),
                                   static_cast<float>(gui_height()), {0, 0, window_width_, window_height_});
        return;
    }
    const Rectangle at = application_position();
    drawing_.graphics.set_view(0, 0, static_cast<float>(gui_width()), static_cast<float>(gui_height()),
                               {static_cast<int>(at.left), static_cast<int>(at.top), static_cast<int>(at.right - at.left),
                                static_cast<int>(at.bottom - at.top)});
}

// Whatever the scripts have set for blending stays as it is.
void Picture::copy_application_surface() {
    Graphics& graphics = drawing_.graphics;
    const Rectangle at = application_position();
    const bool blending = graphics.blending();
    graphics.set_blending(false);
    drawing_.surface_stretched_ext(application_surface_, at.left, at.top, at.right - at.left, at.bottom - at.top, 0xffffff, 1);
    graphics.set_blending(blending);
}

// A script that ended with an error may have left a surface as target. All others would draw on that from then on.
bool Picture::end_events(int targets) {
    while (drawing_.graphics.target_count() > targets) drawing_.graphics.reset_target();
    return !world_.finish_events();
}

bool Picture::run_events(int number) {
    // Only few objects have one of the rare kinds. Mostly none of them is there, and then nobody has to be asked.
    const std::vector<int>& objects = objects_[place_of(number)];
    if (std::none_of(objects.begin(), objects.end(), [&](int object) { return world_.lists.count_all(object) > 0 || world_.first(object) != nullptr; })) return true;
    const int targets = drawing_.graphics.target_count();
    order_ = world_.layers.all();  // an event can make new layers
    for (const Layer* layer : order_) {
        if (!layer->visible) continue;
        layer->visit(elements_, [&](const Element& element) {
            if (element.kind == Element::kInstance && element.instance->visible && (!world_.party.on() || world_.party.sees(*element.instance))) world_.perform(*element.instance, kDrawEvent, number);
        });
    }
    return end_events(targets);
}

bool Picture::draw_views() {
    Graphics& graphics = drawing_.graphics;
    if (!graphics.is_surface(application_surface_)) add_application_surface();
    graphics.set_bright(application_surface_, is_bright_);
    Room& room = world_.room;
    graphics.set_target(application_surface_);
    graphics.clear(kBlack | (room.background & 0xffffff));
    bool goes_on = true;
    for (int number = 0; goes_on && number < (room.views_enabled ? Room::kViews : 1); number++) {
        const View& view = room.views[number];
        const Camera* camera = world_.cameras.find(view.camera);
        if (!room.views_enabled) {
            graphics.set_view(0, 0, static_cast<float>(room.width), static_cast<float>(room.height),
                              {0, 0, graphics.width(application_surface_), graphics.height(application_surface_)});
        } else if (view.visible && camera) {
            graphics.set_view(camera->x, camera->y, camera->width, camera->height, {view.port_x, view.port_y, view.port_width, view.port_height});
        } else {
            continue;
        }
        room.current_view = number;
        watched_ = other.begin && other.begin(other.self);
        goes_on = run_events(kDrawBegin) && draw_layers() && run_events(kDrawEnd);
    }
    room.current_view = 0;
    graphics.reset_target();
    return goes_on;
}

// --- Layers and what lies on them ------------------------------------------------------------------------------------

bool Picture::draw_layers() {
    const int targets = drawing_.graphics.target_count();
    order_ = world_.layers.all();
    for (Layer* layer : order_) {
        if (layer->visible) draw_layer(*layer);
    }
    if (watched_) other.end(other.self);
    return end_events(targets);
}

void Picture::draw_layer(Layer& layer) {
    layer_ = &layer;
    if (watched_) other.before(other.self, layer);
    run_script(layer.begin_script);
    if (layer.effect && layer.effect_enabled) drawing_.apply(*layer.effect, static_cast<double>(time_) / 1e6);
    layer.visit(elements_, [&](const Element& element) { visit_element(layer, element); });
    run_script(layer.end_script);
    if (watched_) other.after(other.self, layer);
    layer_ = nullptr;
}

void Picture::run_script(const Value& script) {
    if (script.is_undefined()) return;
    const Stopwatch::Lap lap(world_.script_time);
    const World::Event before = world_.event;
    world_.event = {kDrawEvent, kDraw, -1};
    scripts_.call(script, &scripts_.globals(), &scripts_.globals(), {});
    world_.report_error();
    world_.event = before;
}

void Picture::visit_element(Layer& layer, const Element& element) {
    if (element.kind == Element::kInstance && !(element.instance->visible && element.instance->active && (!world_.party.on() || world_.party.sees(*element.instance)))) return;
    if (!watched_ || !other.element(other.self, layer, element)) draw_element(layer, element);
}

bool Picture::take_inner(Instance& instance) {
    if (!watched_ || !layer_ || !draws_itself_[static_cast<size_t>(instance.object)]) return false;
    Element element;
    element.kind = Element::kInstance;
    element.instance = &instance;
    return other.element(other.self, *layer_, element);
}

void Picture::draw_element(Layer& layer, const Element& element) {
    switch (element.kind) {
        case Element::kInstance: {
            Instance& instance = *element.instance;
            if (draws_itself_[static_cast<size_t>(instance.object)]) world_.perform(instance, kDrawEvent, kDraw);
            else draw_self(instance);
            break;
        }
        case Element::kTileMap: element.tile_map->map.draw(layer.x + element.tile_map->x, layer.y + element.tile_map->y, time_); break;
        case Element::kBackground: draw_background(layer, *element.background); break;
        case Element::kSprite: draw_sprite(layer, *element.sprite); break;
        case Element::kSequence: draw_sequence(layer, *element.sequence); break;
    }
}

void Picture::draw_self(const Instance& instance) {
    drawing_.sprite_ext(instance.sprite, instance.image_index, instance.x, instance.y, instance.image_xscale, instance.image_yscale,
                        instance.image_angle, static_cast<int>(instance.image_blend), instance.image_alpha);
}

void Picture::draw_background(const Layer& layer, const BackgroundThing& background) {
    if (!background.visible) return;
    const double x = layer.x + background.x, y = layer.y + background.y;
    const int colour = static_cast<int>(background.colour);
    if (background.sprite >= 0 && background.stretch) {
        drawing_.sprite_stretched_ext(background.sprite, background.picture, x, y, world_.room.width, world_.room.height, colour,
                                      background.alpha);
    } else if (background.sprite >= 0) {
        drawing_.sprite_tiled(background.sprite, background.picture, x, y, background.tile_x, background.tile_y, colour, background.alpha);
    } else if (background.alpha >= 1) {
        drawing_.graphics.clear(kBlack | (background.colour & 0xffffff));  // costs less than a rectangle
    } else {
        const Rectangle seen = drawing_.graphics.visible();
        const int colour_before = drawing_.colour();
        const double alpha_before = drawing_.alpha();
        drawing_.set_colour(colour);
        drawing_.set_alpha(background.alpha);
        drawing_.rectangle(seen.left, seen.top, seen.right, seen.bottom, false);
        drawing_.set_colour(colour_before);
        drawing_.set_alpha(alpha_before);
    }
}

void Picture::draw_sprite(const Layer& layer, const SpriteThing& sprite) {
    drawing_.sprite_ext(sprite.sprite, sprite.picture, layer.x + sprite.x, layer.y + sprite.y, sprite.xscale, sprite.yscale, sprite.angle,
                        static_cast<int>(sprite.colour), sprite.alpha);
}

// --- Places ----------------------------------------------------------------------------------------------------------

Rectangle Picture::application_position() const {
    const Graphics& graphics = drawing_.graphics;
    const int width = std::max(1, graphics.width(application_surface_)), height = std::max(1, graphics.height(application_surface_));
    const double scale = std::min(static_cast<double>(window_width_) / width, static_cast<double>(window_height_) / height);
    const double wide = std::round(width * scale), high = std::round(height * scale);
    const double left = std::floor((window_width_ - wide) / 2), top = std::floor((window_height_ - high) / 2);
    return {static_cast<float>(left), static_cast<float>(top), static_cast<float>(left + wide), static_cast<float>(top + high)};
}

void Picture::maximise_gui(double across, double down, double x, double y) {
    gui_is_maximised_ = across > 0 && down > 0;
    maximised_ = {x, y, across, down};
}

Picture::GuiPlace Picture::gui_place() const {
    if (gui_is_maximised_) return maximised_;
    const Rectangle at = application_position();
    return {at.left, at.top, (at.right - at.left) / gui_width(), (at.bottom - at.top) / gui_height()};
}

double Picture::gui_width() const {
    if (gui_is_maximised_) return window_width_ / maximised_.across;
    return std::max(1, drawing_.graphics.width(application_surface_));
}
double Picture::gui_height() const {
    if (gui_is_maximised_) return window_height_ / maximised_.down;
    return std::max(1, drawing_.graphics.height(application_surface_));
}

Picture::Place Picture::window_to_gui(double x, double y) const {
    const GuiPlace place = gui_place();
    return {(x - place.x) / place.across, (y - place.y) / place.down};
}

Picture::Place Picture::window_to_room(double x, double y) const {
    const Rectangle at = application_position();
    const double across = (x - at.left) * drawing_.graphics.width(application_surface_) / (at.right - at.left);
    const double down = (y - at.top) * drawing_.graphics.height(application_surface_) / (at.bottom - at.top);
    const Room& room = world_.room;
    if (!room.views_enabled) {
        return {across * room.width / std::max(1, drawing_.graphics.width(application_surface_)),
                down * room.height / std::max(1, drawing_.graphics.height(application_surface_))};
    }
    // The view that was drawn last lies on top. Beside all of them the first one counts.
    const View* found = nullptr;
    for (const View& view : room.views) {
        if (!view.visible || !world_.cameras.find(view.camera)) continue;
        const bool holds = across >= view.port_x && across < view.port_x + view.port_width && down >= view.port_y &&
                           down < view.port_y + view.port_height;
        if (!found || holds) found = &view;
    }
    if (!found) return {across, down};
    const Camera& camera = *world_.cameras.find(found->camera);
    return {camera.x + (across - found->port_x) * camera.width / std::max(1, found->port_width),
            camera.y + (down - found->port_y) * camera.height / std::max(1, found->port_height)};
}

}  // namespace beyond
