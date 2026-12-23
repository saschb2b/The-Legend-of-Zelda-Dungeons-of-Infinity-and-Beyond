#include "view/hd_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr int kView = 1;       // the one that shows the room
constexpr int kFullScale = 4;  // the game's own surfaces have so many pixels in a row for one of the room
constexpr const char* kFloorLayers[] = {"Tiles_Floor_Upper", "Tiles_Higher", "Tiles_Highest", "Tiles_Ceiling"};
constexpr const char* kWetLayers[] = {"Tiles_Floor_Lower", "Tiles_Floor_Upper", "Tiles_Water_Lower", "Tiles_Water_Upper"};
double mix(double a, double b, double part) { return a + (b - a) * part; }
}  // namespace

HdView::HdView(World& world, Drawing& drawing, Picture& picture)
    : world_(world), graphics_(drawing.graphics), picture_(picture), shaders_(drawing.graphics), rooms_(world, drawing.graphics),
      things_(world, rooms_), lighting_(world, rooms_), moment_(world), scene_(drawing.graphics, shaders_, rooms_),
      lens_(drawing.graphics, shaders_), wanted_(world.memory.names.number("NovaHDView")),
      wanted_quality_(world.memory.names.number("NovaHDQuality")), blur_(world.memory.names.number("NovaHDBlur")),
      room_(world.memory.names.number("CurrentRoomIndex")), camera_x_(world.memory.names.number("X")),
      camera_y_(world.memory.names.number("Y")), frame_(world.memory.names.number("NovaFrame")),
      curtain_(world.memory.names.number("DarkScreenAlpha")) {
    scene_.camera.aim(1);
    watch_.on = true;
    Picture::Other& other = picture.other;
    other.self = this;
    other.begin = [](void* self) { return static_cast<HdView*>(self)->begin_view(); };
    other.before = [](void* self, Layer& layer) { static_cast<HdView*>(self)->before(layer); };
    other.after = [](void* self, Layer& layer) { static_cast<HdView*>(self)->after(layer); };
    other.end = [](void* self) { static_cast<HdView*>(self)->end(); };
    other.element = [](void* self, Layer& layer, const Element& element) { return static_cast<HdView*>(self)->take(layer, element); };
}

HdView::~HdView() {
    close();
    picture_.other = {};
}

double HdView::global(Name name, double otherwise) const { return read_number(world_.scripts.globals().find(name), otherwise); }

// A player's own choice counts at once. That of the program only changes on the way from one room to another.
Quality HdView::next_quality() {
    const int own = static_cast<int>(global(wanted_quality_, 0)), place = rooms_.place();
    const bool begins = !on_ || tested_, elsewhere = place != place_;
    place_ = place;
    tested_ = false;
    if (own >= 1 && own <= kQualities) return static_cast<Quality>(own - 1);
    const Quality best = choice.best();
    if (begins || best == quality_) return best;
    // Its shaders are translated one after the other until then.
    constexpr int kEvery = 4;
    if (pictures_ % kEvery == 0) shaders_.prepare(best);
    return elsewhere && shaders_.prepared(best) ? best : quality_;
}

std::string HdView::report() const {
    constexpr const char* kNames[kQualities] = {"smallest", "light", "full"};
    const int own = static_cast<int>(global(wanted_quality_, 0));
    char text[160];
    std::snprintf(text, sizeof text, "the HD-2D view: %s quality, %s, %d pixels for one, measured %.1f milliseconds for a picture", kNames[static_cast<int>(quality_)],
                  own ? "as the player wants" : choice.on() ? "chosen by itself" : "as in every test", scale_, choice.seconds() * 1000);
    return text;
}

// The canvases follow the size of the window: nothing is drawn finer than it can show.
int HdView::fitting_scale() const {
    const double fits = std::min(picture_.window_width() / TiltedCamera::kWidth, picture_.window_height() / TiltedCamera::kHeight);
    return std::clamp(static_cast<int>(std::ceil(fits - 0.3)), 2, kFullScale);
}

// The game brings the finished picture to the window through two surfaces, which are larger than most screens. They need no more
// pixels than the scene has.
void HdView::set_detail(float detail) {
    graphics_.set_detail(picture_.application_surface(), detail);
    Instance* const renderer = world_.first(things_.renderer());
    graphics_.set_detail(read_whole(renderer ? renderer->find(frame_) : nullptr, 0), detail);
}

// The canvases for this, in place of others.
void HdView::open(int scale, Quality quality) {
    scene_.close();
    lens_.close();
    jumped_ = true;
    scale_ = scale;
    quality_ = quality;
    shaders_.choose(quality_);
    scene_.open(scale_, quality_);
    lens_.open();
}

void HdView::close() {
    rooms_.clear();
    lighting_.clear();
    moment_.clear();
    scene_.close();
    lens_.close();
}

