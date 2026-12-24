#include "view/hd_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "view/arcade_furniture.h"
#include "view/arcade_machines.h"
#include "view/flat_kinds.h"
#include "view/kinds.h"
#include "view/laying.h"
#include "view/passed.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr int kView = 1;       // the one that shows the room
constexpr float kOwnScale = 4;  // the game's own surfaces have so many units for one pixel of the room
constexpr const char* kFloorLayers[] = {"Tiles_Floor_Upper", "Tiles_Higher", "Tiles_Highest", "Tiles_Ceiling"};
constexpr double kBetweenFloors = 1400;  // the depth between the two
constexpr const char* kQualityNames[kQualities] = {"Low", "Medium", "High", "Best"};  // in the options
double mix(double a, double b, double part) { return a + (b - a) * part; }
}  // namespace

HdView::HdView(World& world, Drawing& drawing, Picture& picture)
    : world_(world), drawing_(drawing), graphics_(drawing.graphics), picture_(picture), shaders_(drawing.graphics), rooms_(world, drawing.graphics),
      games_(world.game), things_(world, rooms_, games_), lighting_(world, rooms_), staging_(world, rooms_), stairwell_(drawing.graphics, shaders_, world, rooms_),
      effects_(world, drawing, rooms_, lighting_),
      scene_(drawing.graphics, shaders_, rooms_), workshop_(rooms_, scene_.plants(), scene_.skins()),
      lens_(drawing.graphics, shaders_), fringe_(drawing.graphics, shaders_), wanted_(world.memory.names.number("NovaHDView")),
      wanted_quality_(world.memory.names.number("NovaHDQuality")), blur_(world.memory.names.number("NovaHDBlur")),
      room_(world.memory.names.number("CurrentRoomIndex")), camera_x_(world.memory.names.number("X")),
      camera_y_(world.memory.names.number("Y")), passes_(world.memory.names.number("RoomTransition")),
      end_x_(world.memory.names.number("TransitionEndX")), end_y_(world.memory.names.number("TransitionEndY")), frame_(world.memory.names.number("NovaFrame")),
      shown_width_(world.memory.names.number("NovaShownWidth")), shown_height_(world.memory.names.number("NovaShownHeight")),
      curtain_(world.memory.names.number("DarkScreenAlpha")), width_(world.memory.names.number("W")), height_(world.memory.names.number("H")),
      palette_(world.memory.names.number("Palette")), pond_(find_object(world.game, "oGemPondWater")) {
    scene_.camera.aim(1);
    watch_.on = true;
    picture.other = own_part();
}

Picture::Other HdView::own_part() {
    Picture::Other other;
    other.self = this;
    other.begin = [](void* self) { return static_cast<HdView*>(self)->begin_view(); };
    other.before = [](void* self, Layer& layer) { static_cast<HdView*>(self)->before(layer); };
    other.after = [](void* self, Layer& layer) { static_cast<HdView*>(self)->after(layer); };
    other.end = [](void* self) { static_cast<HdView*>(self)->end(); };
    other.element = [](void* self, Layer& layer, const Element& element) { return static_cast<HdView*>(self)->take(layer, element); };
    return other;
}

HdView::~HdView() {
    close();
    picture_.other = {};
}

double HdView::global(Name name, double otherwise) const { return read_number(world_.scripts.globals().find(name), otherwise); }

void HdView::rest(bool covers, bool is_used) {
    constexpr double kBriefly = 0.5;
    const double now = Stopwatch::now();
    if (is_used) used_ = now;
    shaders_.rest(covers && now - used_ > kBriefly ? ShaderTime::kCovered : ShaderTime::kAtRest);
    is_covered_ = is_covered_ || covers;
}

// A player's own choice counts at once. That of the program only changes on the way from one room to another or behind a page: another one needs all
// canvases and many models anew. So whoever turns his phone only gets other pixels.
HdView::Step HdView::next_step(const Size& shown) {
    const int own = std::clamp(static_cast<int>(global(wanted_quality_, 0)), 0, kQualities), place = rooms_.place(), window = steps_in(shown);
    const bool begins = !on_ || tested_, is_turned = window != window_scale_, is_unseen = place != place_ || is_covered_;
    place_ = place;
    sees_page_ = is_covered_;
    tested_ = is_covered_ = false;
    window_scale_ = window;
    choice.be_careful(shaders_.are_slow());
    choice.begin(window, own);
    const Quality quality = next_quality(on_ ? quality_ : shaders_.quality(), choice.best(), own > 0);
    if (is_expecting_) return {quality_, choice.scale()};  // as the title has made it
    if (begins || is_unseen || (own && quality != quality_)) return {quality, choice.scale()};
    return {quality_, is_turned ? choice.scale() : scale_};
}

