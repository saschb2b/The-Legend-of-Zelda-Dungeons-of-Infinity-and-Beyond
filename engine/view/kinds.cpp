#include "view/kinds.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

#include "view/read.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

using Pixel = PixelKind;

// What the game's objects are, with all that descend from them. A later line wins. Everything else that stands somewhere is a thing.
constexpr struct {
    Pixel::Kind kind;
    const char* object;
} kObjects[] = {
    {Pixel::kFigure, "oLink"}, {Pixel::kFigure, "oLinkDeath"}, {Pixel::kFigure, "oLinkRevive"}, {Pixel::kFigure, "oSword"},
    {Pixel::kFigure, "oRod_Cane"}, {Pixel::kFigure, "oCape"}, {Pixel::kFigure, "oNPC"}, {Pixel::kFigure, "oNPC_OldLady"},
    {Pixel::kFigure, "oShopKeeper"}, {Pixel::kFigure, "oHeartGuy"}, {Pixel::kFigure, "oDeadHungryGuy"}, {Pixel::kFigure, "oPrisoner"},
    {Pixel::kFigure, "oFairy_Queen"}, {Pixel::kFigure, "oDwarfWorker"},
    {Pixel::kEnemy, "oEnemy"}, {Pixel::kEnemy, "oEnemy_Beamos_Eye"}, {Pixel::kEnemy, "oEnemy_Guru_Bar"}, {Pixel::kEnemy, "oEnemy_Lynel"},
    {Pixel::kEnemy, "oEnemy_Pikit_Tongue"}, {Pixel::kEnemy, "oEnemy_Pirugusu"}, {Pixel::kEnemy, "oZora"}, {Pixel::kEnemy, "oSoldierWeapon"},
    {Pixel::kItem, "oItem"}, {Pixel::kItem, "oItem_Kinstone_Main"}, {Pixel::kItem, "oGem"}, {Pixel::kItem, "oOrb"},
    {Pixel::kItem, "oWishStone"}, {Pixel::kItem, "oBossHeartCrystal"}, {Pixel::kItem, "oFairy_Health"}, {Pixel::kThing, "oItem_Treasure"},
    {Pixel::kShot, "oProjectile"}, {Pixel::kShot, "oBomb"}, {Pixel::kShot, "oIceShard"}, {Pixel::kShot, "oAghanim_MorphBall"},
    {Pixel::kPlant, "oBush"}, {Pixel::kLiquid, "oGemPondWater"}, {Pixel::kLiquid, "oWaterfall"},
    {Pixel::kDoor, "oDoor"}, {Pixel::kDoor, "oHouseDoor"}, {Pixel::kDoor, "oCastleWallDoor"}, {Pixel::kDoor, "oFinalBossGate"},
    {Pixel::kDoor, "oCurtain"}, {Pixel::kGround, "oFloorSwitch"}, {Pixel::kGround, "oMovingFloor"}, {Pixel::kGround, "oWarp"},
    // What only flies by
    {Pixel::kNone, "oEffects"}, {Pixel::kNone, "oLeaf_Outside"}, {Pixel::kNone, "oRainDrop"}, {Pixel::kNone, "oRainSplash"},
    {Pixel::kNone, "oPowder"}, {Pixel::kNone, "oStarfield"},
    {Pixel::kFlame, "oLampFlame"}, {Pixel::kFlame, "oMineFire"}, {Pixel::kFlame, "oSaveTentFire"}, {Pixel::kFlame, "oFireEffect"},
    {Pixel::kFlame, "oRodFireEffect"}, {Pixel::kFlame, "oFireTower"}, {Pixel::kFlame, "oFireIceTower"},
};

// --- Shaders ---------------------------------------------------------------------------------------------------------

