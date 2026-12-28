#include "view/ground_fog.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

#include "view/cells.h"
#include "view/kept_floor.h"
#include "view/plants.h"
#include "view/shader_tools.h"
#include "view/stage.h"
#include "view/surroundings.h"
#include "view/things.h"
#include "view/valley.h"
#include "view/wind.h"
#include "view/wood.h"

namespace beyond {

namespace {

constexpr double kInfinity = std::numeric_limits<double>::infinity();
constexpr float kMargin = 16;      // so far beyond the picture it flows as well
constexpr float kBeside = 88;      // and so far beside the forest's rooms, where only crowns are seen (Surroundings::home_of)
constexpr double kHigh = 11;       // the ground and the fog on it (kGroundFogVertex)
constexpr float kSoft = 4.5f;      // rows in which a strip begins and ends
constexpr double kComes = 0.3;     // It comes while the title's camera has that much of its way down to the game's before it (TiltedCamera::low).
constexpr int kArrives = 90;        // or in so many steps for an eye that goes around the player.
constexpr float kAhead = 130, kReach = 190;  // That one has it so far to all sides of a place so far before it: a little behind it as well, for when it turns.
constexpr float kFades = 64;       // There it ends softly.
constexpr float kGone = 0.03f;     // Where less of it lies nobody sees any.
constexpr int kRowsAtOnce = 8;     // of its cells to begin with. All of them would hold up the picture in which one comes into the forest

float smooth(float from, float to, float x) {
    const float part = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// The two structures repeat after so many pixels, and drift so often around while the time counts to where it begins anew.
constexpr float kBroad[2] = {300, 170}, kFine[2] = {210, 116};
constexpr float kFineBegins = 0.5f;
constexpr float kPlain = 0.75f;    // as in fog_form without any structure
constexpr float kFiner = 2.8f, kTorn = 0.85f;      // what pours is less than in the forest, and one sees it from its beginning to its end
constexpr float kAcross = 6, kAlong = 2.4f;        // where it falls it is finer still

// The same as in the shader (kFogForm).
float form_of(float broad, float fine, float torn) {
    const float part = std::clamp((0.62f * broad + 0.38f * fine - 0.32f) * (1 / 0.48f), 0.0f, 1.0f), body = part * part * (3 - 2 * part);
    const float thread = std::max(1 - std::fabs(2 * fine - 1) * 1.7f, 0.0f);
    return 0.75f + (0.02f + body + 0.22f * thread * thread - 0.75f) * torn;
}

// These are asked some thousand times for a picture, so they do without the library.
int whole(float at) {
    const int cut = static_cast<int>(at);
    return cut - (static_cast<float>(cut) > at);
}

float squared(float x) { return x * x; }

uint32_t byte_of(float value) { return static_cast<uint32_t>(static_cast<int>(std::clamp(value, 0.0f, 1.0f) * 255 + 0.5f)); }

// Whether the castle's outer wall stands there, or south of it, where it hides the ground (rampart.h)
bool is_castle(const RoomModel& room, float x, float y) {
    if (!room.rampart) return false;
    const Props& props = room.props;
    const int column = static_cast<int>(std::floor((x - static_cast<float>(props.x)) / kTile)), row = static_cast<int>(std::floor((y - static_cast<float>(props.y)) / kTile));
    for (int plane = 0; plane < Props::kPlanes; plane++) {
        for (int south = 0; south < props.height; south++) {
            const PropCell& cell = props.cell(plane, column, south);
            if (cell.rampart && south + (cell.prop.is_top() ? cell.prop.rows : 0) >= row) return true;
        }
    }
    return std::any_of(props.raised.begin(), props.raised.end(), [&](const Props::Raised& one) {
        const float across = (x - static_cast<float>(one.x)) / static_cast<float>(one.wide), down = (y - static_cast<float>(one.y)) / static_cast<float>(one.deep);
        return across * across + down * down < 1;
    });
}

// The part of the floor in the picture. On the way down from the title one sees so far that only the near part of it matters.
Rectangle seen_by(const TiltedCamera& camera) {
    constexpr double kFar = 360;
    if (camera.is_around()) {
        const TiltedCamera::Way eye = camera.eye(), ahead = camera.ahead();
        const float x = eye.x + kAhead * ahead.x, y = eye.y + kAhead * ahead.y;
        return {x - kReach, y - kReach, x + kReach, y + kReach};
    }
    const auto rectangle = [](double left, double top, double right, double bottom) { return Rectangle{static_cast<float>(left), static_cast<float>(top), static_cast<float>(right), static_cast<float>(bottom)}; };
    const TiltedCamera::Place left = camera.place_at(0, camera.height(), 0), right = camera.place_at(camera.width(), camera.height(), 0);
    const double wider = 0.3 * (right.x - left.x);
    if (camera.is_low()) return rectangle(left.x - wider, left.y - kFar, right.x + wider, left.y + kHigh);
    return rectangle(std::min(camera.west(), camera.place_at(0, 0, 0).x), camera.north(), std::max(camera.east(), camera.place_at(camera.width(), 0, 0).x), camera.floor() + kHigh);
}

bool is_small(const Stand& stand) {
    const ThingType& type = *stand.type;
    return type.kind == ThingType::kStanding && !stand.form && !type.falls && !type.hero && !type.held;
}

}  // namespace

void GroundFog::open(Quality quality) {
    is_fine_ = is_full(quality);
    cell_ = is_fine_ ? 4 : 8;
    is_small_ = quality == Quality::kSmallest;
    every_ = is_small_ ? 3 : 2;  // it moves on that seldom, and a picture shows it between two of its steps
    apart_ = quality == Quality::kBest ? 8 : is_fine_ ? 16 : 32;
    skins_ = quality == Quality::kBest ? 4 : is_fine_ ? 3 : is_small_ ? 1 : 2;
    clear();
}

void GroundFog::clear() {
    flow_.clear();
    walkers_.clear();
    cuts_.clear();
    falls_.clear();
    around_ = {};
    is_there_ = false;
    next_ = kInfinity;
}

void GroundFog::take_over(const GroundFog& other) {
    if (other.cell_ != cell_ || other.every_ != every_) return;
    if (noise_.empty()) noise_ = other.noise_;
    flow_ = other.flow_;
    walkers_ = other.walkers_;
    falls_ = other.falls_;
    around_ = other.around_;
    is_there_ = other.is_there_;
    lies_here_ = other.lies_here_;
    low_ = other.low_;
    tall_ = other.tall_;
    level_ = other.level_;
    floor_ = other.floor_;
    grain_ = other.grain_;
    torn_ = other.torn_;
    time_ = other.time_;
}

// The corners of the skin lie so far apart that they have no use for what is fine in it. A quarter as fine it stays in the processor's cache from one
// picture to the next, and what is not there takes longer than all the rest of the skin.
void GroundFog::read_noise() {
    const Pixels& noise = shaders_.noise();
    const int coarse = noise.width / kNoise, all = coarse * coarse;
    noise_.clear();
    for (int row = 0; row < kNoise; row++) {
        for (int column = 0; column < kNoise; column++) {
            int sums[2] = {};
            for (int i = 0; i < all; i++) {
                const size_t at = static_cast<size_t>(((row * coarse + i / coarse) * noise.width + column * coarse + i % coarse) * 4);
                for (size_t channel = 0; channel < 2; channel++) sums[channel] += noise.rgba[at + channel];
            }
            for (const int sum : sums) noise_.push_back(static_cast<uint8_t>((sum + all / 2) / all));
        }
    }
}

// The noise at many places, which are counted in its points. The skin asks for some thousands in every picture: so it goes in steps that the processor can
// do for several places together.
void GroundFog::read(const float* across, const float* down, int count, int channel, float* values) const {
    constexpr int kLast = kNoise - 1, kEnd = kNoise * kNoise - 1;
    int places[kAtOnce];
    float beside[kAtOnce], below[kAtOnce];
    for (int i = 0; i < count; i++) {
        const int left = whole(across[i]), top = whole(down[i]);
        beside[i] = across[i] - static_cast<float>(left);
        below[i] = down[i] - static_cast<float>(top);
        places[i] = (top & kLast) * kNoise + (left & kLast);
    }
    const uint8_t* const noise = noise_.data() + channel;
    const auto at = [&](int place) { return static_cast<float>(noise[(place & kEnd) * 2]); };
    for (int i = 0; i < count; i++) {
        const int here = places[i], next = (here & ~kLast) + ((here + 1) & kLast);
        const float west = at(here), east = at(next), south_west = at(here + kNoise), south_east = at(next + kNoise);
        const float upper = west + (east - west) * beside[i], lower = south_west + (south_east - south_west) * beside[i];
        values[i] = (upper + (lower - upper) * below[i]) * (1 / 255.0f);
    }
}

// How thick the structure is at each of these homes, from 0 to about 1.2, where so much of it is to be seen
void GroundFog::find_forms(const Home* homes, const float* calm, float torn, int count, float* forms) const {
    constexpr float kPoints = kNoise, kMiddle = 0.5f;
    float across[kAtOnce], down[kAtOnce], broad[kAtOnce], fine[kAtOnce];
    for (int from = 0; from < count; from += kAtOnce) {
        const int some = std::min(count - from, kAtOnce);
        for (int i = 0; i < some; i++) {
            across[i] = homes[from + i].x * (kPoints / kBroad[0]) - kMiddle;
            down[i] = homes[from + i].y * (kPoints / kBroad[1]) - kMiddle;
        }
        read(across, down, some, 0, broad);
        for (int i = 0; i < some; i++) {
            across[i] = homes[from + i].x * (kPoints / kFine[0]) + 0.25f * kPoints * broad[i] - kMiddle;
            down[i] = homes[from + i].y * (kPoints / kFine[1]) + kFineBegins * kPoints - kMiddle;
        }
        read(across, down, some, 1, fine);
        for (int i = 0; i < some; i++) forms[from + i] = form_of(broad[i], fine[i], torn * calm[from + i]);
    }
}

float GroundFog::noise_at(float u, float v) const {
    const float across = kNoise * u - 0.5f, down = kNoise * v - 0.5f;
    float value = 0;
    read(&across, &down, 1, 0, &value);
    return value;
}

float GroundFog::form_at(float x, float y, float torn) const {
    const Home home{x, y};
    const float calm = 1;
    float form = 0;
    find_forms(&home, &calm, torn, 1, &form);
    return form;
}

FogFlow::Ground GroundFog::ask(const void* self, float x, float y) {
    const Asking& asking = *static_cast<const Asking*>(self);
    return asking.fog.ground_at(asking, x, y);
}

float GroundFog::Asking::shade_at(float x, float y) const {
    constexpr float kApart = 32;
    const int to_column = whole(x / kApart), to_row = whole(y / kApart);
    if (to_column != column || to_row != row) {
        const bool goes_on = to_row == row && to_column == column + 1;
        for (int i = 0; i < 4; i++) {
            const bool is_known = goes_on && i % 2 == 0;
            shades[i] = is_known ? shades[i + 1] : frame.lighting.shade_at(static_cast<double>(kApart) * (to_column + i % 2), static_cast<double>(kApart) * (to_row + i / 2), false);
        }
        column = to_column;
        row = to_row;
    }
    const float beside = x / kApart - static_cast<float>(column), below = y / kApart - static_cast<float>(row);
    const float upper = shades[0] + (shades[1] - shades[0]) * beside, lower = shades[2] + (shades[3] - shades[2]) * beside;
    return upper + (lower - upper) * below;
}

// Cold air lies where nothing moves it: between trees and behind them, seen from the wind. Open water keeps it off, but it rises at the banks. This is the
// one place that knows how much lies where. Beyond the two rooms of the forest the land goes on to the edges of the window, with a ground like that in them.
FogFlow::Ground GroundFog::ground_at(const Asking& asking, float x, float y) const {
    constexpr float kEdge = 5, kWall = 6, kOnWay = 0.62f, kOnMeadow = 0.95f, kBesideWay = 0.42f, kLee = 0.34f, kDry = 0.46f, kMoist = 70;
    FogFlow::Ground ground;
    if (!lies_here_) {
        constexpr float kEnds = 20;
        const float inside = std::min({x - around_.left, around_.right - x, y - around_.top, around_.bottom - y});
        const bool is_floor = !rooms_.is_wall(x, y) && rooms_.room_at(x, y) && std::fabs(static_cast<float>(rooms_.height_at(x, y, low_)) - floor_) < kWall;
        ground.open = is_floor ? 1.0f : 0.0f;
        ground.seen = is_floor ? smooth(4, kEnds, inside) : 0;
        ground.moon = 0;
        // What it wells out of stands there.
        for (const Fall& fall : falls_) {
            const Pour& pour = fall.pour;
            const float fast = std::max(std::hypot(pour.across, pour.down), 0.01f), beside = x - pour.x, below = y - pour.y;
            const float along = (beside * pour.across + below * pour.down) / fast, aside = std::fabs(below * pour.across - beside * pour.down) / fast;
            if (along < 0 && along > -pour.deep && aside < pour.wide) ground.open = 0;
        }
        return ground;
    }
    const Surroundings::Home home = Surroundings::home_of(x, y);
    const RoomModel* const room = rooms_.room_at(home.x, home.y);
    const GroundForm::Land* const land = room && !room->relief.forms[1].land.empty() ? &room->relief.forms[1].land : nullptr;
    const auto point_at = [&](double across, double down) { return land ? land->at(home.x + across - room->left, home.y + down - room->top) : GroundForm::Land::Point{}; };
    const GroundForm::Land::Point here = point_at(0, 0);
    const Matter::Kind matter = rooms_.matter_at(home.x, home.y, false);
    const float way = land ? 1 - smooth(-kEdge, kEdge, here.lawn) : matter == Matter::kEarth ? 1.0f : 0.0f;
    ground.rest = kOnMeadow + (kOnWay - kOnMeadow) * way;
    if (land) ground.rest *= 1 - kBesideWay * smooth(-6, 1, here.lawn) * (1 - smooth(8, 22, here.lawn));  // so one always sees where that ends
    if (puddles_.ready() && way > 0) {
        const float water = puddles_.water_at(x, y), bank = smooth(0.46f, 0.55f, water) * (1 - smooth(0.57f, 0.64f, water));
        ground.rest *= 1 - 0.92f * way * smooth(0.57f, 0.67f, water);
        ground.rest += 0.26f * way * bank;
    }
    float lee = 0;
    rooms_.each_model([&](const RoomModel& other) {
        constexpr float kFar = 40;
        constexpr double kRoot = 2.5;
        if (x < other.left - kFar || x > other.right + kFar || y < other.top - kFar || y > other.bottom + kFar) return;
        for (const Props::Trunk& trunk : other.props.trunks) {
            const float beside = x - static_cast<float>(trunk.x), below = (y - static_cast<float>(trunk.y)) * 1.2f, wide = static_cast<float>(trunk.wide);
            const float square = beside * beside + below * below;
            if (trunk.lower || square > squared(wide + kFar)) continue;
            const float far = std::sqrt(square);
            // The larger roots stand in it like the trunk.
            if (far < wide || wood_over(trunk.wood, trunk.turned, static_cast<double>(x) - trunk.x, static_cast<double>(y) - trunk.y) > kRoot) ground.open = 0;
            const float downwind = (beside * Wind::kAcross + below * Wind::kDown) / std::max(far, 1.0f);
            lee = std::max(lee, std::exp(-std::max(far - wide, 0.0f) / 13) * (0.55f + 0.45f * downwind));
        }
    });
    ground.rest += kLee * lee;
    // Fire dries the air.
    for (const Torches::Torch& torch : asking.frame.lighting.torches().all()) {
        const float square = squared(x - torch.x) + squared(y - torch.y);
        if (square < squared(kMoist)) ground.rest *= kDry + (1 - kDry) * smooth(20, kMoist, std::sqrt(square));
    }
    // It runs down into hollows, and a hump looks out of it.
    if (land) {
        constexpr double kAround = 18;
        constexpr float kGathers = 0.16f, kRuns = 0.30f;
        const float west = point_at(-kAround, 0).high, east = point_at(kAround, 0).high, north = point_at(0, -kAround).high, south = point_at(0, kAround).high;
        ground.high = here.high + home.z;
        ground.rest = std::max(ground.rest + kGathers * std::clamp((west + east + north + south) / 4 - ground.high, -1.6f, 1.6f), 0.0f);
        if (home.is_here) {
            ground.across = kRuns * (west - east) / static_cast<float>(2 * kAround);
            ground.down = kRuns * (north - south) / static_cast<float>(2 * kAround);
        }
    }
    const bool is_ground = room && (matter == Matter::kGrass || matter == Matter::kEarth) && !rooms_.is_wall(home.x, home.y) && rooms_.height_at(home.x, home.y, false) <= kWall;
    if (!is_ground || is_castle(*room, home.x, home.y) || (!home.is_here && y < Valley::wall_line(x))) ground.open = ground.seen = 0;
    ground.seen *= home.part;
    ground.moon = 1 - 0.85f * asking.shade_at(home.x, home.y);
    return ground;
}

// Who walks takes the air along, and who lands blows it aside.
void GroundFog::follow(const Frame& frame, int passed) {
    constexpr double kFurthest = 12, kFlies = 2;
    for (Walker& walker : walkers_) walker.seen = false;
    for (const Stand& stand : frame.stands) {
        const ThingType& type = *stand.type;
        if (type.kind != ThingType::kStanding || stand.level != level_ || type.held || type.falls || type.flies || stand.piece > 0) continue;
        const double x = stand.middle + stand.spot.aside, y = stand.spot.y;
        const auto found = std::find_if(walkers_.begin(), walkers_.end(), [&](const Walker& walker) { return walker.instance == stand.instance; });
        Walker& walker = found != walkers_.end() ? *found : walkers_.emplace_back(Walker{stand.instance, x, y, stand.touch.air, true});
        walker.seen = true;
        const double steps = std::max(passed, 1), across = (x - walker.x) / steps, down = (y - walker.y) / steps;
        if (std::hypot(across, down) < kFurthest && stand.touch.air <= kFlies && passed > 0) {
            Stir stir;
            stir.x = static_cast<float>(x);
            stir.y = static_cast<float>(y - 1);
            stir.far = std::max(static_cast<float>(flow_.cell()) * 1.1f, 6.5f);
            stir.across = static_cast<float>(across);
            stir.down = static_cast<float>(down);
            stirs_.push_back(stir);
            if (walker.air > kFlies) {
                stir.kind = Stir::kBlows;
                stir.far = 17;
                stir.strength = 0.65f;
                stir.lasts = 3;
                stirs_.push_back(stir);
            }
        }
        walker.x = x;
        walker.y = y;
        walker.air = stand.touch.air;
    }
    walkers_.erase(std::remove_if(walkers_.begin(), walkers_.end(), [](const Walker& walker) { return !walker.seen; }), walkers_.end());
}

bool GroundFog::Fall::is_dry() const {
    return !seen && std::all_of(std::begin(much), std::end(much), [](float one) { return one <= 0; });
}

// So far on in this direction there is much of it for a while, so that what comes out does not begin with a gap.
float GroundFog::thick_from(float x, float y, float across, float down) const {
    constexpr int kSteps = 24, kLasts = 4;
    constexpr float kStep = 12;
    float forms[kSteps + kLasts] = {}, most = 0, from = 0;
    for (int i = 0; i < kSteps + kLasts; i++) forms[i] = form_at(x + across * kStep * static_cast<float>(i), y + down * kStep * static_cast<float>(i), 1);
    for (int i = 0; i < kSteps; i++) {
        const float here = std::accumulate(forms + i, forms + i + kLasts, 0.0f);
        if (here <= most) continue;
        most = here;
        from = kStep * static_cast<float>(i);
    }
    return from;
}

// Which of them are on the stage now, and which were
void GroundFog::let_fall(const std::vector<Pour>& pours, int passed) {
    constexpr float kSame = 6;
    for (Fall& fall : falls_) fall.seen = false;
    for (const Pour& pour : pours) {
        if (is_there_ && pour.low != low_) continue;
        const auto found = std::find_if(falls_.begin(), falls_.end(), [&](const Fall& fall) { return !fall.seen && std::hypot(fall.pour.x - pour.x, fall.pour.y - pour.y) < kSame; });
        Fall& fall = found != falls_.end() ? *found : falls_.emplace_back();
        fall.pour = pour;
        if (fall.age == 0) {
            const float fast = std::max(std::hypot(pour.across, pour.down), 0.01f);
            fall.gone = thick_from(kFiner * pour.x, kFiner * pour.y, -kFiner * pour.across / fast, -kFiner * pour.down / fast);
            fall.fallen = thick_from(kFiner * pour.x, kFiner * pour.y, 0, -kAlong);
        }
        fall.seen = true;
    }
    for (Fall& fall : falls_) {
        if (!fall.seen) fall.pour.much = 0;
        for (int step = 0; step < std::min(passed, Fall::kSteps); step++) {
            std::copy_backward(fall.much, fall.much + Fall::kSteps - 1, fall.much + Fall::kSteps);
            fall.much[0] = fall.pour.much;
        }
        fall.age += passed;
    }
    // Its light stays in what it has left on the floor. That would be darker than the floor without it.
    if (!lies_here_ && !flow_.is_empty() && flow_.thickest() >= kGone) return;
    falls_.erase(std::remove_if(falls_.begin(), falls_.end(), [](const Fall& fall) { return fall.is_dry(); }), falls_.end());
}

Rectangle GroundFog::part_of_floor(const Frame& frame) {
    if (lies_here_) {
        const Rectangle seen = seen_by(frame.camera);
        return {std::max(seen.left, static_cast<float>(KeptFloor::kLeft) - kBeside) - kMargin, seen.top - kMargin,
                std::min(seen.right, static_cast<float>(KeptFloor::kRight) + kBeside) + kMargin, std::min(seen.bottom, static_cast<float>(Valley::kSouth)) + kMargin};
    }
    // It stays where it is until all is dry, or somewhere else some more comes.
    constexpr float kFar = 72, kBehind = 48, kInside = 24;
    for (const Fall& fall : falls_) {
        const Pour& pour = fall.pour;
        if (pour.x - around_.left > kInside && around_.right - pour.x > kInside && pour.y - around_.top > kInside && around_.bottom - pour.y > kInside) continue;
        const Rectangle here{pour.x - pour.wide - kFar, pour.y - kBehind, pour.x + pour.wide + kFar, pour.y + kFar};
        const bool is_first = around_.right <= around_.left;
        around_ = is_first ? here : Rectangle{std::min(around_.left, here.left), std::min(around_.top, here.top), std::max(around_.right, here.right), std::max(around_.bottom, here.bottom)};
    }
    return around_;
}

void GroundFog::step(const Frame& frame, int64_t time, int passed, const std::vector<Stir>& stirs) {
    constexpr double kNear = kComes + 0.1;  // a little before one sees it
    const bool lies_here = frame.lighting.rain() && frame.lighting.mood().mist > 0;
    const bool is_near = frame.camera.low() < kNear && shaders_.has(ShaderSet::kGroundFog), is_around = frame.camera.is_around();
    if (!is_near || lies_here != lies_here_ || is_around != goes_around_) clear();
    lies_here_ = lies_here;
    goes_around_ = is_around;
    came_ = is_there_ ? std::min(came_ + passed, kArrives) : 0;
    if (!is_near) return;
    if (noise_.empty() && (lies_here_ || !frame.stage.pours.empty())) read_noise();
    let_fall(frame.stage.pours, passed);
    if (!lies_here_ && falls_.empty() && (flow_.is_empty() || flow_.thickest() < kGone)) return clear();
    if (!is_there_) {
        // Its own lies on the upper floor, and other fog where the first of it falls.
        low_ = !lies_here_ && falls_.front().pour.low;
        const RoomModel* const room = low_ ? rooms_.room_at(falls_.front().pour.x, falls_.front().pour.y) : nullptr;
        tall_ = room && room->relief.tall;
        level_ = low_ ? kLevelLower : kLevelUpper;
        floor_ = low_ ? kLowerFloor : 0;
        grain_ = lies_here_ ? 1 : kFiner;
        torn_ = lies_here_ ? 1 : kTorn;
        is_plain_ = !lies_here_ && !is_fine_;
        flow_.open(lies_here_ ? cell_ : 4, every_, lies_here_ ? kRowsAtOnce : 1 << 20);
    }
    is_there_ = true;
    time_ = time;
    flow_.go_inside(!lies_here_);
    puddles_.read(&shaders_.noise());
    // A room that is built when somebody gets close to it brings the ground for the fog that he has seen coming.
    uint32_t known = 0;
    rooms_.each_model([&](const RoomModel& room) { known = known * 31 + static_cast<uint32_t>(room.serial); });
    if (known != ground_known_) flow_.ask_again();
    ground_known_ = known;
    stirs_ = stirs;
    follow(frame, passed);
    const Asking asking{*this, frame};
    sources_.clear();
    for (Fall& fall : falls_) {
        // As fast as the air is there, now that what lies before it holds it up.
        constexpr float kBefore = 6, kFurthest = 800;
        // Its structure does so much more slowly: it is drawn out on the way to all sides, and would lie there in rings.
        constexpr float kSlower = 0.15f;
        const Pour& pour = fall.pour;
        const float fast = std::max(std::hypot(pour.across, pour.down), 0.01f);
        const FogFlow::Air air = flow_.at(pour.x + pour.across / fast * kBefore, pour.y + pour.down / fast * kBefore);
        fall.gone = std::min(fall.gone + kSlower * static_cast<float>(passed) * std::max((air.across * pour.across + air.down * pour.down) / fast, 0.1f * fast), kFurthest);
        if (fall.seen) sources_.push_back({fall.pour, fall.gone});
    }
    const Rectangle part = part_of_floor(frame);
    if (part.right <= part.left || part.bottom <= part.top) return clear();  // An eye that goes around the player is where none of it lies.
    flow_.go_on(time, part, &asking, &ask, stirs_, sources_);
}

// Every strip begins so far south of the last one, or at somebody's feet, or at the roots of a tree: then those come between the two.
void GroundFog::find_cuts(const Frame& frame) {
    constexpr double kLater = 4.5;  // as in each_from_the_back: what stands so far south of somebody's feet is still behind him
    constexpr double kOwn = 8;      // a blade that he swings comes later than its place would say, and is before all fog there
    constexpr double kRoots = 6, kWide = 24;  // so much of them is in the fog, and so far they reach to both sides
    constexpr float kSwings = 0.36f;
    const double same = apart_ / 16.0, half = flow_.cell() / 2.0;
    const double north = std::max(frame.camera.north() - kHigh, static_cast<double>(flow_.y(0)) - half);
    const double south = std::min(frame.camera.floor() + kHigh, static_cast<double>(flow_.y(flow_.rows() - 1)) + half);
    cuts_.clear();
    if (lies_here_) {
        rooms_.each_model([&](const RoomModel& room) {
            for (const Props::Trunk& trunk : room.props.trunks) {
                const double foot = trunk.y + large_tree().stands, aside = std::fabs(trunk.x - frame.camera.x - frame.camera.width() / 2) - frame.camera.width() / 2;
                if (!trunk.lower && foot > north && foot < south && aside < frame.camera.aside(kWide)) cuts_.push_back({foot - kRoots, foot + 0.5});
            }
        });
    }
    const size_t trees = cuts_.size();
    for (double row = std::floor(north / apart_) * apart_; row < south + apart_; row += apart_) {
        const bool is_near = std::any_of(cuts_.begin(), cuts_.begin() + static_cast<std::ptrdiff_t>(trees), [&](const Cut& cut) { return std::fabs(cut.row - row) < apart_ / 3.0; });
        if (!is_near || row <= north || row >= south) cuts_.push_back({row, row + kLater, lies_here_ ? kSwings * static_cast<float>(apart_) : 0.0f});
    }
    for (const Stand& stand : frame.stands) {
        if (stand.level != level_ || stand.is_painted() || stand.type->falls || stand.type->held || stand.spot.y < north || stand.spot.y > south) continue;
        if (std::fabs(stand.spot.order - stand.spot.y) > kOwn) continue;
        cuts_.push_back({stand.spot.y, std::floor(stand.spot.order + 4) + 1});
    }
    std::sort(cuts_.begin(), cuts_.end(), [](const Cut& a, const Cut& b) { return a.row < b.row; });
    size_t last = 0;
    for (size_t i = 1; i < cuts_.size(); i++) {
        const double order = std::max(cuts_[i].order, cuts_[last].order);
        const float swings = std::min(cuts_[i].swings, cuts_[last].swings);
        if (cuts_[i].row - cuts_[last].row > same) {
            cuts_[++last] = cuts_[i];
        } else {
            cuts_[last].swings = swings;
        }
        cuts_[last].order = order;
    }
    cuts_.resize(last + 1);
    // Two of them never cross.
    for (size_t i = 0; i < cuts_.size(); i++) {
        constexpr double kPart = 0.4;
        if (i > 0) cuts_[i].swings = std::min(cuts_[i].swings, static_cast<float>(kPart * (cuts_[i].row - cuts_[i - 1].row)));
        if (i + 1 < cuts_.size()) cuts_[i].swings = std::min(cuts_[i].swings, static_cast<float>(kPart * (cuts_[i + 1].row - cuts_[i].row)));
    }
    strip_ = 0;
    find_next();
}

float GroundFog::Cut::phase() const {
    const double turns = row * 0.07725;
    return static_cast<float>(turns - std::floor(turns));
}

// The same as in the shader (kGroundFogVertex).
float GroundFog::Cut::at(float x) const {
    if (swings <= 0) return static_cast<float>(row);
    const auto way = [x](float often, float from) {
        const float turns = x * often + from;
        return std::fabs(turns - static_cast<float>(whole(turns)) - 0.5f);
    };
    return static_cast<float>(row) - swings * (2.4f * way(0.047f, phase()) + 1.6f * way(0.129f, 1.7f * phase()) - 1);
}

void GroundFog::find_next() {
    constexpr double kJust = 0.01;
    next_ = kInfinity;
    if (strip_ + 1 >= cuts_.size()) return;
    const double from = cuts_[strip_].order, to = cuts_[strip_ + 1].order;
    next_ = std::max(std::min((from + to) / 2, to - kJust), from);
}

// The corners of the skin, for the whole picture
void GroundFog::build(const Frame& frame) {
    early_ = std::max(static_cast<float>(time_ % 100000) - frame.time, 0.0f);
    from_x_ = grain_ * static_cast<float>(std::floor(frame.camera.x));
    from_y_ = grain_ * static_cast<float>(std::floor(frame.camera.y));
    const float part = flow_.part_of(time_, early_);
    const Rectangle seen = seen_by(frame.camera);
    const float size = static_cast<float>(flow_.cell()), left = seen.left - size, top = seen.top - static_cast<float>(kHigh);
    first_column_ = std::max(static_cast<int>((left - flow_.x(0)) / size), 0);
    first_row_ = std::max(static_cast<int>((top - flow_.y(0)) / size), 0);
    columns_ = std::min(static_cast<int>((seen.right - seen.left) / size) + 4, flow_.columns() - first_column_);
    rows_ = std::min(static_cast<int>((seen.bottom - top) / size) + 3, flow_.rows() - first_row_);
    if (columns_ < 2 || rows_ < 2) {
        columns_ = rows_ = 0;  // none of it is in the picture
        return;
    }
    const size_t count = static_cast<size_t>(columns_ * rows_);
    corners_.resize(count);
    thick_.resize(count);
    homes_.resize(count);
    size_t at = 0;
    for (int row = 0; row < rows_; row++) {
        const FogFlow::Air* const before = flow_.before(first_row_ + row) + first_column_;
        const FogFlow::Air* const now = flow_.now(first_row_ + row) + first_column_;
        const float y = flow_.y(first_row_ + row);
        for (int column = 0; column < columns_; column++, at++) {
            const auto mixed = [&](float FogFlow::Air::*what) { return before[column].*what + (now[column].*what - before[column].*what) * part; };
            homes_[at] = {grain_ * (flow_.x(first_column_ + column) + mixed(&FogFlow::Air::came_across)), grain_ * (y + mixed(&FogFlow::Air::came_down))};
            thick_[at] = mixed(&FogFlow::Air::much);
        }
    }
    const size_t wide = static_cast<size_t>(columns_);
    calm_.assign(wide, 1);
    forms_.resize(wide);
    for (int row = 0; row < rows_; row++) {
        constexpr float kMixes = 0.8f, kSteps = 8;
        const FogFlow::Ground* const ground = flow_.ground(first_row_ + row) + first_column_;
        const size_t first = static_cast<size_t>(row) * wide, up = row > 0 ? wide : 0, down = row + 1 < rows_ ? wide : 0;
        const Home *const home = &homes_[first], *const north = home - up, *const south = home + down;
        // Where the flow has drawn its structure out so far that only stripes would be left, it is mixed.
        const float beside = 1 / squared(2 * size * grain_), below = 1 / squared(static_cast<float>((up + down) / wide) * size * grain_);
        for (size_t column = 1; column + 1 < wide; column++) {
            const float across = squared(home[column + 1].x - home[column - 1].x) + squared(home[column + 1].y - home[column - 1].y);
            const float along = squared(south[column].x - north[column].x) + squared(south[column].y - north[column].y);
            const float drawn = across * beside + along * below;
            calm_[column] = static_cast<float>(static_cast<int>(kSteps / (1 + kMixes * std::max(drawn * 0.5f - 1, 0.0f)) + 0.5f)) * (1 / kSteps);
        }
        find_forms(home, calm_.data(), torn_, columns_, forms_.data());
        const float y = flow_.y(first_row_ + row);
        for (size_t column = 0; column < wide; column++) {
            float much = thick_[first + column] * ground[column].seen;
            thick_[first + column] = much * forms_[column];
            if (is_plain_) much = thick_[first + column] * (1 / kPlain);
            corners_[first + column] = {flow_.x(first_column_ + static_cast<int>(column)), y, byte_of(ground[column].moon) << 24 | byte_of(much * (1 / FogFlow::kMost)),
                                        home[column].x - from_x_ + 4096 * static_cast<float>(whole(4 * (floor_ + ground[column].high) + 0.5f)), home[column].y - from_y_ + 8192 * kSteps * calm_[column]};
        }
    }
    if (goes_around_) {
        for (size_t i = 0; i < count; i++) {
            Vertex& corner = corners_[i];
            const float inside = std::min({corner.x - seen.left, seen.right - corner.x, corner.y - seen.top, seen.bottom - corner.y}), stays = smooth(0, kFades, inside);
            if (stays >= 1) continue;
            corner.colour = (corner.colour & 0xffffff00) | static_cast<uint32_t>(static_cast<float>(corner.colour & 0xff) * stays + 0.5f);
            thick_[i] *= stays;
        }
    }
    // Nothing that one can take or that can hurt is hidden.
    for (const Stand& stand : frame.stands) {
        if (stand.level != level_ || !is_small(stand)) continue;
        constexpr float kNear = 7, kFar = 20, kLeft = 0.35f;
        const float x = static_cast<float>(stand.middle + stand.spot.aside), y = static_cast<float>(stand.spot.y);
        if (std::any_of(falls_.begin(), falls_.end(), [&](const Fall& fall) { return std::hypot(fall.pour.x - x, fall.pour.y - y) < fall.pour.wide; })) continue;  // it comes out of that
        const auto first_behind = [&](float place, float first, int all) { return std::clamp(whole((place - first) / size) + 1, 0, all); };
        const Vertex& corner_of_all = corners_.front();
        const int west = first_behind(x - kFar, corner_of_all.x, columns_), east = first_behind(x + kFar, corner_of_all.x, columns_);
        const int north = first_behind(y - kFar, corner_of_all.y, rows_), south = first_behind(y + kFar, corner_of_all.y, rows_);
        for (int row = north; row < south; row++) {
            for (int column = west; column < east; column++) {
                const size_t here = static_cast<size_t>(row * columns_ + column);
                Vertex& corner = corners_[here];
                const float stays = kLeft + (1 - kLeft) * smooth(kNear, kFar, std::hypot(corner.x - x, corner.y - y));
                corner.colour = (corner.colour & 0xffffff00) | static_cast<uint32_t>(static_cast<float>(corner.colour & 0xff) * stays + 0.5f);
                thick_[here] *= stays;
            }
        }
    }
    // Which side of a bank is turned to the moon
    constexpr float kSteep = 7.5f, kSide = 2.2f;
    const float across = 0.47f * kSide * kSteep / (2 * size), along = 0.36f * kSide * kSteep / (2 * size);
    at = 0;
    for (int row = 0; row < rows_; row++) {
        const size_t up = row > 0 ? wide : 0, down = row + 1 < rows_ ? wide : 0;
        for (int column = 0; column < columns_; column++, at++) {
            const float side = (thick_[at + (column + 1 < columns_)] - thick_[at - (column > 0)]) * across + (thick_[at + down] - thick_[at - up]) * along;
            corners_[at].colour |= byte_of(thick_[at] * (1 / FogFlow::kMost)) << 8 | byte_of(0.5f + 0.5f * side) << 16;
        }
    }
    // Where one would see none, nothing is drawn.
    constexpr float kLeast = 0.035f, kLeastThick = 0.07f;  // the second one: as in kGroundFogFragment
    shows_.resize(count);
    for (at = 0; at < count; at++) {
        const float much = static_cast<float>(corners_[at].colour & 0xff) * (FogFlow::kMost / 255), thick = thick_[at];
        shows_[at] = is_small_ ? thick + 0.5f * torn_ * much * (0.25f + 0.77f * thick * std::max(1.5f - thick, 0.0f)) > kLeastThick : much > kLeast;
    }
    for (at = 0; at + wide + 1 < count; at++) shows_[at] = shows_[at] | shows_[at + 1] | shows_[at + wide] | shows_[at + wide + 1];
}

// A square of its cells after the other: an eye in there sees a third of them.
void GroundFog::leave_out_unseen(const TiltedCamera& camera) {
    constexpr int kSquare = 8;
    constexpr double kLow = 6;
    const Matrix to_picture = camera.to_picture();
    for (int row = 0; row < rows_; row += kSquare) {
        const int last = std::min(row + kSquare, rows_ - 1);
        for (int column = 0; column < columns_; column += kSquare) {
            const int end = std::min(column + kSquare, columns_ - 1);
            const Vertex &first = corners_[static_cast<size_t>(row * columns_ + column)], &other = corners_[static_cast<size_t>(last * columns_ + end)];
            const double floor = static_cast<double>(floor_);
            if (TiltedCamera::sees(to_picture, {first.x, first.y, other.x, other.y}, floor - kLow, floor + kHigh)) continue;
            for (int y = row; y < last; y++) std::fill_n(shows_.begin() + (y * columns_ + column), end - column, uint8_t{0});
        }
    }
}

void GroundFog::begin(const Frame& frame, int level, RoomModels::Which which) {
    next_ = kInfinity;
    cuts_.clear();
    if (!is_there_ || flow_.is_empty() || level != level_ || (low_ && (which == RoomModels::kTall) != tall_)) return;
    build(frame);
    if (columns_ == 0) return;
    find_cuts(frame);
    put_all(frame);
    graphics_.set_shader(-1);
}

// What stays the same for all of it in a picture
void GroundFog::put_all(const Frame& frame) {
    const TiltedCamera& camera = frame.camera;
    graphics_.set_shader(shaders_[ShaderSet::kGroundFog]);
    const Look look(graphics_, shaders_, frame);
    look.put_lamps();
    look.put_room(frame.lighting.room_at(camera.x + camera.width() / 2, camera.y + camera.height() / 2), 1);
    look.put_wind();
    put_lights();
    constexpr float kHides = 0.86f, kHidesLittle = 0.35f;  // What comes out of something is seen beside a lamp as well.
    // The lighter qualities have no reads for what pours: its corners alone say how thick it lies there (build).
    put(graphics_, "Torn", {is_plain_ ? 0 : torn_, lies_here_ ? kHides : kHidesLittle});
    const auto home = [](float at, float repeats) { return at / repeats - std::floor(at / repeats); };
    put(graphics_, "Home", {home(from_x_, kBroad[0]), home(from_y_, kBroad[1]), home(from_x_, kFine[0]), home(from_y_, kFine[1]) + kFineBegins});
}

void GroundFog::draw(const Frame& frame) {
    const Cut begins = cuts_[strip_], ends = cuts_[strip_ + 1];
    const float from = static_cast<float>(begins.row), to = static_cast<float>(ends.row), size = static_cast<float>(flow_.cell());
    strip_++;
    find_next();
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kGroundFog]);
    Look(graphics_, shaders_, frame).put_patterns();
    put(graphics_, "Strip", {from, to, 1 / kSoft, 1 - smooth(0, static_cast<float>(kComes), static_cast<float>(frame.camera.low()))});
    put(graphics_, "Swings", {begins.swings, begins.phase(), ends.swings, ends.phase()});
    // Its ends from one column of the corners to the next: what lies beyond both is not drawn.
    begins_.clear();
    ends_.clear();
    float begins_west = begins.at(corners_.front().x), ends_west = ends.at(corners_.front().x);
    for (int column = 1; column < columns_; column++) {
        const float x = corners_[static_cast<size_t>(column)].x, begins_east = begins.at(x), ends_east = ends.at(x);
        begins_.push_back(std::min(begins_west, begins_east));
        ends_.push_back(std::max(ends_west, ends_east) + kSoft);
        begins_west = begins_east;
        ends_west = ends_east;
    }
    const float top = corners_.front().y;
    const int first = std::clamp(static_cast<int>(std::floor((from - begins.swings - top) / size)), 0, rows_ - 1);
    const int last = std::clamp(static_cast<int>(std::ceil((to + ends.swings + kSoft - top) / size)), first, rows_ - 1);
    const auto y_of = [&](int row) { return static_cast<double>(corners_[static_cast<size_t>(row * columns_)].y); };
    Look(graphics_, shaders_, frame).put_lamps_near(y_of(first), y_of(last));
    for (int row = first; row < last; row++) {
        const Vertex* const upper = &corners_[static_cast<size_t>(row * columns_)];
        const Vertex* const lower = upper + columns_;
        const uint8_t* const shows = &shows_[static_cast<size_t>(row * columns_)];
        const auto is_seen = [&](int column) { return shows[column] && lower->y > begins_[static_cast<size_t>(column)] && upper->y < ends_[static_cast<size_t>(column)]; };
        for (int column = 0; column + 1 < columns_;) {
            if (!is_seen(column)) {
                column++;
                continue;
            }
            int end = column + 1;
            while (end + 1 < columns_ && is_seen(end)) end++;
            Vertex* corner = graphics_.quads(end - column, graphics_.plain().texture);
            for (; column < end; column++) {
                *corner++ = upper[column];
                *corner++ = upper[column + 1];
                *corner++ = lower[column + 1];
                *corner++ = lower[column];
            }
        }
    }
    for (const Fall& fall : falls_) {
        if (fall.pour.high > 0 && fall.pour.y >= from && fall.pour.y < to && !fall.is_dry()) draw_fall(frame, fall);
    }
    graphics_.set_shader(-1);
}

