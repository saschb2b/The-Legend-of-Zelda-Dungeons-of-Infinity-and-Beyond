#include "view/skins.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <utility>

#include "view/chance.h"
#include "view/ground_painter.h"
#include "view/skin_hands.h"
#include "view/skin_texture.h"

namespace beyond {

namespace {

constexpr int kMostCells = 6000;            // in the store
constexpr int kBlock = 4;                   // pixels across and down that have a number of their own
constexpr size_t kCover = SkinPages::Covers::kPixels;

// How long things take on a PC, in thousandths of a millisecond (spare_time.h)
constexpr float kLooks = 0.15f;             // at one tile of a room and all maps, whether anything has changed there,
constexpr float kFinds = 8, kPaints = 5.5f;   // at the drawing of a cell, and what is painted for every texel in one pixel of it
constexpr float kLaysOver = 5;              // and to lay the skin of the ground over a tile
constexpr int kRowsAtOnce = 4;              // of tiles whose cells are found in one portion

Rectangle common(const Rectangle& one, const Rectangle& other) {
    return {std::max(one.left, other.left), std::max(one.top, other.top), std::min(one.right, other.right), std::min(one.bottom, other.bottom)};
}

Rectangle all_of(const RoomModel& room) {
    const float left = static_cast<float>(room.left), top = static_cast<float>(room.top);
    return {left, top, left + static_cast<float>(room.place.columns * kTile), top + static_cast<float>(room.place.rows * kTile)};
}

float size_of(const Rectangle& part) { return std::max(part.right - part.left, 0.0f) * std::max(part.bottom - part.top, 0.0f); }

uint64_t mixed(uint64_t sum, uint64_t number) {
    sum = (sum ^ number) * 0x9E3779B97F4A7C15u;
    return sum ^ sum >> 29;
}

}  // namespace

const Skins::TimedStep Skins::kReads[] = {
    {kSum, 0.05f}, {RoomPicture::kLay, 0.15f}, {RoomPicture::kLookAt, 0.16f}, {RoomPicture::kFindLines, 0.12f}, {RoomPicture::kTakeLines, 0.25f},
    {RoomPicture::kFindSeams, 0.12f}, {RoomPicture::kFindTones, 0.35f}, {kCovers, 0.25f}, {kCells, 0.35f},
};
const int Skins::kSteps = static_cast<int>(std::size(kReads));

void Skins::open(int fine, bool is_small) {
    close();
    store_.open(fine, is_small);
    const int side = store_.painter()->side();
    const uint32_t* const texels = store_.texels(SkinStore::kSquares);
    squares_ = add_skin(graphics_, side, side, {texels, texels + side * side}, is_small);
    changes_ = models_ = 0;
}

void Skins::close() {
    take(nullptr);
    for (const std::unique_ptr<Skin>& skin : skins_) skin->pages.remove(graphics_);
    skins_.clear();
    if (squares_) graphics_.remove_texture(squares_);
    squares_ = 0;
    store_.close();
}

// --- Which room ------------------------------------------------------------------------------------------------------

Skins::Skin* Skins::skin_of(const RoomModel& room) const {
    const auto found = std::find_if(skins_.begin(), skins_.end(), [&](const std::unique_ptr<Skin>& skin) { return skin->floor == room.floor && skin->index == room.index; });
    return found == skins_.end() ? nullptr : found->get();
}

uint64_t Skins::tiles_of(const RoomModel& room, uint32_t& maps) const {
    uint64_t sum = 1;
    maps = 0;
    for (int map = 0; map < RoomTiles::kMaps; map++) {
        const TileMap* const tiles = rooms_.tile_map(map);
        if (!tiles) continue;
        const uint64_t before = sum;
        for (int row = 0; row < room.place.rows; row++) {
            const int line = room.place.row + row, first = std::max(room.place.column, 0), last = std::min(room.place.column + room.place.columns, tiles->columns());
            if (line < 0 || line >= tiles->rows()) continue;
            const uint32_t* const from = &tiles->tiles()[static_cast<size_t>(line) * static_cast<size_t>(tiles->columns())];
            for (int column = first; column < last; column++) {
                if (from[column]) sum = mixed(sum, static_cast<uint64_t>(from[column]) << 32 | static_cast<uint32_t>(map << 20 | row << 10 | (column - first)));
            }
        }
        if (sum != before) maps |= 1u << map;
    }
    return sum;
}

uint32_t Skins::number_of(const RoomModel& room) const {
    const Skin* const skin = skin_of(room);
    return skin ? skin->number : 0;
}

uint32_t Skins::places_of(const RoomModel& room) const {
    const Skin* const skin = skin_of(room);
    uint32_t places = 0;
    for (const Atlas::Place place : {Atlas::kLower, Atlas::kUpper, Atlas::kHigher, Atlas::kRoof, Atlas::kScenery, Atlas::kOverhead}) {
        const bool has_ground = (place == Atlas::kLower || place == Atlas::kUpper) && room.ground[place == Atlas::kUpper].has_skin();
        if (has_ground || !skin || skin->maps & RoomPicture::maps_of(place) || skin->pages.has(place)) places |= 1u << place;
    }
    return places;
}

void Skins::remove(Skin& skin) {
    if (work_.skin == &skin) take(nullptr);
    skin.pages.remove(graphics_);
}

void Skins::let_go(const RoomModel& room) {
    Skin* const skin = skin_of(room);
    if (!skin) return;
    remove(*skin);
    skins_.erase(std::find_if(skins_.begin(), skins_.end(), [&](const std::unique_ptr<Skin>& one) { return one.get() == skin; }));
}

void Skins::look_at_rooms() {
    if (!store_.painter() || rooms_.pictures().empty() || (rooms_.changes() == changes_ && rooms_.version() == models_)) return;
    changes_ = rooms_.changes();
    models_ = rooms_.version();
    const auto is_gone = [&](const std::unique_ptr<Skin>& skin) {
        if (rooms_.has(skin->floor, skin->index)) return false;
        remove(*skin);
        return true;
    };
    skins_.erase(std::remove_if(skins_.begin(), skins_.end(), is_gone), skins_.end());
    rooms_.each_model([&](const RoomModel& room) { look_at(room); });
}

// Its skin. That is one to be made if the room has none yet, or other tiles than when somebody last looked.
Skins::Skin& Skins::look_at(const RoomModel& room) {
    Skin* skin = skin_of(room);
    if (!skin) {
        skin = skins_.emplace_back(std::make_unique<Skin>()).get();
        skin->floor = room.floor;
        skin->index = room.index;
    } else if (skin->serial == room.serial && skin->looked == rooms_.changes()) {
        return *skin;
    }
    skin->looked = rooms_.changes();
    const uint64_t tiles = tiles_of(room, skin->maps);
    if (skin->serial == room.serial && skin->tiles == tiles) return *skin;
    skin->serial = room.serial;
    skin->tiles = tiles;
    skin->stage = Skin::kUnread;
    skin->is_right = false;
    if (work_.skin == skin) take(nullptr);
    return *skin;
}

Skins::Need Skins::need_of(const RoomModel& room, bool is_near) const {
    if (!store_.painter() || rooms_.pictures().empty() || room.work) return Need::kNothing;
    const Skin* const skin = skin_of(room);
    if (!skin || skin->serial != room.serial || !skin->is_right) return Need::kSkin;
    return skin->stage == Skin::kDone || (skin->is_forgotten && !is_near) ? Need::kNothing : Need::kBetter;
}

size_t Skins::bytes_of(const RoomModel& room) const {
    const Skin* const skin = skin_of(room);
    if (!skin) return 0;
    size_t bytes = skin->pages.bytes();
    for (const Reading& reading : skin->readings) bytes += reading.cells.size() * sizeof(int) + (reading.colours.pictures.size() + reading.tones.pictures.size()) * sizeof(uint32_t);
    return bytes;
}

// Whether what one sees of a room has no skin yet, for the most part, and is small enough to be worth a start of its own. That is so when a room
// comes into the picture, and once more when the camera jumps.
bool Skins::needs_part(const RoomModel& room, const Skin& skin, const Rectangle& seen) const {
    constexpr float kLarge = 0.65f, kEnough = 0.5f;  // of the room, and of what one sees
    if (skin.stage != Skin::kUnread || skin.is_whole || room.present <= 0) return false;
    const Rectangle all = all_of(room), part = common(all, seen);
    const Rectangle& there = &skin == work_.skin && work_.is_seen ? work_.seen : skin.shown;
    return size_of(part) > 0 && size_of(part) < size_of(all) * kLarge && size_of(common(part, there)) < size_of(part) * kEnough;
}

// Puts away what was begun for another one.
void Skins::take(Skin* skin) {
    work_.pages.remove(graphics_);
    work_ = {};
    work_.skin = skin;
}

// All cells but those of the first rooms, and what the pictures of the others showed. A skin that is there stays as it is.
void Skins::forget() {
    constexpr size_t kKept = kMostCells / 4 * 3;
    std::vector<bool> stays(static_cast<size_t>(store_.count()));
    std::vector<const Skin*> kept;
    size_t count = 0;
    for (const int index : order_) {
        const auto found = std::find_if(skins_.begin(), skins_.end(), [&](const std::unique_ptr<Skin>& skin) { return skin->floor == rooms_.floor() && skin->index == index; });
        if (found == skins_.end()) continue;
        std::vector<size_t> more;
        for (const Reading& reading : (*found)->readings) {
            for (const int cell : reading.cells) {
                if (cell == kNothing || stays[static_cast<size_t>(cell)]) continue;
                stays[static_cast<size_t>(cell)] = true;
                more.push_back(static_cast<size_t>(cell));
            }
        }
        if (count + more.size() > kKept) {
            for (const size_t cell : more) stays[cell] = false;
            break;
        }
        count += more.size();
        kept.push_back(found->get());
    }
    const std::vector<int> numbers = store_.keep(stays);
    for (const std::unique_ptr<Skin>& skin : skins_) {
        const bool is_kept = std::find(kept.begin(), kept.end(), skin.get()) != kept.end();
        for (Reading& reading : skin->readings) {
            if (!is_kept) reading = {};
            for (int& cell : reading.cells) cell = cell == kNothing ? kNothing : numbers[static_cast<size_t>(cell)];
        }
        if (is_kept) continue;
        skin->is_forgotten = true;
        if (skin->stage == Skin::kUnpainted) skin->stage = Skin::kUnread;
    }
}

float Skins::work_on(const RoomModel& room, const Rectangle& seen, float time) {
    float left = time;
    if (skin_of(room) != work_.skin || !work_.skin) left -= kLooks * static_cast<float>(room.place.columns * room.place.rows);
    Skin& skin = look_at(room);
    const bool is_part = needs_part(room, skin, seen);
    if (&skin != work_.skin || is_part) {
        take(&skin);
        if (skin.is_forgotten) skin.stage = Skin::kUnread;
        if (skin.stage == Skin::kUnread && store_.count() > kMostCells) forget();
        work_.is_seen = is_part;
        work_.seen = seen;
    }
    do {
        left -= go_on(room, left);
    } while (work_.skin && next_takes(room) <= left);
    return time - left;
}

bool Skins::prepare(const Rectangle& seen) {
    constexpr float kPortion = 500;
    look_at_rooms();
    const RoomModel* next = nullptr;
    rooms_.each_model([&](const RoomModel& room) {
        if (need_of(room) < (next ? need_of(*next) : Need::kNothing)) next = &room;
    });
    if (next) work_on(*next, seen, kPortion);
    return next != nullptr;
}

float Skins::next_takes(const RoomModel& room) const {
    // At first somebody has to look at it.
    if (!work_.skin || work_.skin != skin_of(room)) return kLooks * static_cast<float>(room.place.columns * room.place.rows);
    if (work_.part < kParts && work_.skin->stage == Skin::kUnread) {
        const TimedStep& step = kReads[work_.step];
        const RoomPicture::Side side = step.step == kSum || step.step == RoomPicture::kLay ? side_of(room) : picture_.side();
        if (step.step != kCells) return step.time * static_cast<float>(side.columns * side.rows);
        const float each = step.time + (has_ground(room, work_.part) ? kLaysOver : 0);
        return each * static_cast<float>(side.columns * std::min(side.rows - work_.row, kRowsAtOnce));
    }
    const int fine = store_.painter()->fine();
    return work_.painted < work_.cells.size() ? kFinds + kPaints * static_cast<float>(fine * fine) : work_.pages.takes(room, store_);
}

// One step, and how much of this time that takes
float Skins::go_on(const RoomModel& room, float time) {
    Skin& skin = *work_.skin;
    const float takes = next_takes(room);
    const Reading (&readings)[kParts] = work_.is_seen ? work_.readings : skin.readings;
    if (work_.part < kParts && skin.stage == Skin::kUnread) {
        read(room);
    } else if (work_.cells.empty()) {
        // What it needs, each of them once
        std::vector<bool> known(static_cast<size_t>(store_.count()));
        for (const Reading& reading : readings) {
            for (const int cell : reading.cells) {
                if (cell == kNothing || known[static_cast<size_t>(cell)]) continue;
                known[static_cast<size_t>(cell)] = true;
                work_.cells.push_back(cell);
            }
        }
        if (work_.cells.empty()) work_.cells.push_back(SkinStore::kSquares);
    } else if (work_.painted < work_.cells.size()) {
        return paint(time);
    } else if (!work_.pages.make(graphics_, room, readings, store_)) {
        finish();
    }
    return takes;
}

// In the first round only one cell of each drawing. What is there already takes no time.
float Skins::paint(float time) {
    const bool is_first = !work_.skin->is_right;
    const int fine = store_.painter()->fine();
    const float each = kFinds + kPaints * static_cast<float>(fine * fine);
    float takes = 0;
    for (; work_.painted < work_.cells.size(); work_.painted++) {
        const int cell = work_.cells[work_.painted];
        if (is_first ? store_.has_drawing(cell) : store_.is_painted(cell)) continue;
        if (takes > 0 && takes + each > time) break;
        store_.paint(cell);
        takes += each;
    }
    return takes;
}

void Skins::finish() {
    Skin& skin = *work_.skin;
    std::swap(skin.pages, work_.pages);
    skin.number = ++count_;
    skin.shown = work_.seen;
    if (!work_.is_seen) {
        const bool has_all = std::all_of(work_.cells.begin(), work_.cells.end(), [&](int cell) { return store_.is_painted(cell); });
        skin.stage = has_all ? Skin::kDone : Skin::kAlike;
        skin.is_whole = skin.is_right = true;
    }
    take(nullptr);
}

// --- What it shows ---------------------------------------------------------------------------------------------------

// The tiles of the part in hand that are read
RoomPicture::Side Skins::side_of(const RoomModel& room) const {
    return work_.is_seen ? RoomPicture::side_in(room, work_.part, work_.seen) : RoomPicture::side_of(room, work_.part);
}

// One step of the part in hand. What shows the same as before is not read again.
void Skins::read(const RoomModel& room) {
    Skin& skin = *work_.skin;
    Reading& reading = work_.is_seen ? work_.readings[work_.part] : skin.readings[work_.part];
    const bool has_more = read_step(room, kReads[work_.step].step, reading);
    if (work_.row > 0 || (has_more && ++work_.step < kSteps)) return;
    reading.sum = work_.sum;
    work_.step = 0;
    if (++work_.part < kParts || work_.is_seen) return;
    skin.stage = Skin::kUnpainted;
    skin.is_forgotten = false;
}

// False if there is nothing more to do for this part.
bool Skins::read_step(const RoomModel& room, int step, Reading& reading) {
    const int part = work_.part;
    const RoomPicture::Side side = RoomPicture::side_of(room, part);
    switch (step) {
        case kSum:
            if (work_.is_seen) return true;
            work_.sum = RoomPicture::sum_of(rooms_, room, part);
            return work_.sum != reading.sum;
        case RoomPicture::kLay:
            reading = {};
            if (side.columns == 0) return false;
            reading.cells.assign(static_cast<size_t>(side.columns * side.rows), kNothing);
            if (part == RoomPicture::kStones && room.stone_skin.width == side.columns * store_.painter()->side()) {
                take_cells(room.stone_skin, room.serial, reading.cells);
                return false;
            }
            return picture_.lay(rooms_, room, part, side_of(room));
        case kCovers:
            if (part < Atlas::kPlaces) find_covers(reading);
            return true;
        case kCells:
            find_cells(room, part, reading.cells);
            return true;
        default:
            picture_.go_on(step);
            return true;
    }
}

// Of a skin that is there already, all of them.
void Skins::take_cells(const Pixels& skin, int serial, std::vector<int>& cells) {
    const int side = store_.painter()->side(), columns = skin.width / side;
    for (size_t at = 0; at < cells.size(); at++) {
        const int column = static_cast<int>(at) % columns, row = static_cast<int>(at) / columns;
        uint32_t* to = nullptr;
        cells[at] = store_.find_painted(mixed(static_cast<uint64_t>(serial) << 32 | at, 1), to);
        for (int y = 0; to && y < side; y++) {
            const uint8_t* const from = &skin.rgba[static_cast<size_t>(((row * side + y) * skin.width + column * side) * 4)];
            std::memcpy(to + y * side, from, static_cast<size_t>(side) * sizeof(uint32_t));
        }
    }
}

// What moves stays as it is drawn.
void Skins::find_covers(Reading& reading) const {
    std::unordered_map<uint64_t, int> known;
    const RoomPicture::Side& side = picture_.side();
    const size_t stride = picture_.stride();
    for (int row = side.row; row < side.row + side.rows; row++) {
        for (int column = side.column; column < side.column + side.columns; column++) {
            if (picture_.moves(column, row)) continue;
            const size_t first = picture_.corner(column, row);
            uint32_t lines = 0, tones = 0;  // the maps that have any there
            for (size_t i = 0; i < kCover; i++) {
                const size_t place = first + i / kTile * stride + i % kTile;
                const uint32_t map = 1u << picture_.maps[place];
                if (picture_.lines[place]) lines |= map;
                if (picture_.tones[place] != OwnTones::kSame) tones |= map;
            }
            for (int map = 0; (lines | tones) >> map; map++) {
                uint32_t pixels[kCover];
                if (lines >> map & 1) {
                    uint64_t sum = 1;
                    for (size_t i = 0; i < kCover; i++) {
                        const size_t place = first + i / kTile * stride + i % kTile;
                        const uint32_t line = picture_.maps[place] == map ? picture_.lines[place] : 0;
                        pixels[i] = line == 0 ? 0 : picture_.colours[place];
                        sum = mixed(sum, pixels[i]);
                    }
                    const auto [found, is_new] = known.emplace(sum, static_cast<int>(known.size()));
                    if (is_new) reading.colours.pictures.insert(reading.colours.pictures.end(), pixels, pixels + kCover);
                    reading.colours.places.push_back({map, column, row, found->second});
                }
                if (tones >> map & 1) {
                    for (size_t i = 0; i < kCover; i++) {
                        const size_t place = first + i / kTile * stride + i % kTile;
                        pixels[i] = 0xff000000 | (picture_.maps[place] == map ? picture_.tones[place] : OwnTones::kSame) * 0x010101u;
                    }
                    reading.tones.places.push_back({map, column, row, static_cast<int>(reading.tones.pictures.size() / kCover)});
                    reading.tones.pictures.insert(reading.tones.pictures.end(), pixels, pixels + kCover);
                }
            }
        }
    }
}

// Whether a crack runs through a tile of a wall, and which one. `number` is that of the room, or below 0 where there are none.
uint8_t Skins::crack_at(int column, int row, int number) const {
    constexpr double kShare = 0.06;
    constexpr size_t kMostLines = 12;  // pixels. Where it has more, nobody would see it
    if (number < 0 || chance(column, row, 510 + number) >= kShare) return 0;
    const size_t first = picture_.corner(column, row), middle = first + (kTile / 2) * (picture_.stride() + 1);
    const uint8_t map = picture_.maps[middle], hand = picture_.hands[middle];
    if ((map != RoomTiles::kWalls && map != RoomTiles::kWallsLower) || (hand != Matter::kStone && hand != Matter::kWet && hand != Matter::kPlaster)) return 0;
    size_t lines = 0;
    for (size_t i = 0; i < kCover; i++) lines += picture_.lines[first + i / kTile * picture_.stride() + i % kTile] != 0;
    return lines > kMostLines ? uint8_t{0} : static_cast<uint8_t>(1 + static_cast<int>(chance(column, row, 710 + number) * SkinPainter::kCracks));
}

// Each pixel counts for four cells, so they share what it takes to know them again.
void Skins::sum_blocks() {
    const size_t stride = picture_.stride(), across = stride / kBlock, all = picture_.colours.size() / stride / kBlock * across;
    blocks_.resize(all);
    for (size_t at = 0; at < all; at++) {
        const size_t first = at / across * kBlock * stride + at % across * kBlock;
        uint64_t sum = 1, any = 0;
        for (size_t y = 0; y < kBlock; y++) {
            const size_t line = first + y * stride;
            uint64_t pixels[2];
            uint32_t hands, lines;
#if defined(__3DS__)
            const size_t ry = line / stride, rx = line % stride;
            std::memcpy(pixels, picture_.colours.row(ry) + rx, sizeof pixels);
            std::memcpy(&hands, picture_.hands.row(ry) + rx, sizeof hands);
            std::memcpy(&lines, picture_.lines.row(ry) + rx, sizeof lines);
#else
            std::memcpy(pixels, &picture_.colours[line], sizeof pixels);
            std::memcpy(&hands, &picture_.hands[line], sizeof hands);
            std::memcpy(&lines, &picture_.lines[line], sizeof lines);
#endif
            sum = mixed(mixed(mixed(sum, pixels[0]), pixels[1]), static_cast<uint64_t>(hands) << 32 | lines);
            any |= pixels[0] | pixels[1];
        }
        blocks_[at] = any ? sum | 1 : 0;
    }
}

// Whether that lies on the tiles of this part with a skin of its own.
bool Skins::has_ground(const RoomModel& room, int part) const {
    return (part == Atlas::kLower || part == Atlas::kUpper) && room.ground[part == Atlas::kUpper].skin.width == room.place.columns * store_.painter()->side();
}

// What a cell shows of the ground goes to `own_`, 0 where that is nothing. False if it is nothing at all.
bool Skins::take_ground(const RoomModel& room, int part, int column, int row) {
    const GroundModel& ground = room.ground[part == Atlas::kUpper];
    const int side = store_.painter()->side(), fine = store_.painter()->fine();
    if (!has_ground(room, part)) return false;
    own_.assign(static_cast<size_t>(side * side), 0);
    const size_t first = picture_.corner(column, row);
    const bool is_ground = store_.is_small() || ground.is_mostly[static_cast<size_t>(row * room.place.columns + column)] != 0;
    bool any = false;
    for (int at = 0; at < side * side; at++) {
        const int x = at % side, y = at / side;
        if (picture_.hands[first + static_cast<size_t>(y / fine) * picture_.stride() + static_cast<size_t>(x / fine)] != Hand::kGround) continue;
        uint32_t& to = own_[static_cast<size_t>(at)];
        to = ground.skin.texel(column * side + x, row * side + y);
        if (!is_ground) {
            // The matter of this tile is another one, which makes less of heights.
            const int high = std::clamp(static_cast<int>(static_cast<float>(static_cast<int>(to >> 16 & 255) - 128) * GroundPainter::kBump + 128.5f), 0, 255);
            to = (to & 0xff000000) | static_cast<uint32_t>(high) << 16 | 0x8080u;
        }
        any = true;
    }
    return any;
}

// Whether a tile shows nothing else. When a door opens, something may lie there that was not there before.
bool Skins::shows_ground(int column, int row) const {
#if defined(__3DS__)
    const size_t first = picture_.corner(column, row), stride = picture_.stride();
    const size_t base_y = first / stride, base_x = first % stride;
    for (size_t y = 0; y < kTile; y++) {
        const uint8_t* const line = picture_.hands.row(base_y + y) + base_x;
        if (std::any_of(line, line + kTile, [](uint8_t hand) { return hand != Hand::kGround; })) return false;
    }
    return true;
#else
    const auto first = picture_.hands.begin() + static_cast<ptrdiff_t>(picture_.corner(column, row));
    for (ptrdiff_t y = 0; y < kTile; y++) {
        const auto line = first + y * static_cast<ptrdiff_t>(picture_.stride());
        if (std::any_of(line, line + kTile, [](uint8_t hand) { return hand != Hand::kGround; })) return false;
    }
    return true;
#endif
}

// The number of each in the store, and what is missing there, for the next few rows
void Skins::find_cells(const RoomModel& room, int which, std::vector<int>& cells) {
    const int columns = RoomPicture::side_of(room, which).columns;
    const bool is_floor = which == Atlas::kLower || which == Atlas::kUpper;
    const std::vector<uint8_t>& whole = room.ground[which == Atlas::kUpper].is_whole;
    constexpr int kSide = SkinPainter::kSide, kAround = SkinPainter::kAround;
    static_assert(kAround == kBlock && kSide % kBlock == 0);
    const GroundForm::Land& land = room.relief.forms[1].land;
    const bool has_way = which == Atlas::kUpper && !land.empty();
    if (work_.row == 0) sum_blocks();
    const RoomPicture::Side& side = picture_.side();
    const size_t stride = picture_.stride();
    const int first_row = side.row + work_.row, last_row = std::min(first_row + kRowsAtOnce, side.row + side.rows);
    work_.row = last_row < side.row + side.rows ? last_row - side.row : 0;
    for (int row = first_row; row < last_row; row++) {
        for (int column = side.column; column < side.column + side.columns; column++) {
            if (which < Atlas::kPlaces && !room.shown.has(static_cast<Atlas::Place>(which), column, row)) continue;
            // The picture of a tile at the edge of a way shows the edge of a tile, and nobody sees that (Woodland::lay_way). Those around them show the grass
            // of others, and have their skin, too. Their own would end where that mud begins.
            const GroundForm::Land::Edge edge = has_way ? land.edge(column, row) : GroundForm::Land::Edge();
            if (edge.has_mud) continue;
            const int across = column + edge.lawn_x, down = row + edge.lawn_y;
            const bool is_there = across >= side.column && down >= side.row && across < side.column + side.columns && down < side.row + side.rows;
            const size_t first = picture_.corner(is_there ? across : column, is_there ? down : row) - kAround * stride - kAround, block = first / stride / kBlock * (stride / kBlock) + first % stride / kBlock;
            int& cell = cells[static_cast<size_t>(row * columns + column)];
            uint64_t sum = 1, any = 0;
            for (size_t i = 0; i < kSide / kBlock * (kSide / kBlock); i++) {
                const uint64_t part = blocks_[block + i / (kSide / kBlock) * (stride / kBlock) + i % (kSide / kBlock)];
                sum = mixed(sum, part);
                any |= part;
            }
            // Where there is nothing but ground its own skin is enough (draw).
            if (!any || (is_floor && !whole.empty() && whole[static_cast<size_t>(row * columns + column)] && shows_ground(column, row))) continue;
            if (picture_.moves(column, row)) {
                cell = SkinStore::kSquares;
                continue;
            }
            const uint8_t crack = crack_at(column, row, is_floor ? room.index : -1);
            // The ground looks different in every place.
            const bool is_on_ground = take_ground(room, which, column, row);
            if (is_on_ground) sum = mixed(sum, static_cast<uint64_t>(room.serial) << 32 | static_cast<uint32_t>(which << 28 | row << 14 | column));
            SkinPainter::Patch* patch = nullptr;
            const RoomPicture::Place place = picture_.place_of(column, row);
            cell = store_.find(mixed(sum, crack), place.column, place.row, patch);
            if (!patch) continue;
            for (int y = 0; y < kSide; y++) {
                const size_t line = first + static_cast<size_t>(y) * stride;
#if defined(__3DS__)
                const size_t ry = line / stride, rx = line % stride;
                std::memcpy(patch->colours + y * kSide, picture_.colours.row(ry) + rx, kSide * sizeof(uint32_t));
                std::memcpy(patch->hands + y * kSide, picture_.hands.row(ry) + rx, kSide);
                std::memcpy(patch->lines + y * kSide, picture_.lines.row(ry) + rx, kSide);
#else
                std::memcpy(patch->colours + y * kSide, &picture_.colours[line], kSide * sizeof(uint32_t));
                std::memcpy(patch->hands + y * kSide, &picture_.hands[line], kSide);
                std::memcpy(patch->lines + y * kSide, &picture_.lines[line], kSide);
#endif
            }
            patch->crack = crack;
            if (is_on_ground) store_.lay_over(cell, own_);
        }
    }
}

// --- Drawing ---------------------------------------------------------------------------------------------------------

void Skins::draw_over(Atlas::Place place, int map) const {
    rooms_.each([&](const RoomModel& room) {
        if (const Skin* const skin = skin_of(room)) skin->pages.draw_over(graphics_, place, map);
    });
}

void Skins::draw(Atlas::Place place, const Rectangle& seen) const {
    const uint32_t maps = RoomPicture::maps_of(place);
    rooms_.each([&](const RoomModel& room) {
        const Skin* const skin = skin_of(room);
        const Rectangle part = common(all_of(room), seen);
        if (size_of(part) <= 0) return;
        if (!skin) {
            leave(part);
        } else if (!skin->is_whole && skin->maps & maps) {
            // All around what has one
            const Rectangle has = size_of(common(part, skin->shown)) > 0 ? common(part, skin->shown) : Rectangle{part.left, part.bottom, part.right, part.bottom};
            for (const Rectangle& side : {Rectangle{part.left, part.top, part.right, has.top}, {part.left, has.bottom, part.right, part.bottom},
                                          {part.left, has.top, has.left, has.bottom}, {has.right, has.top, part.right, has.bottom}}) leave(side);
        }
        // What one walks on has its skin from the first picture on, and lies below all others.
        if (place == Atlas::kLower || place == Atlas::kUpper) {
            const GroundModel& ground = room.ground[place == Atlas::kUpper];
            if (ground.has_skin()) graphics_.draw_block(ground.tiles, ground.texture);
        }
        if (skin) skin->pages.draw(graphics_, place);
    });
}

bool Skins::draw(const RoomModel& room, RoomPicture::Part part) const {
    const Skin* const skin = skin_of(room);
    if (!skin || !skin->pages.has(part)) return false;
    skin->pages.draw(graphics_, part);
    return true;
}

void Skins::leave(const Rectangle& part) const {
    constexpr float kCell = kTile;
    const int columns = static_cast<int>(std::ceil((part.right - part.left) / kCell)), rows = static_cast<int>(std::ceil((part.bottom - part.top) / kCell));
    for (int row = 0; row < rows; row++) {
        if (columns <= 0) return;
        Vertex* corner = graphics_.quads(columns, squares_);
        for (int column = 0; column < columns; column++) {
            const float left = part.left + static_cast<float>(column) * kCell, top = part.top + static_cast<float>(row) * kCell;
            const float right = std::min(left + kCell, part.right), bottom = std::min(top + kCell, part.bottom), u = (right - left) / kCell, v = (bottom - top) / kCell;
            *corner++ = {left, top, 0xffffffff, 0, 0};
            *corner++ = {right, top, 0xffffffff, u, 0};
            *corner++ = {right, bottom, 0xffffffff, u, v};
            *corner++ = {left, bottom, 0xffffffff, 0, v};
        }
    }
}

}  // namespace beyond
