#include "view/hero_body.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <utility>

#include "script/json.h"
#include "view/read.h"
#include "view/turn.h"

namespace beyond {

namespace {
constexpr size_t kMostBytes = 8u << 20, kMostCorners = 60000;

const Value* field(const Value* owner, std::string_view name) {
    const Struct* const structure = owner ? owner->structure() : nullptr;
    if (!structure) return nullptr;
    for (size_t i = 0; i < structure->size(); i++) {
        if (structure->name(i) == name) return &structure->values[i];
    }
    return nullptr;
}
std::string text_of(const Value* value) { return value && value->text() ? std::string(value->text()->view()) : std::string(); }

// The lists of numbers in a glTF file
class Lists {
public:
    Lists(const Value& doc, Bytes data) : accessors_(field(&doc, "accessors")), views_(field(&doc, "bufferViews")), data_(data) {}

    // So many numbers for each entry. False if it is something else.
    bool read(int which, size_t wide, std::vector<float>& to) const {
        enum { kByte = 5121, kShort = 5123, kFloat = 5126 };
        const Value* const list = read_item(accessors_, which);
        const Value* const view = read_item(views_, read_whole(field(list, "bufferView"), -1));
        if (!list || !view) return false;
        const int kind = read_whole(field(list, "componentType"), 0), count = read_whole(field(list, "count"), -1);
        const size_t size = kind == kByte ? 1 : kind == kShort ? 2 : kind == kFloat ? 4 : 0;
        const auto at = static_cast<size_t>(std::max(read_whole(field(view, "byteOffset"), 0), 0));
        if (count < 0 || size == 0 || widths(text_of(field(list, "type"))) != wide || !data_.has(at, static_cast<size_t>(count) * wide * size)) return false;
        const uint8_t* from = data_.data + at;
        to.resize(static_cast<size_t>(count) * wide);
        for (float& number : to) {
            uint16_t small = 0;
            if (kind == kFloat) std::memcpy(&number, from, 4);
            else if (kind == kShort) std::memcpy(&small, from, 2), number = small;
            else number = *from;
            from += size;
        }
        return true;
    }

private:
    static size_t widths(const std::string& type) {
        return type == "SCALAR" ? 1 : type == "VEC2" ? 2 : type == "VEC3" ? 3 : type == "VEC4" ? 4 : type == "MAT4" ? 16 : 0;
    }
    const Value *accessors_, *views_;
    Bytes data_;
};

std::array<float, 9> rows_of(const Quaternion& q) {
    return {1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y - q.z * q.w), 2 * (q.x * q.z + q.y * q.w), 2 * (q.x * q.y + q.z * q.w), 1 - 2 * (q.x * q.x + q.z * q.z),
            2 * (q.y * q.z - q.x * q.w), 2 * (q.x * q.z - q.y * q.w), 2 * (q.y * q.z + q.x * q.w), 1 - 2 * (q.x * q.x + q.y * q.y)};
}

struct Way {
    float x = 0, y = 0, z = 0;
};
Way turned(const Quaternion& q, const Way& a) {
    const Way b{q.y * a.z - q.z * a.y + q.w * a.x, q.z * a.x - q.x * a.z + q.w * a.y, q.x * a.y - q.y * a.x + q.w * a.z};
    return {a.x + 2 * (q.y * b.z - q.z * b.y), a.y + 2 * (q.z * b.x - q.x * b.z), a.z + 2 * (q.x * b.y - q.y * b.x)};
}

// Three bones and how much of a corner each of them carries, in 4 bytes: 6 bits for each bone, and 7 each for how many of 127 parts the second and the third one have.
uint32_t packed(const float* bones, const float* parts) {
    std::array<int, 4> order = {0, 1, 2, 3};
    std::sort(order.begin(), order.end(), [&](int a, int b) { return parts[a] > parts[b]; });
    float sum = 0;
    for (int i = 0; i < HeroBody::kCarry; i++) sum += parts[order[static_cast<size_t>(i)]];
    uint32_t which[HeroBody::kCarry] = {}, much[HeroBody::kCarry] = {};
    for (int i = 0; i < HeroBody::kCarry; i++) {
        const auto from = static_cast<size_t>(order[static_cast<size_t>(i)]);
        much[i] = static_cast<uint32_t>(std::lround(127 * parts[from] / std::max(sum, 1.0f)));
        which[i] = much[i] ? static_cast<uint32_t>(bones[from]) & 63 : 0;
    }
    return which[0] | (which[2] & 3) << 6 | which[1] << 8 | (which[2] >> 2 & 3) << 14 | much[1] << 16 | (which[2] >> 4 & 1) << 23 | much[2] << 24 | which[2] >> 5 << 31;
}

// Two triangles that share an edge become one quad, so there are fewer of them. `to` gets 4 corners for each, the same one twice where a triangle is alone.
void pair(const std::vector<uint32_t>& triangles, std::vector<uint32_t>& to) {
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> edges;  // whose it is, going around that way
    const auto count = static_cast<uint32_t>(triangles.size() / 3);
    for (uint32_t t = 0; t < count; t++) {
        for (uint32_t k = 0; k < 3; k++) edges[{triangles[3 * t + k], triangles[3 * t + (k + 1) % 3]}] = t;
    }
    std::vector<bool> done(count);
    for (uint32_t t = 0; t < count; t++) {
        if (done[t]) continue;
        done[t] = true;
        const uint32_t* const at = &triangles[3 * t];
        bool alone = true;
        for (uint32_t k = 0; k < 3 && alone; k++) {
            const uint32_t a = at[k], b = at[(k + 1) % 3], c = at[(k + 2) % 3];
            const auto other = edges.find({b, a});
            if (other == edges.end() || done[other->second]) continue;
            const uint32_t* const far = &triangles[3 * other->second];
            const uint32_t d = far[0] != a && far[0] != b ? far[0] : far[1] != a && far[1] != b ? far[1] : far[2];
            done[other->second] = true;
            alone = false;
            to.insert(to.end(), {b, c, a, d});
        }
        if (alone) to.insert(to.end(), {at[0], at[1], at[2], at[2]});
    }
}

HeroBody::Read& files() {
    static HeroBody::Read read;
    return read;
}
}  // namespace