constexpr const char* kNothing = "vec4 what_is_it() { return vec4(0.0); }\n";
constexpr const char* kIsAround = "vec4 what_is_it() { return vec4(PIXEL_AROUND, 2.0); }\n";
constexpr const char* kIsPlant = "vec4 what_is_it() { return vec4(PIXEL_PLANT, 1.0); }\n";
constexpr const char* kIsLiquid = "vec4 what_is_it() { return vec4(PIXEL_LIQUID, 1.0); }\n";
constexpr const char* kIsFlame = "vec4 what_is_it() { return vec4(PIXEL_FLAME, 1.0); }\n";
constexpr const char* kIsWall = "vec4 what_is_it() { return vec4(PIXEL_WALL, 1.0); }\n";
constexpr const char* kIsDoor = "vec4 what_is_it() { return vec4(PIXEL_DOOR, 1.0); }\n";
constexpr const char* kIsAsTold = "uniform vec4 Belongs;\nvec4 what_is_it() { return Belongs; }\n";

constexpr const char* kIsPool = "vec4 what_is_it() { return vec4(inside(pool_at(place)) > 0.0 ? PIXEL_LIQUID : PIXEL_GROUND, 1.0); }\n";

// Level with stones on it is the top of a wall, or a ledge around a lower floor.
constexpr const char* kIsRelief = R"(
vec4 what_is_it() {
    if (Wet.x > 0.0 && face.z > 0.93 && (lies > 0.5 ? hollow > 0.0 : texture2D(Water, OnWater.xy + world.xy * OnWater.zw).r > 0.5)) return vec4(PIXEL_LIQUID, 1.0);
    if (normalize(face).z < 0.6) return vec4(PIXEL_WALL, 1.0);
    return vec4(drawn.z > 0.5 ? PIXEL_TOP : PIXEL_GROUND, 1.0);
}
)";
constexpr const char* kIsDryRelief = R"(
vec4 what_is_it() {
    if (normalize(face).z < 0.6) return vec4(PIXEL_WALL, 1.0);
    return vec4(drawn.z > 0.5 ? PIXEL_TOP : PIXEL_GROUND, 1.0);
}
)";
// Of scenery its matter says what it is, or where it stands.
constexpr const char* kIsBody = R"(
varying float made;     // of which matter, and 32 more if its colours are of this view, as those of houses and of the castle's outer wall
uniform vec4 Belongs;   // below 0: scenery
uniform vec4 Doors[8];  // where they are in the rooms, and the stairs: left, top, right, bottom
uniform vec4 Steps[4];
bool is_in(vec4 place) { return world.x > place.x && world.y > place.y && world.x < place.z && world.y < place.w; }
bool is_of(float matter) { return abs(mod(floor(made + 0.5), 32.0) - matter) < 0.5; }
vec4 what_is_it() {
    if (form.z > 5.5) return vec4(0.0);  // the shade of something, or water that runs down
    vec4 pixel = texture2D(gm_BaseTexture, at * Canvas.xy);
    if (special > 0.5 && special < 3.5 && form.z < 0.5 && pixel.r > 0.87 && pixel.r - pixel.b > 0.42) return vec4(PIXEL_FLAME, 1.0);
    if (Belongs.a >= 0.0) return Belongs;
    if (is_of(GRASS) || is_of(LEAVES)) return vec4(PIXEL_PLANT, 1.0);
    if (is_of(ROOF)) return vec4(PIXEL_TOP, 1.0);
    if (made > 31.5 || is_of(PLASTER)) return vec4(facing.z > 0.7 ? PIXEL_TOP : PIXEL_WALL, 1.0);
    for (int i = 0; i < 8; i++) {
        if (is_in(Doors[i])) return vec4(PIXEL_DOOR, 1.0);
    }
    for (int i = 0; i < 4; i++) {
        if (is_in(Steps[i])) return vec4(PIXEL_GROUND, 1.0);
    }
    return vec4(PIXEL_THING, 1.0);
}
)";
constexpr const char* kBodyCorners = R"(
varying float made;
void main() {
    place_it();
    made = kind + 32.0 * painted;
}
)";