// No picture waits for a shader. So it stays as it is, or begins like the title, until those of the best one are there. Where that is a lesser one
// because this takes too long, any that is there and still lower is better.
Quality HdView::next_quality(Quality present, Quality best, bool is_wanted) {
    const bool is_urgent = best < present, has_begun = (on_ || can_draw(present)) && !is_urgent;
    // The flat view in its place is worse than a picture that comes late.
    shaders_.ask_for(has_begun ? present : best, best, !on_ ? ShaderTime::kCovered : is_urgent || is_wanted ? ShaderTime::kAtRest : ShaderTime::kMoving);
    Quality next = best;
    while (next != present && next != Quality::kSmallest && !can_draw(next)) next = static_cast<Quality>(static_cast<int>(next) - 1);
    return can_draw(next) ? next : present;
}

// A test does not wait for anything.
bool HdView::can_draw(Quality quality) const { return !choice.on() || shaders_.ready(quality); }

const char* HdView::name_of(Quality quality) { return kQualityNames[static_cast<int>(quality)]; }

std::string HdView::looks() const {
    if (global(wanted_, 0) < 0.5) return "flat view";
    const int own = std::clamp(static_cast<int>(global(wanted_quality_, 0)), 0, kQualities);
    return own ? kQualityNames[own - 1] : std::string(kQualityNames[static_cast<int>(choice.best())]) + ", automatic";
}

std::string HdView::report() const {
    if (fitting_.scene.width == 0) return "the HD-2D view: no picture yet";
    const int own = static_cast<int>(global(wanted_quality_, 0));
    char text[160];
    std::snprintf(text, sizeof text, "the HD-2D view: %s quality, %s, %d x %d pixels shown as %d x %d, measured %.1f milliseconds for a picture",
                  kQualityNames[static_cast<int>(quality_)], own ? "as the player wants" : choice.on() ? "chosen by itself" : "as in every test",
                  fitting_.scene.width, fitting_.scene.height, fitting_.finished.width, fitting_.finished.height, choice.seconds() * 1000);
    return text + std::string(". ") + workshop_.report();
}

// How large the game shows the room. It says so from its second picture on.
Size HdView::shown_size() const {
    Instance* const renderer = world_.first(things_.renderer());
    const auto told = [&](Name name) { return read_whole(renderer ? renderer->find(name) : nullptr, 0); };
    if (told(shown_width_) > 0 && told(shown_height_) > 0) return {told(shown_width_), told(shown_height_)};
    if (expected_.height > 0) return expected_;
    const int height = std::min(picture_.window_height(), picture_.window_width() * 3 / 4);
    return {static_cast<int>(std::lround(height * 4 / 3.0)), height};
}

// The game brings the finished picture to the window through two surfaces of a fixed size, which get as many pixels as that has.
void HdView::set_detail(Graphics::Detail detail) {
    detail_ = detail;
    fit(picture_.application_surface());
    Instance* const renderer = world_.first(things_.renderer());
    fit(read_whole(renderer ? renderer->find(frame_) : nullptr, 0));
}

void HdView::fit(int surface) { graphics_.set_detail(surface, detail_); }

// The canvases for this, in place of others.
void HdView::open(Quality quality) {
    scene_.close();
    lens_.close();
    jumped_ = true;
    quality_ = quality;
    shaders_.choose(quality_);
    rooms_.use_leaves(is_full(quality_));
    scene_.open(quality_);
    workshop_.clear();
    workshop_.measure(choice.on());
    choice.look_again();
    effects_.open(quality_, shaders_.noise());
    lens_.open();
}

void HdView::close() {
    is_expecting_ = false;
    rooms_.clear();
    workshop_.clear();
    lighting_.clear();
    staging_.clear();
    effects_.clear();
    stairwell_.close();
    scene_.close();
    lens_.close();
}

