#include "view/hero_figure.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/log.h"
#include "core/png.h"
#include "view/hero_shaders.h"
#include "view/shader_tools.h"
#include "view/shaders.h"

namespace beyond {

namespace {
constexpr float kDeep = 64;       // Nothing of him is further from his middle, in pixels of the game.
constexpr double kAround = 0.34, kInside = 0.18, kApart = 0.7;  // How wide his lines are, and how much nearer something is that has one

// Where the game draws what its hero has in his hand, so far to the right and down from the middle of his feet, for the first three pictures of the movement. Read off its
// picture with a ruler (engine/tools/models/hero/grips.py).
struct Grips {
    HeroMoment::Act act;
    struct Way {
        HeroFigure::Way at[3];
    } up, down, left, right;
};
constexpr Grips kGrips[] = {
    {HeroMoment::kRod, {{{-7, -11}, {-7, -15}, {-7.5f, -16}}}, {{{8, -10}, {8, -6}, {6.5f, -1}}}, {{{-3, -13}, {-9.5f, -6}, {-7, -3.5f}}}, {{{3, -13}, {9.5f, -6}, {7, -3.5f}}}},
    {HeroMoment::kHookshot, {{{-5, -19}, {-5, -19}, {-5, -19}}}, {{{5, 0}, {5, 0}, {5, 0}}}, {{{-9.5f, -5}, {-9.5f, -5}, {-9.5f, -5}}}, {{{9.5f, -5}, {9.5f, -5}, {9.5f, -5}}}},
    {HeroMoment::kBoomerang, {{{-7, -12}, {-7, -12}, {-7, -12}}}, {{{8, -9}, {8, -9}, {8, -9}}}, {{{5, -10}, {5, -10}, {5, -10}}}, {{{-5, -10}, {-5, -10}, {-5, -10}}}},
    {HeroMoment::kHoldingItem, {{{6, -14}, {6, -14}, {6, -14}}}, {{{6, -14}, {6, -14}, {6, -14}}}, {{{6, -14}, {6, -14}, {6, -14}}}, {{{6, -14}, {6, -14}, {6, -14}}}},
};

const HeroFigure::Way* grip_of(const HeroMoment& moment, HeroMoment::Way way) {
    for (const Grips& one : kGrips) {
        if (one.act != moment.act) continue;
        const Grips::Way& there = way == HeroMoment::kUp ? one.up : way == HeroMoment::kLeft ? one.left : way == HeroMoment::kRight ? one.right : one.down;
        return &there.at[std::clamp(static_cast<int>(moment.picture), 0, 2)];
    }
    return nullptr;
}

// To where he looks in the picture, for an eye that has gone around him so far
HeroMoment::Way seen_from(HeroMoment::Way way, double turn) {
    constexpr HeroMoment::Way kRound[] = {HeroMoment::kDown, HeroMoment::kRight, HeroMoment::kUp, HeroMoment::kLeft};
    const int own = static_cast<int>(std::find(kRound, kRound + 4, way) - kRound);
    return kRound[((own + static_cast<int>(std::lround(turn / 90))) % 4 + 4) % 4];
}

float part_of(float from, float to, float much) { return from + (to - from) * much; }

// Half as wide and high, each pixel out of four
Pixels halved(const Pixels& of) {
    Pixels picture{of.width / 2, of.height / 2, {}};
    picture.rgba.resize(static_cast<size_t>(picture.width) * static_cast<size_t>(picture.height) * 4);
    const size_t row = static_cast<size_t>(of.width) * 4;
    for (size_t y = 0, to = 0; y < static_cast<size_t>(picture.height); y++) {
        const uint8_t* from = &of.rgba[2 * y * row];
        for (int x = 0; x < picture.width; x++, from += 8) {
            for (size_t k = 0; k < 4; k++) picture.rgba[to++] = static_cast<uint8_t>((from[k] + from[k + 4] + from[k + row] + from[k + row + 4] + 2) / 4);
        }
    }
    return picture;
}

bool read_picture(const std::string& path, Pixels& picture) {
    std::vector<uint8_t> file;
    return HeroBody::read_file(path, file) && read_png({file.data(), file.size()}, picture);
}

int texture_of(Graphics& graphics, Pixels picture, int side) {
    while (picture.width > side) picture = halved(picture);
    const int texture = graphics.add_texture(picture);
    graphics.add_smaller(texture);
    return texture;
}
}  // namespace

const char* HeroFigure::file_of(int character) {
    if (const char* const tried = std::getenv("BEYOND_HERO")) return tried;
    constexpr const char* kOwn[] = {"taper"};
    constexpr int kFirst = 9;
    const int which = character - kFirst;
    return which >= 0 && which < static_cast<int>(std::size(kOwn)) ? kOwn[which] : "";
}

bool HeroFigure::choose(const std::string& name, int rows) {
    // He is some forty pixels high in a small picture. All of his would take ten megabytes there for nothing.
    constexpr int kSmall = 540;
    const int side = rows <= kSmall ? 256 : rows <= 1200 ? 512 : 1024;
    const bool is_small = rows > 0 && rows <= kSmall;
    const std::string path = "models/heroes/" + name;
    if (name == name_ && is_small == is_small_) {
        if (is_there() && side != skin_) read_skin(path, side);
        return name.empty() || is_there();
    }
    close();
    name_ = name, is_small_ = is_small;
    if (name.empty()) return true;
    std::vector<uint8_t> file;
    std::string error = "its file is missing";
    if (!graphics_.has_depths()) error = "this device has no depths";
    else if (HeroBody::read_file(path + ".glb", file) && body_.read({file.data(), file.size()}, error)) {
        body_.keep_skin(is_small);
        read_skin(path, side);
        if (colour_ && shape_) mesh_ = graphics_.add_mesh(body_.corners.data(), body_.corners.size() / 4);
        else error = "its pictures are missing";
    }
    if (mesh_) {
        add_shaders();
        body_.corners = {};
        motion_.begin(body_);
        feels_.begin();
        hat_ = body_.bone("hat"), crown_ = {};
        head_ = body_.bone("head"), shield_ = body_.bone("shield"), hand_ = body_.bone("hand_l"), eyes_ = body_.bone("eyes"), sideways_ = body_.movement("aside");
        return true;
    }
    log_line("The hero %s cannot be drawn: %s", name.c_str(), error.c_str());
    close();
    name_ = name;
    return false;
}

void HeroFigure::read_skin(const std::string& path, int side) {
    if (shape_) graphics_.remove_texture(shape_);
    skin_ = side;
    Pixels picture;
    shape_ = read_picture(path + "-shape.png", picture) ? texture_of(graphics_, std::move(picture), side) : 0;
    read_colours(path);
}

void HeroFigure::read_colours(const std::string& path) {
    if (colour_) graphics_.remove_texture(colour_);
    colour_ = 0;
    Pixels picture;
    if (!read_picture(path + "-colour.png", picture)) return;
    dye(picture);
    colour_ = texture_of(graphics_, std::move(picture), skin_);
}

// The cloth keeps its light and dark places.
void HeroFigure::dye(Pixels& picture) const {
    const auto bright = [](float red, float green, float blue) { return 0.3f * red + 0.59f * green + 0.11f * blue; };
    for (size_t kind = 0; kind < std::min(body_.dyes.size(), std::size(worn_)); kind++) {
        const auto& levels = body_.dyes[kind];
        const auto level = static_cast<size_t>(std::max(worn_[kind], 0));
        if (level == 0 || level >= levels.size()) continue;
        const float usual = 1 / std::max(bright(levels[0][0], levels[0][1], levels[0][2]), 1.0f);
        for (size_t i = 0; i + 3 < picture.rgba.size(); i += 4) {
            uint8_t* const at = &picture.rgba[i];
            if ((at[3] & 3) != kind + 1) continue;
            const float much = std::pow(bright(at[0], at[1], at[2]) * usual, 0.85f);
            for (size_t k = 0; k < 3; k++) at[k] = static_cast<uint8_t>(std::min(levels[level][k] * much, 255.0f));
        }
    }
}

void HeroFigure::add_shaders() {
    if (shaders_[0] >= 0) return;
    const std::string first = kPrecision, sloped = "#define SLOPES\n";
    texts_ = {first + kHeroVertex, first + kHeroFragment, first + sloped + kHeroVertex, first + sloped + kHeroFragment, first + kPlainVertex, first + kHeroPaintFragment, first + kHeroShapeFragment,
              first + kHeroPixelsFragment, first + kHeroBorderFragment};
    shaders_[kColours] = graphics_.add_shader("hero's colours", texts_[0], texts_[1]);
    shaders_[kSlopes] = graphics_.add_shader("hero's surface", texts_[2], texts_[3]);
    shaders_[kPaint] = graphics_.add_shader("hero in his cell", texts_[4], texts_[5]);
    shaders_[kShape] = graphics_.add_shader("hero's shape in his cell", texts_[4], texts_[6]);
    shaders_[kPixels] = graphics_.add_shader("hero of pixels", texts_[4], texts_[7]);
    shaders_[kBorder] = graphics_.add_shader("line around his pixels", texts_[4], texts_[8]);
}

void HeroFigure::close() {
    for (int* const texture : {&colour_, &shape_, &seen_[0], &seen_[1], &small_}) {
        if (*texture) graphics_.remove_texture(*texture);
        *texture = 0;
    }
    if (mesh_) graphics_.remove_block(mesh_);
    mesh_ = side_ = 0;
    sideways_ = nullptr;
    body_ = {};
    name_.clear();
}

void HeroFigure::step(const HeroMoment& moment, int passed) {
    motion_.step(body_, moment, passed);
    feels_.step(moment, aside_, passed, &motion_);
    if (moment.act == HeroMoment::kNone) return;
    shown_ = moment;
    const int worn[] = {moment.gear.tunic, moment.gear.gloves + 1, moment.gear.place};
    if (body_.dyes.empty() || !mesh_ || std::equal(std::begin(worn), std::end(worn), worn_)) return;
    std::copy(std::begin(worn), std::end(worn), worn_);
    read_colours("models/heroes/" + name_);
}

// From above a hat hides the face below it. So he lifts his to who plays, so far that its brim stands around his face like a frame. A little less, and one would look along the brim: it was a
// stick through his head. To the side he lifts it less and turns it a part of the way. The lower the eye is, the less of all that. From behind a hat that leaves the face free would stand before
// his shoulders like a plate, so there he bows his head. `around`: where the eye is, from ahead of him. What he feels turns it, too.
HeroBody::Turned HeroFigure::face(double around, const TiltedCamera& camera, const Vector& right) {
    constexpr double kPi = 3.14159265358979, kLifts = 0.58, kAside = 0.2, kLow = 0.5, kHigh = 0.8, kLevel = 0.05;
    const double steep = std::clamp((camera.cosine() - kLow) / (kHigh - kLow), 0.0, 1.0) * motion_.looks();
    around = std::remainder(around, 2 * kPi);
    const HeroBody::Share& side = body_.shares[around < 0 ? 0 : 1];
    const double share = side.stands + (side.goes - side.stands) * motion_.going();
    const double half = std::copysign(std::min(std::abs(around), kPi - std::abs(around)) * share * steep / 2, around);
    const double away = std::min(std::cos(around), 0.0), bows = static_cast<double>(body_.bows) * kPi / 180 * std::clamp((camera.cosine() - kLevel) / (kHigh - kLow), 0.0, 1.0) * motion_.looks();
    const double beside = std::abs(std::sin(around)), lifts = kLifts * (1 - kAside * beside);
    const double lift = (lifts * (away < 0 ? beside : 1) * steep + bows * away * away) * (1 - motion_.holds()) / 2;  // A load needs the crown level from every side.
    const auto part = [](double number) { return static_cast<float>(number); };
    aside_ = -half * 360 / kPi;
    const double after = half + (feels_.turned() + motion_.leads()) * kPi / 360, leans = feels_.tilted() * (1 - motion_.holds()) * kPi / 360;
    const Quaternion turn{0, part(std::sin(after)), 0, part(std::cos(after))}, lean{0, 0, part(std::sin(leans)), part(std::cos(leans))}, back{part(-right.x * std::sin(lift)), part(-right.y * std::sin(lift)), part(-right.z * std::sin(lift)), part(std::cos(lift))};
    return {head_, back * turn * lean};
}

// No one shape of such a face is right from everywhere. From above the brows would hide eyes that lie as deep as they have to for who sees him from the side. So they slide back only there, and his
// nose, lips and chin come forward. His file says how far, as the first and the last moment of the movement "aside". `right`, `eye`: the ways of the picture. His bones have to be there already.
const HeroPose& HeroFigure::slid(const TiltedCamera& camera, const Vector& right, const Vector& eye) {
    constexpr double kFrom = 28, kTo = 58, kLow = 0.5, kHigh = 0.8;  // degrees, and as in `face`
    if (!sideways_ || head_ < 0) return motion_.pose();
    const float* const row = &rows_[12 * static_cast<size_t>(head_)];
    const Vector ahead{static_cast<double>(row[2]), static_cast<double>(row[6]), static_cast<double>(row[10])};
    const double turned = std::atan2(std::abs(dot(ahead, right)), dot(ahead, eye)) * 180 / 3.14159265358979, part = std::clamp((turned - kFrom) / (kTo - kFrom), 0.0, 1.0);
    const double much = part * part * (3 - 2 * part), low = 1 - std::clamp((camera.cosine() - kLow) / (kHigh - kLow), 0.0, 1.0);
    if (much <= 0) return motion_.pose();
    posed_ = motion_.pose();
    for (const HeroBody::Movement::Track& track : sideways_->tracks) {
        if (track.what != HeroBody::Movement::Track::kAt) continue;
        const float* const first = track.numbers.data();
        const float* const last = first + track.numbers.size() - 3;
        const auto goes = static_cast<float>(much * (track.bone == eyes_ ? low : 1));  // Under his brows deep eyes would be hidden from above.
        for (int k = 0; k < 3; k++) posed_.bones[static_cast<size_t>(track.bone)].at[k] += (last[k] - first[k]) * goes;
    }
    return posed_;
}

// Of what he has several of, only the one that he has now is there.
bool HeroFigure::is_worn(const HeroBody::Part& part) const {
    const auto is_one = [&](const char* kind, int level) { return part.name.rfind(kind, 0) != 0 || part.name == kind + std::to_string(level + 1); };
    if (part.name == "bow" || part.name == "string") return shown_.act == HeroMoment::kBow;
    if (part.name == "flame") return shown_.gear.is_lit;
    // "right eye open", "mouth smile"
    const auto is_what = [&](std::string_view kind, const char* what) { return part.name.rfind(kind, 0) != 0 || part.name.compare(kind.size(), std::string::npos, what) == 0; };
    const auto eye = [&](HeroFace::Side side) { return HeroFace::name_of(feels_.eye(side)); };
    if (!is_what("right eye ", eye(HeroFace::kHisRight)) || !is_what("left eye ", eye(HeroFace::kHisLeft)) || !is_what("mouth ", HeroFace::name_of(feels_.mouth()))) return false;
    return is_one("knife", shown_.gear.sword) && is_one("shield", has_shield() ? shown_.gear.shield : -1);
}

void HeroFigure::look(const TiltedCamera& camera, const TiltedCamera::Point&, int fine) {
    const double turned = -(motion_.turned() + (camera.is_around() ? camera.turn() : 0)) * 3.14159265358979 / 180;
    const double level = camera.sine(), high = camera.cosine();  // the camera counts from straight above
    const Vector right{std::cos(turned), 0, -std::sin(turned)}, eye{std::sin(turned) * level, high, std::cos(turned) * level}, up = cross(eye, right);
    const auto put = [](const Vector& way, double more, float (&to)[4]) {
        to[0] = static_cast<float>(way.x), to[1] = static_cast<float>(way.y), to[2] = static_cast<float>(way.z), to[3] = static_cast<float>(more);
    };
    const double rows = 1 / camera.upright();
    put(right, 0, right_);
    put(up, rows, up_);
    put(eye, 1 / kDeep, eye_);
    fine_ = fine;
    const HeroBody::View view = body_.holding(motion_.pose(), face(turned, camera, right), motion_.holds());
    body_.bend(motion_.pose(), rows_, view);
    sizes_ = body_.turns(slid(camera, right, eye), view, turns_);
    const auto project = [&](size_t which, const float (&at)[3]) {
        const float* const row = &rows_[12 * which];
        const auto moved = [&](int k) { return static_cast<double>(row[4 * k] * at[0] + row[4 * k + 1] * at[1] + row[4 * k + 2] * at[2] + row[4 * k + 3]); };
        const Vector place{moved(0), moved(1), moved(2)};
        return Way{static_cast<float>(dot(place, right)), static_cast<float>(-dot(place, up) * rows)};
    };
    if (hat_ >= 0) {
        const auto hat = static_cast<size_t>(hat_);
        crown_ = project(hat, body_.bones[hat].at);
    }
    // A place in the box around what hangs on a bone, each of them from 0 to 1
    const auto seen = [&](size_t which, float x, float y, float z) {
        const HeroBody::Bone& bone = body_.bones[which];
        const float at[3] = {bone.at[0] + part_of(bone.low[0], bone.high[0], x), bone.at[1] + part_of(bone.low[1], bone.high[1], y), bone.at[2] + part_of(bone.low[2], bone.high[2], z)};
        return project(which, at);
    };
    double left = 0, top = 0, wide = 0, low = 0;
    for (size_t i = 0; i < body_.bones.size(); i++) {
        const HeroBody::Bone& bone = body_.bones[i];
        if (bone.low[0] > bone.high[0] || (static_cast<int>(i) == shield_ && !has_shield())) continue;
        for (int corner = 0; corner < 8; corner++) {
            const Way at = seen(i, corner & 1 ? 1.0f : 0.0f, corner & 2 ? 1.0f : 0.0f, corner & 4 ? 1.0f : 0.0f);
            left = std::min<double>(left, at.across), wide = std::max<double>(wide, at.across);
            top = std::min<double>(top, at.down), low = std::max<double>(low, at.down);
        }
    }
    off_ = {};
    const double turn = camera.is_around() ? camera.turn() : 0;
    const HeroMoment::Way way = seen_from(shown_.way, turn);
    if (const Way* const grip = hand_ >= 0 ? grip_of(shown_, way) : nullptr) {
        const Way fist = seen(static_cast<size_t>(hand_), 0.5f, 0.5f, 0.5f);
        off_ = {fist.across - grip->across, fist.down - grip->down};
    }
    const auto whole = [](double at) { return static_cast<int>(std::floor(at)); };
    box_ = {whole(left) - 1, whole(top) - 1, whole(wide) + 2, whole(low) + 2};
    box_.right = std::min(box_.right, box_.left + kWidest);
    box_.bottom = std::min(box_.bottom, box_.top + kTallest);
}

void HeroFigure::draw_body(int surface, Shader shader, int texture, const Area& part) {
    graphics_.set_target(surface);
    graphics_.set_view(0, 0, 1, 1, {0, 0, side_, side_});  // His lines look beyond the part that he needs.
    graphics_.clear(0);
    graphics_.clear_depth();
    graphics_.set_view(static_cast<float>(box_.left), static_cast<float>(box_.top), static_cast<float>(box_.right - box_.left), static_cast<float>(box_.bottom - box_.top), part);
    graphics_.set_depth(Graphics::kTested | Graphics::kHiding);
    graphics_.set_shader(shaders_[shader]);
    graphics_.set_uniform(graphics_.find_uniform(graphics_.shader(), "Bones"), turns_.data(), turns_.size());
    const auto as_large = [&](const char* name, const float(&way)[4]) { put(graphics_, name, {way[0] * sizes_.all, way[1] * sizes_.all, way[2] * sizes_.all, way[3]}); };
    as_large("Right", right_);
    as_large("Up", up_);
    as_large("Eye", eye_);
    std::array<float, 12> grows{};
    std::array<float, 3> grown{};
    for (size_t i = 0; i < grown.size(); i++) {
        const HeroBody::Sizes::Grown& one = sizes_.grown[i];
        const float(&joint)[3] = body_.bones[static_cast<size_t>(one.bone)].at;
        for (size_t k = 0; k < 3; k++) grows[4 * i + k] = joint[k];
        grows[4 * i + 3] = one.more;
        grown[i] = static_cast<float>(one.bone);
    }
    graphics_.set_uniform(graphics_.find_uniform(graphics_.shader(), "Grows"), grows.data(), grows.size());
    graphics_.set_uniform(graphics_.find_uniform(graphics_.shader(), "Grown"), grown.data(), grown.size());
    graphics_.set_filter(true);
    uint32_t first = 0, last = 0;  // what lies side by side at once
    for (const HeroBody::Part& one : body_.parts) {
        if (!is_worn(one)) continue;
        if (one.first != last) {
            if (last > first) graphics_.draw_mesh(mesh_, first, last - first, texture);
            first = one.first;
        }
        last = one.first + one.quads;
    }
    if (last > first) graphics_.draw_mesh(mesh_, first, last - first, texture);
    graphics_.set_depth(0);
    graphics_.set_filter(false);
    graphics_.reset_target();
}

// What lies around his cell is painted, too, because he may have been larger in the last picture.
void HeroFigure::finish(int to, Shader shader, const Area& own, int painted) {
    const Area cell{own.x, own.y, own.width + kGap, own.height + kGap};
    graphics_.set_target(to);
    graphics_.set_shader(shaders_[shader]);
    const float pixel = 1 / static_cast<float>(side_), page = 1 / static_cast<float>(graphics_.width(to)), rows = 1 / static_cast<float>(graphics_.height(to));
    const float around = pixel * static_cast<float>(std::max(kAround * fine_, 1.0)), inside = pixel * static_cast<float>(std::max(kInside * fine_, 0.8));
    put(graphics_, "Lines", {around, around, inside, inside});
    put(graphics_, "Step", static_cast<float>(kApart / (2 * kDeep)));
    put(graphics_, "Flash", is_struck() ? 1.0f : 0.0f);
    put_texture(graphics_, "Slopes", seen_[1], 0);
    put_texture(graphics_, "Depths", depths_[0], 0);
    const float wide = pixel * static_cast<float>(cell.width), tall = pixel * static_cast<float>(cell.height);
    if (painted) {
        put_texture(graphics_, "Painted", painted, 0);
        put(graphics_, "OnPage", {static_cast<float>(cell.x) * page, static_cast<float>(cell.y) * rows, page / pixel, rows / pixel});
    }
    put_part(graphics_, seen_[0], {static_cast<float>(cell.x), static_cast<float>(cell.y), static_cast<float>(cell.x + cell.width), static_cast<float>(cell.y + cell.height)}, {0, 0, wide, tall});
    graphics_.set_shader(-1);
    graphics_.reset_target();
}

void HeroFigure::make_surfaces() {
    const int side = std::max(kWidest, kTallest) * fine_;
    if (side == side_) return;
    for (int i = 0; i < 2; i++) {
        if (seen_[i]) graphics_.remove_texture(seen_[i]);
        seen_[i] = graphics_.add_surface(side, side);
        depths_[i] = graphics_.add_depth(seen_[i]);
    }
    side_ = side;
}

void HeroFigure::draw(int colours, int shapes, const Area& cell) {
    make_surfaces();
    const Area part{0, 0, cell.width, cell.height};
    const bool blending = graphics_.blending();
    graphics_.set_blending(false);
    draw_body(seen_[0], kColours, colour_, part);
    draw_body(seen_[1], kSlopes, shape_, part);
    finish(colours, kPaint, cell, 0);
    if (shapes) finish(shapes, kShape, cell, colours);
    graphics_.set_blending(blending);
}

// Each large pixel gets the colour that most of its samples have, and none in between, or he would look like a small photograph. Around him goes a line of one pixel.
void HeroFigure::draw_flat(int page) {
    const Graphics::Settings before = graphics_.settings();
    make_surfaces();
    if (!small_) small_ = graphics_.add_surface(kPage, kPage);
    box_ = {-kPage / 2, -kPageFeet, kPage / 2, kPage - kPageFeet};
    const int fine = kPage * fine_;
    graphics_.set_blending(false);
    draw_body(seen_[0], kColours, colour_, {0, 0, fine, fine});
    draw_body(seen_[1], kSlopes, shape_, {0, 0, fine, fine});
    const Rectangle all{0, 0, static_cast<float>(kPage), static_cast<float>(kPage)};
    const float part = static_cast<float>(fine) / static_cast<float>(side_), light = is_struck() ? 1.0f : 0.0f;
    graphics_.set_target(small_);
    graphics_.set_shader(shaders_[kPixels]);
    put(graphics_, "Sample", 1 / static_cast<float>(side_));
    put(graphics_, "Flash", light);
    const std::array<float, 8> eyes = eyes_on_page();
    graphics_.set_uniform(graphics_.find_uniform(graphics_.shader(), "Eyes"), eyes.data(), eyes.size());
    put_texture(graphics_, "Slopes", seen_[1], 0);
    put_part(graphics_, seen_[0], all, {0, 0, part, part});
    graphics_.reset_target();
    graphics_.set_target(page);
    graphics_.set_shader(shaders_[kBorder]);
    put(graphics_, "Pixel", 1 / static_cast<float>(kPage));
    put(graphics_, "Flash", light);
    put_part(graphics_, small_, all, {0, 0, 1, 1});
    graphics_.set_shader(-1);
    graphics_.reset_target();
    graphics_.set_settings(before);
}

// Of both the upper left pixel, the side of the white, away from the nose, and 1 if it looks at us, or 2 if it is shut
std::array<float, 8> HeroFigure::eyes_on_page() const {
    std::array<float, 8> to{};
    constexpr double kLeast = 0.1;  // An eye that looks past us further than that is a line.
    for (size_t i = 0; head_ >= 0 && i < std::min<size_t>(body_.eyes.size(), 2); i++) {
        const HeroBody::Eye& eye = body_.eyes[i];
        const float* const row = &rows_[12 * static_cast<size_t>(head_)];
        const auto along = [&](const float (&way)[4], bool is_place) {  // how far that is this way
            double sum = 0;
            for (int k = 0; k < 3; k++) {
                const float* const of = row + 4 * k;
                const float(&from)[3] = is_place ? eye.at : eye.way;
                sum += static_cast<double>(way[k] * (of[0] * from[0] + of[1] * from[1] + of[2] * from[2] + (is_place ? of[3] : 0)));
            }
            return sum;
        };
        to[4 * i] = static_cast<float>(std::floor(along(right_, true)) + kPage / 2);
        to[4 * i + 1] = static_cast<float>(std::floor(-along(up_, true) * static_cast<double>(up_[3])) + kPageFeet - 1);
        to[4 * i + 2] = along(right_, false) > 0 ? 1.0f : -1.0f;
        to[4 * i + 3] = along(eye_, false) <= kLeast ? 0.0f : feels_.is_shut(eye.at[0] > 0 ? HeroFace::kHisLeft : HeroFace::kHisRight) ? 2.0f : 1.0f;
    }
    return to;
}

// Lightning goes through him, and every other picture shows that.
bool HeroFigure::is_struck() const { return shown_.act == HeroMoment::kShock && static_cast<int>(shown_.picture) % 2 == 1; }

}  // namespace beyond