// --- While the game draws its layers ---------------------------------------------------------------------------------

bool HdView::begin_view() {
    if (world_.room.current_view == 0) begin_picture();
    if (!on_ || world_.room.current_view != kView) return false;
    const Camera* const camera = world_.cameras.find(world_.room.views[kView].camera);
    const RoomModel* const here = rooms_.current();
    constexpr double kJump = 64;
    jumped_ = jumped_ || std::fabs(camera->x - scene_.camera.x) + std::fabs(camera->y - scene_.camera.y) > kJump;
    if (jumped_) lighting_.clear();
    scene_.begin(camera->x, camera->y);
    const double rim = here && !here->relief.sky ? std::clamp(1 - (scene_.camera.y - here->top - 16) / 48, 0.0, 1.0) : 0;
    scene_.camera.aim(mix(scene_.camera.rim(), rim, jumped_ ? 1 : 0.15));
    Instance* const link = world_.first(things_.link());
    if (quality_ == Quality::kSmallest) {
        scene_.camera.look_straight();
    } else if (link) {
        const double across = (link->x - camera->x) / (Scene::kWidth / 2) - 1, down = (link->y - camera->y) / (Scene::kHeight / 2) - 1;
        scene_.camera.follow(std::clamp(across, -1.0, 1.0), std::clamp(down, -1.0, 1.0), jumped_ ? 1 : 0.06);
    }
    for (int i = 0; i < 4; i++) {
        floors_[i] = world_.layers.find(kFloorLayers[i]);
        wet_[i] = world_.layers.find(kWetLayers[i]);
    }
    floor_ = Atlas::kFloorBelow;
    stands_.clear();
    over_.clear();
    return true;
}

void HdView::begin_picture() {
    const bool on = ready() && global(wanted_, 0) > 0.5 && world_.first(things_.camera()) && static_cast<int>(global(room_, -1)) != -1;
    pictures_++;
    if (on_ && !on) {
        close();
        set_detail(1);
    }
    if (!on) {
        on_ = false;
        return;
    }
    const int scale = fitting_scale();
    choice.begin(scale);
    const Quality quality = next_quality();
    if (!on_ || scale != scale_ || quality != quality_) open(scale, quality);
    on_ = true;
    set_detail(static_cast<float>(scale_) / kFullScale);
    things_.begin();
    const Camera* const camera = world_.cameras.find(world_.room.views[kView].camera);
    if (camera) rooms_.update(camera->x, camera->y);
}

void HdView::before(const Layer& layer) {
    if (floor_ == Atlas::kPlaces) return;
    for (int floor = Atlas::kFloorAbove; floor <= Atlas::kRoof; floor++) {
        if (&layer == floors_[floor - 1]) floor_ = floor;
    }
    const auto wet = std::find(std::begin(wet_), std::end(wet_), &layer) - std::begin(wet_);
    scene_.begin_flat(static_cast<Atlas::Place>(floor_), wet < 2 ? Scene::kFloor : wet < 4 ? Scene::kPool : Scene::kDry);
}

void HdView::after(const Layer& layer) {
    if (floor_ == Atlas::kPlaces) return;
    scene_.end_flat();
    if (&layer != floors_[3]) return;
    // Everything above the ceiling waits until the scene is on the screen.
    floor_ = Atlas::kPlaces;
    graphics_.set_blend_mode(0);
    graphics_.begin_recording();
}

bool HdView::take(Layer& layer, const Element& element) {
    if (element.kind == Element::kTileMap && floor_ < Atlas::kPlaces) return take_tiles(layer, *element.tile_map);
    return element.kind == Element::kInstance && take_instance(layer, element);
}

// The tiles of scenery are missing in the picture of their floor. They get another one.
bool HdView::take_tiles(const Layer& layer, TileMapThing& tiles) {
    const int number = rooms_.prop_map(tiles);
    if (number < 0) return false;
    const auto draw = [&](Atlas::Place place, const TileChoice& which) {
        scene_.atlas.use(graphics_, place);
        tiles.map.draw(layer.x + tiles.x, layer.y + tiles.y, picture_.time(), which);
    };
    // The frame over a door belongs to the picture of the wall too, or the stones that it hides would shine through along its edge.
    if (floor_ == Atlas::kRoof) draw(Atlas::kFloorAbove, rooms_.without_props(number));
    draw(number < RoomModels::kFirstOverhead ? Atlas::kScenery : Atlas::kOverhead, rooms_.only_props(number));
    draw(static_cast<Atlas::Place>(floor_), rooms_.without_props(number));
    return true;
}

