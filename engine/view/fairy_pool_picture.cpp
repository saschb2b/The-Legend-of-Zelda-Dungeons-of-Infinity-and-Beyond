#include "view/fairy_pool_picture.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/chance.h"
#include "view/props.h"

namespace beyond {

namespace {

constexpr float kPi = 3.14159265f;

struct Vec {
    float x = 0, y = 0;
};
Vec operator+(const Vec& a, const Vec& b) { return {a.x + b.x, a.y + b.y}; }
Vec operator-(const Vec& a, const Vec& b) { return {a.x - b.x, a.y - b.y}; }
Vec operator*(const Vec& a, float much) { return {a.x * much, a.y * much}; }
float dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y; }
float cross(const Vec& a, const Vec& b) { return a.x * b.y - a.y * b.x; }
float length(const Vec& a) { return std::hypot(a.x, a.y); }

float soft(float from, float to, float at) {
    const float part = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}
float mixed(float from, float to, float part) { return from + (to - from) * part; }
float roll(int x, int y, int which) { return static_cast<float>(chance(x, y, which)); }
float swing(int x, int y, int which) { return 2 * roll(x, y, which) - 1; }  // from -1 to 1

// Soft hills of this size, from -0.5 to 0.5
float hills(float x, float y, float size, int which) {
    const float u = x / size, v = y / size, left = std::floor(u), top = std::floor(v);
    const float across = soft(0, 1, u - left), down = soft(0, 1, v - top);
    const int column = static_cast<int>(left), row = static_cast<int>(top);
    return mixed(mixed(roll(column, row, which), roll(column + 1, row, which), across), mixed(roll(column, row + 1, which), roll(column + 1, row + 1, which), across), down) - 0.5f;
}
float roughness(float x, float y) { return hills(x, y, 6.1f, 340) * 0.5f + hills(x, y, 2.7f, 341) * 0.3f + hills(x, y, 1.1f, 342) * 0.2f; }

// How far an edge that is rounded so much lies below its middle, so far inside of it
float rounded(float inside, float much) {
    const float left = much - std::clamp(inside, 0.0f, much);
    return much - std::sqrt(std::max(much * much - left * left, 0.0f));
}

// --- The edge of the water ---------------------------------------------------------------------------------------------

// Its right half, from behind her to the middle of the front. Corners that look out of the water are rounder than those that look into it.
constexpr float kOutwards = 5.5f, kInwards = 3.5f;
constexpr Vec kCorners[] = {{40, -24}, {40, -8}, {56, -8}, {56, 8}, {24, 8}, {24, 24}};

class Shore {
public:
    Shore() {
        constexpr size_t kCount = std::size(kCorners);
        Vec from{0, kCorners[0].y};
        for (size_t i = 0; i < kCount; i++) {
            const Vec corner = kCorners[i], after = i + 1 < kCount ? kCorners[i + 1] : Vec{0, corner.y};
            const Vec in = (corner - from) * (1 / length(corner - from)), out = (after - corner) * (1 / length(after - corner));
            const float turn = cross(in, out), round = turn > 0 ? kOutwards : kInwards;
            const Vec stop = corner - in * round;
            Piece line;
            line.from = from;
            line.along = in;
            line.length = length(stop - from);
            add(line);
            Piece arc;
            arc.from = corner - in * round + out * round;
            arc.along = stop - arc.from;  // from its middle to where it begins
            arc.length = round * kPi / 2;
            arc.round = round;
            arc.turn = turn;
            add(arc);
            from = corner + out * round;
        }
        Piece last;
        last.from = from;
        last.along = {-1, 0};
        last.length = from.x;
        add(last);
    }
    struct Place {
        float inside = 0;  // of the water, in pixels. Below 0 beside it
        float along = 0;   // the edge, as the hands of a clock go, from behind her on
    };
    Place find(float x, float y) const {
        const Vec at{std::fabs(x), y};
        float best = 1e9f, side = 0, along = 0;
        const Piece* closest = nullptr;
        for (const Piece& piece : pieces_) {
            const Vec way = at - piece.from;
            float far = 0, beside = 0, on = 0;
            if (piece.round > 0) {
                // Beyond its ends the straight pieces are closer.
                if (dot(way, piece.along) < 0 || cross(piece.along, way) * piece.turn < 0) continue;
                beside = (piece.round - std::sqrt(dot(way, way))) * piece.turn, far = beside * beside;
            } else {
                on = std::clamp(dot(way, piece.along), 0.0f, piece.length), beside = cross(piece.along, way);
                const Vec left = way - piece.along * on;
                far = dot(left, left);
            }
            if (far >= best) continue;
            best = far, side = beside, along = on, closest = &piece;
        }
        if (closest->round > 0) along = angle(*closest, at - closest->from) * closest->round;
        along += closest->begins;
        const float far = std::sqrt(best);
        return {side >= 0 ? far : -far, x < 0 ? length_ - along : along};
    }
    float all_around() const { return length_; }
    // The middles of its corners that look out of the water, or of those that look into it
    template <class Each>
    void each_corner(bool out, Each each) const {
        for (const Piece& piece : pieces_) {
            const float middle = piece.begins + piece.length / 2;
            if (piece.round > 0 && (piece.turn > 0) == out) each(middle), each(length_ - middle);
        }
    }
    // The place there, and the way out of the water
    std::pair<Vec, Vec> at(float along) const {
        along -= std::floor(along / length_) * length_;
        const bool left = along > length_ / 2;
        if (left) along = length_ - along;
        const Piece* piece = pieces_;
        while (piece + 1 < std::end(pieces_) && along > piece->begins + piece->length) piece++;
        const float on = std::min(along - piece->begins, piece->length);
        Vec place = piece->from + piece->along * on, out{piece->along.y, -piece->along.x};
        if (piece->round > 0) {
            const Vec there = turned(*piece, on / piece->round);
            place = piece->from + there, out = there * (piece->turn / piece->round);
        }
        return left ? std::pair{Vec{-place.x, place.y}, Vec{-out.x, out.y}} : std::pair{place, out};
    }

private:
    struct Piece {
        Vec from, along;           // for a round one its middle, and the way from there to its beginning
        float length = 0, begins = 0;
        float round = 0, turn = 0;  // 1 to the right
    };
    void add(Piece piece) {
        piece.begins = count_ ? pieces_[count_ - 1].begins + pieces_[count_ - 1].length : 0;
        pieces_[count_++] = piece;
        length_ = 2 * (piece.begins + piece.length);
    }
    static float angle(const Piece& piece, const Vec& way) {
        return std::atan2(cross(piece.along, way) * piece.turn, dot(piece.along, way));
    }
    static Vec turned(const Piece& piece, float to) {
        const float c = std::cos(to), s = std::sin(to) * piece.turn;
        return {piece.along.x * c - piece.along.y * s, piece.along.x * s + piece.along.y * c};
    }
    Piece pieces_[2 * std::size(kCorners) + 1];
    size_t count_ = 0;
    float length_ = 0;
};

const Shore& shore() {
    static const Shore known;
    return known;
}

// By so much less a place is inside where it is about as far from one side as from another: what is cut out so far inside is round in its corners then.
float less_between(float one, float other) {
    constexpr float kRound = 4.5f;
    const float off = one - other;
    return std::fabs(off) < kRound ? std::min(one, other) + kRound - (one + other + std::sqrt(2 * kRound * kRound - off * off)) / 2 : 0;
}

// The edge of the water itself stays where it is.
Shore::Place place_at(float x, float y) {
    const Vec &back = kCorners[0], &arm = kCorners[3], &front = kCorners[5];
    const float aside = std::fabs(x);
    float less = 0;
    if (y < -arm.y) less = less_between(back.x - aside, y - back.y);
    else if (y > arm.y) less = less_between(front.x - aside, front.y - y);
    else less = less_between(arm.x - aside, arm.y - std::fabs(y));
    Shore::Place place = shore().find(x, y);
    place.inside -= less * soft(1, 5, place.inside);
    return place;
}

// --- Its stones --------------------------------------------------------------------------------------------------------

// Those beside each other along the edge, on one side of it
class Ring {
public:
    // Some joints have their place. So does one in each corner that such a ring goes around closely: no stone is a wedge there. The others are about so far
    // from each other, unevenly, and lean a little.
    Ring(std::vector<float> placed, bool is_outside, float usual, float uneven, float leans, int seed) : seed_(seed) {
        shore().each_corner(!is_outside, [&](float along) { placed.push_back(along); });
        std::sort(placed.begin(), placed.end());
        for (size_t i = 0; i < placed.size(); i++) {
            const float far = (i + 1 < placed.size() ? placed[i + 1] : placed[0] + shore().all_around()) - placed[i];
            const int before = static_cast<int>(joints_.size()), count = std::max(static_cast<int>(std::lround(far / usual)), 1);
            std::vector<float> ends{0};
            for (int k = 0; k < count; k++) ends.push_back(ends.back() + 1 + uneven * swing(before + k, 0, seed));
            for (int k = 0; k < count; k++) {
                const float along = placed[i] + ends[static_cast<size_t>(k)] / ends.back() * far;
                const auto [place, out] = shore().at(along);
                const Vec way = out + Vec{-out.y, out.x} * (k ? leans * swing(before + k, 1, seed) : 0);
                joints_.push_back({along, place, way * (1 / length(way))});
            }
        }
    }
    struct Stone {
        int number = 0;
        float left = 0, right = 0;  // so far inside of its two joints
    };
    Stone find(float x, float y, float along) const {
        const int count = static_cast<int>(joints_.size());
        if (along < joints_[0].along) along += shore().all_around();
        const auto after = std::upper_bound(joints_.begin(), joints_.end(), along, [](float at, const Joint& joint) { return at < joint.along; });
        Stone stone;
        stone.number = static_cast<int>(after - joints_.begin() + count - 1) % count;
        for (int i = 0; i < 3; i++) {
            const int next = (stone.number + 1) % count;
            stone.left = beyond(joints_[static_cast<size_t>(stone.number)], x, y), stone.right = -beyond(joints_[static_cast<size_t>(next)], x, y);
            if (i == 2 || (stone.left >= 0 && stone.right >= 0)) break;
            stone.number = stone.left < 0 ? (stone.number + count - 1) % count : next;
        }
        return stone;
    }
    float own(const Stone& stone, int which) const { return swing(stone.number, which, seed_ + 50); }

private:
    struct Joint {
        float along;
        Vec place, way;
    };
    static float beyond(const Joint& joint, float x, float y) { return cross(joint.way, Vec{x, y} - joint.place); }
    std::vector<Joint> joints_;
    int seed_;
};

struct Rings {
    // One broad stone lies behind her, and one in the middle of the front.
    const float front = shore().all_around() / 2;
    Ring rim{{-6.2f, 6.2f, front - 6.4f, front + 6.4f}, true, 11.2f, 0.24f, 0.16f, 405}, step{{}, false, 8.6f, 0.22f, 0.10f, 409};
};
const Rings& rings() {
    static const Rings known;
    return known;
}

// How far outside of a basin a place is. The basin has eight sides (models_fountain.cpp), and what is given is from its middle.
float beside_basin(float x, float y) {
    constexpr float kHalf = 15.3f, kHigh = 11.25f, kCut = 5.3f;
    const float across = std::fabs(x) - kHalf, down = std::fabs(y) - kHigh, corner = (across + down + kCut) * 0.70711f;
    return std::max({across, down, corner});
}

// How far inside of a stone a place is: so far from the nearer one of its joints, and so far from the nearer one of its other two sides. Its corners are worn.
float on_stone(float aside, float ahead) {
    constexpr float kWorn = 1.8f;
    return aside < kWorn && ahead < kWorn ? kWorn - std::hypot(kWorn - aside, kWorn - ahead) : std::min(aside, ahead);
}

struct Face {
    float high = 0, tone = 0;
};

// Its upper side: how it lies, how rounded its edges are, and the earth between it and the next one
Face stone_face(float edge, float round, float rough, float lies, float light, float deep, float joint_tone) {
    const float joint = soft(0.10f, -0.35f, edge), high = lies - rounded(edge, round) + 0.07f * rough * 2;
    return {edge < 0 ? std::min(high, -deep) : high, light * (1 - joint_tone * joint) * (1 - 0.18f * soft(1, 0, edge))};
}

// Rows of stones, which go out from below her as rings do. Their middle lies behind the edge, so nothing on the bed looks like a lid or a switch.
Face bed_face(float x, float y, float rough, float wave) {
    constexpr float kMiddle = -26, kWide = 6.4f, kLong = 8.2f, kTurn = 2 * kPi;
    const float far = std::hypot(x, y - kMiddle);
    const float ring = std::floor(far / kWide), count = std::round((ring + 0.5f) * kWide * kTurn / kLong);
    const int row = static_cast<int>(ring), all = static_cast<int>(count);
    const float turn = (std::atan2(y - kMiddle, x) / kTurn + 0.5f) * count + ring * 0.37f + 0.19f * ring * ring, wide = far * kTurn / count;
    const auto joint = [&](int cell) { return static_cast<float>(cell) + 0.17f * swing(row, (cell % all + all) % all, 471); };
    int cell = static_cast<int>(std::floor(turn));
    if (turn < joint(cell)) cell--;
    else if (turn > joint(cell + 1)) cell++;
    const float in = far - ring * kWide, edge = std::min({in, kWide - in, (turn - joint(cell)) * wide, (joint(cell + 1) - turn) * wide}) + 0.9f * rough - 0.20f;
    const int own = row * 64 + (cell % all + all) % all;
    return stone_face(edge, 0.9f, rough * 0.7f, 0.10f * swing(own, 1, 475), 0.66f + 0.10f * swing(own, 2, 475) + 0.08f * wave + 0.16f * rough, 0.9f, 0.55f);
}

}  // namespace