bool HdView::expect(const KeptFloor& kept, const RoomModels& rooms, const Scene& scene, const Size& shown) {
    const Quality quality = shaders_.quality();  // that of the title, which has the same shaders
    if (on_ || !ready() || !can_draw(quality)) return false;
    const bool is_wanted = global(wanted_, 0) > 0.5;
    if (is_expecting_ && (!is_wanted || quality_ != quality)) close();
    if (!is_wanted) return false;
    // Each of these is enough for one picture on a slow device.
    if (!is_expecting_) {
        open(quality);
        is_expecting_ = true;
        learnt_ = 0;
        return true;
    }
    if (learnt_ < 2) {
        if (learnt_++ == 0) rooms_.learn(rooms);
        else scene_.learn(scene);
        return true;
    }
    expected_ = shown;
    scene_.set_size(fit_to(shown, quality_, choice.scale()).scene);
    const bool goes_on = world_.first(things_.camera()) && read_whole(rooms_.level().global(room_), -1) >= 0 && rooms_.level().floor() > 0;
    return (goes_on ? rooms_.expect_here() : rooms_.expect(world_, kept)) || scene_.prepare(scene_.size());
}

// --- While the game draws its layers ---------------------------------------------------------------------------------

bool HdView::begin_view() {
    if (world_.room.current_view == 0) begin_picture();
    if (!on_ || world_.room.current_view != kView) return false;
    const Camera* const camera = world_.cameras.find(world_.room.views[kView].camera);
    const RoomModel* const here = rooms_.current();
    constexpr double kJump = 64;
    left_ = camera->x;
    top_ = camera->y;
    const TiltedCamera::Point more = ahead();
    const double x = left_ + more.x, y = top_ + more.y;
    jumped_ = jumped_ || std::fabs(x - scene_.camera.x) + std::fabs(y - scene_.camera.y) > kJump;
    if (jumped_) {
        lighting_.clear();
        effects_.clear();
    }
    scene_.begin(x, y, passed_);
    // The view begins at the upper edge of a wall. The more of a room's end is open, the less it is lifted there.
    const double closed = here ? std::clamp(RoomModels::closed(*here, x) * 2 - 0.5, 0.0, 1.0) : 0;
    const double rim = here ? closed * std::clamp(1 - (y - here->top - 16) / 48, 0.0, 1.0) : 0;
    scene_.camera.aim(mix(scene_.camera.rim(), rim, jumped_ ? 1 : eased(0.15, passed_)));
    staging_.update(jumped_);
    const Stage& stage = staging_.stage();
    const Atlas& atlas = scene_.atlas;
    scene_.draw_plants_for(lighting_.rains());
    workshop_.work({atlas.x, atlas.y, atlas.x + Atlas::kWidth, atlas.y + Atlas::kHeight},
                   stage.hides_rooms() ? Workshop::Sight::kNothing : sees_page_ ? Workshop::Sight::kPage : Workshop::Sight::kRooms);
    scene_.camera.come_near({}, 1);
    TiltedCamera::Point around = scene_.camera.project(stage.spot.at.x, stage.spot.at.y, stage.spot.at.z);
    around.y += (scene_.camera.height() - around.y) * stage.low;
    scene_.camera.come_near(around, stage.near);
    effects_.begin(world_.steps_taken, scene_.camera);
    for (int i = 0; i < 4; i++) floors_[i] = world_.layers.find(kFloorLayers[i]);
    if (Instance* const pond = world_.first(pond_)) {
        const double wide = read_number(pond->find(width_), 0), high = read_number(pond->find(height_), 0);
        const Rectangle place{static_cast<float>(pond->x), static_cast<float>(pond->y), static_cast<float>(pond->x + wide), static_cast<float>(pond->y + high)};
        scene_.water.add_pond(pond->depth <= kBetweenFloors, place, read_whole(pond->find(palette_), 0) ? Liquid::kGreen : Liquid::kBlue);
    }
    floor_ = Atlas::kLower;
    sky_ = false;
    stands_.clear();
    falls_.clear();
    over_.clear();
    return true;
}