// What a thing draws is kept until everything in the picture is known.
bool HdView::take_instance(Layer& layer, const Element& element) {
    if (inside_) return false;
    Instance& instance = *element.instance;
    const ThingType& type = things_.type_of(instance);
    if (type.kind == ThingType::kSorter) {
        // It runs the Draw events of other things, which come here one by one, and draws nothing itself.
        picture_.draw_element(layer, element);
        return true;
    }
    if (instance.object == things_.intro() && quality_ != Quality::kSmallest) {
        // It lays the night and the lightning over the whole picture. This view has its own light for both.
        record(layer, element);
        draw_curtain(instance);
        return true;
    }
    const Layer* const own = world_.layers.find(instance.lies_on);
    Stand stand;
    if (!own || !things_.find_stand(instance, *own, stand)) return false;
    const bool shows = find_open(instance, stand);
    join(stand);
    const Graphics::Recording drawing = record(layer, element);
    uncovered_.push_back(drawing);
    for (const Graphics::Recording& part : uncovered_) {
        stand.drawing = part;
        if (shows) stands_.push_back(stand);
    }
    uncovered_.clear();
    return true;
}

// Two things at the same place are one picture, like a cart and what it carries. They keep the game's order.
void HdView::join(Stand& stand) const {
    const auto is_part = [&](const Stand& other) {
        return other.x == stand.x && other.y == stand.y && other.level == stand.level && other.type->kind == ThingType::kStanding && !other.raised;
    };
    if (stand.type->kind != ThingType::kStanding || stand.raised) return;
    const auto found = std::find_if(stands_.begin(), stands_.end(), is_part);
    if (found != stands_.end()) stand.spot = found->spot;
}

// False if nothing of it can be seen. What goes from one room to another walks under the walls, but they end in this view. So it has
// to be cut off where they begin in the flat picture, and stays as high as the wall is there.
bool HdView::find_open(const Instance& instance, Stand& stand) const {
    const Things::Size size = things_.size_of(instance);
    if (size.height <= 0) return true;
    const double left = instance.x - size.left, top = instance.y - size.top;
    if (top > scene_.camera.y + Scene::kHeight + 2) return false;
    if (stand.level == kLevelHighest || stand.type->kind != ThingType::kStanding) return true;
    constexpr uint8_t kFrame = kCellWall | kCellAbove;  // of a door. It hides what goes through as the ceiling does
    const uint8_t cell = rooms_.cell_at(stand.middle, stand.spot.foot), walls = stand.low ? kCellWall : kCellRoof, all = walls | kCellAbove;
    const bool is_under = (cell & walls) || (cell & kFrame) == kFrame;
    if (!(cell & all)) {
        if (!(cell & kCellWall) && stand.spot.z > 0) find_ceiling(top, stand);
        return true;
    }
    const Rectangle whole{static_cast<float>(left), static_cast<float>(top), static_cast<float>(left + size.width), static_cast<float>(top + size.height)};
    Rectangle open;
    if (!rooms_.find_opening(all, stand.middle, stand.spot.foot, whole, open)) return !is_under;
    if (!stand.raised) {
        const double x = std::clamp<double>(stand.middle, open.left, open.right - 1), y = std::clamp<double>(stand.spot.foot, open.top, open.bottom - 1);
        stand.spot.z = things_.height_of(*stand.type, x, y, stand.low);
    }
    if (is_under) stand.open = open;
    return true;
}

// In a doorway, which rises with its wall, the head of a thing is under the ceiling already.
void HdView::find_ceiling(double top, Stand& stand) const {
    constexpr float kFar = 1e6f;
    double edge = std::floor(stand.spot.foot / kTile) * kTile;
    while (edge > top && !(rooms_.cell_at(stand.middle, edge - 1) & kCellRoof)) edge -= kTile;
    if (edge > top) stand.open = {-kFar, static_cast<float>(edge), kFar, kFar};
}

// Above the ceiling everything is being recorded already. That goes on in a new piece afterwards.
Graphics::Recording HdView::record(Layer& layer, const Element& element) {
    inside_ = true;
    if (floor_ == Atlas::kPlaces) over_.push_back(graphics_.end_recording());
    graphics_.begin_recording();
    picture_.draw_element(layer, element);
    const Graphics::Recording drawing = graphics_.end_recording();
    if (floor_ == Atlas::kPlaces) graphics_.begin_recording();
    inside_ = false;
    return drawing;
}

// The black from which the first picture in the rain appears.
void HdView::draw_curtain(Instance& intro) {
    const double dark = std::clamp(read_number(intro.find(curtain_), 0), 0.0, 1.0);
    if (dark <= 0 || floor_ < Atlas::kPlaces) return;
    const uint32_t black = static_cast<uint32_t>(std::lround(dark * 255)) << 24;
    const Graphics::Plain plain = graphics_.plain();
    const float left = static_cast<float>(scene_.camera.x), top = static_cast<float>(scene_.camera.y);
    Vertex* const corner = graphics_.quads(1, plain.texture);
    corner[0] = {left, top, black, plain.u, plain.v};
    corner[1] = {left + Scene::kWidth, top, black, plain.u, plain.v};
    corner[2] = {left + Scene::kWidth, top + Scene::kHeight, black, plain.u, plain.v};
    corner[3] = {left, top + Scene::kHeight, black, plain.u, plain.v};
}