bool find_fairy_pool(const Props& props, FairyPoolPlace& pool) {
    // The first row of a basin in the game's sheet of tiles (pieces.cpp), and from one basin to the other
    constexpr int kFirst = 28, kWide = 4, kApart = 12;
    if (props.cells.empty()) return false;
    const auto is_basin = [&](int plane, int column, int row) {
        const PropCell &first = props.cell(plane, column, row), &last = props.cell(plane, column + kWide - 1, row);
        return first.prop.stands() && first.tile == kFirst && last.prop.stands() && last.tile == kFirst + kWide - 1;
    };
    for (const int plane : {Props::kUpper, Props::kLower}) {
        for (int row = 0; row < props.height; row++) {
            for (int column = 0; column + kApart + kWide <= props.width; column++) {
                if (!is_basin(plane, column, row) || !is_basin(plane, column + kApart, row)) continue;
                pool.x = static_cast<float>(props.x + (column + (kApart + kWide) / 2) * kTile);
                pool.y = static_cast<float>(props.y + (row - 1) * kTile);
                pool.upper = plane == Props::kUpper;
                return true;
            }
        }
    }
    return false;
}

float FairyPoolPicture::inside(float x, float y) { return place_at(x, y).inside; }

FairyPoolPicture::FairyPoolPicture(int fine) : fine_(fine), width_(kWidth * fine), height_(kHeight * fine) {
    texels_.resize(static_cast<size_t>(width_ * height_));
    result_ = {width_, height_, std::vector<uint8_t>(texels_.size() * 4)};
}

