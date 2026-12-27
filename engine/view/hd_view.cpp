#include "view/hd_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "view/arcade_furniture.h"
#include "view/arcade_machines.h"
#include "view/flat_kinds.h"
#include "view/heights.h"
#include "view/kinds.h"
#include "view/laying.h"
#include "view/passed.h"
#include "view/read.h"
#include "view/shader_tools.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr int kView = 1;       // the one that shows the room
constexpr float kOwnScale = 4;  // the game's own surfaces have so many units for one pixel of the room
constexpr uint32_t kBlack = 0xff000000;
constexpr const char* kFloorLayers[] = {"Tiles_Floor_Upper", "Tiles_Higher", "Tiles_Highest", "Tiles_Ceiling"};
constexpr double kBetweenFloors = 1400;  // the depth between the two
constexpr const char* kQualityNames[kQualities] = {"Low", "Medium", "High", "Best"};  // in the options
double mix(double a, double b, double part) { return a + (b - a) * part; }
}  // namespace

HdView::HdView(World& world, Drawing& drawing, Picture& picture)
    : world_(world), drawing_(drawing), graphics_(drawing.graphics), picture_(picture), shaders_(drawing.graphics), rooms_(world, drawing.graphics),
      games_(world.game), things_(world, rooms_, games_), lighting_(world, rooms_, &draughts_), staging_(world, rooms_), stairwell_(drawing.graphics, shaders_, world, rooms_),
      effects_(world, drawing, rooms_, lighting_, &tossing_),
      scene_(drawing.graphics, shaders_, rooms_), workshop_(shaders_, rooms_, scene_.plants(), scene_.shades(), scene_.returned(), scene_.skins()),
      lens_(drawing.graphics, shaders_), fringe_(drawing.graphics, shaders_), wanted_(world.memory.names.number("NovaHDView")),
      wanted_quality_(world.memory.names.number("NovaHDQuality")), blur_(world.memory.names.number("NovaHDBlur")),
      room_(world.memory.names.number("CurrentRoomIndex")), camera_x_(world.memory.names.number("X")),
      camera_y_(world.memory.names.number("Y")), passes_(world.memory.names.number("RoomTransition")),
      end_x_(world.memory.names.number("TransitionEndX")), end_y_(world.memory.names.number("TransitionEndY")), frame_(world.memory.names.number("NovaFrame")),
      shown_width_(world.memory.names.number("NovaShownWidth")), shown_height_(world.memory.names.number("NovaShownHeight")),
      shown_left_(world.memory.names.number("NovaShownLeft")), shown_top_(world.memory.names.number("NovaShownTop")), around_(world.memory.names.number("NovaAround")), leaves_(world.memory.names.number("OutsideCameraDestroy")),
      curtain_(world.memory.names.number("DarkScreenAlpha")), width_(world.memory.names.number("W")), height_(world.memory.names.number("H")),
      palette_(world.memory.names.number("Palette")), pond_(find_object(world.game, "oGemPondWater")), forest_(drawing.graphics, shaders_), window_(drawing.graphics), between_(drawing.graphics) {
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

// Nothing changes in front of somebody who can act: neither the quality nor the number of pixels, whatever has been found out about the computer. That waits
// until the rooms are in the dark, and comes then if its shaders are there. What the player chooses comes at once, and as long as those are missing the
// game stands still (Play::holds). In another window only the pixels change.
HdView::Step HdView::next_step(const Size& shown) {
    const int own = std::clamp(static_cast<int>(global(wanted_quality_, 0)), 0, kQualities), window = steps_in(shown);
    const bool is_chosen = !on_ || own != own_, is_turned = window != std::exchange(window_scale_, window);
    sight_ = std::exchange(covered_, Workshop::Sight::kRooms);
    choice.be_careful(shaders_.are_slow());
    choice.begin(window, own);
    if (is_expecting_) {
        own_ = own;
        return {quality_, choice.scale(quality_)};  // as the title has made it
    }
    const Quality best = choice.best();
    shaders_.ask_for(is_chosen ? best : quality_);
    const bool is_there = can_draw(best);
    if (is_there) own_ = own;
    if (!on_ || (is_there && (is_chosen || is_black()))) return {best, choice.scale()};
    return {quality_, is_turned || is_black() ? choice.scale(quality_) : scale_};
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

bool HdView::take_size(Size& scene) {
    scene = fitting_.scene;
    if (scene == told_) return false;
    told_ = scene;
    return true;
}

// How large the game shows the room. It says so from its second picture on.
Size HdView::shown_size() const {
    Instance* const renderer = world_.first(things_.renderer());
    const auto told = [&](Name name) { return read_whole(renderer ? renderer->find(name) : nullptr, 0); };
    if (told(shown_width_) > 0 && told(shown_height_) > 0) return {told(shown_width_), told(shown_height_)};
    if (expected_.shown.height > 0) return expected_.shown;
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

void HdView::fit(int surface) {
    graphics_.set_fleeting(surface);
    graphics_.set_detail(surface, detail_);
    graphics_.set_bright(surface, graphics_.is_bright(picture_.application_surface()));
}

// The canvases for this, in place of others.
void HdView::open(Quality quality) {
    scene_.close();
    lens_.close();
    jumped_ = true;
    quality_ = quality;
    shaders_.choose(quality_);
    rooms_.use_leaves(is_full(quality_));
    scene_.open(quality_);
    scene_.lay_anew();
    workshop_.clear();
    workshop_.measure(choice.on());
    effects_.open(quality_, shaders_.noise());
    lens_.open(static_cast<int>(std::lround(scene_.camera.width())), static_cast<int>(std::lround(scene_.camera.height())));
}

void HdView::close() {
    is_expecting_ = false;
    rooms_.clear();
    workshop_.clear();
    lighting_.clear();
    staging_.clear();
    effects_.clear();
    tossing_.clear();
    between_.clear();
    signs_.clear();
    stairwell_.close();
    scene_.close();
    lens_.close();
    window_.close();
    forest_.close();
}

bool HdView::expect(const KeptFloor& kept, const RoomModels& rooms, const Scene& scene, const Size& shown, int left, int top) {
    const Quality quality = shaders_.quality();  // that of the title, which has the same shaders
    if (on_ || !ready() || !can_draw(quality)) return false;
    const bool is_wanted = global(wanted_, 0) > 0.5;
    if (is_expecting_ && (!is_wanted || quality_ != quality)) close();
    if (!is_wanted) return false;
    const Picture::Whole& whole = picture_.whole();
    expected_ = {{whole.width, whole.height}, left < 0 ? -1 : whole.left + left, whole.top + top, shown};
    // Each of these is enough for one picture on a slow device.
    if (!is_expecting_) {
        fitting_ = fit_to(shown, quality, choice.scale(quality));
        look_around(beside(shown));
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
    fitting_ = fit_to(shown, quality_, choice.scale(quality_));
    fit_scene(shown);
    const bool goes_on = world_.first(things_.camera()) && read_whole(rooms_.level().global(room_), -1) >= 0 && rooms_.level().floor() > 0;
    if ((goes_on ? rooms_.expect_here() : rooms_.expect(world_, kept)) || (goes_on && scene_.shades().prepare(lighting_)) || scene_.prepare(scene_.size())) return true;
    open_forest(goes_on ? rooms_.level().floor() : 0);
    return forest_.prepare(true);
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
    const TiltedCamera::Point at = place_of_camera();
    const double x = at.x, y = at.y;
    jumped_ = jumped_ || std::fabs(x - place_x_) + std::fabs(y - place_y_) > kJump;
    place_x_ = x;
    place_y_ = y;
    if (jumped_) {
        lighting_.clear();
        effects_.clear();
        draughts_.clear();
        tossing_.clear();
        between_.clear();
        signs_.clear();
    }
    scene_.begin(x, y, passed_);
    // The view begins at the upper edge of a wall. The more of a room's end is open, the less it is lifted there.
    const double closed = here ? std::clamp(RoomModels::closed(*here, x) * 2 - 0.5, 0.0, 1.0) : 0;
    const double rim = here ? closed * std::clamp(1 - (y - here->top - 16) / 48, 0.0, 1.0) : 0;
    scene_.camera.aim(mix(scene_.camera.rim(), rim, jumped_ ? 1 : eased(0.15, passed_)));
    staging_.shows_around = goes_on();
    staging_.update(jumped_, lighting_.lamps(), scene_.flames_on_walls());
    const Stage& stage = staging_.stage();
    scene_.draw_plants_for(lighting_.rains());
    workshop_.share(can_glide());
    workshop_.work(laid_out(), stage.hides_rooms() ? Workshop::Sight::kNothing : sight_);
    if (stage.hides_rooms() || scene_.water.is_dry()) shaders_.lay_beds();
    scene_.camera.come_near({}, 1);
    TiltedCamera::Point around = scene_.camera.project(stage.spot.at.x, stage.spot.at.y, stage.spot.at.z);
    around.y += (scene_.camera.height() - scene_.camera.sides().bottom - around.y) * stage.low;
    scene_.camera.come_near(around, is_coarse() ? 1 : stage.near);  // where every pixel of a figure is one of the scene none can become a little larger
    effects_.begin(last_, scene_.camera);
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
    passed_ = on_ ? passed_since(last_, staging_.now()) : 1;
    last_ = staging_.now();
    time_ += passed_;
    if (on_ && !on) close();
    if (!on) {
        on_ = false;
        told_in_.reset();
        set_detail({});
        return;
    }
    const Size shown = shown_size();
    const Step step = next_step(shown);
    if (!on_ && !can_draw(step.quality)) return;  // the flat picture stays a little longer
    fitting_ = fit_to(shown, step.quality, step.scale);
    const bool is_other = look_around(beside(shown));
    if ((!on_ && !is_expecting_) || step.quality != quality_ || is_other) open(step.quality);
    else if (shaders_.has_other_light() && can_draw(quality_)) shaders_.choose(quality_);
    is_hidden_ = is_expecting_;
    is_expecting_ = false;
    scale_ = step.scale;
    fit_scene(shown);
    open_forest(rooms_.level().floor());
    while (forest_.prepare() && !choice.on()) continue;
    on_ = true;
    set_detail({static_cast<float>(fitting_.finished.width) / (Scene::kWidth * kOwnScale),
                static_cast<float>(fitting_.finished.height) / (Scene::kHeight * kOwnScale)});
    things_.begin(passed_);
    if (world_.cameras.find(world_.room.views[kView].camera)) {
        const TiltedCamera::Point at = place_of_camera();
        workshop_.begin(at.x, at.y, staging_.stage().hides_rooms(), lighting_, passed_);  // as in the last one
    }
}

// The corner of the game's picture in the rooms. This is the one place that says where the eye is.
TiltedCamera::Point HdView::place_of_camera() const {
    const Camera* const camera = world_.cameras.find(world_.room.views[kView].camera);
    const TiltedCamera::Point more = ahead();
    return {camera->x + more.x, camera->y + more.y, 1};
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
        scene_.tile_light().draw(tiles.map, x, y, picture_.time(), kNoLava);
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
    if (type.kind == ThingType::kHidden || type.kind == ThingType::kFall || things_.is_out_of_sight(instance, layer)) {
        record(layer, element);
        if (type.kind == ThingType::kFall) falls_.push_back(things_.fall_of(instance));
        return true;
    }
    const float stays = type.flies && window_.is_there() ? staying(instance, type) : 1;
    const bool is_elsewhere = stays == 1 && rooms_.is_elsewhere(instance.x, instance.y);
    const Layer* const own = world_.layers.find(instance.lies_on);
    Stand stand;
    if (!own || !things_.find_stand(instance, *own, stand)) {
        if (is_elsewhere) {
            const Graphics::Recording drawing = record(layer, element);
            if (is_on_stage(drawing)) graphics_.draw_recording(drawing, {});
            else graphics_.draw_elsewhere(drawing);
            return true;
        }
        for (const Rectangle& part : things_.sunk_parts(instance)) {
            scene_.water.add_plate(floor_ == Atlas::kUpper, part);
            // The stones below must not show through.
            if (floor_ < Atlas::kPlaces) scene_.leave(static_cast<Atlas::Place>(floor_), part, rooms_.is_ground(part, floor_ == Atlas::kLower) ? GroundStyle::kSunk : GroundStyle::kNothing);
        }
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
    if (!type.hero && !stand.borne) stand.there = stays * rooms_.shown_at(stand.middle, stand.spot.y).there;
    Stand guest;
    guest_ = things_.find_guest(instance, stand, guest);
    cutting_ = things_.cut_at_switch(instance);
    const auto draw = [&] {
        type_ = &type;
        const Graphics::Recording last = record(layer, element);
        type_ = nullptr;
        pieces_.push_back({last, Things::kItself});
    };
    draw();
    if (is_elsewhere && std::none_of(pieces_.begin(), pieces_.end(), [&](const Drawn& drawn) { return is_on_stage(drawn.drawing); })) {
        for (const Drawn& drawn : pieces_) graphics_.draw_elsewhere(drawn.drawing);
        pieces_.clear();
        guest_ = -1;
        return true;
    }
    if (type.hero && mark_.half <= 0 && pieces_.size() == 1 && pieces_[0].drawing.count == 0 && things_.unhide(instance)) {
        pieces_.clear();
        draw();
        things_.hide(instance);
        stand.blinks = true;
    }
    const bool is_sky = type.kind == ThingType::kSky;
    sky_ = sky_ || is_sky;
    const Things::Size size = things_.size_of(instance);
    const bool is_below = size.height > 0 && instance.y - size.top > scene_.camera.floor() + 2;
    constexpr float kFaint = 0.5f;  // It has no light around it any more.
    const bool wanted = stays < kFaint || effects_.see(instance, stand);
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
            else if (drawn.piece == Things::kLink) things_.add_link(stand, drawn.sprite, drawn.x, drawn.y, drawn.below, stands_);
            else if (drawn.piece == Things::kPart) things_.add_part(instance, stand, drawn.sprite, drawn.x, drawn.y, stands_);
            else if (drawn.piece == Things::kGuest) stands_.push_back(guest);
            else things_.add_gear(stand, drawn.piece, stands_);
        }
    }
    pieces_.clear();
    guest_ = -1;
    return true;
}

// Whether somebody whose place is in another room (RoomModels::is_elsewhere) shows himself here all the same, by the foot of what he draws. The player's
// death and messages have no place of their own, and lie at 0, 0. Whoever runs around on the screen of a machine has one there, and only draws on that.
bool HdView::is_on_stage(const Graphics::Recording& drawing) const {
    const Rectangle part = graphics_.extent_of(drawing).part;
    return part.right > part.left && !rooms_.is_elsewhere((part.left + part.right) / 2, part.bottom);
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
    else if (things_.is_part(*type_, sprite)) turn_to(Things::kPart, sprite, x, y);
    else turn_to(guest_ >= 0 && sprite == guest_ ? Things::kGuest : things_.gear_of(*type_, sprite));
    return draw_cutting() && sprite == guest_;
}

// With the shader that the game has set for its own picture. False if there is none, or none any more.
bool HdView::draw_cutting() {
    const Things::Cutting one = cutting_;
    cutting_ = {};
    if (one.sprite < 0) return false;
    if (one.wide == 0) drawing_.sprite(one.sprite, one.picture, one.x, one.y);
    else drawing_.sprite_part(one.sprite, one.picture, one.left, one.top, one.wide, one.tall, one.x, one.y);
    return true;
}

// Who plays at an arcade is drawn by the machine, and stands in front of it here. So does the player's shield in front of him, and every
// link of a chain and every part with a body of its own where it is.
void HdView::turn_to(Things::Piece piece, int sprite, double x, double y) {
    if (piece == piece_.piece && piece != Things::kLink && piece != Things::kPart) return;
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
    const Graphics::Plain plain = graphics_.plain();
    put_part(graphics_, plain.texture, own_picture(), {plain.u, plain.v, plain.u, plain.v}, static_cast<uint32_t>(std::lround(much * 255)) << 24);
}

// The place of the finished picture in the game's room
Rectangle HdView::own_picture() const {
    const float left = static_cast<float>(left_), top = static_cast<float>(top_);
    return {left, top, left + Scene::kWidth, top + Scene::kHeight};
}

// --- The picture -----------------------------------------------------------------------------------------------------

void HdView::end() {
    if (floor_ == Atlas::kPlaces) over_.push_back(graphics_.end_recording());
    covers_.clear();
    if (window_.is_there()) {
        for (const Graphics::Recording& drawing : over_) graphics_.add_covers(drawing, own_picture(), covers_);
    }
    if (part_.glides) Between::number(stands_);
    tossing_.move(stands_, scene_.camera, effects_.passed());
    std::stable_sort(stands_.begin(), stands_.end(), [](const Stand& a, const Stand& b) {
        return a.level != b.level ? a.level < b.level : a.spot.order < b.spot.order;
    });
    effects_.end(stands_, time_);
    stir();
    lighting_.guests = effects_.lamps();
    lighting_.see_over(scene_.camera.rim());
    lighting_.update(place_x_, place_y_, time_, staging_.stage(), passed_);
    constexpr float kByLamplight = 0.4f;  // the sun outshines a screen more than lamps do
    lighting_.screens.update(stands_, static_cast<double>(time_), lighting_.open() * (lighting_.is_last_evening() ? kByLamplight : 1));
    focus();
    jumped_ = false;
    if (!part_.glides) between_.clear();
    else if (!between_.learn(stands_, scene_.camera, staging_.stage(), passed_)) signs_.clear();  // What is written there goes with the rooms.
    signs_.begin(passed_, static_cast<double>(shown_size().height) / Scene::kHeight);

    const double now = Stopwatch::now();
    choice.pass(now - last_picture_);
    last_picture_ = now;
    constexpr int kEvery = 15;  // waiting for the graphics processor costs time by itself
    if (SteadyTime* const times = std::exchange(asked_, nullptr)) {
        constexpr double kAtOnce = 0.05;  // seconds
        for (double spent = 0; !times->is_known() && spent < kAtOnce;) {
            const double seconds = draw_timed();
            times->add(seconds);
            spent += seconds;
        }
    } else if (shows_kinds_) {
        draw_picture();
    } else if (staging_.stage().is_black() || is_hidden_) {
        draw_picture();  // it takes no time, and would say nothing about the others
    } else if (choice.wants_time() && !staging_.linger.goes_on() && ++untimed_ >= kEvery) {
        untimed_ = 0;
        const Rectangle game = window_.game_part();
        choice.add(quality_, scale_, draw_timed(), 1.0 - static_cast<double>((game.right - game.left) * (game.bottom - game.top)));
    } else {
        draw_picture();
    }
    if (part_.goes_on && can_glide()) {
        place_ = graphics_.settings();
        graphics_.keep_rest();
    }
    for (const Graphics::Recording& drawing : over_) graphics_.draw_recording(drawing, {});
    graphics_.release_recordings();
}

// --- Pictures between two steps --------------------------------------------------------------------------------------

void HdView::show_part(const ShownPart& part) {
    part_ = part;
    is_drawn_around_ = false;
    effects_.keep(part.glides);
}

bool HdView::can_glide() const {
    return part_.glides && on_ && !shows_kinds_ && !is_hidden_ && !staging_.stage().hides_rooms() && !staging_.linger.goes_on();
}

bool HdView::draw_again(double much) {
    if (!graphics_.has_rest() || !place_) return false;
    const Graphics::Settings before = graphics_.settings();
    graphics_.set_settings(*place_);
    part_.much = much;
    again_ = true;
    draw_picture();
    again_ = false;
    graphics_.draw_rest(signs_.look_back(early()));
    graphics_.set_settings(before);
    return true;
}

// After the last picture of a step, while the chip draws it, there is time for what the player does not see yet.
void HdView::work_ahead(double seconds) {
    const Graphics::Settings before = graphics_.settings();
    workshop_.work_ahead(laid_out(), seconds);
    graphics_.set_settings(before);
    place_.reset();  // the rooms are not those of this step any more
}

// The part of the engine's room that the flat pictures reach
Rectangle HdView::laid_out() const {
    const Atlas& atlas = scene_.atlas;
    return {atlas.x, atlas.y, atlas.x + static_cast<float>(atlas.part.width), atlas.y + static_cast<float>(atlas.part.height)};
}

// Everything that moves is where it was so many steps before the newest one, or with 0 where that has it.
void HdView::look_back(float early) {
    between_.look_back(early, stands_, scene_.camera);
    lighting_.look_back(early);
    effects_.look_back(early);
}

// What the effects have seen goes on through the air.
void HdView::stir() {
    if (const RoomModel* const here = rooms_.current()) {
        const Rectangle room{static_cast<float>(here->left), static_cast<float>(here->top), static_cast<float>(here->right), static_cast<float>(here->bottom)};
        for (const Happening& one : effects_.happenings()) draughts_.add(one, room);
        for (const Happening& one : staging_.slams()) draughts_.add(one, room);
    }
    draughts_.step(effects_.passed());
}

void HdView::focus() {
    const Instance* const link = world_.first(things_.link());
    if (!link) return;
    const auto row_of = [&](double x, double y) { return (scene_.camera.project(x, y - 8, 0).y - scene_.camera.sides().top) / Scene::kHeight; };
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

void HdView::finish(int scene, const TiltedCamera& camera, const Lighting& lighting, const Stage& stage, const Rectangle& to, float early) {
    Lens::Sources from{scene, camera, lighting, stage, time_, global(blur_, 5) / 10};
    from.early = early;
    if (is_coarse()) {
        from.enlarged = {static_cast<float>(fitting_.finished.width) / static_cast<float>(fitting_.scene.width),
                         static_cast<float>(fitting_.finished.height) / static_cast<float>(fitting_.scene.height)};
    }
    from.around = &window_;
    lens_.draw(from, to);
}

// So many steps before the newest one lies the present picture.
float HdView::early() const { return can_glide() ? static_cast<float>(std::clamp(1 - part_.much, 0.0, 1.0)) : 0; }

void HdView::draw_picture() {
    const float early = this->early();
    if (early > 0) look_back(early);
    draw_rooms(early);
    if (early > 0) look_back(0);
}

void HdView::draw_rooms(float early) {
    const Instance* const link = world_.first(things_.link());
    const Stage& stage = early > 0 ? between_.stage() : staging_.stage();
    Scene::Contents contents{stands_, falls_, lighting_, stage, effects_, time_, sky_, link != nullptr, link ? link->x : 0, link ? link->y : 0};
    contents.screens = {this, [](void* self) { static_cast<HdView*>(self)->play_games(); }};
    contents.again = again_;
    contents.early = early;
    contents.left_x = between_.left_for_player().across;
    contents.left_y = between_.left_for_player().down;
    contents.last = lens_.blurred();
    contents.grove = forest_.grove();
    contents.air = Heights::air(lighting_.night(), lighting_.fireworks());
    const TiltedCamera& camera = scene_.camera;
    const Rectangle own = own_picture();
    if (shows_kinds_) {
        contents.kinds = kinds_.get();
        kinds_->begin();
        kinds_->show(scene_.draw(contents), own, camera.own_part());
        kinds_->end();
        return;
    }
    if (stage.is_black() || is_hidden_) {  // the end of the adventure, and the moment between two circles
        darken(1);
        window_.cover(kBlack);
        return;
    }
    if (stage.stair.light > 0) {
        stairwell_.look(stage, stands_, time_, camera.sides());
        finish(scene_.draw_stair(stairwell_, time_), stairwell_.camera(), stairwell_.lighting(), stairwell_.stage(), own);
    } else {
        finish(scene_.draw(contents), camera, lighting_, stage, own, early);
        const TiltedCamera::Point spot = camera.project(stage.spot.at.x, stage.spot.at.y, stage.spot.at.z);
        constexpr int kBars = 16;  // two that are too thin to be seen (NovaSides_Light)
        const Size shown = shown_size();
        const bool has_bars = !window_.is_there(), beside = has_bars && picture_.window_width() - shown.width >= kBars, above = has_bars && picture_.window_height() - shown.height >= kBars;
        fringe_.draw({stage.edges, camera, lighting_, window_, static_cast<float>(time_ % 100000) - early, beside, above, again_ ? 0 : passed_}, static_cast<float>(spot.x / camera.width()),
                     static_cast<float>(spot.y / camera.height()), own);
    }
    for (const uint32_t colour : covers_) window_.cover(colour);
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

// Gives how long it took. Reading a pixel waits until the graphics processor is through with everything that was drawn before.
double HdView::draw_timed() {
    const auto wait = [&] {
        uint8_t pixel[4];
        graphics_.read(picture_.application_surface(), {0, 0, 1, 1}, pixel);
    };
    const double begun = Stopwatch::now();
    wait();
    {
        const Stopwatch::Lap lap(watch_);
        draw_picture();
        wait();
    }
    measuring_ += Stopwatch::now() - begun;
    return watch_.take();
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
    return scene_.camera.in_game(camera.x + more.x, camera.y + more.y, x, y, is_low(x, y) ? kLowerFloor : 0);
}

TiltedCamera::Point HdView::follow(double x, double y) const {
    if (!on_) return {0, 0, 1};
    const TiltedCamera::Point camera = game_camera(), more = ahead();
    const TiltedCamera::Point at = scene_.camera.in_game(camera.x + more.x, camera.y + more.y, x, y, rooms_.height_at(x, y, is_low(x, y)));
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

void HdView::tie(int whose, int which, const Signs::Box& box) {
    if (can_glide()) graphics_.tie(signs_.add(whose, which, box, early()));
}

void HdView::untie() {
    if (can_glide()) graphics_.untie();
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