// --- The picture -----------------------------------------------------------------------------------------------------

void HdView::end() {
    if (floor_ == Atlas::kPlaces) over_.push_back(graphics_.end_recording());
    std::stable_sort(stands_.begin(), stands_.end(), [](const Stand& a, const Stand& b) {
        return a.level != b.level ? a.level < b.level : a.spot.order < b.spot.order;
    });
    moment_.update(stands_);
    lighting_.update(scene_.camera.x, scene_.camera.y, pictures_, moment_, quality_);
    if (Instance* link = world_.first(things_.link())) {
        lens_.focus(scene_.camera.project(link->x, link->y - 8, 0).y / Scene::kHeight, jumped_ ? 1 : 0.2);
    }
    jumped_ = false;

    const double now = Stopwatch::now();
    choice.pass(now - last_picture_);
    last_picture_ = now;
    constexpr int kEvery = 15;  // waiting for the graphics processor costs time by itself
    if (choice.unknown() && global(wanted_quality_, 0) == 0) {
        // The game's first picture is black, so nobody sees that it stays a little longer.
        constexpr double kLongest = 0.3;
        for (double spent = 0; choice.unknown() && spent < kLongest;) spent += draw_timed();
        choice.decide();
        tested_ = true;
    } else if (choice.wants_time() && quality_ == choice.best() && pictures_ % kEvery == 0) {
        draw_timed();
    } else {
        draw_picture();
    }
    for (const Graphics::Recording& drawing : over_) graphics_.draw_recording(drawing, {});
    graphics_.release_recordings();
}

void HdView::draw_picture() {
    const int scene = scene_.draw(stands_, lighting_, moment_, pictures_);
    const float left = static_cast<float>(scene_.camera.x), top = static_cast<float>(scene_.camera.y);
    lens_.draw({scene, scene_.camera, lighting_, pictures_, global(blur_, 5) / 10}, {left, top, left + Scene::kWidth, top + Scene::kHeight});
}

// Reading a pixel waits until the graphics processor is through with everything that was drawn before.
double HdView::draw_timed() {
    const auto wait = [&] {
        uint8_t pixel[4];
        graphics_.read(picture_.application_surface(), {0, 0, 1, 1}, pixel);
    };
    wait();
    {
        const Stopwatch::Lap lap(watch_);
        draw_picture();
        wait();
    }
    const double seconds = watch_.take();
    choice.add(quality_, seconds);
    return seconds;
}

// --- For the game's scripts ------------------------------------------------------------------------------------------

TiltedCamera::Point HdView::game_camera() const {
    Instance* const camera = world_.first(things_.camera());
    return {read_number(camera ? camera->find(camera_x_) : nullptr, 0), read_number(camera ? camera->find(camera_y_) : nullptr, 0), 1};
}

TiltedCamera::Point HdView::point(double x, double y) const {
    const TiltedCamera::Point camera = game_camera();
    if (!on_) return {x - camera.x, y - camera.y, 1};
    return scene_.camera.project(camera.x, camera.y, x, y, 0);
}

TiltedCamera::Point HdView::follow(double x, double y) const {
    if (!on_) return {0, 0, 1};
    const TiltedCamera::Point camera = game_camera(), at = scene_.camera.project(camera.x, camera.y, x, y, rooms_.height_at(x, y, false));
    return {at.x - (x - camera.x) * at.size, at.y - (y - camera.y) * at.size, at.size};
}

Matrix HdView::shift(double x, double y) const {
    const TiltedCamera::Point camera = game_camera(), by = follow(x, y);
    const float size = static_cast<float>(by.size);
    return {{size, 0, 0, 0, 0, size, 0, 0, 0, 0, 1, 0, static_cast<float>(by.x + camera.x * (1 - by.size)),
             static_cast<float>(by.y + camera.y * (1 - by.size)), 0, 1}};
}

TiltedCamera::Point HdView::beside(double x, double y) const {
    Instance* const link = world_.first(things_.link());
    if (!on_ || !link) return {x, y, 1};
    const TiltedCamera::Point camera = game_camera(), by = follow(link->x, link->y);
    return {camera.x + (x - camera.x) * by.size + by.x, camera.y + (y - camera.y) * by.size + by.y, by.size};
}

void HdView::cover() {
    if (!inside_) return;
    uncovered_.push_back(graphics_.end_recording());
    graphics_.begin_recording();
}

void HdView::uncover() {
    if (!inside_) return;
    over_.push_back(graphics_.end_recording());
    graphics_.begin_recording();
}

}  // namespace beyond