FairyPoolPicture::Texel FairyPoolPicture::look(float x, float y) const {
    constexpr float kPlinthWide = 3.2f;
    const Shore::Place place = place_at(x, y);
    const float out = -place.inside, aside = std::fabs(x) - kBasin.x, ahead = y - kBasin.y, basin = beside_basin(aside, ahead);
    const float rough = roughness(x, y), wave = hills(x, y, 9, 360);
    Texel texel;
    texel.inside = place.inside;
    if (place.inside >= kStep) {
        const Face face = bed_face(x, y, rough, wave);
        texel.part = kBed, texel.high = face.high;
        texel.tone = face.tone * (1 - 0.40f * soft(3.4f, 0, place.inside - kStep));  // Little light gets to the foot of a wall.
        return texel;
    }
    if (place.inside >= 0) {
        const Ring& ring = rings().step;
        const Ring::Stone stone = ring.find(x, y, place.along);
        const float edge = on_stone(std::min(stone.left, stone.right), std::min(place.inside + 0.9f, kStep - place.inside)) + 0.8f * rough - 0.22f;
        const Face face = stone_face(edge, 0.9f, rough * 0.7f, 0.10f * ring.own(stone, 1), 0.72f + 0.11f * ring.own(stone, 3) + 0.10f * wave + 0.16f * rough, 0.9f, 0.62f);
        texel.part = kLedge, texel.high = face.high;
        texel.tone = face.tone * (1 - 0.34f * soft(1.8f, 0, place.inside));
        return texel;
    }
    // Below the water of a basin a course of stones goes down from its rim, and another one from there to the foot of her who stands in it.
    constexpr float kInner = 3.9f, kCourse = 3.9f, kWedges = 14;
    if (const float in_bowl = -basin - kInner; in_bowl > -1) {
        const bool is_first = in_bowl < kCourse;
        const float down = 1.25f * ahead + 1.2f, turn = (std::atan2(down, aside) / (2 * kPi) + 0.5f) * kWedges + (is_first ? 0.0f : 0.5f), cell = std::floor(turn);
        const int own = static_cast<int>(cell) + (x > 0 ? 40 : 60) + (is_first ? 0 : 100);
        const float beside = std::min(turn - cell, cell + 1 - turn) * 2 * kPi * std::hypot(aside, down) / kWedges, ahead_of = is_first ? std::min(in_bowl + 1.9f, kCourse - in_bowl) : in_bowl - kCourse;
        const float edge = on_stone(beside, ahead_of) + 0.7f * rough - 0.20f;
        const Face face = stone_face(edge, 0.9f, rough * 0.7f, 0.10f * swing(own, 1, 490), 0.76f + 0.08f * swing(own, 2, 490) + 0.10f * wave + 0.16f * rough, 0.9f, is_first ? 0.50f : 0.25f);
        texel.part = kBed, texel.high = face.high * (is_first ? 0.8f : 0.3f), texel.tone = face.tone;
        texel.inside = -kRim * 0.5f;  // Over it lies the basin.
        return texel;
    }
    // The stone along which the water of a basin runs lies over those of the rim.
    const Vec from{kRun.from_x, kRun.from_y}, run = Vec{kRun.to_x, kRun.to_y} - from, on = Vec{std::fabs(x), y} - from;
    const float far = length(run), along = dot(on, run) / far, across = cross(run, on) / far;
    constexpr float kSpoutHalf = 3.6f, kGroove = 1.45f;
    if (std::fabs(across) < kSpoutHalf && along > -2 && basin > -1) {
        const int own = x > 0 ? 1 : 2;
        const float edge = std::min(kSpoutHalf - std::fabs(across), out + 0.3f) + 0.8f * rough - 0.22f, in_groove = std::max(1 - across * across / (kGroove * kGroove), 0.0f);
        const Face face = stone_face(edge, 1.3f, rough, 0.35f, 0.80f + 0.05f * swing(own, 1, 480) + 0.10f * wave + 0.2f * rough, 1.5f, 0.80f);
        texel.inside = std::max(texel.inside, 0.5f - kRim);  // It begins further out than they do.
        texel.part = kSpout, texel.high = face.high - 1.1f * in_groove - rounded(out, 2) * 0.6f, texel.tone = face.tone * (1 - 0.34f * std::sqrt(in_groove));
        return texel;
    }
    if (out < kRim) {
        const Ring& ring = rings().rim;
        const Ring::Stone stone = ring.find(x, y, place.along);
        // No two reach equally far out.
        const float ends = kRim - 0.45f + 0.45f * ring.own(stone, 4), beside_run = along > -2 ? std::fabs(across) - kSpoutHalf : kRim;
        const float edge = std::min(on_stone(std::min(stone.left, stone.right), std::min(out + 0.4f, ends - out)), beside_run) + rough + 0.25f * wave - 0.30f;
        // Knees and hands have worn those in the middle of the front, where one kneels before her.
        const float kneels = std::exp(-x * x / 225) * soft(16, 24, y) * soft(0, 3, edge);
        const float lies = 0.16f * ring.own(stone, 1) + 0.03f * std::min(stone.left, 6.0f) * ring.own(stone, 2);
        const Face face = stone_face(edge, 1.5f, rough, lies, 0.70f + 0.13f * ring.own(stone, 3) + 0.10f * wave + 0.2f * rough + 0.10f * kneels, 1.5f, 0.80f);
        texel.part = kAround, texel.high = face.high - rounded(out, 3) * 0.9f - 0.55f * kneels, texel.tone = face.tone;
        return texel;
    }
    if (basin < kPlinthWide) {
        // Around the foot of a basin
        constexpr float kStones = 14;
        const float turn = (std::atan2(ahead * 1.3f, aside) / (2 * kPi) + 0.5f) * kStones, cell = std::floor(turn), wide = 2 * kPi * std::hypot(aside, ahead) / kStones;
        const int own = static_cast<int>(cell) + (x > 0 ? 20 : 0);
        const float edge = on_stone(std::min(turn - cell, cell + 1 - turn) * wide, std::min(kPlinthWide - basin, out - kRim)) + 0.8f * rough - 0.25f;
        const Face face = stone_face(edge, 1.3f, rough, 0.12f * swing(own, 1, 485), 0.70f + 0.11f * swing(own, 2, 485) + 0.10f * wave + 0.2f * rough, 1.5f, 0.80f);
        texel.part = kPlinth, texel.high = face.high, texel.tone = face.tone;
        // As if the rim were broader there
        texel.inside = -kRim * out / (out + kPlinthWide - basin);
        return texel;
    }
    // Beside all of it the floor lies in its shade, and is a little damp.
    texel.inside = -kRim;
    texel.tone = 0.42f * std::exp(-1.1f * std::min(out - kRim, basin - kPlinthWide));
    return texel;
}