constexpr struct {
    ShaderSet::Kind shader;
    const char* what;
} kSceneShaders[] = {
    {ShaderSet::kRelief, kIsRelief}, {ShaderSet::kReliefFloorDry, kIsDryRelief}, {ShaderSet::kReliefWallDry, kIsDryRelief}, {ShaderSet::kReliefWall, kIsRelief}, {ShaderSet::kBody, kIsBody}, {ShaderSet::kPlant, kIsPlant}, {ShaderSet::kMeadow, kIsPlant}, {ShaderSet::kAroundPlant, kIsPlant}, {ShaderSet::kAroundMeadow, kIsPlant},
    {ShaderSet::kCard, kIsAsTold}, {ShaderSet::kFigure, kIsAsTold}, {ShaderSet::kGameFigure, kIsAsTold}, {ShaderSet::kPaintedThing, kIsAsTold}, {ShaderSet::kFall, kIsLiquid}, {ShaderSet::kDrain, kIsLiquid}, {ShaderSet::kLake, kIsLiquid}, {ShaderSet::kSilt, kIsLiquid},
    {ShaderSet::kLava, kIsLiquid}, {ShaderSet::kFlame, kIsFlame}, {ShaderSet::kTorch, kIsFlame}, {ShaderSet::kEmber, kIsFlame}, {ShaderSet::kWay, kIsDoor},
    {ShaderSet::kBack, kIsAround}, {ShaderSet::kDistant, kIsAround}, {ShaderSet::kParticle, kNothing}, {ShaderSet::kSign, kNothing}, {ShaderSet::kRain, kNothing}, {ShaderSet::kThread, kNothing},
    {ShaderSet::kMist, kNothing}, {ShaderSet::kFog, kNothing}, {ShaderSet::kGroundFog, kNothing}, {ShaderSet::kStars, kNothing}, {ShaderSet::kGlow, kNothing}, {ShaderSet::kScreenLight, kNothing}, {ShaderSet::kSpot, kNothing}, {ShaderSet::kRill, kNothing},
    {ShaderSet::kSunbeam, kNothing}, {ShaderSet::kShaft, kNothing}, {ShaderSet::kWindow, kIsWall}, {ShaderSet::kStorey, kIsWall}, {ShaderSet::kFairyPool, kIsPool},
};

std::string with_main_as(std::string_view shader, const char* name) {
    std::string text(shader);
    const size_t main = text.find("void main");
    if (main != std::string::npos) text.replace(main, 9, std::string("void ") + name);
    return text;
}

// The colours and some matters by their names
std::string names() {
    std::string text;
    char line[80];
    for (const Pixel& kind : kPixelKinds) {
        std::string name = kind.name;
        std::transform(name.begin(), name.end(), name.begin(), [](char letter) { return static_cast<char>(letter - 'a' + 'A'); });
        std::snprintf(line, sizeof line, "#define PIXEL_%s vec3(%d.0, %d.0, %d.0) / 255.0\n", name.c_str(), kind.red, kind.green, kind.blue);
        text += line;
    }
    constexpr struct {
        const char* name;
        Matter::Kind matter;
    } kMatters[] = {{"GRASS", Matter::kGrass}, {"LEAVES", Matter::kLeaves}, {"ROOF", Matter::kRoof}, {"PLASTER", Matter::kPlaster}};
    for (const auto& [name, matter] : kMatters) {
        std::snprintf(line, sizeof line, "#define %s %d.0\n", name, static_cast<int>(matter));
        text += line;
    }
    return text;
}

}  // namespace

std::string Kinds::painting(std::string_view fragments, const char* what) {
    return with_main_as(fragments, "draw_it") + names() + (what ? what : kIsAsTold) +
        "void main() {\n"
        "    draw_it();\n"
        "    vec4 what = what_is_it();\n"
        "    gl_FragColor = vec4(what.rgb, 1.0) * step(0.5, gl_FragColor.a + what.a - 1.0);\n"
        "}\n";
}

Kinds::Kinds(Graphics& graphics, ShaderSet& shaders, const Game& game)
    : graphics_(graphics), shaders_(shaders), objects_(game.objects.size(), uint8_t{kUnknown}) {
    static_assert(std::size(kSceneShaders) == kScene);
    for (int(&others)[kScene] : others_) std::fill(std::begin(others), std::end(others), -1);
    for (const auto& [kind, name] : kObjects) {
        const int ancestor = find_object(game, name);
        for (size_t object = 0; ancestor >= 0 && object < objects_.size(); object++) {
            int kin = static_cast<int>(object);
            while (kin >= 0 && kin != ancestor) kin = game.objects[static_cast<size_t>(kin)].parent;
            if (kin == ancestor) objects_[object] = kind;
        }
    }
}