void GroundFog::draw_around(const Frame& frame) {
    if (!is_there_ || flow_.is_empty()) return;
    build(frame);
    if (columns_ == 0) return;
    leave_out_unseen(frame.camera);
    put_all(frame);
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);
    Look(graphics_, shaders_, frame).put_patterns();
    put(graphics_, "Strip", {-100000, 100000, 1 / kSoft, lies_here_ ? smooth(0, static_cast<float>(kArrives), static_cast<float>(came_)) : 1});
    put(graphics_, "Swings", {0, 0, 0, 0});
    const TiltedCamera::Way eye = frame.camera.eye();
    put(graphics_, "SeenFrom", {eye.x, eye.y, eye.z});
    for (int skin = 1; skin <= skins_; skin++) {
        const float part = 1 / static_cast<float>(skins_);
        put(graphics_, "Skin", {static_cast<float>(skin) * part, part});
        for (int row = 0; row + 1 < rows_; row++) {
            const Vertex* const upper = &corners_[static_cast<size_t>(row * columns_)];
            const Vertex* const lower = upper + columns_;
            const uint8_t* const shows = &shows_[static_cast<size_t>(row * columns_)];
            for (int column = 0; column + 1 < columns_;) {
                if (!shows[column]) {
                    column++;
                    continue;
                }
                int end = column + 1;
                while (end + 1 < columns_ && shows[end]) end++;
                Vertex* corner = graphics_.quads(end - column, graphics_.plain().texture);
                for (; column < end; column++) {
                    *corner++ = upper[column];
                    *corner++ = upper[column + 1];
                    *corner++ = lower[column + 1];
                    *corner++ = lower[column];
                }
            }
        }
    }
    put(graphics_, "Skin", {1, 1});
    for (const Fall& fall : falls_) {
        if (fall.pour.high > 0 && !fall.is_dry()) draw_fall(frame, fall);
    }
    graphics_.set_shader(-1);
}

