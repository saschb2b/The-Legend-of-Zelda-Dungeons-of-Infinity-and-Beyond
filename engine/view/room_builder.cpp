#include "view/room_builder.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/all_around.h"
#include "view/atlas.h"
#if defined(__3DS__)
#include "view/model_files.h"
#include "view/sculptures.h"
#endif
#include "view/crests.h"
#include "view/flora.h"
#include "view/gate_arch.h"
#include "view/ground_rain.h"
#include "view/ground_snow.h"
#include "view/hall.h"
#include "view/house_rooms.h"
#include "view/house_things.h"
#include "view/house_walls.h"
#include "view/house_windows.h"
#include "view/houses.h"
#include "view/joined_ground.h"
#include "view/kept_floor.h"
#include "view/leaf_fall.h"
#include "view/openings.h"
#include "view/rampart.h"
#include "view/season_meadow.h"
#include "view/storey_colours.h"
#include "view/storey_temple.h"
#include "view/surroundings.h"
#include "view/uplands.h"
#include "view/valley.h"
#include "view/wall_beams.h"
#include "view/wall_cracks.h"
#include "view/wall_feet.h"
#include "view/wall_niches.h"
#include "view/water.h"
#include "view/water_sight.h"

namespace beyond {

namespace {

// Only those that one sees: a secret one must not be told from what grows before it.
std::vector<Door> doors_of(const std::vector<Doorway>& doorways) {
    std::vector<Door> doors;
    for (const Doorway& doorway : doorways) doors.push_back(doorway.door);
    return doors;
}

// A few chips at the foot of the wall before it
GroundTrace chips_of(const WallCrack& crack) {
    constexpr float kOut = 1.1f * kTile, kReach = 8;
    const float x = (static_cast<float>(crack.column) + 0.5f) * kTile, y = (static_cast<float>(crack.row) + 0.5f) * kTile;
    const float right = crack.side == WallMark::kWest ? kOut : crack.side == WallMark::kEast ? -kOut : 0, down = crack.side == WallMark::kNorth ? kOut : crack.side == WallMark::kSouth ? -kOut : 0;
    return {GroundTrace::kRubble, x + right, y + down, kReach, 0.4f, crack.lower};
}

}  // namespace

// In this order: the joined ground has more faces, and a picture asks for the piece of each of them.
void RoomModel::finish_relief() {
    if (AllAround::is_on()) join_ground(relief);
    for (Relief::Part& part : relief.parts) {
        part.has_trodden = part.has_bricks = part.has_hewn = part.has_plain = part.has_water_face = part.has_blades = false;
        const size_t begin = size_t{part.first} * 4, end = std::min(begin + size_t{part.count} * 4, relief.corners.size());
        for (size_t i = begin; i + 3 < end; i += 4) {
            float min_a = 1.0f, max_a = 0.0f, max_face_z = 0.0f;
            bool all_plain = true;
            for (size_t j = 0; j < 4; j++) {
                const Corner& corner = relief.corners[i + j];
                const float kind = std::floor((corner.u + 16384.0f) / 32768.0f);
                const bool trodden = kind > 7.5f;
                if (trodden) part.has_trodden = true;
                const bool plain = !trodden && std::floor(kind * 0.5f) > 1.5f;
                if (plain) part.has_plain = true;
                else all_plain = false;
                const float number = std::floor((corner.v + 1024.0f) / 8192.0f);
                if (std::fabs(number - static_cast<float>(Matter::kBlade)) < 0.5f) part.has_blades = true;
                const float ax = (static_cast<float>(corner.colour & 255u) - 128.0f) / 127.0f;
                const float ay = (static_cast<float>((corner.colour >> 8) & 255u) - 128.0f) / 127.0f;
                const float fz = std::sqrt(std::max(1.0f - ax * ax - ay * ay, 0.0f));
                max_face_z = std::max(max_face_z, fz);
                const float a = trodden ? 1.0f : static_cast<float>((corner.colour >> 24) & 255u) / 255.0f;
                min_a = std::min(min_a, a);
                max_a = std::max(max_a, a);
            }
            if (max_face_z > 0.92f && !all_plain) part.has_water_face = true;
            if (min_a < 0.71f && max_a > 0.53f) part.has_bricks = true;
            if (min_a < 0.994f && max_a > 0.986f) part.has_hewn = true;
        }
    }
    ground_and_walls.measure(relief.corners, relief.corners.size() / 4);
}

void RoomModel::remove(Graphics& graphics) const {
    for (const int mesh : {relief_mesh, props_mesh, meadow_mesh, storey.mesh, storey.falls}) {
        if (mesh) graphics.remove_block(mesh);
    }
    for (const int texture : {stones, rampart, pools[0].texture, pools[1].texture, fairy_pool.picture}) {
        if (texture) graphics.remove_texture(texture);
    }
    for (const GroundModel& one : ground) one.remove(graphics);
}

// The picture and the skin of a floor are here and there.
size_t RoomModel::bytes() const {
    size_t bytes = corners * sizeof(Corner) + stone_picture.rgba.size() * 2 + stone_skin.rgba.size() + heights.lower.bytes() + heights.upper.bytes();
    for (const GroundModel& one : ground) {
        bytes += 2 * (one.picture.rgba.size() + one.skin.rgba.size() + one.skin.small.size() * sizeof(uint16_t)) + (one.cast ? one.cast->bytes() : 0);
#if defined(__3DS__)
        bytes += one.banded_picture.bytes();
#endif
    }
    for (const Pools& one : pools) bytes += static_cast<size_t>((one.place.right - one.place.left) * (one.place.bottom - one.place.top)) * 4;
    return bytes;
}

Rectangle RoomModel::with_land(bool of_title) const {
    const bool has_land = of_title || (floor == 0 && land != TiltedCamera::Sides()), is_last = of_title || place.bottom() >= KeptFloor::kBottom;
    const float beyond = has_land ? kRim * kTile : 0;
    return {static_cast<float>(left) - beyond, static_cast<float>(top), static_cast<float>(right) + beyond, static_cast<float>(has_land && is_last ? Valley::kSouth : bottom)};
}

namespace {
// So many corners of a storey get their colours at once, and so long that takes, or to send all of them to the graphics processor, in thousandths of a millisecond.
constexpr size_t kColoursAtOnce = 2000;
constexpr float kStoreyMeshTakes = 300;
// So many of them have one. Whoever walks along with what goes by there is a picture (Standing::draw_storeys).
size_t with_one_colour(const RoomModel& room) {
    const bool has_picture = room.hall && room.hall->moment.walkers[0];
    return has_picture ? static_cast<size_t>(room.storey.quads) * 4 : room.storey.corners.size();
}
// So much of the floor is seen in a window that shows so much more than the game's picture.
TiltedCamera::Sides floor_beside(const TiltedCamera::Sides& more) {
    Atlas atlas;
    atlas.show_beside(more);
    return atlas.beyond;
}
}  // namespace

RoomBuilder::RoomBuilder(const Sheet& sheet, const TilePictures& pictures, const Grit& grit, const Level& level, Graphics& graphics, int index, const Level::Room& place, Fineness fine,
                         const PlantSight& sight, const TiltedCamera::Sides& beside)
    : sheet_(sheet), pictures_(pictures), grit_(grit), level_(level), graphics_(graphics), fine_(fine), sight_(sight), is_seen_beside_(beside != TiltedCamera::Sides()), model_(std::make_unique<RoomModel>()) {
    model_->index = index;
    model_->floor = level.floor();
    model_->place = place;
    model_->left = place.x;
    model_->top = place.y;
    model_->right = place.right();
    model_->bottom = place.bottom();
    model_->around = AllAround::is_on();
    model_->leaves = fine_.leaves;
    model_->coarse = fine_.coarse;
    model_->snows = place.is_outdoors && level.snows();
    model_->evening = place.is_outdoors && level.is_last_evening();
    if (place.is_outdoors) model_->season = level.season();
    if (place.is_house) model_->mealtime = level.mealtime();
    if (level.floor() == 0 || place.is_outdoors) model_->land = beside;
    if (level.is_kept()) around_ = std::make_unique<Surroundings>(sight);
    else if (level.floor() == 0 && is_seen_beside_) around_ = std::make_unique<Surroundings>(sight, place.y < KeptFloor::kTop + 1 ? Surroundings::kNorth : Surroundings::kSouth, floor_beside(beside));
    else if (place.is_outdoors && is_seen_beside_) uplands_ = std::make_unique<Uplands>(level.open_rooms(), place, level.falls(), beside);
    if (uplands_) model_->uplands = uplands_->reach();
}

RoomBuilder::~RoomBuilder() {
    // It was given up on the way.
    if (model_) model_->remove(graphics_);
}

bool RoomBuilder::step(const RoomModel* old) {
    RoomModel& model = *model_;
    switch (stage_) {
        case kRead:
            read_tiles();
            stage_ = kLowerGround;
            return true;
        case kLowerGround:
        case kUpperGround:
            if (read_floor(stage_ == kUpperGround, old)) return true;
            stage_ = stage_ == kUpperGround ? kUpperForm : kLowerForm;
            return true;
        case kLowerForm:
        case kUpperForm: {
            const bool upper = stage_ == kUpperForm;
            GroundModel& ground = model.ground[upper];
            if (model.work && model.work->find_form(upper, ground)) return true;
            if (upper) ground.form.land = std::move(land_);
            if (!ground.is_mostly.empty() || !ground.form.empty()) relief_->set_ground(upper, ground.is_mostly, ground.form, fine_.shapes);
            if (upper) cells_ = {};
            stage_ = upper ? kPools : flora_of(model.floor).is_wild ? kWoodland : kUpperGround;
            return true;
        }
        case kWoodland:
            if (!woodland_) woodland_ = std::make_unique<Woodland>(model.grid, model.props, tiles_of(level_, model.index, model.place));
            if (woodland_->step()) return true;
            land_ = woodland_->take();
            woodland_.reset();
            stage_ = kUpperGround;
            return true;
        case kPools:
#if !defined(__3DS__)
            if (paint_pools()) return true;
#endif
            stage_ = kStones;
            return true;
        case kStones:
            paint_stones();
            stage_ = kRelief;
            return true;
        case kRelief:
            if (relief_->step()) return true;
            model.relief = relief_->take();
            relief_.reset();
            if (around_) around_->add_land(model.relief);
            if (uplands_) uplands_->add_land(model.relief);
            model.is_house = model.place.is_house && model.relief.indoors;
            model.hall = model.relief.walls ? find_hall() : nullptr;
            find_door();
            if (model.relief.meadow && model.relief.walls) grass_ = find_grass(*model.relief.walls, level_.falls());
            props_ = std::make_unique<PropBuilder>(model.props, fine_, sight_);
            if (!grass_.empty() && is_crag(model.relief.wall_kind)) {
                const Level::Room& place = model.place;
                const Crest crest(grass_, {static_cast<float>(place.x), static_cast<float>(place.y), static_cast<float>(place.right()), static_cast<float>(place.bottom())});
                crest.add_to(model.relief);
                if (model.snows) crest.add_snow(*props_, fine_.shapes, *model.relief.walls);
            }
            props_->stand_among(model.relief.wall_kind);
            if (around_ && around_->is_south()) props_->show_feet();
            if (model.is_house) props_->look_from((model.place.x + model.place.right()) / 2);
            if (model.is_house && model.relief.closed) {
                niches_ = std::make_unique<WallNiches>();
                props_->tell(niches_.get());
            }
            stage_ = kAtWalls;
            return true;
        case kAtWalls: {
            if (add_to_walls()) return true;
            const RoomTiles tiles = tiles_of(level_, model.index, model.place);
            open_windows(tiles);
            // Those of a storey may still need the walls of the game's own view (raise_walls).
            if (!model.hall || !model.hall->opens) {
                model.relief.own_walls.reset();
                model.relief.own_below.reset();
            }
            if (model.is_house) model.morning = in_the_morning(model.windows, model.relief);
            if (is_house_kind(model.grid.wall_kind) && model.relief.walls) {
                trim_windows(*props_, model.windows, house_room(model.index));
                hang_things(*props_, *model.relief.walls, house_room(model.index), tiles.x, tiles.y);
            }
            for (const bool upper : {false, true}) let_in_rain(upper);
            stand_at_feet(tiles);
            mark_floors();
#if defined(__3DS__)
            // Finish floor painting before building scenery meshes so GroundPainter/EdgeField
            // never overlap with PropBuilder's geometry buffers.
            stage_ = !model.around && model.work ? kFloors : kScenery;
#else
            stage_ = kScenery;
#endif
            return true;
        }
        case kScenery:
            if (props_->step()) return true;
            if (around_ && around_->step(*props_, model.props)) return true;
            if (uplands_ && uplands_->step(*props_)) return true;
            uplands_.reset();
            if (niches_) niches_->open(model.relief);
            niches_.reset();
            model.fires = find_fires(model.props);
            light_by_lava(model.lava, model.fires);
            light_by_windows(model.props, model.fires);
            light_stalls(level_.stalls(), model.grid, model.fires);
            lay_ponds();
            meadow_ = std::make_unique<MeadowBuilder>(model.grid, model.props, grass_, model.is_house ? Flora::Wayside() : wayside_in(model.season, flora_of(model.floor).wayside), level_.hung(),
                                                      doors_of(model.doorways), around_ ? around_->further() : 0, &model.relief.forms[1].land, level_.is_kept());
            for (const bool upper : {false, true}) meadow_->see_streets(upper, ends_[upper]);
#if defined(__3DS__)
            // Scenery geometry is built; drop cached GLB models before ordering props and painting floors.
            ModelFiles::clear_cache();
            Sculpture::clear_cache();
#endif
            stage_ = kMeadow;
            return true;
        case kMeadow:
            if (meadow_->step()) return true;
            if (around_) around_->add_meadow(meadow_->planter(), model.relief.forms[1].land, fine_.shapes);
            around_.reset();
            if (model.hall && model.hall->grow) model.hall->grow(site_of_storey(), meadow_->planter());
            if (!model.around || !fine_.leaves) take_meadow();
            stage_ = kOrder;
            return true;
        case kOrder:
            props_->finish(fine_.leaves ? Meadow() : model.meadow);
            if (!fine_.leaves) model.meadow = {};
            props_.reset();
            stage_ = kReliefMesh;
            return true;
        case kReliefMesh:
#if !defined(__3DS__)
            model.heights.begin(model.relief, model.grid, {static_cast<float>(model.left), static_cast<float>(model.top), static_cast<float>(model.right), static_cast<float>(model.bottom)});
#endif
            model.relief.hidden = {};
#if !defined(__3DS__)
            model.shown = {model.place.columns, model.place.rows, model.left, model.top};
            model.shown.add(model.relief);
#endif
            if (!model.around && fine_.coarse && ((model.floor == 6 && model.relief.meadow) || (model.hall && model.hall->windows == RoomWindow::kLake))) {
                trim_floors(model.relief, tiles_of(level_, model.index, model.place), model.lit_floor);
            }
#if !defined(__3DS__)
            model.finish_relief();
#endif
#if defined(__3DS__)
            if (model.relief.chunked) model.corners += model.relief.corner_chunks.size();
            else model.relief_mesh = send(model.relief.corners, model.relief.closed);
#else
            model.relief_mesh = send(model.relief.corners, model.relief.closed);
#endif
            stage_ = kSceneryMesh;
            return true;
        case kSceneryMesh:
#if !defined(__3DS__)
            model.heights.add(model.props);
            for (const bool upper : {false, true}) {
                if (model.around) footing_[upper] = find_footing(model.props, upper);
            }
            model.shown.add(model.props);
            model.scenery.measure_scenery(model.props.corners);
            model.props.crystal_quads.clear();
            model.props.globe_quads.clear();
            model.props.window_quads.clear();
            model.props.pool_quads.clear();
            for (size_t i = 0; i + 3 < model.props.corners.size(); i += 4) {
                bool has_crystal = false, has_globe = false, has_window = false, has_pool = false;
                for (size_t j = 0; j < 4; j++) {
                    const Corner& corner = model.props.corners[i + j];
                    const uint32_t flags = (corner.colour >> 24) & 255u;
                    const uint32_t kind = flags & 31u;
                    if (kind == Matter::kCrystal) {
                        has_crystal = true;
                        if ((flags & 0xc0u) == 0x80u) has_globe = true;
                    } else if (kind == Matter::kWet && flags >= 128u) {
                        has_pool = true;
                    }
                    if (corner.u >= 98304.0f) {
                        float v = corner.v;
                        if (v >= 32768.0f) {
                            v -= 65536.0f;
                            if (v >= 65536.0f) v -= std::floor(v / 65536.0f) * 65536.0f;
                        }
                        if (v >= static_cast<float>(Atlas::kPaints) - 0.5f && v <= static_cast<float>(Atlas::kPaints) + 2.5f) has_window = true;
                    }
                }
                const uint32_t quad = static_cast<uint32_t>(i / 4);
                if (has_crystal) model.props.crystal_quads.push_back(quad);
                if (has_globe) model.props.globe_quads.push_back(quad);
                if (has_window) model.props.window_quads.push_back(quad);
                if (has_pool) model.props.pool_quads.push_back(quad);
            }
#endif
#if defined(__3DS__)
            if (model.props.chunked) model.corners += model.props.corner_chunks.size();
            else model.props_mesh = send(model.props.corners);
#else
            model.props_mesh = send(model.props.corners);
#endif
            if (model.hall) {
                StoreySite site = site_of_storey();
                if (model.hall->hang && !site.is_dark) {
                    for (RoomFire& fire : model.fires) {
                        if (fire.kind == RoomFire::kStall) model.hall->hang(site, fire);
                    }
                }
                storey_ = std::make_unique<StoreyBuilder>(std::move(site), *model.hall);
            }
            stage_ = kStorey;
            return true;
        case kStorey:
            if (storey_ && storey_->step()) return true;
            if (storey_) model.storey = storey_->take();
            if (storey_ && model.hall->opens) {
                const Relief& relief = model.relief;
                let_in(model.windows, relief.own_walls ? *relief.own_walls : *relief.walls, model.hall->windows, model.storey.openings);
                model.relief.own_walls.reset();
                model.relief.own_below.reset();
            }
            if (storey_ && model.hall->shows) add_soft(model.windows, model.hall->windows, model.hall->shows(site_of_storey()));
            if (model.around && storey_) end_at_walls(model.windows, *model.relief.walls);
            storey_.reset();
            stage_ = kWindowWalls;
            return true;
        case kWindowWalls:
#if !defined(__3DS__)
            for (RoomWindows* const windows : {&model.windows, &model.morning}) windows->walls = find_light_walls(*windows, model.relief);
#endif
            stage_ = kStoreyMesh;
            return true;
        case kStoreyMesh:
            if (const size_t all = with_one_colour(model); !fine_.shapes && colours_told_ < all) {
                if (tell_colours(model.storey.corners, colours_told_, std::min(kColoursAtOnce, all - colours_told_))) model.storey.is_wet = true;
                colours_told_ += kColoursAtOnce;
                return true;
            }
            if (model.storey.quads) model.storey.mesh = send(model.storey.corners);
            if (model.storey.drops) model.storey.falls = send(model.storey.water);
            stage_ = model.around ? kBodies : kMeadowMesh;
            return true;
        case kBodies:
            if (raise_ground()) return true;
            for (const bool upper : {false, true}) plant_ground(upper);
            stage_ = kMeadowMesh;
            return true;
        case kMeadowMesh:
            if (meadow_) take_meadow();
            if (!model.meadow.corners.empty()) model.meadow_mesh = send(model.meadow.corners);
            stage_ = kFloors;
            return true;
        case kFloors:
            if (model.work && model.work->step(model.ground)) return true;
            model.work.reset();
#if defined(__3DS__)
            stage_ = props_ ? kScenery : kDone;
#else
            stage_ = kDone;
#endif
            return true;
        case kDone: break;
    }
    return false;
}

// For a room with this many tiles, which is as large as a picture. Longer ones take longer.
float RoomBuilder::takes() const {
    constexpr float kTiles = 1024;
    constexpr float kStages[] = {300, 60, 120, 120, 60, 120, 0, 300, 80, 80, 80, 50, 80, 80, 80, 0, 100, 0, 300, 20, 400, 0};
    if (stage_ == kPools) return FreePools::kTakes;
    if (stage_ == kStorey) return storey_ ? StoreyBuilder::kTakes : 0;
    if (stage_ == kStoreyMesh) return model_->storey.quads ? kStoreyMeshTakes : 0;
    return kStages[stage_] * static_cast<float>(model_->place.columns * model_->place.rows) / kTiles;
}

// A part of what says how deep the liquids are that lie free. False when that is known of both floors.
bool RoomBuilder::paint_pools() {
    RoomModel& model = *model_;
    if (fairy_pool_) {
        if (fairy_pool_->step()) return true;
        model.fairy_pool.picture = graphics_.add_texture(fairy_pool_->take());
        fairy_pool_.reset();
        pools_on_ = 2;
    } else if (pools_on_ == 0 && !pools_ && find_fairy_pool(model.props, model.fairy_pool)) {
        // It takes the place of the only water there.
        fairy_pool_ = std::make_unique<FairyPoolPicture>(fine_.leaves ? 4 : 2);
        return true;
    }
    if (pools_ && pools_->step()) return true;
    if (pools_) {
        const FreePools::Part& part = pools_->part();
        const float left = static_cast<float>(model.left) + static_cast<float>(part.left), top = static_cast<float>(model.top) + static_cast<float>(part.top);
        if (part.width) model.pools[pools_on_] = {graphics_.add_texture(pools_->take()), {left, top, left + static_cast<float>(part.width), top + static_cast<float>(part.height)}};
        pools_.reset();
        pools_on_++;
    }
    while (pools_on_ < 2 && model.liquids[pools_on_] == Liquid::kNone) pools_on_++;
    if (pools_on_ == 2) return false;
    FreePools::Part part = FreePools::read(sheet_, pictures_, tiles_of(level_, model.index, model.place), pools_on_ == 1);
    const Liquid liquid = model.liquids[pools_on_];
    part.seed = model.floor * 100 + model.index;
    part.is_thick = liquid == Liquid::kRed;
    part.stones = look_of(liquid, model.floor, model.place.is_outdoors).stones;
    std::copy_if(outlets_.begin(), outlets_.end(), std::back_inserter(part.outlets), [&](const Outlet& outlet) { return outlet.upper == (pools_on_ == 1); });
    pools_ = std::make_unique<FreePools>(std::move(part));
    return true;
}

// The graphics processor has them from now on.
int RoomBuilder::send(std::vector<Corner>& corners, bool one_sided) {
#if defined(__3DS__)
    model_->corners += corners.size();
    return 0;
#endif
    const int mesh = graphics_.add_mesh(corners.data(), corners.size() / 4, one_sided);
    model_->corners += corners.size();
    std::vector<Corner>().swap(corners);
    return mesh;
}

// What hangs on walls, what grows out of them, then the pillars before them and the frames of doors, one after the other. False if nothing was
// left.
bool RoomBuilder::add_to_walls() {
    RoomModel& model = *model_;
    size_t at = at_walls_++;
    if (at < model.hangings.size()) {
        add_hanging(*props_, model.hangings[at], model.relief, model.left, model.top, static_cast<int>(at));
        return true;
    }
    at -= model.hangings.size();
    if (at-- == 0) {
        add_rock_crystals(*props_, crystals_, model.relief, model.left, model.top);
        add_trophies(*props_, trophies_, model.relief, model.left, model.top);
        return true;
    }
    if (at < pilasters_.size()) {
        add_pilaster(*props_, pilasters_[at], model.relief, model.left, model.top, model.hall ? model.hall->carries : 1);
        return true;
    }
    at -= pilasters_.size();
    if (at >= model.doorways.size()) return false;
    // The last stair opens onto the round platform. An eye behind the player would see the blank back of the lintel.
    if (model.floor == 13 && model.index == 0 && model.doorways[at].door.down > 0) return true;
    add_doorway(*props_, model.doorways[at], model.relief);
    return true;
}

void RoomBuilder::open_windows(const RoomTiles& tiles) {
    RoomModel& model = *model_;
    const bool has_own = model.hall && (model.hall->windows != RoomWindow::kNone || model.hall->open);
    RoomWindow::Style style = has_own ? model.hall->windows : windows_on(model.floor, model.is_house);
    // In a dark room they would show what the game hides, and a storey that builds its openings itself says later where they are (raise_walls).
    if (opening_of(style) && (level_.is_dark(model.index) || (model.hall && model.hall->opens && style != RoomWindow::kLake))) style = RoomWindow::kNone;
    model.windows = find_windows(tiles, model.relief, model.hangings, style, dice_of(tiles));
    if (model.hall && model.hall->open) model.hall->open(site_of_storey(), model.windows);
}

std::unique_ptr<RoomModel> RoomBuilder::outline() {
    RoomModel& model = *model_;
    // In the open air there is no upper storey. Keep storage bounded even for the largest connected maps.
    if (!model.place.is_outdoors && model.floor && model.place.columns * model.place.rows <= 64 * 64) {
        read_tiles();
        model.props = {};
        model.relief = relief_->outline();
        model.is_house = model.place.is_house && model.relief.indoors;
        model.hall = model.relief.walls ? find_hall() : nullptr;
        open_windows(tiles_of(level_, model.index, model.place));
        if (model.hall && model.hall->opens) {
            let_in(model.windows, *model.relief.walls, model.hall->windows, model.hall->opens(site_of_storey()));
        }
    }
    return std::move(model_);
}

const Hall* RoomBuilder::find_hall() const {
    return Hall::of(model_->floor, model_->place.is_outdoors, model_->place.is_house, level_.is_arcade(model_->index));
}

// What the floor of the game has at the feet of the walls of a hall
void RoomBuilder::stand_at_feet(const RoomTiles& tiles) {
    const RoomModel& model = *model_;
    if (!model.hall || !model.hall->at_feet) return;
    WallFeet feet{model.relief, model.grid, model.props, {}, level_.is_dark(model.index), dice_of(tiles)};
    feet.keep_away(tiles, level_.stairs_of(model.index), pilasters_);
    feet.kept.push_back(model.lava);
    model.hall->at_feet(*props_, feet);
}

RoomTiles RoomBuilder::tiles_of(const Level& level, int index, const Level::Room& place) {
    RoomTiles tiles;
    for (int map = 0; map < RoomTiles::kMaps; map++) {
        const TileMapThing* const from = level.find_map(map);
        if (from) tiles.maps[map] = {from->map.tiles().data(), from->map.columns(), from->map.rows()};
    }
    tiles.column = place.column;
    tiles.row = place.row;
    tiles.columns = place.columns;
    tiles.rows = place.rows;
    tiles.x = place.x;
    tiles.y = place.y;
    tiles.is_outdoors = place.is_outdoors;
    tiles.is_arcade = level.is_arcade(index);
    tiles.has_bed = look_of(Liquid::kBlue, level.floor(), place.is_outdoors).has_bed();
    tiles.doors = level.all_doors();
    tiles.falls = level.falls();
    tiles.curtains = level.curtains();
    tiles.hung = level.hung();
    for (const Level::HungRoots& roots : level.hung_roots()) tiles.roots.push_back(roots.at);
    tiles.chests = level.chests();
    tiles.standing = level.standing();
    for (int other = 0; place.is_outdoors && other < level.rooms(); other++) {
        Level::Room room;
        if (other == index || !level.find_room(other, room) || room.is_outdoors) continue;
        tiles.rooms.push_back({static_cast<float>(room.x), static_cast<float>(room.y), static_cast<float>(room.right()),
                               static_cast<float>(room.bottom())});
    }
    return tiles;
}

void RoomBuilder::read_tiles() {
    const RoomTiles tiles = tiles_of(level_, model_->index, model_->place);
    cells_ = read_cells(sheet_, tiles);
    if (model_->around && model_->floor > 0 && !model_->place.is_house && !cells_.doorways.empty()) fit_gates(cells_, tiles, level_.beside_gates());
    model_->mark = mark_of(tiles);
    model_->floors = mark_of_ground(tiles);
    model_->grid = cells_.grid;
    model_->grid.is_seen_beside = is_seen_beside_;
    model_->grid.snows = model_->snows;
    const Hall* const around = find_hall();
    if (model_->grid.wall_kind == kLastWalls) model_->grid.over = CellGrid::kSky;  // The last floor hangs among the stars.
    else if (around && around->raise) model_->grid.over = around->closes ? CellGrid::kRoof : CellGrid::kStorey;
    if (model_->around) model_->waters = waters_of(model_->grid);
    find_roof(tiles);
    model_->hangings = std::move(cells_.hangings);
    crystals_ = std::move(cells_.crystals);
    trophies_ = std::move(cells_.trophies);
    outlets_ = std::move(cells_.outlets);
    pilasters_ = std::move(cells_.pilasters);
    for (const Pilaster& pilaster : pilasters_) {
        const double across = pilaster.is_turned() ? 1 : Pilaster::kAlong, down = pilaster.is_turned() ? Pilaster::kAlong : 1;
        const double x = model_->left + (pilaster.foot_column + across / 2) * kTile, y = model_->top + (pilaster.foot_row + down / 2) * kTile;
        model_->taken.push_back({static_cast<float>(x), static_cast<float>(y), Pilaster::kAlong * kTile / 2.0f});
    }
    model_->doorways = cells_.doorways;
    std::copy(std::begin(cells_.liquids), std::end(cells_.liquids), std::begin(model_->liquids));
    model_->lava = cells_.lava;
    Props& props = model_->props;
    props.width = model_->place.columns;
    props.height = model_->place.rows;
    props.x = model_->place.x;
    props.y = model_->place.y;
    props.cells = cells_.props;
    props.pits = cells_.grid.pits;
    props.snows = model_->snows;
    props.evening = model_->evening;
    if (model_->place.is_outdoors) props.signs = level_.signs();
    if (model_->around && model_->place.is_outdoors && !model_->snows) props.kerb_boards = find_kerb_boards(tiles);
    props.season = model_->season;
    if (model_->place.is_house) props.home = {model_->floor, model_->index, model_->mealtime};
    props.pumpkins = model_->place.is_outdoors && level_.has_pumpkins();
    for (const bool right : {false, true}) props.adjoins[right] = adjoins(right);
    props.seen_beside = is_seen_beside_;
    relief_ = std::make_unique<ReliefBuilder>(model_->grid, level_.stairs_of(model_->index), model_->place.is_outdoors);
#if defined(__3DS__)
    if (model_->relief.chunked) relief_->use_chunks();
#endif
    std::vector<Door> doors;
    for (const Doorway& doorway : model_->doorways) doors.push_back(doorway.door);
    relief_->set_doors(std::move(doors));
    const Hall* const hall = find_hall();
    if (hall && hall->surround) relief_->stand_in_stone();
    if (!model_->around && fine_.coarse) relief_->spare_hidden();
}

// Whether the next room of the village lies all along that side
bool RoomBuilder::adjoins(bool right) const {
    const Level::Room& own = model_->place;
    if (!own.is_outdoors) return false;
    for (int index = 0; index < level_.rooms(); index++) {
        Level::Room other;
        if (!level_.find_room(index, other) || !other.is_outdoors || other.y > own.y || other.bottom() < own.bottom()) continue;
        if (right ? other.x == own.right() : other.right() == own.x) return true;
    }
    return false;
}

// A part of one of the floors. False when all of it is read.
bool RoomBuilder::read_floor(bool upper, const RoomModel* old) {
    if (!reader_) reader_ = std::make_unique<GroundReader>(sheet_, pictures_, cells_, upper, model_->floor * 64 + model_->index);
    if (reader_->step(tiles_of(level_, model_->index, model_->place))) return true;
    GroundPlan ground = reader_->take();
    reader_.reset();
    if (upper) Woodland::lay_way(land_, ground, Rampart::is_there(model_->props));
    if (upper && is_house_kind(model_->grid.wall_kind)) {
        const HouseRoom& house = house_room(model_->index);
        for (const HouseRoom::Goal& goal : house.goals) {
            if (goal.x > 0) ground.goals.push_back({goal.y / kTile * ground.columns + goal.x / kTile, house.treads});
        }
    }
    if (!ground.empty()) find_ground(upper, std::move(ground), old);
    return false;
}

// A floor that carries light has a film of rain below each window.
void RoomBuilder::let_in_rain(bool upper) {
    RoomModel& model = *model_;
    const GroundPlan* const plan = model.work ? model.work->plan(upper) : nullptr;
    if (!plan || plan->carries.rain <= 0) return;
    std::vector<GroundPlan::Drip> drips;
    for (const RoomWindow& window : model.windows.all) {
        if (window.is_above() || window.lower == upper) continue;
        drips.push_back(drip_below(*plan, static_cast<float>(window.middle.x - model.left), static_cast<float>(window.middle.y - model.top), static_cast<float>(window.out.x),
                                   static_cast<float>(window.out.y), shape_of(window.style).half));
        if (drips.back().wide <= 0) drips.pop_back();
    }
    model.work->let_in(upper, std::move(drips));
}

void RoomBuilder::find_ground(bool upper, GroundPlan ground, const RoomModel* old) {
    GroundModel& model = model_->ground[upper];
    if (model_->place.is_outdoors && is_seen_beside_) ground.goes_on = true;
    if (model_->snows) {
        ground.snow = find_snow(ground, find_houses(model_->props), level_.stalls(), model_->left, model_->top);
        ground.keeps = std::max(ground.keeps, GroundSnow::kKeeps);
    }
    ends_[upper] = ground.ends;
    tell_ground(ground);
    ground.is_outdoors = model_->place.is_outdoors;
    ground.is_swept = !ground.is_outdoors && level_.is_swept(model_->place);
    model.is_whole = ground.bare;
    model.is_mostly = ground.most;
    model.keeps = ground.keeps;
    model.carries = ground.carries;
    lay_tiles(model);
    // This is the one place that decides whether what was painted before, or is being painted, is still right. Where a wall has been opened one sees more
    // than before.
    const GroundModel* const before = old && old->floors == model_->floors && old->snows == model_->snows && old->season == model_->season ? &old->ground[upper] : nullptr;
    const bool has_same_way = !before || !upper || before->form.land.edges == land_.edges;
    if (before && has_same_way && (before->paint || (old->work && old->work->plan(upper))) && ground.hides(before->hidden)) {
        model.hidden = before->hidden;
        model.form = before->form;
        model_->fall[upper] = old->fall[upper];
        if (model_->around && old->around) near_[upper] = old->relief.forms[upper].near;
        else if (model_->around && GroundBodies::has(ground)) plans_[upper] = std::make_unique<GroundPlan>(std::move(ground));
        return;
    }
    if (model_->floor == 9 && ground.kinds[GroundStyle::kRugHem].is_there && model_->liquids[upper] == Liquid::kBlue) {
        ground.puddles = FreePools::kinds(tiles_of(level_, model_->index, model_->place), upper);
        for (uint8_t& tile : ground.puddles) tile = tile == FreePools::kFree;
    }
    if (model_->season.is(Season::kSpring) || model_->season.is(Season::kAutumn)) {
        const LeafFall fall = find_leaf_fall(ground, find_houses(model_->props), level_.stalls(), model_->props, model_->left, model_->top);
        if (!fall.much.empty()) ground.fall = model_->fall[upper] = std::make_shared<const LeafFall>(fall);
    }
    model.hidden = ground.hidden;
    if (!model_->work) model_->work = std::make_unique<GroundWork>(graphics_, grit_, fine_.shapes);
    model_->work->add(upper, std::move(ground));
}

std::unique_ptr<RoomModel> RoomBuilder::take(RoomModel* old) {
    for (const bool upper : {false, true}) {
        GroundModel& ground = model_->ground[upper];
        if (!old || ground.is_mostly.empty() || ground.paint) continue;
        const GroundPlan* const plan = model_->work ? model_->work->plan(upper) : nullptr;
        if (model_->around && old->around && !plan) {
            ground.cast = old->ground[upper].cast;
        }
        if (!plan && old->work && old->work->plan(upper)) {
            // It goes on with what is being painted.
            if (!model_->work) model_->work = std::make_unique<GroundWork>(graphics_, grit_, fine_.shapes);
            model_->work->take(upper, *old->work);
        }
        const Pixels& before = old->ground[upper].picture;
        const bool is_begun = model_->work && model_->work->shows_part(upper), is_done = before.width == model_->place.columns * kTile && before.height == model_->place.rows * kTile;
        if (!is_begun && !is_done) continue;
        ground.take(old->ground[upper]);
        // Where it is not right any more, it is good enough until there is something new.
        if (plan) ground.leave_out(graphics_, *plan);
    }
    return std::move(model_);
}

void RoomBuilder::take_meadow() {
    RoomModel& model = *model_;
    model.meadow = meadow_->take();
    // All four corners of what grows are at its root.
    for (size_t i = 0; i < model.meadow.corners.size() && !model.relief.meadow; i += 4) model.taken.push_back({model.meadow.corners[i].x, model.meadow.corners[i].y});
    meadow_.reset();
}

// What has come up between the stones of a floor and at the foot of what stands there, and all that grows there as high as the ground lies now
void RoomBuilder::plant_ground(bool upper) {
    using Sprout = GroundForm::Near::Sprout;
    RoomModel& model = *model_;
    if (near_[upper]) model.relief.forms[upper].near = std::move(near_[upper]);
    const std::shared_ptr<const GroundForm::Near>& near = model.relief.forms[upper].near;
    if (!meadow_ || !near) return;
    Planter& planter = meadow_->planter();
    const Meadow::Layer layer = upper ? Meadow::kOnUpper : Meadow::kOnLower;
    planter.go_to(layer, upper ? 0 : kLowerFloor);
    for (const Sprout& sprout : near->sprouts) {
        const double x = model.left + static_cast<double>(sprout.x), y = model.top + static_cast<double>(sprout.y), size = static_cast<double>(sprout.size);
        switch (sprout.kind) {
            case Sprout::kTuft: planter.add_sprout(x, y, 4 + static_cast<int>(3.9 * size), 2.4 + 2.4 * size * size); break;
            case Sprout::kDry: planter.add_sprout(x, y, 3 + static_cast<int>(2.9 * size), 2.2 + 2.6 * size * size, Planter::kStraw); break;
            case Sprout::kSmall: planter.add_sprout(x, y, 3 + static_cast<int>(1.9 * size), 1.5 + 1.6 * size); break;
        }
    }
    planter.raise(layer, *near, model.left);
}

// What has a body for an eye close to the ground, floor by floor. False if nothing was left to do.
bool RoomBuilder::raise_ground() {
    RoomModel& model = *model_;
    for (; raised_ < 2; raised_++) {
        const bool upper = raised_ == 1;
        const GroundPlan* const plan = plans_[upper] ? plans_[upper].get() : model.work ? model.work->plan(upper) : nullptr;
        if (!plan || !GroundBodies::has(*plan)) continue;
        if (!bodies_) {
            std::vector<GroundForm::Pebble> pebbles;
            if (meadow_) pebbles = meadow_->planter().pebbles(upper ? Meadow::kOnUpper : Meadow::kOnLower, model.left);
            bodies_ = std::make_unique<GroundBodies>(*plan, grit_, upper ? model.heights.upper : model.heights.lower, footing_[upper], fine_.shapes, &model.relief.forms[upper], std::move(pebbles));
        }
        if (bodies_->step()) return true;
        GroundBodies::Made made = bodies_->take();
        bodies_.reset();
        plans_[upper].reset();
        model.ground[upper].cast = std::make_shared<const GroundCast>(std::move(made.cast));
        model.relief.forms[upper].near = std::make_shared<const GroundForm::Near>(std::move(made.near));
        raised_++;
        return true;
    }
    return false;
}

// The tiles that show nothing else as one block, a long quad for all that lie side by side.
void RoomBuilder::lay_tiles(GroundModel& model) {
#if defined(__3DS__)
    (void)model;
    return;
#endif
    if (model.tiles) graphics_.remove_block(std::exchange(model.tiles, 0));
    const int columns = model_->place.columns, rows = model_->place.rows;
    const float left = static_cast<float>(model_->left), top = static_cast<float>(model_->top), across = 1.0f / static_cast<float>(columns), down = 1.0f / static_cast<float>(rows);
    std::vector<Vertex> corners;
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++) {
            const int first = column;
            while (column < columns && model.is_whole[static_cast<size_t>(row * columns + column)]) column++;
            if (column == first) continue;
            const float u = static_cast<float>(first) * across, v = static_cast<float>(row) * down, right = static_cast<float>(column) * across, below = static_cast<float>(row + 1) * down;
            const float x = left + static_cast<float>(first * kTile), y = top + static_cast<float>(row * kTile), wide = static_cast<float>((column - first) * kTile);
            corners.push_back({x, y, 0xffffffff, u, v});
            corners.push_back({x + wide, y, 0xffffffff, right, v});
            corners.push_back({x + wide, y + kTile, 0xffffffff, right, below});
            corners.push_back({x, y + kTile, 0xffffffff, u, below});
        }
    }
    if (!corners.empty()) {
        model.tiles = graphics_.add_block();
        graphics_.fill_block(model.tiles, corners.data(), static_cast<int>(corners.size() / 4));
    }
}