int Kinds::make(ShaderSet::Kind kind, const char* what) {
    const int original = shaders_[kind];
    const std::string_view corners = graphics_.vertex_text(original);
    const std::string& vertex = texts_.emplace_back(kind == ShaderSet::kBody ? with_main_as(corners, "place_it") + kBodyCorners : std::string(corners));
    const std::string& fragment = texts_.emplace_back(painting(graphics_.fragment_text(original), what));
    if (kind == ShaderSet::kGameFigure) return graphics_.add_variant(graphics_.find_shader("shd_PixelRender"), "kinds of the game's figures", vertex, fragment);
    return graphics_.add_shader("kinds of pixels", vertex, fragment);
}

void Kinds::exchange(bool begins) {
    int(&others)[kScene] = others_[static_cast<int>(shaders_.quality()) + (shaders_.is_around() ? kQualities : 0)];
    for (int i = 0; i < kScene; i++) {
        const auto& [kind, what] = kSceneShaders[i];
        if (!shaders_.has(kind)) continue;
        if (begins && others[i] < 0) others[i] = make(kind, what);
        others[i] = shaders_.exchange(kind, others[i]);
    }
}

void Kinds::put(PixelKind::Kind kind) const {
    const auto part = [](uint8_t value) { return static_cast<float>(value) / 255; };
    if (kind == PixelKind::kNone) return beyond::put(graphics_, "Belongs", {0, 0, 0, 0});
    const PixelKind& own = kPixelKinds[kind];
    beyond::put(graphics_, "Belongs", {part(own.red), part(own.green), part(own.blue), 1});
}

// Which of it belongs to a door or to stairs is told by the place.
void Kinds::put_scenery(const TiltedCamera& camera, const RoomModels& rooms) const {
    constexpr float kFrame = 6;     // so far that of a door reaches beyond its drawing
    constexpr double kBeside = 32;  // and so far beside the picture something can be that is still seen
    float doors[4 * 8] = {}, steps[4 * 4] = {};
    const auto add = [&](float* next, const float* end, double x, double y, double wide, double tall, float around) {
        if (x > camera.x + camera.width() + kBeside || y > camera.south() + kBeside || x + wide < camera.x - kBeside || y + tall < camera.north() - kBeside) return next;
        if (next == end) return next;
        next[0] = static_cast<float>(x) - around;
        next[1] = static_cast<float>(y) - around;
        next[2] = static_cast<float>(x + wide) + around;
        next[3] = static_cast<float>(y + tall) + around;
        return next + 4;
    };
    float *door = doors, *step = steps;
    rooms.each([&](const RoomModel& room) {
        for (const Doorway& doorway : room.doorways) door = add(door, std::end(doors), doorway.door.x, doorway.door.y, Door::kWide, Door::kWide, kFrame);
        for (const Stairs& stairs : room.relief.stairs) step = add(step, std::end(steps), room.left + stairs.x, room.top + stairs.y, 4 * kTile, stairs.height, 0);
    });
    beyond::put(graphics_, "Belongs", {0, 0, 0, -1});
    beyond::put(graphics_, "Doors", doors);
    beyond::put(graphics_, "Steps", steps);
}

void Kinds::show(int scene, const Rectangle& to, const Rectangle& part) const {
    const Graphics::Settings before = graphics_.settings();
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_blending(false);
    graphics_.set_colour_writes(true, true, true, false);  // the scene has rows there
    put_picture(graphics_, scene, to, 1, part);
    graphics_.set_settings(before);
}

PixelKind::Kind Kinds::kind_of(int object, const ThingType& type) const {
    if (type.kind == ThingType::kSky || type.kind == ThingType::kCover || type.falls) return PixelKind::kNone;
    // Somebody whom a thing shows has no object of his own.
    if (object < 0 || type.hero || type.held) return PixelKind::kFigure;
    return knows(object) ? static_cast<PixelKind::Kind>(objects_[static_cast<size_t>(object)]) : PixelKind::kThing;
}

}  // namespace beyond