Quaternion operator*(const Quaternion& a, const Quaternion& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

Quaternion between(const Quaternion& from, const Quaternion& to, float part) {
    const float same = from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w < 0 ? -part : part, rest = 1 - part;
    const Quaternion mixed{from.x * rest + to.x * same, from.y * rest + to.y * same, from.z * rest + to.z * same, from.w * rest + to.w * same};
    const float size = std::sqrt(mixed.x * mixed.x + mixed.y * mixed.y + mixed.z * mixed.z + mixed.w * mixed.w);
    if (size < 1e-6f) return to;
    return {mixed.x / size, mixed.y / size, mixed.z / size, mixed.w / size};
}

void HeroBody::set_files(Read read) { files() = std::move(read); }
bool HeroBody::read_file(const std::string& path, std::vector<uint8_t>& to) { return files() && files()(path, to); }

bool HeroBody::read(Bytes file, std::string& error) {
    *this = {};
    const auto fails = [&](const char* why) {
        *this = {};
        error = why;
        return false;
    };
    constexpr size_t kHead = 20;
    if (file.size > kMostBytes || !file.has(0, kHead) || file.u32(0) != 0x46546C67 || file.u32(4) != 2) return fails("it is no glTF file");
    const size_t words = file.u32(12);
    if (!file.has(kHead, words + 8)) return fails("it is cut off");
    const Bytes data{file.data + kHead + words + 8, file.size - kHead - words - 8};
    Memory memory;
    Value doc;
    if (!read_json(memory, *make_text(std::string_view(reinterpret_cast<const char*>(file.data + kHead), words)), doc, error)) return fails("its first half is no JSON");
    const Lists lists(doc, data);
    const Value* const nodes = field(&doc, "nodes");
    const Value* const joints = field(read_item(field(&doc, "skins"), 0), "joints");
    if (read_length(joints) < 1 || read_length(joints) > kMostBones) return fails("it has no bones, or too many");
    std::vector<int> bone_of(static_cast<size_t>(read_length(nodes)), -1);
    for (int i = 0; i < read_length(joints); i++) {
        const int node = read_whole(read_item(joints, i), -1);
        if (node < 0 || node >= read_length(nodes)) return fails("a bone is missing");
        bone_of[static_cast<size_t>(node)] = i;
        Bone bone;
        bone.name = text_of(field(read_item(nodes, node), "name"));
        for (int k = 0; k < 3; k++) bone.from[k] = static_cast<float>(read_number(read_item(field(read_item(nodes, node), "translation"), k), 0));
        std::fill(std::begin(bone.low), std::end(bone.low), std::numeric_limits<float>::max());
        std::fill(std::begin(bone.high), std::end(bone.high), std::numeric_limits<float>::lowest());
        bones.push_back(bone);
    }
    for (int i = 0; i < read_length(joints); i++) {
        const Value* const children = field(read_item(nodes, read_whole(read_item(joints, i), -1)), "children");
        for (int k = 0; k < read_length(children); k++) {
            const int child = read_whole(read_item(children, k), -1), bone = child >= 0 && child < read_length(nodes) ? bone_of[static_cast<size_t>(child)] : -1;
            if (bone <= i) return fails("a bone comes before the one that it hangs on");
            bones[static_cast<size_t>(bone)].parent = i;
        }
    }
    for (Bone& bone : bones) {
        for (int k = 0; k < 3; k++) bone.at[k] = bone.from[k] + (bone.parent >= 0 ? bones[static_cast<size_t>(bone.parent)].at[k] : 0);
    }

    // All parts share their corners.
    std::vector<float> places, on, carriers, much;
    const Value* const cloths = field(field(&doc, "extras"), "dyes");
    for (int i = 0; i < read_length(cloths); i++) {
        auto& cloth = dyes.emplace_back();
        for (int level = 0; level < read_length(read_item(cloths, i)); level++) {
            Dye& dye = cloth.emplace_back();
            for (int k = 0; k < 3; k++) dye[static_cast<size_t>(k)] = static_cast<float>(read_number(read_item(read_item(read_item(cloths, i), level), k), 0));
        }
    }
    const Value* const marks = field(field(&doc, "extras"), "eyes");
    for (int i = 0; i < read_length(marks); i++) {
        Eye& eye = eyes.emplace_back();
        for (int k = 0; k < 3; k++) {
            eye.at[k] = static_cast<float>(read_number(read_item(read_item(marks, i), k), 0));
            eye.way[k] = static_cast<float>(read_number(read_item(read_item(marks, i), 3 + k), 0));
        }
    }
    const Value* const sides = field(field(&doc, "extras"), "shares");
    for (size_t i = 0; i < shares.size(); i++) {
        const Value* const side = read_item(sides, static_cast<int>(i));
        shares[i] = {static_cast<float>(read_number(read_item(side, 0), shares[i].stands)), static_cast<float>(read_number(read_item(side, 1), shares[i].goes))};
    }
    bows = static_cast<float>(read_number(field(field(&doc, "extras"), "bows"), 0));
    const Value* const meshes = field(&doc, "meshes");
    const auto piece_of = [&](int mesh) { return read_item(field(read_item(meshes, mesh), "primitives"), 0); };
    const Value* const has = field(piece_of(0), "attributes");
    const auto list_of = [&](const char* name) { return read_whole(field(has, name), -1); };
    if (!lists.read(list_of("POSITION"), 3, places) || !lists.read(list_of("TEXCOORD_0"), 2, on) || !lists.read(list_of("JOINTS_0"), 4, carriers) || !lists.read(list_of("WEIGHTS_0"), 4, much))
        return fails("its corners are not as they should be");
    const size_t count = places.size() / 3;
    if (count == 0 || count > kMostCorners || on.size() != 2 * count || carriers.size() != 4 * count || much.size() != 4 * count) return fails("it has the wrong number of corners");
    for (size_t i = 0; i < count; i++) {
        for (size_t k = 0; k < 4; k++) {
            const auto bone = static_cast<size_t>(carriers[4 * i + k]);
            if (bone >= bones.size()) return fails("a corner hangs on a bone that is not there");
            if (much[4 * i + k] < 64) continue;
            for (size_t axis = 0; axis < 3; axis++) {
                const float from = places[3 * i + axis] - bones[bone].at[axis];
                bones[bone].low[axis] = std::min(bones[bone].low[axis], from);
                bones[bone].high[axis] = std::max(bones[bone].high[axis], from);
            }
        }
    }
    for (int mesh = 0; mesh < read_length(meshes); mesh++) {
        std::vector<float> numbers;
        if (!lists.read(read_whole(field(piece_of(mesh), "indices"), -1), 1, numbers) || numbers.size() % 3 != 0) return fails("its triangles are not as they should be");
        std::vector<uint32_t> triangles, quads;
        for (const float number : numbers) {
            if (!(number >= 0) || number >= static_cast<float>(count)) return fails("a triangle has a corner that is not there");
            triangles.push_back(static_cast<uint32_t>(number));
        }
        pair(triangles, quads);
        parts.push_back({text_of(field(read_item(meshes, mesh), "name")), static_cast<uint32_t>(corners.size() / 4), static_cast<uint32_t>(quads.size() / 4)});
        for (const uint32_t i : quads) corners.push_back({places[3 * i], places[3 * i + 1], places[3 * i + 2], packed(&carriers[4 * i], &much[4 * i]), on[2 * i], on[2 * i + 1]});
    }

    const Value* const animations = field(&doc, "animations");
    for (int i = 0; i < read_length(animations); i++) {
        const Value* const from = read_item(animations, i);
        const Value *const channels = field(from, "channels"), *const samplers = field(from, "samplers"), *const more = field(from, "extras");
        Movement movement;
        movement.name = text_of(field(from, "name"));
        movement.loops = read_number(field(more, "loop"), 0) > 0.5;
        movement.ahead = static_cast<float>(read_number(field(more, "ahead"), 0));
        movement.looks = static_cast<float>(read_number(field(more, "look"), 1));
        movement.holds = static_cast<float>(read_number(field(more, "holds"), 0));
        const Value* const faces = field(more, "faces");
        for (int k = 0; k < read_length(faces); k++) {
            const Value* const face = read_item(faces, k);
            movement.faces.push_back({static_cast<float>(read_number(read_item(face, 0), 0)), text_of(read_item(face, 1)), text_of(read_item(face, 2)), text_of(read_item(face, 3))});
        }
        for (int k = 0; k < read_length(channels); k++) {
            const Value* const target = field(read_item(channels, k), "target");
            const Value* const sampler = read_item(samplers, read_whole(field(read_item(channels, k), "sampler"), -1));
            const std::string what = text_of(field(target, "path"));
            const int node = read_whole(field(target, "node"), -1);
            Movement::Track track;
            track.bone = node >= 0 && node < read_length(nodes) ? bone_of[static_cast<size_t>(node)] : -1;
            track.what = what == "rotation" ? Movement::Track::kTurn : what == "scale" ? Movement::Track::kSize : Movement::Track::kAt;
            std::vector<float> times;
            const size_t wide = track.what == Movement::Track::kTurn ? 4 : 3;
            if (track.bone < 0 || !lists.read(read_whole(field(sampler, "input"), -1), 1, times) || !lists.read(read_whole(field(sampler, "output"), -1), wide, track.numbers) || times.empty() ||
                track.numbers.size() != wide * times.size() || (movement.moments && movement.moments != static_cast<int>(times.size())))
                return fails("a movement is not as it should be");
            movement.moments = static_cast<int>(times.size());
            movement.seconds = times.back();
            if (movement.when.empty()) {
                for (const float time : times) movement.when.push_back(movement.seconds > 0 ? time / movement.seconds : 0);
            }
            movement.tracks.push_back(std::move(track));
        }
        movements.push_back(std::move(movement));
    }
    return true;
}

void HeroBody::keep_skin(bool small) {
    constexpr std::string_view kSmall = "small ";
    const auto is_small = [&](const Part& part) { return part.name.compare(0, kSmall.size(), kSmall) == 0; };
    small = small && std::any_of(parts.begin(), parts.end(), is_small);
    parts.erase(std::remove_if(parts.begin(), parts.end(), [&](const Part& part) { return is_small(part) != small; }), parts.end());
    std::vector<Corner> kept;
    for (Part& part : parts) {
        if (small) part.name.erase(0, kSmall.size());
        const auto from = corners.begin() + 4 * static_cast<std::ptrdiff_t>(part.first);
        part.first = static_cast<uint32_t>(kept.size() / 4);
        kept.insert(kept.end(), from, from + 4 * static_cast<std::ptrdiff_t>(part.quads));
    }
    corners = std::move(kept);
}

const HeroBody::Movement* HeroBody::movement(std::string_view name) const {
    const auto found = std::find_if(movements.begin(), movements.end(), [&](const Movement& one) { return one.name == name; });
    return found == movements.end() ? nullptr : &*found;
}

int HeroBody::bone(std::string_view name) const {
    const auto found = std::find_if(bones.begin(), bones.end(), [&](const Bone& one) { return one.name == name; });
    return found == bones.end() ? -1 : static_cast<int>(found - bones.begin());
}

HeroPose HeroBody::at_rest() const {
    HeroPose pose;
    pose.bones.resize(bones.size());
    for (size_t i = 0; i < bones.size(); i++) std::copy(std::begin(bones[i].from), std::end(bones[i].from), std::begin(pose.bones[i].at));
    return pose;
}

const HeroBody::Movement::Shown* HeroBody::Movement::face(float part) const {
    const Shown* now = nullptr;
    for (const Shown& one : faces) {
        if (one.from <= part) now = &one;
    }
    return now;
}

void HeroBody::pose(const Movement& movement, float part, HeroPose& to) const {
    to = at_rest();
    if (movement.when.empty()) return;
    const float moment = std::clamp(part, 0.0f, 1.0f);
    const auto after = std::upper_bound(movement.when.begin(), movement.when.end() - 1, moment);
    const size_t second = static_cast<size_t>(after - movement.when.begin()), first = second > 0 ? second - 1 : 0;
    const float far = movement.when[second] - movement.when[first], rest = far > 0 ? std::min((moment - movement.when[first]) / far, 1.0f) : 0;
    for (const Movement::Track& track : movement.tracks) {
        HeroPose::Bone& bone = to.bones[static_cast<size_t>(track.bone)];
        const float* const numbers = track.numbers.data();
        if (track.what == Movement::Track::kTurn) {
            const float *const a = numbers + 4 * first, *const b = numbers + 4 * second;
            bone.turn = between({a[0], a[1], a[2], a[3]}, {b[0], b[1], b[2], b[3]}, rest);
        } else if (track.what == Movement::Track::kSize) {
            bone.size = numbers[3 * first] * (1 - rest) + numbers[3 * second] * rest;
        } else {
            for (size_t k = 0; k < 3; k++) bone.at[k] = numbers[3 * first + k] * (1 - rest) + numbers[3 * second + k] * rest;
        }
    }
}

void HeroBody::bend(const HeroPose& pose, std::vector<float>& rows, const View& view) const {
    rows.resize(12 * bones.size());
    std::array<float, 12 * kMostBones> in_space;  // the same from 0, 0, 0
    for (size_t i = 0; i < bones.size(); i++) {
        const HeroPose::Bone& bone = pose.bones[i];
        const std::array<float, 9> turn = rows_of(bone.turn);
        float* const own = &in_space[12 * i];
        const float* const over = bones[i].parent >= 0 ? &in_space[12 * static_cast<size_t>(bones[i].parent)] : nullptr;
        for (size_t row = 0; row < 3; row++) {
            for (size_t column = 0; column < 3; column++) {
                float sum = over ? 0 : turn[3 * row + column];
                for (size_t k = 0; over && k < 3; k++) sum += over[4 * row + k] * turn[3 * k + column];
                own[4 * row + column] = sum * bone.size;
            }
            own[4 * row + 3] = over ? over[4 * row] * bone.at[0] + over[4 * row + 1] * bone.at[1] + over[4 * row + 2] * bone.at[2] + over[4 * row + 3] : bone.at[row];
        }
        for (const Turned& turned : view) {
            if (static_cast<int>(i) != turned.bone) continue;
            const std::array<float, 9> more = rows_of(turned.turn);
            for (size_t column = 0; column < 3; column++) {
                const float before[3] = {own[column], own[4 + column], own[8 + column]};
                for (size_t row = 0; row < 3; row++) own[4 * row + column] = more[3 * row] * before[0] + more[3 * row + 1] * before[1] + more[3 * row + 2] * before[2];
            }
        }
        float* const to = &rows[12 * i];
        for (size_t row = 0; row < 3; row++) {
            std::copy(own + 4 * row, own + 4 * row + 3, to + 4 * row);
            to[4 * row + 3] = own[4 * row + 3] - own[4 * row] * bones[i].at[0] - own[4 * row + 1] * bones[i].at[1] - own[4 * row + 2] * bones[i].at[2];
        }
    }
}

HeroBody::View HeroBody::holding(const HeroPose& pose, const Turned& head, double much) const {
    View view{head};
    if (head.bone < 0 || much <= 0) return view;
    std::vector<float> rows;
    bend(pose, rows, {});
    const auto joint = [&](int which) {
        const float* const row = &rows[12 * static_cast<size_t>(which)];
        const float* const at = bones[static_cast<size_t>(which)].at;
        const auto moved = [&](int k) { return static_cast<double>(row[4 * k] * at[0] + row[4 * k + 1] * at[1] + row[4 * k + 2] * at[2] + row[4 * k + 3]); };
        return Vector{moved(0), moved(1), moved(2)};
    };
    const Turn turn{head.turn.x, head.turn.y, head.turn.z, head.turn.w};
    const Vector neck = joint(head.bone);
    const std::pair<int, int> arms[] = {{bone("arm_l"), bone("hand_l")}, {bone("arm_r"), bone("hand_r")}};
    size_t next = 1;
    for (const auto& [arm, hand] : arms) {
        if (arm < 0 || hand < 0) continue;
        // Each arm turns around its shoulder as far as its hand has to go, on the shortest way.
        const Vector shoulder = joint(arm), before = unit(joint(hand) - shoulder), after = unit(neck + turned(joint(hand) - neck, turn) - shoulder), axis = cross(before, after);
        // One that he has let go hangs lower than his chin.
        const double there = std::clamp(joint(hand).y - neck.y - 0.5, 0.0, 1.0);
        const Turn goes = mix(Turn{}, even({axis.x, axis.y, axis.z, 1 + dot(before, after)}), much * there);
        view[next++] = {arm, {static_cast<float>(goes.x), static_cast<float>(goes.y), static_cast<float>(goes.z), static_cast<float>(goes.w)}};
    }
    return view;
}

HeroBody::Sizes HeroBody::turns(const HeroPose& pose, const View& view, std::vector<float>& to) const {
    to.resize(8 * bones.size());
    Sizes sizes;
    size_t grown = 0;
    std::array<Quaternion, kMostBones> turn;
    std::array<Way, kMostBones> joint;
    for (size_t i = 0; i < bones.size(); i++) {
        const HeroPose::Bone& bone = pose.bones[i];
        const bool hangs = bones[i].parent >= 0;
        const auto over = static_cast<size_t>(std::max(bones[i].parent, 0));
        const Quaternion before = hangs ? turn[over] : Quaternion{};
        const Way from = turned(before, {bone.at[0], bone.at[1], bone.at[2]});
        joint[i] = hangs ? Way{joint[over].x + from.x, joint[over].y + from.y, joint[over].z + from.z} : from;
        Quaternion q = before * bone.turn;
        for (const Turned& more : view) {
            if (static_cast<int>(i) == more.bone) q = more.turn * q;
        }
        // Its opposite is the same turn. What lies between two bones goes the short way round only if both are on the same side.
        if (q.x * before.x + q.y * before.y + q.z * before.z + q.w * before.w < 0) q = {-q.x, -q.y, -q.z, -q.w};
        turn[i] = q;
        const Way rest = turned(q, {bones[i].at[0], bones[i].at[1], bones[i].at[2]});
        const Quaternion way = Quaternion{(joint[i].x - rest.x) / 2, (joint[i].y - rest.y) / 2, (joint[i].z - rest.z) / 2, 0} * q;
        const float numbers[8] = {q.x, q.y, q.z, q.w, way.x, way.y, way.z, way.w};
        std::copy(std::begin(numbers), std::end(numbers), to.begin() + static_cast<std::ptrdiff_t>(8 * i));
        if (i == 0) sizes.all = bone.size;
        else if (bone.size != 1 && grown < sizes.grown.size()) sizes.grown[grown++] = {static_cast<int>(i), bone.size - 1};
    }
    return sizes;
}

}  // namespace beyond