// What most of the floor is of, looked up in the middle of every tile. Of two floors it is the one with more of its own.
void RoomBuilder::tell_ground(const GroundPlan& ground) {
    std::array<int, GroundStyle::kKinds> count{};
    for (int y = kTile / 2; y < ground.height(); y += kTile) {
        for (int x = kTile / 2; x < ground.width(); x += kTile) count[ground.ground(x, y)]++;
    }
    count[GroundStyle::kNothing] = 0;
    const auto most = std::max_element(count.begin(), count.end());
    if (*most > tiles_of_it_) tiles_of_it_ = *most, most_ground_ = static_cast<uint8_t>(most - count.begin());
}

// What has happened to its floors, as the builder of a hall says. And a few chips lie below every crack that the game has drawn on a wall, whether a bomb opens
// that one or not.
void RoomBuilder::mark_floors() {
    RoomModel& model = *model_;
    if (!model.work) return;
    std::vector<GroundTrace> all;
    if (model.hall && model.hall->traces) model.hall->traces(site_of_storey(), all);
    for (GroundTrace& trace : all) trace.x -= static_cast<float>(model.left), trace.y -= static_cast<float>(model.top);
    for (const WallCrack& crack : model.grid.cracks) all.push_back(chips_of(crack));
    for (const bool upper : {false, true}) {
        std::vector<GroundTrace> traces;
        std::copy_if(all.begin(), all.end(), std::back_inserter(traces), [&](const GroundTrace& trace) { return trace.lower != upper; });
        blacken(upper, traces);
        model.work->mark(upper, std::move(traces));
    }
}

