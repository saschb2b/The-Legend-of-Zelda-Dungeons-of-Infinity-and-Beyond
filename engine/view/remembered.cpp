#include "view/remembered.h"

#include <algorithm>
#include <cmath>

#include "view/structure.h"
#include "view/wall_soot.h"

namespace beyond {

namespace {

Paint paint_of(const Colour& colour) { return {colour.red, colour.green, colour.blue}; }

// A piece that looks like the floor would be taken for a crack in it, so it is a little brighter or, on a bright one, darker.
void stand_out(GroundMark& piece, const Pixels& picture) {
    constexpr int kNear = 5;
    constexpr float kLeast = 0.16f, kBright = 0.55f, kMost = 1.7f;
    const GroundArea area = GroundArea{static_cast<int>(piece.x) - kNear, static_cast<int>(piece.y) - kNear, static_cast<int>(piece.x) + kNear, static_cast<int>(piece.y) + kNear}.within(picture.width, picture.height);
    Paint floor;
    int count = 0;
    for (int y = area.top; y < area.bottom && !picture.rgba.empty(); y++) {
        for (int x = area.left; x < area.right; x++) {
            const uint8_t* const pixel = &picture.rgba[(static_cast<size_t>(y) * static_cast<size_t>(picture.width) + static_cast<size_t>(x)) * 4];
            if (pixel[3] == 255) continue;
            floor = {floor.red + static_cast<float>(pixel[0]) / 255, floor.green + static_cast<float>(pixel[1]) / 255, floor.blue + static_cast<float>(pixel[2]) / 255};
            count++;
        }
    }
    if (count == 0) return;
    const float part = 1 / static_cast<float>(count);
    floor = {floor.red * part, floor.green * part, floor.blue * part};
    const auto bright_of = [](const Paint& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; };
    // Another colour counts as well as another brightness.
    const float red = piece.colour.red - floor.red, green = piece.colour.green - floor.green, blue = piece.colour.blue - floor.blue;
    const float other = std::sqrt((red * red + green * green + blue * blue) / 3), own = std::max(bright_of(piece.colour), 0.02f), base = bright_of(floor);
    if (other >= kLeast) return;
    const float by = std::clamp((base < kBright ? std::max(own, base) + kLeast - other : std::min(own, base) - kLeast + other) / own, 1 / kMost, kMost);
    for (Paint* colour : {&piece.colour, &piece.other}) *colour = {colour->red * by, colour->green * by, colour->blue * by};
}

}  // namespace

void Remembered::clear() {
    kept_.clear();
    job_ = {};
    has_work_ = false;
    is_forgotten_ = true;
}

int Remembered::count() const {
    int all = 0;
    for (const Room& room : kept_) all += room.floors[0].marks.count() + room.floors[1].marks.count();
    return all;
}

Remembered::Room& Remembered::room_of(int index) {
    const auto found = std::find_if(kept_.begin(), kept_.end(), [&](const Room& room) { return room.index == index; });
    if (found != kept_.end()) return *found;
    kept_.push_back({index, {}});
    return kept_.back();
}

// --- What happens ----------------------------------------------------------------------------------------------------

// What has met a wall burns or freezes at the foot of it, a little before that.
void Remembered::go_to_foot(float& x, float& y) const {
    constexpr float kInside = 12, kBefore = 2.5f, kWays[][2] = {{0, 1}, {1, 0}, {-1, 0}, {0, -1}};
    for (float far = 0; far <= kInside; far++) {
        for (const auto& way : kWays) {
            const float to_x = x + way[0] * far, to_y = y + way[1] * far;
            if (rooms_.is_wall(to_x, to_y)) continue;
            x = to_x + (far > 0 ? way[0] * kBefore : 0);
            y = to_y + (far > 0 ? way[1] * kBefore : 0);
            return;
        }
    }
}

void Remembered::add(const Happening& happening) {
    float x = happening.x, y = happening.y;
    if (happening.kind == Happening::kFire || happening.kind == Happening::kFrost) go_to_foot(x, y);
    const RoomModel* const model = rooms_.room_at(x, y);
    if (!model || !is_own(model->index)) return;
    News news{model->index, !happening.low, happening.kind, {}};
    GroundMark& mark = news.mark;
    mark.x = x - static_cast<float>(model->left);
    mark.y = y - static_cast<float>(model->top);
    mark.size = happening.size;
    mark.much = happening.much;
    mark.colour = paint_of(happening.colour);
    mark.other = paint_of(happening.other);
    mark.seed = next_seed_++;
    switch (happening.kind) {
        case Happening::kBlast: mark.is_thrown = true; break;
        case Happening::kFire: break;
        case Happening::kFrost: mark.kind = GroundMark::kFrost; break;
        case Happening::kStep:
        case Happening::kPrint:
            mark.kind = happening.kind == Happening::kStep ? GroundMark::kStep : GroundMark::kPrint;
            if (mark.kind == GroundMark::kStep) mark.dust = model->ground[!happening.low].dusty;
            mark.turn = std::atan2(happening.down, happening.across);
            break;
        case Happening::kStubble: mark.kind = GroundMark::kStubble; break;
        case Happening::kCrumbs:
            mark.kind = GroundMark::kCrumbs;
            mark.seed = happening.what;
            break;
        case Happening::kPiece:
            mark.kind = GroundMark::kPiece;
            mark.what = static_cast<GroundMark::What>(happening.what);
            mark.turn = std::atan2(happening.down, happening.across);
            stand_out(mark, model->ground[!happening.low].picture);
            break;
        case Happening::kPassing:
        case Happening::kStroke:
        case Happening::kSlam: return;
    }
    take(news);
    news_.push_back(news);
}

void Remembered::take(const News& news) {
    KeptMarks& marks = room_of(news.room).floors[news.is_upper].marks;
    if (news.kind == Happening::kFire) return marks.burn(news.mark, news.mark.much, quality_, steps_);
    if (news.kind == Happening::kBlast) marks.blow(news.mark.x, news.mark.y, news.mark.much);
    marks.add(news.mark, quality_, steps_);
}

void Remembered::hear(const std::vector<News>& news, bool has_looked) {
    for (const News& one : news) {
        if (!has_looked || !is_own(one.room)) take(one);
    }
}

// Nothing of it lies in the pictures of its own rooms yet.
void Remembered::learn(const Remembered& other) {
    floor_ = other.floor_;
    steps_ = other.steps_;
    next_seed_ = other.next_seed_;
    kept_ = other.kept_;
    for (Room& room : kept_) room.floors[0].texture = room.floors[1].texture = 0;
    has_soot_ = true;
}

bool Remembered::lies_free(double x, double y, bool low) const {
    constexpr double kFlat = 1.5;
    return !rooms_.is_wall(x, y) && rooms_.has_floor(x, y) && !rooms_.has_liquid(x, y) && rooms_.is_low(x, y) == low &&
        std::fabs(rooms_.height_at(x, y, low) - (low ? kLowerFloor : 0)) < kFlat;
}

void Remembered::step(const std::vector<Happening>& happenings, const std::vector<Feet>& feet, int passed) {
    if (rooms_.floor() != floor_) {
        clear();
        floor_ = rooms_.floor();
    }
    steps_ += passed;
    news_.clear();
    for (const Happening& one : happenings) add(one);
    for (Room& room : kept_) {
        for (const bool upper : {false, true}) {
            KeptMarks& marks = room.floors[upper].marks;
            const auto are_here = [&](const Feet& one) { return one.room == room.index && one.low != upper; };
            if (marks.is_empty() || !(marks.is_busy() || std::any_of(feet.begin(), feet.end(), are_here))) continue;
            // In a room that is not there at the moment pieces wait.
            const RoomModel* const model = rooms_.find_ready(room.index);
            KeptMarks::IsFree is_free;
            if (model) is_free = [this, model, upper](float x, float y) { return lies_free(model->left + static_cast<double>(x), model->top + static_cast<double>(y), !upper); };
            for (int i = 0; i < passed; i++) {
                for (const Feet& one : feet) {
                    if (model && are_here(one)) marks.push(static_cast<float>(one.x - model->left), static_cast<float>(one.y - model->top));
                }
                if (marks.is_busy()) marks.step(steps_, is_free);
            }
            if (marks.is_busy()) marks.look_over();
            has_soot_ = has_soot_ || marks.has_other_soot();
        }
    }
}

// --- Into the pictures -----------------------------------------------------------------------------------------------

void Remembered::begin_job(Room& room, bool upper, const GroundModel& ground) {
    KeptMarks& marks = room.floors[upper].marks;
    const GroundArea area = marks.take_stale().within(ground.picture.width, ground.picture.height);
    if (!area.any()) return;
    job_.is_there = true;
    job_.is_upper = upper;
    job_.index = room.index;
    job_.texture = ground.texture;
    job_.row = 0;
    painter_.begin(area, ground.skin.width / ground.picture.width, !ground.skin.small.empty(), job_.result);
    marks.find(area, marks_);
}

// For the walls, and for floors that are no ground of ours
void Remembered::find_soot(Structure& structure, WallSoot& walls) {
    has_soot_ = false;
    structure.soot().clear();
    walls.clear();
    for (const Room& room : kept_) {
        for (const bool upper : {false, true}) {
            room.floors[upper].marks.each_soot([&](const GroundMark& mark) {
                structure.soot().add(room.index, upper, mark);
                walls.add(room.index, upper, mark);
            });
        }
    }
    for (Room& room : kept_) {
        const RoomModel* const model = rooms_.find_ready(room.index);
        for (const bool upper : {false, true}) {
            const GroundArea changed = room.floors[upper].marks.take_soot();
            if (model && changed.any()) show(structure, *model, upper, changed);
        }
    }
}

// That part of a floor has something else on it now.
void Remembered::show(Structure& structure, const RoomModel& model, bool upper, const GroundArea& area) const {
    if (model.present <= 0) return;
    const float x = static_cast<float>(model.left), y = static_cast<float>(model.top);
    const Rectangle part{x + static_cast<float>(area.left), y + static_cast<float>(area.top), x + static_cast<float>(area.right), y + static_cast<float>(area.bottom)};
    structure.renew(upper ? Atlas::kUpper : Atlas::kLower, part);
}

// The rooms in the picture come first. In one whose floor was painted anew nothing lies any more.
bool Remembered::find_job() {
    has_work_ = false;
    for (const bool is_seen : {true, false}) {
        for (Room& room : kept_) {
            const RoomModel* const model = rooms_.find_ready(room.index);
            if (!model || (model->present > 0) != is_seen) continue;
            for (const bool upper : {false, true}) {
                Floor& floor = room.floors[upper];
                const GroundModel& ground = model->ground[upper];
                if (!ground.texture || !ground.paint || ground.picture.rgba.empty()) {
                    // There is no picture of ours, or not yet. Then only soot lies on what the game shows there (find_soot).
                    floor.marks.forget_stale();
                    continue;
                }
                if (floor.texture != ground.texture) {
                    floor.texture = ground.texture;
                    floor.marks.lay_again();
                }
                if (!floor.marks.is_stale()) continue;
                has_work_ = true;
                begin_job(room, upper, ground);
                if (job_.is_there) return true;
            }
        }
    }
    return false;
}

void Remembered::lay(Structure& structure, WallSoot& walls) {
    if (is_forgotten_) {
        structure.soot().clear();
        walls.clear();
    }
    is_forgotten_ = false;
    if (has_soot_) find_soot(structure, walls);
    int left = is_full(quality_) ? 5000 : 2000;  // texels, for less than a millisecond on a PC, and two or three on a weak device
    while (left > 0 && (job_.is_there || find_job())) {
        const RoomModel* const model = rooms_.find_ready(job_.index);
        const GroundModel* const ground = model ? &model->ground[job_.is_upper] : nullptr;
        if (!ground || ground->texture != job_.texture) {
            job_.is_there = false;  // All of that floor is laid once more.
            continue;
        }
        const GroundArea& area = job_.result.area;
        const int fine = ground->skin.width / ground->picture.width, line = (area.width() + 2) * fine * fine, rows = std::clamp(left / line, 1, area.height() - job_.row);
        painter_.paint(ground->picture, ground->skin, marks_, job_.row, job_.row + rows, job_.result);
        job_.row += rows;
        left -= (rows + 2) * line;
        if (job_.row < area.height()) continue;
        job_.is_there = false;
        graphics_.fill_texture(ground->paint, {area.left, area.top, area.width(), area.height()}, job_.result.picture.data());
        graphics_.fill_texture(ground->texture, {area.left * fine, area.top * fine, area.width() * fine, area.height() * fine}, job_.result.texels());
        show(structure, *model, job_.is_upper, area);
    }
}

}  // namespace beyond