bool FairyPoolPicture::step() {
    if (row_ == 2 * height_) return false;
    if (row_ < height_) {
        for (int x = 0; x < width_; x++) {
            const float half = 0.5f, fine = static_cast<float>(fine_);
            texels_[at(x, row_)] = look((static_cast<float>(x) + half) / fine + kLeft, (static_cast<float>(row_) + half) / fine + kTop);
        }
    } else {
        finish(row_ - height_);
    }
    row_++;
    return true;
}

// Slopes are those of one surface: at the edge of a stone's face to the next part of the pool there is a step, and none.
void FairyPoolPicture::finish(int y) {
    const auto coded = [](float value) { return static_cast<uint8_t>(std::clamp(value * 255 + 0.5f, 0.0f, 255.0f)); };
    for (int x = 0; x < width_; x++) {
        const Texel& here = texels_[at(x, y)];
        // Its neighbours beside the line count half as much, so that a slanting joint has no teeth.
        const auto slope = [&](int across, int down) {
            float sum = 0;
            for (const int side : {-1, 1}) {
                for (const int off : {-1, 0, 1}) {
                    const int column = x + side * across + off * down, row = y + side * down + off * across;
                    if (column < 0 || row < 0 || column >= width_ || row >= height_) continue;
                    const Texel& beside = texels_[at(column, row)];
                    if ((beside.part == kLedge) == (here.part == kLedge) && (beside.part == kBed) == (here.part == kBed)) sum += static_cast<float>(off ? side : 2 * side) * (beside.high - here.high);
                }
            }
            return here.part == kFloor ? 0 : sum * static_cast<float>(fine_) / 8;
        };
        uint8_t* const texel = &result_.rgba[at(x, y) * 4];
        texel[0] = coded(0.5f + here.inside / (2 * kRim));
        texel[1] = coded(0.5f + slope(1, 0) / (2 * kSteepest));
        texel[2] = coded(0.5f + slope(0, 1) / (2 * kSteepest));
        texel[3] = coded(here.tone);
    }
}

Pixels FairyPoolPicture::take() { return std::move(result_); }

}  // namespace beyond