// Soot sinks to the foot of a wall on which a torch hangs.
void RoomBuilder::blacken(bool upper, std::vector<GroundTrace>& traces) const {
    const RoomModel& model = *model_;
    const GroundPlan* const plan = model.work->plan(upper);
    const float sooty = plan ? plan->sooty() : 0;
    if (sooty <= 0) return;
    for (const Level::WallLamp& lamp : level_.wall_lamps()) {
        if (lamp.x < model.left || lamp.x >= model.right || lamp.y < model.top || lamp.y >= model.bottom) continue;
        const float out_x = lamp.side == WallFrame::kWest ? 1.0f : lamp.side == WallFrame::kEast ? -1.0f : 0.0f, out_y = lamp.side == WallFrame::kNorth ? 1.0f : lamp.side == WallFrame::kSouth ? -1.0f : 0.0f;
        const GroundPlan::Drip foot = drip_below(*plan, static_cast<float>(lamp.x - model.left), static_cast<float>(lamp.y - model.top), out_x, out_y, 1);
        if (foot.wide > 0) traces.push_back({GroundTrace::kSoot, foot.x - 7 * out_x, foot.y - 7 * out_y, 15, sooty, !upper});
    }
}

// All that is known of a hall to whoever builds what rises over its walls. That stands over what is at them.
StoreySite RoomBuilder::site_of_storey() const {
    const RoomModel& model = *model_;
    using Mark = UpperStorey::Mark;
    const bool broken = model.hall && model.hall->is_broken;
    std::vector<Mark> marks;
    const auto mark = [&](WallFrame::Side side, double x, double y, Mark::What what) {
        const bool across = side == WallFrame::kNorth || (side == WallFrame::kSouth && model.hall && model.hall->closes);
        marks.push_back({side, across ? x : y, across ? y : x, what});
    };
    for (const RoomWindow& window : model.windows.all) {
        if (window.style == RoomWindow::kBreach) continue;
        mark(window.side, window.middle.x, window.middle.y, window.style == RoomWindow::kStained ? Mark::kStained : RoomWindow::is_tall(window.style) ? Mark::kWindow : Mark::kOpening);
    }
    for (const Doorway& doorway : model.doorways) {
        // What is built stands still: it is up there as it was before somebody has found this one.
        if (!doorway.on_wall || doorway.door.status == Door::kFound) continue;
        const WallFrame::Place at = doorway.frame.at(doorway.frame.wide() / 2, doorway.frame.tall() / 2, 0);
        mark(doorway.frame.side(), at.x, at.y, broken && doorway.look == DoorLook::kBlown ? Mark::kCrack : Mark::kOpening);
        if (!doorway.door.lower) marks.back().gate = doorway.door.gate;
    }
    for (const Pilaster& pilaster : pilasters_) {
        if (pilaster.lower) continue;
        mark(pilaster.side, model.left + (pilaster.column + pilaster.columns() / 2.0) * kTile, model.top + (pilaster.row + pilaster.rows() / 2.0) * kTile, Mark::kPillar);
    }
    const auto is_here = [&](double x, double y) { return x >= model.left && x < model.right && y >= model.top && y < model.bottom; };
    const auto mark_all = [&](const std::vector<Level::WallLamp>& things, Mark::What what) {
        for (const Level::WallLamp& thing : things) {
            if (is_here(thing.x, thing.y)) mark(thing.side, thing.x, thing.y, what);
        }
    };
    mark_all(level_.wall_lamps(), Mark::kLamp);
    // A whole storey puts an arch over a curtain. In a broken one the roots grow from the bank, even above an inner wall.
    if (!broken) mark_all(level_.wall_curtains(), Mark::kCurtain);
    else {
        const auto side_of = [](int side) { return side == WallMark::kNorth ? WallFrame::kNorth : side == WallMark::kSouth ? WallFrame::kSouth : side == WallMark::kWest ? WallFrame::kWest : WallFrame::kEast; };
        for (const WallCrack& crack : model.grid.cracks) {
            if (!crack.lower) mark(side_of(crack.side), model.grid.x + (crack.column + 0.5) * kTile, model.grid.y + (crack.row + 0.5) * kTile, Mark::kCrack);
        }
        for (const Hanging& hanging : model.hangings) {
            if (!hanging.lower && !hanging.window) mark(hanging.side, model.left + (hanging.column + hanging.columns() / 2.0) * kTile, model.top + (hanging.row + hanging.rows() / 2.0) * kTile, Mark::kKept);
        }
    }
    for (const Rectangle& fall : level_.falls()) {
        const double wide = static_cast<double>(fall.right - fall.left), middle = static_cast<double>(fall.left) + wide / 2, y = static_cast<double>(fall.top);
        if (is_here(middle, y)) marks.push_back({WallFrame::kNorth, middle, y, Mark::kFall, wide});
    }
    const RoomTiles tiles = tiles_of(level_, model.index, model.place);
    const auto site_over = [&](const Walls& walls) {
        StoreySite site(walls, marks, model.relief.wall_kind);
        // On the nearest wall of their side. Over one further in nothing rises, but what grows behind it knows of them.
        if (broken) {
            for (const Level::HungRoots& roots : level_.hung_roots()) {
                constexpr double kNear = 26, kApart = 30;  // from there on they are at no other wall (lay_bays)
                const double x = static_cast<double>(roots.at.left + roots.at.right) / 2, y = static_cast<double>(roots.at.top + roots.at.bottom) / 2;
                const UpperStorey::Run* nearest = nullptr;
                double least = kNear, away = kApart;
                for (const UpperStorey::Run& run : site.runs) {
                    const bool north = run.side == WallFrame::kNorth;
                    const double along = north ? x : y, way = std::fabs((north ? y : x) - run.at);
                    if (run.side == roots.side && along > run.from && along < run.to && way < least) least = way, nearest = &run;
                    if (run.side == roots.side) away = std::min(away, way);
                }
                const bool north = roots.side == WallFrame::kNorth;
                if (nearest || away >= kApart) site.marks.push_back({roots.side, north ? x : y, north ? y : x, Mark::kRoots});
            }
        }
        site.ground = most_ground_;
        site.fine = fine_.shapes;
        site.is_dark = level_.is_dark(model.index);
        site.room = model.index;
        for (const RoomFire& fire : model.fires) {
            if (fire.kind == RoomFire::kHearth && !fire.lower) site.hearths.push_back({fire.x, fire.y, fire.z});
        }
        site.dice = dice_of(tiles);
        for (const WallCrack& crack : find_cracks(tiles)) {
            const double x = model.left + (crack.column + 0.5) * kTile, y = model.top + (crack.row + 0.5) * kTile;
            const bool turned = crack.side == WallMark::kWest || crack.side == WallMark::kEast;
            if (!crack.lower) site.cracks.push_back({static_cast<WallFrame::Side>(crack.side), turned ? y : x, turned ? x : y, Mark::kNothing});
        }
        site.lava = model.lava;
        site.find_taken(tiles);
        return site;
    };
    StoreySite site = site_over(*model.relief.walls);
    if (model.relief.own_walls) site.above = std::make_shared<const StoreySite>(site_over(*model.relief.own_walls));
    return site;
}

