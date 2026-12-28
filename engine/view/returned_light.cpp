#include "view/returned_light.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/passed.h"
#include "view/shader_tools.h"
#include "view/tones.h"
#include "view/water.h"

namespace beyond {

namespace {

// So many times as strong as it would be. A path tracer finds one to three hundredths of all light on a floor in it, and one or two tenths of that on a
// wall, which one would hardly see. A patch of sun is drawn much darker than it would be, so that counts for more. What shines by itself is given as it
// looks from beside it.
constexpr float kStrength = 6.2f, kOfFires = 2.5f, kOfSun = 24, kInTheDark = 1.5f;
constexpr Colour kLava = {4.6f, 2.0f, 0.35f};
constexpr float kOnceMore = 1.08f;  // of a lamp only the first light that comes back is followed. The second adds so little that one does not see where
constexpr float kUnseen = 0.0005f;
constexpr float kEverywhere = 0.35f;  // so much of what level floors have of it has gone on so often that it is everywhere in the room
constexpr float kPace = 1.0f / 16;  // for every picture, of one that appears
constexpr float kFollows = 0.4f;    // so much of the way to what a light is now, too: a wide wall that flickers is seen more than a flame that does

float highest(const Colour& colour) { return std::max({colour.red, colour.green, colour.blue}); }
Colour times(const Colour& one, const Colour& other) { return {one.red * other.red, one.green * other.green, one.blue * other.blue}; }

// The numbers of a paint are those of a screen. Counted in light its colour is purer, and it gets purer with every time that light comes back from it.
Colour purer(const Colour& paint) {
    constexpr float kPurer = 0.25f;
    const float most = std::max(highest(paint), 0.001f);
    const auto part = [&](float one) { return one * std::pow(one / most, kPurer); };
    return {part(paint.red), part(paint.green), part(paint.blue)};
}

// Deep blue is dark. So much of it that something gets as light as from any other colour would be the loudest thing in a room, above all on a wall that is blue itself.
// So of what is bluer than this there is less, with less colour.
Colour calm(const Colour& light) {
    constexpr float kBlue = 1.35f;  // so many times as strong as all of it
    const float all = light.red * 0.30f + light.green * 0.59f + light.blue * 0.11f, most = kBlue * all;
    if (light.blue <= most) return light;
    const Colour grey = {all, all, all};
    return (grey + (light - grey) * ((most - all) / (light.blue - all))) * (most / light.blue);
}

// The paint of a floor with a liquid on it. Of water that is what its bed throws back: on its way it has lost the most of its red (`left` in kPour), and about half
// of it is thrown back into the water by the surface. All else that one sees of water is a mirror, which throws nothing around. Blood hides the floor.
Colour below(const LiquidLook& liquid, const Colour& floor) {
    constexpr float kComesOut = 0.73f, kGamma = 2.2f;
    if (liquid.ground[3] < 0) return purer({liquid.deep[0], liquid.deep[1], liquid.deep[2]});
    const Colour bed = purer(liquid.has_bed() ? Colour{liquid.ground[0], liquid.ground[1], liquid.ground[2]} : floor);
    const auto left = [&](int i) { return kComesOut * std::exp(-2.25f / kGamma * (liquid.takes[i] + liquid.takes[i + 4]) * (liquid.takes[3] + liquid.takes[7]) / 4); };
    return times(bed, {left(0), left(1), left(2)});
}

}  // namespace

void ReturnedLight::open(Quality quality, const Atlas& atlas) {
    is_on_ = is_full(quality);
    resize(atlas);
}

void ReturnedLight::resize(const Atlas& atlas) {
    columns_ = (atlas.is_around ? atlas.part.width : Atlas::kWidth) / kTile + 4;
    rows_ = (atlas.is_around ? atlas.part.height : Atlas::kHeight) / kTile + 4;
    const int cells = is_on_ ? columns_ * rows_ : 0;
    for (int& texture : textures_) {
        if (texture) graphics_.remove_texture(texture);
        texture = is_on_ ? graphics_.add_empty_texture(LightNet::kFaces * columns_, rows_, false) : 0;
    }
    sum_.assign(static_cast<size_t>(cells * LightNet::kValues), 0);
    pixels_.assign(static_cast<size_t>(cells * LightNet::kFaces), 0);
    between_.assign(static_cast<size_t>(is_on_ ? columns_ : 0), 0);
    shown_.clear();
}

void ReturnedLight::close() {
    for (int& texture : textures_) {
        if (texture) graphics_.remove_texture(texture);
        texture = 0;
    }
    kept_.clear();
}

// --- How it is made --------------------------------------------------------------------------------------------------

// Only what has a ceiling: under the open sky most of it is lost.
bool ReturnedLight::can_have(const RoomModel& room) {
    constexpr int kMostCells = 0xffff / LightNet::kSides;
    return room.relief.walls && room.relief.indoors && !room.relief.meadow && room.place.columns * room.place.rows <= kMostCells;
}

void ReturnedLight::look_at_rooms() {
    kept_.erase(std::remove_if(kept_.begin(), kept_.end(), [&](const Kept& kept) { return !rooms_.has(kept.floor, kept.index); }), kept_.end());
}

const ReturnedLight::Kept* ReturnedLight::find(int floor, int index) const {
    const auto found = std::find_if(kept_.begin(), kept_.end(), [&](const Kept& kept) { return kept.index == index && kept.floor == floor; });
    return found == kept_.end() ? nullptr : &*found;
}

ReturnedLight::Kept& ReturnedLight::look_at(const RoomModel& room) {
    if (const Kept* const kept = find(room.floor, room.index)) return kept_[static_cast<size_t>(kept - kept_.data())];
    kept_.emplace_back();
    kept_.back().index = room.index;
    kept_.back().floor = room.floor;
    return kept_.back();
}

bool ReturnedLight::needs(const RoomModel& room) const {
    if (!is_on_ || !can_have(room)) return false;
    const Kept* const kept = find(room.floor, room.index);
    return !kept || kept->serial != room.serial;
}

size_t ReturnedLight::bytes_of(const RoomModel& room) const {
    const Kept* const kept = find(room.floor, room.index);
    if (!kept) return 0;
    size_t bytes = kept->net ? kept->net->bytes() : 0;
    for (const Share& share : kept->shares) bytes += share.values.size() * sizeof(uint16_t);
    return bytes;
}

float ReturnedLight::work_on(const RoomModel& room, const Lighting& lighting, float time) {
    Kept& kept = look_at(room);
    if (!kept.next || kept.next->serial != room.serial) {
        kept.next = std::make_unique<Next>(room.place.columns, room.place.rows, static_cast<float>(room.left), static_cast<float>(room.top));
        Next& next = *kept.next;
        next.serial = room.serial;
        next.how = lighting.light_in(room);
        next.own.assign(next.net.size(), {});
        next.lights.push_back({Light::kKey});
        next.sun = next.how.sunlight;
        if (lighting.sees_hours(room) && !next.how.dark) next.sun = lighting.sunlight_at_its_best(room, false, next.sun.pool), next.morning = lighting.sunlight_at_its_best(room, true, next.sun.pool);
        if (next.sun.has_sun()) next.lights.push_back({Light::kSun});
        if (next.morning.has_sun()) next.lights.push_back({Light::kMorning});
        const auto add_lamp = [&](const Light& light) {
            const bool is_known = std::any_of(next.lights.begin(), next.lights.end(), [&](const Light& one) { return one.is_like(light); });
            if (!is_known && next.lights.size() < kMostLights) next.lights.push_back(light);
        };
        for (const Lamp& lamp : lighting.lamps_in(room)) add_lamp(light_of(lamp));
        // Those that something else has lit here are there again at once.
        for (const Share& share : kept.shares) {
            if (share.light.kind == Light::kLamp) add_lamp(share.light);
        }
    }
    float took = 0;
    while (kept.next && (took == 0 || took + kStep <= time)) {
        step(kept, room);
        took += kStep;
    }
    return took;
}

void ReturnedLight::step(Kept& kept, const RoomModel& room) {
    constexpr int kMeasured = 256, kPainted = 96, kLinked = 64, kShined = 512;  // cells at once
    Next& next = *kept.next;
    const int rows = next.net.rows(), tiles = next.net.tiles();
    const auto each_row = [&](int cells, auto&& work) {
        for (const int end = std::min(next.row + std::max(cells / next.net.columns(), 1), rows); next.row < end; next.row++) work(next.row);
        if (next.row < rows) return;
        next.row = 0;
        next.stage++;
    };
    switch (next.stage) {
        case Next::kMeasure: each_row(kMeasured, [&](int row) { next.net.measure(room.heights, room.grid, room.relief.tall, row); }); return;
        case Next::kPaint: each_row(kPainted / (tiles * tiles), [&](int row) { paint(next, room, row); }); return;
        case Next::kLink: each_row(kLinked, [&](int row) { next.net.link(row); }); return;
        case Next::kEdges:
            next.net.find_edges();
            if (std::any_of(next.own.begin(), next.own.end(), [](const Colour& colour) { return highest(colour) > 0; })) next.lights.push_back({Light::kOwn});
            next.stage++;
            return;
        default: break;
    }
    if (!next.lights.empty()) {
        if (next.shining.values.empty()) next.shining = Shining(next.lights.back(), next.net);
        next.how.sunlight = next.shining.light.kind == Light::kMorning ? next.morning : next.sun;
        if (!go_on(next.net, next.shining, &next.how, &next.own, kShined)) return;
        next.shares.push_back(pack(next.net, next.shining));
        const Share* const before = find_share(kept.shares, next.shining.light);
        if (before) next.shares.back().there = before->there, next.shares.back().much = before->much;
        else if (next.shining.light.kind == Light::kLamp && kept.net) next.shares.back().there = 0;
        next.shining = {};
        next.lights.pop_back();
        if (!next.lights.empty()) return;
    }
    kept.net = std::make_unique<LightNet>(std::move(next.net));
    kept.shares = std::move(next.shares);
    kept.burns = next.burns;
    kept.serial = next.serial;
    kept.shines = false;
    kept.next.reset();
    version_++;
}

void ReturnedLight::paint(Next& next, const RoomModel& room, int row) const {
    const int tiles = next.net.tiles();
    const float part = 1 / static_cast<float>(tiles * tiles);
    for (int column = 0; column < next.net.columns(); column++) {
        Seen all;
        for (int i = 0; i < tiles * tiles; i++) {
            const Seen seen = look_at_tile(next, room, column * tiles + i % tiles, row * tiles + i / tiles);
            all.paint = all.paint + seen.paint * part;
            all.burns += seen.burns * part;
        }
        const size_t cell = next.net.at(column, row);
        next.net.cells[cell].paint = all.paint;
        if (all.burns > 0) next.burns = true, next.own[cell] = kLava * all.burns;
    }
}

// Its maps over each other, as in the flat picture, with the ground that we have painted there. Of water it is what comes out of that again.
ReturnedLight::Seen ReturnedLight::look_at_tile(const Next& next, const RoomModel& room, int column, int row) const {
    constexpr RoomTiles::Map kFromBelow[] = {RoomTiles::kLava, RoomTiles::kFloorLower, RoomTiles::kWaterLower, RoomTiles::kWallsLower, RoomTiles::kDecorLower, RoomTiles::kFloor, RoomTiles::kWater,
                                             RoomTiles::kStairs, RoomTiles::kStairsDecor, RoomTiles::kWalls, RoomTiles::kDecor, RoomTiles::kHigher, RoomTiles::kHighest};
    constexpr int kPixels = kTile * kTile;
    constexpr uint32_t kColour = 0xffffff, kIsWater = 1u << 24, kIsLava = 2u << 24, kBed = 0x60666b;  // in place of alpha, and stone
    uint32_t pixels[kPixels] = {};
    uint8_t hands[kPixels] = {}, maps[kPixels] = {};
    const LiquidLook* water = nullptr;
    const int there_x = room.place.column + column, there_y = room.place.row + row;
    for (const RoomTiles::Map map : kFromBelow) {
        if (const uint32_t liquid = rooms_.shown_tile(map, RoomModels::kLiquid, there_x, there_y)) {
            if (map == RoomTiles::kLava) {
                std::fill_n(pixels, kPixels, kIsLava);
            } else if (Sheet::liquid(liquid) != Liquid::kNone) {
                water = &look_of(Sheet::liquid(liquid), room.floor, room.place.is_outdoors);
                for (int i = 0; i < kPixels; i++) {
                    if (Sheet::is_film(liquid) && (i + i / kTile) % 2) continue;  // half of it is a dry floor
                    pixels[i] = (pixels[i] >> 24 > 2 ? pixels[i] & kColour : kBed) | kIsWater;
                    maps[i] = static_cast<uint8_t>(map);
                }
            }
            continue;
        }
        for (const RoomModels::Share share : {RoomModels::kRest, RoomModels::kFirst, RoomModels::kSecond}) {
            const auto from = static_cast<uint8_t>(share == RoomModels::kRest ? map : RoomTiles::kMaps);  // what stands on a floor is not painted there
            if (const uint32_t tile = rooms_.shown_tile(map, share, there_x, there_y)) rooms_.pictures().lay(tile, 0, from, pixels, hands, maps, kTile);
        }
    }
    uint32_t sums[2][3] = {}, many[2] = {};  // of what is dry, and of what lies below water
    int burns = 0;
    for (int i = 0; i < kPixels; i++) {
        uint32_t pixel = pixels[i];
        const uint32_t mark = pixel & ~kColour;
        burns += mark == kIsLava;
        if (mark == 0 || mark == kIsLava) continue;
        const bool upper = maps[i] == RoomTiles::kFloor || maps[i] == RoomTiles::kWater, lower = maps[i] == RoomTiles::kFloorLower || maps[i] == RoomTiles::kWaterLower;
        const Pixels& ground = room.ground[upper].picture;
        if ((upper || lower) && ground.width == room.place.columns * kTile) {
            const uint8_t* const painted = &ground.rgba[static_cast<size_t>((row * kTile + i / kTile) * ground.width + column * kTile + i % kTile) * 4];
            if (painted[3] == 1) pixel = static_cast<uint32_t>(painted[0] | painted[1] << 8 | painted[2] << 16);
        }
        uint32_t(&sum)[3] = sums[mark == kIsWater];
        for (int channel = 0; channel < 3; channel++) sum[channel] += pixel >> (8 * channel) & 255;
        many[mark == kIsWater]++;
    }
    const CellGrid& grid = room.grid;
    const bool is_there = grid.has(column + kRim, row + kRim), is_upper = is_there && (grid.cell(column + kRim, row + kRim) & (kCellCover | kCellWall)) && !room.relief.tall;
    const Matter::Kind matter = !is_there || grid.matters.empty()
        ? Matter::kStone
        : static_cast<Matter::Kind>(grid.matters[grid.cells.size() * (is_upper ? CellGrid::kUpper : CellGrid::kLower) + grid.at(column + kRim, row + kRim)]);
    Colour all;
    for (int i = 0; i < 2; i++) {
        if (many[i] == 0) continue;
        const Colour mean = Colour{static_cast<float>(sums[i][0]), static_cast<float>(sums[i][1]), static_cast<float>(sums[i][2])} * (1 / static_cast<float>(255 * many[i]));
        const Colour floor = toned(next.how.tone, mean, matter);
        all = all + (i == 1 && water ? below(*water, floor) : purer(floor)) * (static_cast<float>(many[i]) / static_cast<float>(many[0] + many[1]));
    }
    return {all, static_cast<float>(burns) / kPixels};
}

ReturnedLight::Shining::Shining(const Light& one, const LightNet& net)
    : light(one), part(one.kind == Light::kLamp ? net.around(one.x, one.y, one.reach) : net.all()), row(part.top), patches(net.size() * LightNet::kSides), values(net.size() * LightNet::kValues) {}

// What one light gives to so many cells, and then what comes back of it. False if something of that is left to do.
bool ReturnedLight::go_on(const LightNet& net, Shining& shining, const Lighting::Room* how, const std::vector<Colour>* own, int cells) {
    const Light& light = shining.light;
    LightNet::Part part = shining.part;
    part.top = shining.row;
    part.bottom = std::min(shining.row + std::max(cells / std::max(part.right - part.left, 1), 1), part.bottom);
    if (shining.stage == 0) {
        constexpr float kAway = 0.95f, kLeans = 0.30f;  // walls lean back a little
        constexpr float kWays[LightNet::kSides][3] = {{0, 0, 1}, {kAway, 0, kLeans}, {0, kAway, kLeans}, {-kAway, 0, kLeans}, {0, -kAway, kLeans}};
        const auto facing = [&](const LightNet::Place& place, float across, float down, float up) {
            const float(&way)[3] = kWays[place.side];
            return std::max(way[0] * across + way[1] * down + way[2] * up, 0.0f);
        };
        if (light.kind == Light::kOwn) {
            for (size_t i = net.at(0, part.top); i < net.at(0, part.bottom); i++) shining.patches[i * LightNet::kSides] = (*own)[i];
        } else if (light.kind == Light::kKey) {
            const Lighting::Sun& sun = Lighting::kInside;
            constexpr float kMain = 0.94f;  // as in Look::put_sunlight
            net.shine(shining.patches, part, [&](const LightNet::Place& place) {
                constexpr float kOnWalls = 0.55f;  // as in kReliefFull
                const float broad = 1 - kMain + kMain * how->sunlight.broad(place.x, place.y), much = facing(place, sun.from[0], sun.from[1], sun.from[2]) + (place.side == LightNet::kSouthern ? sun.back : 0);
                const float falls = much * (place.side == LightNet::kTop ? broad : 1 - kOnWalls + kOnWalls * broad);
                return Colour{falls, falls, falls};
            });
        } else if (light.kind == Light::kSun || light.kind == Light::kMorning) {
            const Sunlight& falls = how->sunlight;
            const float long_way = std::sqrt(falls.across * falls.across + falls.down * falls.down + 1);
            net.shine(shining.patches, part, [&](const LightNet::Place& place) {
                float much = 0;
                constexpr float kAside = 2;
                for (int i = 0; i < 4; i++) {
                    const float one = i % 2 ? kAside : -kAside, other = i / 2 ? kAside : -kAside;
                    const bool is_top = place.side == LightNet::kTop, is_along = place.side == LightNet::kEastern || place.side == LightNet::kWestern;
                    much += falls.through(place.x + (is_along ? 0 : one), place.y + (is_top ? other : is_along ? one : 0), place.z + (is_top ? 0 : other)) / 4;
                }
                if (much <= 0) return Colour{};
                constexpr float kUp = 40;
                if (!net.sees({place.x - falls.across * kUp, place.y - falls.down * kUp, place.z + kUp, LightNet::kTop}, place, true)) return Colour{};
                constexpr float kUpright = 0.55f;  // as in light_up (shaders.h)
                if (place.side != LightNet::kTop) much *= std::min(facing(place, -falls.across / long_way, -falls.down / long_way, 0) * long_way, kUpright);
                return Colour{much, much, much};
            });
        } else {
            net.shine(shining.patches, part, [&](const LightNet::Place& place) {
                const float across = light.x - place.x, down = light.y - place.y, up = light.z - place.z, far = std::max(std::sqrt(across * across + down * down + up * up), 1.0f);
                const float fades = 1 - far * far / (light.reach * light.reach);
                if (fades <= 0) return Colour{};
                const float faces = kWays[place.side][0] * across + kWays[place.side][1] * down + kWays[place.side][2] * up;
                if (faces <= 0 || (!light.is_broad && !net.sees({light.x, light.y, light.z, LightNet::kTop}, place, false))) return Colour{};
                const float much = fades * fades * (faces / far * 0.8f + 0.2f);
                return Colour{much, much, much};
            });
        }
    } else if (shining.stage == 2) {
        net.shine_again(shining.patches, part, shining.first);
    } else {
        net.gather(shining.patches, part, shining.values);
    }
    shining.row = part.bottom;
    if (shining.row < shining.part.bottom) return false;
    shining.row = shining.part.top;
    if (shining.stage % 2) net.spread(shining.values);
    if (shining.stage == 1) {
        shining.first = shining.values;
        std::fill(shining.patches.begin(), shining.patches.end(), Colour{});
    }
    return ++shining.stage > (light.kind == Light::kLamp ? 1 : 3);
}

// Only the part of the room where there is any.
ReturnedLight::Share ReturnedLight::pack(const LightNet& net, Shining& shining) {
    Share share;
    share.light = shining.light;
    for (size_t i = 0; i < shining.values.size(); i += 3) {
        float* const value = &shining.values[i];
        const Colour colour = calm({value[0], value[1], value[2]});
        value[0] = colour.red, value[1] = colour.green, value[2] = colour.blue;
    }
    share.mean = net.mean(shining.values);
    LightNet::Part& part = share.part;
    part = {net.columns(), net.rows(), 0, 0};
    for (int row = 0; row < net.rows(); row++) {
        for (int column = 0; column < net.columns(); column++) {
            const float* const values = &shining.values[net.at(column, row) * LightNet::kValues];
            if (std::none_of(values, values + LightNet::kValues, [](float value) { return value > kUnseen; })) continue;
            part = {std::min(part.left, column), std::min(part.top, row), std::max(part.right, column + 1), std::max(part.bottom, row + 1)};
        }
    }
    if (part.right <= part.left) return share;
    const int columns = part.right - part.left;
    share.values.resize(static_cast<size_t>((part.bottom - part.top) * columns * LightNet::kValues));
    uint16_t* to = share.values.data();
    for (int row = part.top; row < part.bottom; row++) {
        const float* const from = &shining.values[net.at(part.left, row) * LightNet::kValues];
        for (int value = 0; value < LightNet::kValues; value++) {
            for (int i = 0; i < columns; i++) *to++ = static_cast<uint16_t>(std::min(from[i * LightNet::kValues + value] * kOne + 0.5f, 65535.0f));
        }
    }
    share.most = static_cast<float>(*std::max_element(share.values.begin(), share.values.end())) / kOne;
    return share;
}

// --- What a picture gets of it ---------------------------------------------------------------------------------------

ReturnedLight::Share* ReturnedLight::find_share(std::vector<Share>& shares, const Light& light) {
    Share* nearest = nullptr;
    const auto differs = [&](const Share& share) { return std::fabs(share.light.reach - light.reach); };
    for (Share& share : shares) {
        if (share.light.is_at(light) && (!nearest || differs(share) < differs(*nearest))) nearest = &share;
    }
    return nearest;
}

// The lamps of the room itself are known from the beginning. What else is lit there and stands still is worked out in front of the player, one after the other.
void ReturnedLight::follow_lamps(Kept& kept, const RoomModel& room, const Lighting& lighting) {
    constexpr int kOnce = 160;  // cells
    for (const Lamps::Known& one : lighting.lamps().all()) {
        if (kept.shines) break;
        const Light light = light_of(one.lamp);
        if (!is_lit(one.lamp) || rooms_.room_at(light.x, light.y) != &room) continue;
        if (const Share* const share = find_share(kept.shares, light); share && share->light.is_like(light)) continue;
        kept.shining = Shining(light, *kept.net);
        kept.shines = true;
    }
    if (!kept.shines || !go_on(*kept.net, kept.shining, nullptr, nullptr, kOnce)) return;
    kept.shines = false;
    Share share = pack(*kept.net, kept.shining);
    // A lamp that reaches further now goes over from its old one, which is dark after some pictures.
    const Share* const before = find_share(kept.shares, share.light);
    share.there = before ? before->there : 0;
    const auto is_done = [&](const Share& one) { return one.light.kind == Light::kLamp && highest(one.much) * one.most < kUnseen && (one.light.is_at(share.light) || kept.shares.size() >= kMostLights); };
    if (const auto done = std::find_if(kept.shares.begin(), kept.shares.end(), is_done); done != kept.shares.end()) kept.shares.erase(done);
    if (kept.shares.size() < kMostLights) kept.shares.push_back(std::move(share));
    kept.shining = {};
    version_++;
}

// How much there is of every share, and of how much of the light from everywhere they take the place. Gives how much any place can have changed since all of them
// were added up.
float ReturnedLight::weigh(Kept& kept, const Lighting::Room& light, const Lighting& lighting, int passed) const {
    const float pace = kPace * static_cast<float>(passed), open = light.open, follows = kept.is_new ? 1 : eased(kFollows, passed);
    kept.there = kept.is_new ? 1 : std::min(kept.there + pace, 1.0f);
    for (Share& share : kept.shares) share.lit = {};
    for (const Lamps::Known& one : lighting.lamps().all()) {
        Share* const share = is_lit(one.lamp) ? find_share(kept.shares, light_of(one.lamp)) : nullptr;
        if (share) share->lit = share->lit + one.lamp.colour * (kInTheDark + ((one.lamp.broad ? kStrength : kOfFires) - kInTheDark) * open);
    }
    Colour mean;
    for (Share& share : kept.shares) {
        Colour much;
        const Light& from = share.light;
        if (from.kind == Light::kKey) much = light.mood.key * kStrength;
        else if (from.kind == Light::kSun || from.kind == Light::kMorning) much = light.sun * (light.east == (from.kind == Light::kMorning) ? kOfSun : 0);
        else if (from.kind == Light::kOwn) much = {1, 1, 1};
        else {
            much = share.lit * kOnceMore;
            if (highest(much) > 0) share.there = kept.is_new ? 1 : std::min(share.there + pace, 1.0f);
        }
        share.much = share.much + (much * (share.there * kept.there) - share.much) * follows;
        mean = mean + times(share.mean, share.much);
    }
    // It takes the place of as much, and at most of that part of the light from everywhere. A floor does not have all of that. Its share is measured in the pictures of
    // all rooms.
    constexpr float kMostTaken = 0.72f, kEyes = 0.15f;
    const float has = 0.35f + 0.65f * light.mood.corner;
    const Colour& around = light.mood.ambient;
    const auto fits = [&](float part, float all) { return part > 0 ? std::min(kMostTaken * has * all / part, 1.0f) : 1.0f; };
    const float strength = 1 + (std::min({fits(mean.red, around.red), fits(mean.green, around.green), fits(mean.blue, around.blue)}) - 1) * open;
    const float goes = kept.is_new ? 1 : eased(kEyes, passed);
    kept.strength += (strength - kept.strength) * goes;
    kept.taken = kept.taken + (mean * (kept.strength * open / has) - kept.taken) * goes;
    kept.mean = mean;
    kept.open = open;
    kept.is_new = false;
    float change = std::fabs(open - kept.shown_open) * highest(mean);
    for (const Share& share : kept.shares) {
        const Colour now = share.much * kept.strength, &shown = share.shown;
        change += share.most * std::max({std::fabs(now.red - shown.red), std::fabs(now.green - shown.green), std::fabs(now.blue - shown.blue)});
    }
    return change;
}

void ReturnedLight::begin(const Lighting& lighting, const Rectangle& seen, int passed) {
    constexpr float kLeast = 1 / 127.5f;  // a step of what the texture tells apart
    if (!is_on_) return;
    column_ = static_cast<int>(std::floor(seen.left / kTile)) - 1;
    row_ = static_cast<int>(std::floor(seen.top / kTile)) - 1;
    is_empty_ = true;
    now_.assign({column_, row_});
    const auto each = [&](auto&& work) {
        rooms_.each([&](const RoomModel& room) {
            const Lighting::Room& light = lighting.room(room.index);
            if (light.index < 0 || !can_have(room)) return;
            Kept& kept = look_at(room);
            if (kept.net) work(kept, room, light);
            else kept.is_new = false;
        });
    };
    float change = 0;  // of any place
    each([&](Kept& kept, const RoomModel& room, const Lighting::Room& light) {
        follow_lamps(kept, room, lighting);
        change += weigh(kept, light, lighting, passed);
        now_.insert(now_.end(), {kept.floor, kept.index});
        is_empty_ = false;
    });
    if (is_empty_ || (change < kLeast && now_ == shown_ && version_ == shown_version_)) return;
    shown_ = now_;
    shown_version_ = version_;
    std::fill(sum_.begin(), sum_.end(), 0.0f);
    each([&](Kept& kept, const RoomModel&, const Lighting::Room&) { add_up(kept); });
    fill();
}

void ReturnedLight::add(const Share& share, const LightNet::Part& seen) {
    const Colour all = share.shown * (1 / kOne);
    const float factors[] = {all.red, all.green, all.blue};
    const int columns = share.part.right - share.part.left, stride = seen.right - seen.left;
    const int left = std::max(share.part.left, seen.left), many = std::min(share.part.right, seen.right) - left;
    if (highest(all) * kOne * share.most < kUnseen || many <= 0) return;
    for (int row = std::max(share.part.top, seen.top); row < std::min(share.part.bottom, seen.bottom); row++) {
        for (int value = 0; value < LightNet::kValues; value++) {
            const uint16_t* const from = &share.values[static_cast<size_t>(((row - share.part.top) * LightNet::kValues + value) * columns + left - share.part.left)];
            float* const to = &cells_[static_cast<size_t>(((row - seen.top) * LightNet::kValues + value) * stride + left - seen.left)];
            const float factor = factors[value % 3];
            for (int i = 0; i < many; i++) to[i] += static_cast<float>(from[i]) * factor;
        }
    }
}

// First in the cells of its net. In the picture there is a place for each tile, which has it from the cells around it if these are larger.
void ReturnedLight::add_up(Kept& kept) {
    for (Share& share : kept.shares) share.shown = share.much * kept.strength;
    kept.shown_open = kept.open;
    const LightNet& net = *kept.net;
    const int tiles = net.tiles(), more = tiles - 1;
    const int first_column = static_cast<int>(std::floor(net.x() / kTile)) - column_, first_row = static_cast<int>(std::floor(net.y() / kTile)) - row_;
    const int left = std::max(first_column, 0), right = std::min(first_column + net.columns() * tiles, columns_);
    const int top = std::max(first_row, 0), bottom = std::min(first_row + net.rows() * tiles, rows_);
    if (left >= right || top >= bottom) return;
    const LightNet::Part seen = {std::max((left - first_column) / tiles - more, 0), std::max((top - first_row) / tiles - more, 0),
                                 std::min((right - 1 - first_column) / tiles + 1 + more, net.columns()), std::min((bottom - 1 - first_row) / tiles + 1 + more, net.rows())};
    const int stride = seen.right - seen.left;
    cells_.assign(static_cast<size_t>((seen.bottom - seen.top) * stride * LightNet::kValues), 0);
    const auto line = [&](int row, int value) { return &cells_[static_cast<size_t>(((row - seen.top) * LightNet::kValues + value) * stride)]; };
    const auto add_all = [&](bool own) {
        for (const Share& share : kept.shares) {
            if ((share.light.kind == Light::kOwn) == own) add(share, seen);
        }
    };
    add_all(false);
    const float keeps = 1 - kEverywhere * kept.open;
    const Colour everywhere = kept.mean * (kept.strength * kEverywhere * kept.open);
    const float rest[] = {everywhere.red, everywhere.green, everywhere.blue};
    for (int row = seen.top; row < seen.bottom; row++) {
        // Right beside a patch of sun it must not get brighter than that. Only lava is that bright.
        for (int face = 0; face < LightNet::kFaces; face++) {
            constexpr float kLimit = 1.2f;
            float *const red = line(row, face * 3), *const green = red + stride, *const blue = green + stride;
            for (int i = 0; i < stride; i++) {
                const float most = std::max({red[i], green[i], blue[i]}) / kLimit;
                if (most < 0.4f) continue;
                const float much = 1 / std::sqrt(std::sqrt(1 + most * most * most * most));
                red[i] *= much, green[i] *= much, blue[i] *= much;
            }
        }
    }
    add_all(true);
    for (int row = seen.top; row < seen.bottom; row++) {
        for (int channel = 0; channel < 3; channel++) {
            float* const level = line(row, channel);
            for (int i = 0; i < stride; i++) level[i] = level[i] * keeps + rest[channel];
        }
    }
    float* const between = between_.data();
    constexpr float kNear = 0.75f, kFar = 1 - kNear;  // the middle of a tile lies a quarter of such a cell away from that of its cell
    for (int row = top; row < bottom; row++) {
        const int place = row - first_row, cell = place / tiles, other = std::clamp(place % 2 ? cell + more : cell - more, 0, net.rows() - 1);
        for (int value = 0; value < LightNet::kValues; value++) {
            const float *const one = line(cell, value), *const two = line(other, value);
            float* const to = &sum_[static_cast<size_t>((row * LightNet::kValues + value) * columns_)];
            if (tiles == 1) {
                std::copy_n(one + (left - first_column - seen.left), right - left, to + left);
                continue;
            }
            for (int i = 0; i < stride; i++) between[i] = one[i] * kNear + two[i] * kFar;
            for (int column = left; column < right; column++) {
                const int across = column - first_column, near = across / 2, beside = std::clamp(across % 2 ? near + 1 : near - 1, 0, net.columns() - 1);
                to[column] = between[near - seen.left] * kNear + between[beside - seen.left] * kFar;
            }
        }
    }
}

void ReturnedLight::fill() {
    const auto byte_of = [](float value) { return static_cast<int>(std::min(value * 127.5f + 0.5f, 255.0f)); };
    for (int row = 0; row < rows_; row++) {
        for (int face = 0; face < LightNet::kFaces; face++) {
            const float *const red = &sum_[static_cast<size_t>((row * LightNet::kValues + face * 3) * columns_)], *const green = red + columns_, *const blue = green + columns_;
            uint32_t* const to = &pixels_[static_cast<size_t>((row * LightNet::kFaces + face) * columns_)];
            for (int i = 0; i < columns_; i++) to[i] = static_cast<uint32_t>(byte_of(red[i]) | byte_of(green[i]) << 8 | byte_of(blue[i]) << 16) | 0xff000000;
        }
    }
    turn_ = (turn_ + 1) % kInTurn;
    graphics_.fill_texture(textures_[turn_], 0, rows_, pixels_.data());
}

void ReturnedLight::show(LightNet::Face face, const Rectangle& seen, const Rectangle& to) const {
    if (is_empty_) {
        const float u = graphics_.plain().u, v = graphics_.plain().v;
        Vertex* const corner = graphics_.quads(1, graphics_.plain().texture);
        constexpr uint32_t kNothing = 0xff000000;
        corner[0] = {to.left, to.top, kNothing, u, v};
        corner[1] = {to.right, to.top, kNothing, u, v};
        corner[2] = {to.right, to.bottom, kNothing, u, v};
        corner[3] = {to.left, to.bottom, kNothing, u, v};
        return;
    }
    const auto across = [&](float x) { return (static_cast<float>(face * columns_ - column_) + x / kTile) / static_cast<float>(LightNet::kFaces * columns_); };
    const auto down = [&](float y) { return (y / kTile - static_cast<float>(row_)) / static_cast<float>(rows_); };
    put_part(graphics_, textures_[turn_], to, {across(seen.left), down(seen.top), across(seen.right), down(seen.bottom)});
}

ReturnedLight::Taken ReturnedLight::taken(int index) const {
    const Kept* const kept = is_on_ ? find(rooms_.floor(), index) : nullptr;
    return kept && kept->net ? Taken{kept->taken, kept->there, kept->burns} : Taken{};
}

// Between the four nearest cells
ReturnedLight::Faces ReturnedLight::at(double x, double y) const {
    Faces all{};
    if (is_empty_) return all;
    const float across = std::clamp(static_cast<float>(x) / kTile - static_cast<float>(column_) - 0.5f, 0.0f, static_cast<float>(columns_) - 1.001f);
    const float down = std::clamp(static_cast<float>(y) / kTile - static_cast<float>(row_) - 0.5f, 0.0f, static_cast<float>(rows_) - 1.001f);
    const int column = static_cast<int>(across), row = static_cast<int>(down);
    const float right = across - static_cast<float>(column), below = down - static_cast<float>(row);
    for (int i = 0; i < 4; i++) {
        const float part = (i % 2 ? right : 1 - right) * (i / 2 ? below : 1 - below);
        const float* from = &sum_[static_cast<size_t>((row + i / 2) * LightNet::kValues * columns_ + column + i % 2)];
        for (Colour& face : all) {
            face = face + Colour{from[0], from[columns_], from[2 * columns_]} * part;
            from += 3 * columns_;
        }
    }
    return all;
}

void ReturnedLight::put(double x, double y) const {
    const Faces all = at(x, y);
    float values[LightNet::kValues];
    for (size_t i = 0; i < all.size(); i++) values[i * 3] = all[i].red, values[i * 3 + 1] = all[i].green, values[i * 3 + 2] = all[i].blue;
    beyond::put(graphics_, "Returned", values);
}

void ReturnedLight::put_none() const {
    constexpr float kNothing[LightNet::kValues] = {};
    beyond::put(graphics_, "Returned", kNothing);
}

}  // namespace beyond