void HdView::begin_picture() {
    const bool on = ready() && global(wanted_, 0) > 0.5 && world_.first(things_.camera()) && static_cast<int>(global(room_, -1)) != -1;
    passed_ = on_ ? passed_since(steps_, world_.steps_taken) : 1;
    steps_ = world_.steps_taken;
    time_ += passed_;
    if (on_ && !on) {
        close();
        set_detail({});
    }
    if (!on) {
        on_ = false;
        return;
    }
    const Size shown = shown_size();
    const Step step = next_step(shown);
    if (!on_ && !can_draw(step.quality)) return;  // the flat picture stays a little longer
    if ((!on_ && !is_expecting_) || step.quality != quality_) open(step.quality);
    is_hidden_ = is_expecting_;
    is_expecting_ = false;
    scale_ = step.scale;
    fitting_ = fit_to(shown, quality_, scale_);
    scene_.set_size(fitting_.scene);
    on_ = true;
    set_detail({static_cast<float>(fitting_.finished.width) / (Scene::kWidth * kOwnScale),
                static_cast<float>(fitting_.finished.height) / (Scene::kHeight * kOwnScale)});
    things_.begin(passed_);
    const Camera* const camera = world_.cameras.find(world_.room.views[kView].camera);
    const TiltedCamera::Point more = ahead();
    if (camera) workshop_.begin(camera->x + more.x, camera->y + more.y, staging_.stage().hides_rooms(), passed_);  // as in the last one
}