// The first gap in the walls near the southern edge. A wide one is no door.
void RoomBuilder::find_door() {
    constexpr int kDeepest = 7, kWidest = 8;
    RoomModel& model = *model_;
    const CellGrid& grid = model.grid;
    const int last = grid.height - kRim - 1;
    for (int row = last; row > std::max(last - kDeepest, 0); row--) {
        int first = -1, end = -1;
        for (int column = kRim; column < grid.width - kRim; column++) {
            if (grid.cell(column, row) & kCellWall) continue;
            if (first < 0) first = column;
            end = column;
        }
        if (first < 0) continue;
        model.has_door = end - first < kWidest;
        model.door_x = grid.x + (first + end + 1) * kTile / 2.0;
        model.door_y = grid.y + (row - 1.0) * kTile;
        return;
    }
}

void RoomBuilder::find_roof(const RoomTiles& tiles) {
    constexpr int kKindsTop = 4, kKindRows = 6;  // of the sheet
    const CellGrid& grid = model_->grid;
    for (int row = 0; row < model_->place.rows; row++) {
        for (int column = 0; column < model_->place.columns; column++) {
            if (!(grid.cell(column + kRim, row + kRim) & kCellRoof)) continue;
            model_->roof_column = column;
            model_->roof_row = row;
            const int line = static_cast<int>(tiles.at(RoomTiles::kCeiling, column, row) & kTileNumber) / Sheet::kColumns - kKindsTop;
            if (!tiles.is_outdoors && line >= 0) kind_ = line / kKindRows;
            return;
        }
    }
}