// The lights that lie in it
void GroundFog::put_lights() {
    float places[4 * kLights] = {}, colours[3 * kLights] = {};
    for (size_t i = 0; i < std::min<size_t>(falls_.size(), kLights); i++) {
        const Pour& pour = falls_[i].pour;
        const float place[4] = {pour.x, pour.y, floor_ + pour.high + 3, 1 / std::max(pour.reach, 1.0f)}, colour[3] = {pour.light.red, pour.light.green, pour.light.blue};
        std::copy(place, place + 4, places + 4 * i);
        std::copy(colour, colour + 3, colours + 3 * i);
    }
    put(graphics_, "PourAt", places);
    put(graphics_, "PourLight", colours);
}

// Over the edge, down before it, and out on the floor, where it ends in what already lies there. It comes in tongues, thicker here and thinner there.
void GroundFog::draw_fall(const Frame& frame, const Fall& fall) {
    struct Point {
        float out, up, late, there;  // from the edge, over the floor for a height of 1, how many steps later, and how much of it one sees there
    };
    constexpr float kSpeed = 0.55f, kApart = 2.5f, kThick = 1.3f, kLongest = 2400;  // pixels in a step, and for so many steps something new comes
    const Pour& pour = fall.pour;
    const float fast = std::max(std::hypot(pour.across, pour.down), 0.01f), to_x = pour.across / fast, to_y = pour.down / fast, falls = pour.high / kSpeed;
    const Point points[] = {{-pour.deep, 1, 0, 0}, {-pour.deep * 0.78f, 1.02f, 0, 0.45f}, {-pour.deep * 0.55f, 1.04f, 0, 0.8f}, {-pour.deep * 0.28f, 1.05f, 0, 0.95f}, {-0.5f, 1.06f, 1, 1}, {1.2f, 0.92f, 0.12f * falls + 2, 1}, {2.2f, 0.66f, 0.36f * falls + 2, 0.92f},
                            {2.9f, 0.36f, 0.66f * falls + 2, 0.86f}, {4.0f, 0.10f, falls + 2, 0.8f}, {7.5f, 0, falls + 7, 0.55f}, {12, 0, falls + 14, 0}};
    constexpr int kPoints = sizeof points / sizeof *points;
    const int columns = std::max(static_cast<int>(std::ceil(2 * pour.wide / kApart)), 2) + 1;
    constexpr float kGrows = 2.6f;
    // Where only its corners say how thick it lies, its structure is no finer than they can show, and there is less of it: a gap would be as wide as the edge.
    const float finer_across = is_plain_ ? 1.7f : kAcross, finer_along = is_plain_ ? 1.5f : kAlong, torn = is_plain_ ? 0.5f : torn_;
    const float gone = fall.fallen + std::min(static_cast<float>(fall.age) - early_, kLongest) * kSpeed;
    std::vector<Vertex>& corners = fall_corners_;
    corners.clear();
    float along = 0;
    for (int row = 0; row < kPoints; row++) {
        const Point& point = points[row];
        if (row > 0) along += std::hypot(point.out - points[row - 1].out, (point.up - points[row - 1].up) * pour.high);
        const float late = std::min(point.late, static_cast<float>(Fall::kSteps - 1)), much = fall.much[static_cast<int>(late)];
        const float spares = mix(pour.clears, pour.spares, smooth(-2.5f, 1, point.out));
        for (int column = 0; column < columns; column++) {
            const float part = static_cast<float>(column) / static_cast<float>(columns - 1) * 2 - 1, spreads = 1 + 0.02f * std::max(point.out, 0.0f), aside = part * pour.wide * spreads;
            const float tongue = noise_at((pour.x + aside) / 52, (along - gone) / 90), wide = (1 - smooth(0.80f, 1, std::fabs(part))) * (spares > 0 ? smooth(spares, spares + kGrows, std::fabs(aside)) : 1);
            const float thick = std::min(kThick * much * point.there * wide * (0.6f + 0.8f * smooth(0.25f, 0.75f, tongue)), FogFlow::kMost);
            const float home_x = grain_ * pour.x + finer_across * aside, home_y = grain_ * pour.y + finer_along * (along - gone), lies = thick * form_at(home_x, home_y, torn);
            const float skin = 4.5f * std::min(lies, 1.1f), up = std::max(point.up * pour.high - 1 - 0.7f * skin * std::min(point.up, 1.0f), 0.0f);
            const float x = pour.x + to_x * point.out - to_y * aside, y = pour.y + to_y * point.out + to_x * aside;
            corners.push_back({x, y, byte_of((is_plain_ ? lies / kPlain : thick) / FogFlow::kMost) | byte_of(lies / FogFlow::kMost) << 8 | byte_of(0.62f) << 16, home_x - from_x_ + 4096 * std::round(4 * (floor_ + up)), home_y - from_y_ + 8 * 8192});
        }
    }
    const auto [north, south] = std::minmax_element(corners.begin(), corners.end(), [](const Vertex& a, const Vertex& b) { return a.y < b.y; });
    Look(graphics_, shaders_, frame).put_lamps_near(static_cast<double>(north->y), static_cast<double>(south->y));
    put(graphics_, "Strip", {-100000, 100000, 1 / kSoft, 1});
    put(graphics_, "Swings", {0, 0, 0, 0});
    for (int row = 0; row + 1 < kPoints; row++) {
        const Vertex* const upper = &corners[static_cast<size_t>(row * columns)];
        const Vertex* const lower = upper + columns;
        Vertex* corner = graphics_.quads(columns - 1, graphics_.plain().texture);
        for (int column = 0; column + 1 < columns; column++) {
            *corner++ = upper[column];
            *corner++ = upper[column + 1];
            *corner++ = lower[column + 1];
            *corner++ = lower[column];
        }
    }
}

}  // namespace beyond