void HdView::before(const Layer& layer) {
    if (floor_ == Atlas::kPlaces) return;
    for (int floor = Atlas::kUpper; floor <= Atlas::kRoof; floor++) {
        if (&layer == floors_[floor - 1]) floor_ = floor;
    }
    scene_.begin_flat(static_cast<Atlas::Place>(floor_));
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

bool HdView::take_tiles(const Layer& layer, TileMapThing& tiles) {
    const int map = rooms_.number_of(tiles);
    const float x = layer.x + tiles.x, y = layer.y + tiles.y;
    if (map < 0) {
        // The edges of pits, which are in no other map. This view has lava that ends at the walls by itself.
        if (!rooms_.has_lava()) return false;
        constexpr TileChoice kNoLava = {nullptr, [](const void*, int, int, uint32_t tile) { return Sheet::is_lava_edge(tile) ? 0u : tile; }, 0};
        tiles.map.draw(x, y, picture_.time(), kNoLava);
        return true;
    }
    return Laying{graphics_, scene_, rooms_, picture_.time()}.lay(map, tiles.map, x, y, static_cast<Atlas::Place>(floor_));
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
    if (instance.object == things_.intro()) {
        // It lays the night and the lightning over the whole picture. This view has its own light for both.
        record(layer, element);
        draw_curtain(instance);
        return true;
    }
    if (type.kind == ThingType::kHidden || type.kind == ThingType::kFall) {
        record(layer, element);
        if (type.kind == ThingType::kFall) falls_.push_back(things_.fall_of(instance));
        return true;
    }
    const Layer* const own = world_.layers.find(instance.lies_on);
    Stand stand;
    if (!own || !things_.find_stand(instance, *own, stand)) {
        // A floor that moves lies on the stones of the room. They must not show through, or nobody sees that it moves, and where to.
        if (type.kind == ThingType::kPainted && floor_ < Atlas::kPlaces) {
            const Atlas::Place place = static_cast<Atlas::Place>(floor_);
            FloorPiece piece;
            if ((place == Atlas::kLower || place == Atlas::kUpper) && things_.find_piece(instance, piece) && rooms_.is_ground(piece.part, place == Atlas::kLower)) {
                lay_piece(layer, element, piece);
                return true;
            }
            const Things::Size size = things_.size_of(instance);
            const float left = static_cast<float>(instance.x - size.left), top = static_cast<float>(instance.y - size.top);
            scene_.leave(place, {left, top, left + static_cast<float>(size.width), top + static_cast<float>(size.height)});
        }
        return !effects_.see_at_rest(instance);
    }
    join(stand);
    Stand guest;
    guest_ = things_.find_guest(instance, stand, guest);
    type_ = &type;
    const Graphics::Recording last = record(layer, element);
    pieces_.push_back({last, Things::kItself});
    type_ = nullptr;
    const bool is_sky = type.kind == ThingType::kSky;
    sky_ = sky_ || is_sky;
    const Things::Size size = things_.size_of(instance);
    const bool is_below = size.height > 0 && instance.y - size.top > scene_.camera.y + Scene::kHeight + 2;
    const bool wanted = effects_.see(instance, stand);
    const bool on_stair = type.hero && stair() != 0;
    if (wanted && (on_stair || stand.inside <= Stand::kGone) && !is_below && !(is_sky && quality_ != Quality::kSmallest)) {
        stand.mark = mark_;
        if (ripple_.sprite >= 0) things_.set_wading(ripple_.sprite, ripple_.y, stand);
        for (const Drawn& drawn : pieces_) {
            // Who hides draws nothing, and must not be given away by a shadow. The game's own shadow may be there before its owner is.
            if (drawn.drawing.count == 0 && (mark_.half <= 0 || guest_ >= 0 || pieces_.size() > 1)) continue;
            Stand& whose = drawn.piece == Things::kGuest ? guest : stand;
            whose.drawing = drawn.drawing;
            if (drawn.piece == Things::kItself) things_.add(instance, stand, stands_);
            else if (drawn.piece == Things::kGear) things_.add_gear(stand, stands_);
            else if (drawn.piece == Things::kLink) things_.add_link(stand, drawn.sprite, drawn.x, drawn.y, drawn.below, stands_);
            else stands_.push_back(guest);
        }
    }
    pieces_.clear();
    guest_ = -1;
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

// The game draws a dark spot under many things and a ring around who wades. This view has better shadows and better water.
bool HdView::leave_out(int sprite, double x, double y) {
    double half = 0;
    if (things_.is_shadow(sprite, half)) {
        if (guest_ < 0) mark_ = {half, x, y};
        return true;
    }
    if (things_.is_ripple(sprite)) {
        ripple_ = {sprite, y};
        return true;
    }
    if (effects_.hides(sprite)) return true;
    if (!type_) return false;
    if (type_->strung || type_->hovers) turn_to(Things::kLink, sprite, x, y);
    else turn_to(guest_ >= 0 && sprite == guest_ ? Things::kGuest : things_.is_gear(*type_, sprite) ? Things::kGear : Things::kItself);
    return false;
}

// Who plays at an arcade is drawn by the machine, and stands in front of it here. So does the player's shield in front of him, and every
// link of a chain where it is.
void HdView::turn_to(Things::Piece piece, int sprite, double x, double y) {
    if (piece == piece_.piece && piece != Things::kLink) return;
    end_piece();
    piece_ = {{}, piece, sprite, x, y, mark_.y};
}

void HdView::end_piece() {
    piece_.drawing = graphics_.end_recording();
    pieces_.push_back(piece_);
    graphics_.begin_recording();
}

// Above the ceiling everything is being recorded already. That goes on in a new piece afterwards.
Graphics::Recording HdView::record(Layer& layer, const Element& element) {
    inside_ = true;
    mark_ = {};
    ripple_ = {};
    drawing_.filter = {[](void* self, int sprite, double x, double y) { return static_cast<HdView*>(self)->leave_out(sprite, x, y); }, this};
    if (floor_ == Atlas::kPlaces) over_.push_back(graphics_.end_recording());
    graphics_.begin_recording();
    picture_.draw_element(layer, element);
    turn_to(Things::kItself);
    const Graphics::Recording drawing = graphics_.end_recording();
    drawing_.filter = {};
    if (floor_ == Atlas::kPlaces) graphics_.begin_recording();
    inside_ = false;
    return drawing;
}

// A piece of the floor is drawn where the game draws its own, in the middle of that. So what darkens the game's in a dark room darkens ours too.
void HdView::lay_piece(Layer& layer, const Element& element, const FloorPiece& piece) {
    struct Laid {
        HdView& view;
        const FloorPiece& piece;
    } laid{*this, piece};
    inside_ = true;
    drawing_.filter = {[](void* self, int, double, double) {
        const Laid& one = *static_cast<Laid*>(self);
        one.view.scene_.lay(static_cast<Atlas::Place>(one.view.floor_), one.piece);
        return true;
    }, &laid};
    picture_.draw_element(layer, element);
    drawing_.filter = {};
    inside_ = false;
}

// The black from which the first picture in the rain appears.
void HdView::draw_curtain(Instance& intro) {
    if (floor_ == Atlas::kPlaces) darken(std::clamp(read_number(intro.find(curtain_), 0), 0.0, 1.0));
}

void HdView::darken(double much) {
    if (much <= 0) return;
    const uint32_t black = static_cast<uint32_t>(std::lround(much * 255)) << 24;
    const Graphics::Plain plain = graphics_.plain();
    const float left = static_cast<float>(left_), top = static_cast<float>(top_);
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
    effects_.end(stands_, time_);
    lighting_.guests = effects_.lamps();
    lighting_.update(scene_.camera.x, scene_.camera.y, time_, staging_.stage(), passed_);
    lighting_.screens.update(stands_, static_cast<double>(time_), lighting_.open());
    focus();
    jumped_ = false;

    const double now = Stopwatch::now();
    choice.pass(now - last_picture_);
    last_picture_ = now;
    constexpr int kEvery = 15;  // waiting for the graphics processor costs time by itself
    if (shows_kinds_) {
        draw_picture();
    } else if (staging_.stage().is_black() || is_hidden_) {
        draw_picture();  // it takes no time, and would say nothing about the others
    } else if (choice.unknown()) {
        // The game's first picture is black, so nobody sees that it stays a little longer.
        constexpr double kLongest = 0.3;
        for (double spent = 0; choice.unknown() && spent < kLongest;) spent += draw_timed();
        choice.decide();
        tested_ = true;
    } else if (choice.wants_time() && scale_ == choice.scale() && ++untimed_ >= kEvery) {
        untimed_ = 0;
        draw_timed();
    } else {
        draw_picture();
    }
    for (const Graphics::Recording& drawing : over_) graphics_.draw_recording(drawing, {});
    graphics_.release_recordings();
}

void HdView::focus() {
    const Instance* const link = world_.first(things_.link());
    if (!link) return;
    const auto row_of = [&](double x, double y) { return scene_.camera.project(x, y - 8, 0).y / Scene::kHeight; };
    double boss = 1;
    for (const Stand& stand : stands_) {
        if (stand.type->boss) boss = std::min(boss, row_of(stand.middle, stand.spot.y));
    }
    lens_.focus(row_of(link->x, link->y), boss, lighting_.between_walls(), jumped_ ? 1 : eased(0.2, passed_));
}

// What runs on the machines that are in the picture, and their painted glass
void HdView::play_games() {
    uint32_t scenes = 0, looks = 0;
    for (const Stand& stand : stands_) {
        if (!stand.form || stand.cell.width == 0) continue;
        const ThingShape shape = stand.form->shape;
        ArcadeScenes::lay_front(graphics_, stand.drawing, stand.left, stand.top, shape, is_full(quality_));
        if (stand.form->frame < 0 || shape == ThingShape::kClawMachine || !(is_arcade_machine(shape) || is_arcade_furniture(shape))) continue;
        scenes |= 1u << (stand.form->frame & 15);
        if (has_glass(shape)) looks |= 1u << (stand.form->frame >> 4);
    }
    if (looks) games_.lay_glass(drawing_, looks);
    if (scenes) games_.lay(drawing_, scenes, static_cast<double>(time_), things_.beats());
}

void HdView::draw_picture() {
    const Instance* const link = world_.first(things_.link());
    Scene::Contents contents{stands_, falls_, lighting_, staging_.stage(), effects_, time_, sky_, link != nullptr, link ? link->x : 0, link ? link->y : 0};
    contents.screens = {this, [](void* self) { static_cast<HdView*>(self)->play_games(); }};
    const float left = static_cast<float>(left_), top = static_cast<float>(top_);
    const Rectangle all{left, top, left + Scene::kWidth, top + Scene::kHeight};
    if (shows_kinds_) {
        contents.kinds = kinds_.get();
        kinds_->begin();
        kinds_->show(scene_.draw(contents), all);
        kinds_->end();
        return;
    }
    const Stage& stage = staging_.stage();
    if (stage.is_black() || is_hidden_) {  // the end of the adventure, and the moment between two circles
        darken(1);
        return;
    }
    const double blur = global(blur_, 5) / 10;
    if (stage.stair.light > 0) {
        stairwell_.look(stage, stands_, time_);
        const int scene = scene_.draw_stair(stairwell_, time_);
        lens_.draw({scene, stairwell_.camera(), stairwell_.lighting(), stairwell_.stage(), time_, blur}, all);
        return;
    }
    lens_.draw({scene_.draw(contents), scene_.camera, lighting_, stage, time_, blur}, all);
    const TiltedCamera::Point spot = scene_.camera.project(stage.spot.at.x, stage.spot.at.y, stage.spot.at.z);
    constexpr int kBars = 16;  // two that are too thin to be seen (NovaSides_Light)
    const Size shown = shown_size();
    const bool beside = picture_.window_width() - shown.width >= kBars, above = picture_.window_height() - shown.height >= kBars;
    fringe_.draw({stage.edges, scene_.camera, lighting_, static_cast<float>(time_ % 100000), beside, above, passed_}, static_cast<float>(spot.x) / Scene::kWidth,
                 static_cast<float>(spot.y) / Scene::kHeight, all);
}

// In the flat view this one has no part, so there somebody else takes its place.
void HdView::show_kinds(bool on) {
    if (!kinds_) {
        kinds_ = std::make_unique<Kinds>(graphics_, shaders_, world_.game);
        flat_kinds_ = std::make_unique<FlatKinds>(world_, drawing_, picture_, things_, *kinds_);
    }
    shows_kinds_ = on;
    picture_.other = on && !on_ ? flat_kinds_->other() : own_part();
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

TiltedCamera::Point HdView::ahead() const {
    constexpr double kAcross = 256, kDown = 240;  // from one room to the next
    Instance* const camera = world_.first(things_.camera());
    if (!camera || read_number(camera->find(passes_), 0) == 0) return {0, 0, 1};
    const auto pass = [&](double now, Name end, double whole) {
        const double left = read_number(camera->find(end), now) - now;
        return left - std::copysign(whole, left) * (1 - TiltedCamera::passage(std::clamp(1 - std::fabs(left) / whole, 0.0, 1.0)));
    };
    const TiltedCamera::Point game = game_camera();
    return {pass(game.x, end_x_, kAcross), pass(game.y, end_y_, kDown), 1};
}

// Where the upper floor is open, one stands on the lower one, unless a bridge leads over it.
bool HdView::is_low(double x, double y) const {
    Spot bridge;
    return rooms_.is_low(x, y) && !rooms_.find_spot(x, y, false, bridge);
}

TiltedCamera::Point HdView::point(double x, double y) const {
    const TiltedCamera::Point camera = game_camera();
    if (!on_) return {x - camera.x, y - camera.y, 1};
    const TiltedCamera::Point more = ahead();
    return scene_.camera.project(camera.x + more.x, camera.y + more.y, x, y, is_low(x, y) ? kLowerFloor : 0);
}

TiltedCamera::Point HdView::follow(double x, double y) const {
    if (!on_) return {0, 0, 1};
    const TiltedCamera::Point camera = game_camera(), more = ahead();
    const TiltedCamera::Point at = scene_.camera.project(camera.x + more.x, camera.y + more.y, x, y, rooms_.height_at(x, y, is_low(x, y)));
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

double HdView::stair() const {
    const Stage::Stair& stair = staging_.stage().stair;
    return on_ && stair.light > 0 ? static_cast<double>(stair.side) * (1 + static_cast<double>(stair.walked)) : 0;
}

double HdView::light_beside(bool is_beside) const {
    if (!on_) return 1;
    const Stage& stage = staging_.stage();
    const Spotlight& spot = stage.spot;
    const TiltedCamera::Point at = scene_.camera.project(spot.at.x, spot.at.y, spot.at.z);
    const double way = is_beside ? std::min(at.x, Scene::kWidth - at.x) : std::min(at.y, Scene::kHeight - at.y) / static_cast<double>(spot.high);
    return static_cast<double>(stage.beside(static_cast<float>(way / std::max(static_cast<double>(spot.reach) * at.size, 1.0))));
}

void HdView::cover() {
    if (!inside_) return;
    end_piece();
}

void HdView::uncover() {
    if (!inside_) return;
    over_.push_back(graphics_.end_recording());
    graphics_.begin_recording();
}

}  // namespace beyond