// Nothing grows in them. The relief needs no shore there, so it was built without them.
void RoomBuilder::lay_ponds() {
    CellGrid& grid = model_->grid;
    for (const Rectangle& pond : level_.ponds()) {
        for (int row = kRim; row < grid.height - kRim; row++) {
            for (int column = kRim; column < grid.width - kRim; column++) {
                const double x = grid.x + (column + 0.5) * kTile, y = grid.y + (row + 0.5) * kTile;
                if (x > pond.left && x < pond.right && y > pond.top && y < pond.bottom) grid.cell(column, row) |= kCellWater;
            }
        }
    }
}

void RoomBuilder::paint_stones() {
    model_->stone_picture = paint_wall_stones(kind_, model_->floor * 64 + model_->index);
    if (is_house_kind(model_->grid.wall_kind)) colour_house_tops(model_->grid.wall_kind - kHouseWalls, model_->stone_picture);
    if (model_->grid.beam && model_->stone_picture.width > 0) paint_beam(pictures_, model_->grid.beam, model_->stone_picture);
#if !defined(__3DS__)
    if (model_->stone_picture.width > 0) model_->stones = graphics_.add_texture(model_->stone_picture);
    if (Rampart::is_there(model_->props)) model_->rampart = graphics_.add_texture(paint_rampart());
#endif
}

}  // namespace beyond
