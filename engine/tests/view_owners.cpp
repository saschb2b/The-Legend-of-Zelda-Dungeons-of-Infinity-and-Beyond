// Whether everything in the rooms of the game has the shadow that it needs, and every shadow its owner (docs/VIEW.md, "Shadows").
//
//   test_view_owners REFERENCE FOLDER [FLOOR ... | fights | things]
//
// REFERENCE is the folder that docs/TESTS.md describes, the game's saves go to FOLDER. The game goes through every room and opens the doors there, so that light
// comes in through them. Then it plays the beginning of the great fights, and at last one of every kind of thing appears beside the hero. With floors, `fights` or
// `things` it does only that. In each of the pictures that it looks at:
// - whatever stands has a shadow on its floor and is darkest at its foot, and whatever is in the air has its mark there, straight below;
// - nothing on a floor is dark without something that stands in the way of the light, and everything in a room falls one way. That goes for what moves, as it
//   lies on the canvas, and for what stands still, beside shadows that were found out slowly (shade_by_rays.h);
// - what a lamp has in its canvas lies behind somebody as seen from there, and whoever stands in its light has something there;
// - what the graphics chip finds out about a lamp that goes about is what slow rays through the heights of its room say, also for the light that comes in through a door;
// - no wall keeps the light of a lamp that hangs on it from the floor along its foot, and no door what is sent through it;
// - in the open a shadow goes on from one room into the next one, and in the window of a phone that is held upright every room is there that it shows;
// - the first picture after that phone was turned shows the land on both sides;
// - nothing has its light from a canvas or from numbers that somebody else has left there (left_behind.h).
// With TELL it lists all kinds of things and what became of them.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "draw_context.h"
#include "left_behind.h"
#include "library_engine.h"
#include "owners_of_lamps.h"
#include "script/native_code.h"
#include "shade_by_rays.h"
#include "system/real_files.h"
#include "view/air_marks.h"
#include "view/leaf_shade.h"
#include "view/model_files.h"
#include "view/read.h"

using namespace beyond;

namespace {

constexpr int kFloors = 13;
constexpr int64_t kFirst = 400, kEach = 24, kSettled = 20;  // steps: where the way through the rooms begins, those in each, and after so many it looks
constexpr int kWidth = 640, kHeight = 480;                  // of the window
constexpr int kRooms = 40;                                  // of a floor at most
constexpr int64_t kStays = 30;                              // steps of a thing that appears
constexpr int64_t kFight = 320;                             // and of a fight
constexpr int kVillage = 6, kOpen = 6;                      // its floor, and its rooms without walls, three beside each other and three south of these
constexpr int64_t kReady = 160;                             // steps until everything around one of them is ready
constexpr int64_t kOnPhone = kFirst + kOpen * kReady;       // Then the window is that of a phone, for the three in the north.

constexpr struct {
    int floor;
    const char *room, *begins;
} kFights[] = {{3, "boss", ""}, {7, "boss", ""}, {11, "boss", ""}, {13, "1", "202 set oBoss_Aghanim Intro 0\n202 set oBoss_Aghanim alarm.5 -1\n"}};

// It floats over a table, so it needs a mark there. Whatever else is on something lies on it.
constexpr std::string_view kFloats = "oItem_Kinstone_Main";

// Things that stand on a floor and may do so without a shadow.
constexpr std::string_view kNeedNone[] = {
    "oLinkRevive",     // it is the hero, who has one
    "oHouseDoor",      // a part of the wall of its house
    "oFinalBossGate",  // fire between two posts, which have one each
};

struct Kind {
    int shadows = 0, marks = 0, excused = 0, silent = 0;
    std::string excuse, where;
};

struct Findings {
    std::map<std::string, Kind> kinds;
    int pictures = 0, rooms = 0, pale = 0, stray = 0, twisted = 0, cut = 0, left = 0, shown = 0, missing = 0;
    bool is_turned = false;  // a phone, and the first picture was right
    double apart = 0;
    std::string where_pale, where_stray, where_twisted, where_cut, where_left, where_missing;
    std::set<std::pair<double, double>> borders;  // the middle of each that was seen
    LampFindings lamps;
};

struct Tour : TestEngine {
    std::string name;
    bool start(const std::string& reference, const std::string& folder, const std::string& commands, bool appears);
    bool step(int64_t number);
    void walk(Findings& all);
    void fight(Findings& all);
    void appear(Findings& all);
    void look_around(Findings& all);
    void look(Findings& all, bool at_rooms);
    void look_at_kinds(Findings& all, const std::string& where);
    void look_at_canvas(Findings& all, const std::string& where);
    void look_at_rooms(Findings& all, const std::string& where);
    void look_at_borders(Findings& all);
    void look_again(Findings& all, const std::string& where);
    void look_beside(Findings& all);
    Owner body_of(const Stand& stand) const;
    std::string name_of(const Stand& stand) const { return stand.object < 0 ? "what the view adds" : std::string(engine->game.objects[static_cast<size_t>(stand.object)].name); }
    std::string where() const;
    void finish();
    std::vector<int> objects;  // that appear
    int seen_room = -1;
};

bool descends(const Game& game, int object, int from) {
    for (; object >= 0 && static_cast<size_t>(object) < game.objects.size(); object = game.objects[static_cast<size_t>(object)].parent) {
        if (object == from) return true;
    }
    return false;
}

bool Tour::start([[maybe_unused]] const std::string& reference, [[maybe_unused]] const std::string& folder, const std::string& commands, bool appears) {
#ifdef BEYOND_SCRIPTS
    if (!open(reference + "/game", folder, program_folder() + "stage/beyond.pack", game_scripts, reference + "/original/game.droid")) return false;
#else
    return printf("this program has no scripts\n"), false;
#endif
    std::string all = commands, error;
    if (appears) {
        const Game& game = engine->game;
        for (const char* const family : {"oEnemy", "oItem", "oPickupObj", "oNPC", "oProjectile", "oSoldierWeapon", "oBomb", "oPotion_Thrown", "oFairy_Health", "oBone", "oRock"}) {
            const int from = find_object(game, family);
            for (int object = 0; from >= 0 && object < static_cast<int>(game.objects.size()); object++) {
                const auto& one = game.objects[static_cast<size_t>(object)];
                const bool is_piece = std::string_view(one.name).substr(0, 6) == "oBoss_";  // of somebody who only is there in his fight
                if (one.sprite >= 0 && !is_piece && descends(game, object, from) && std::find(objects.begin(), objects.end(), object) == objects.end()) objects.push_back(object);
            }
        }
        for (size_t i = 0; i < objects.size(); i++) {
            all += std::to_string(kFirst + static_cast<int64_t>(i) * kStays) + " spawn " + std::string(engine->game.objects[static_cast<size_t>(objects[i])].name) + " 30 -8\n";
        }
    }
    for (const char* const left : {"Users", "nova-menu.ini"}) files.remove(left, error);
    if (!files.write("nova-stage.txt", {reinterpret_cast<const uint8_t*>(all.data()), all.size()}, error) || !drawing.start(engine->game, test::CanvasesByName::find, error, true)) {
        return printf("%s\n", error.c_str()), false;
    }
    // A tour starts the engine without Play. Use the same packed models
    // for the shadows as the running game.
    ModelFiles::start([this](const std::string& path, std::vector<uint8_t>& to) { return files.read(path, to); });
    input.start(false);
    engine->picture.start(kWidth, kHeight);
    window.show_game_in({0, 0, kWidth, kHeight});
    engine->world.start();
    engine->scripts.globals().set("NovaHDView", 1);
    engine->scripts.globals().set("NovaHDQuality", 3);  // the first one that has a canvas for only what moves
    return true;
}

bool Tour::step(int64_t number) {
    input.begin_step(number);
    clock.begin_step(0);
    engine->scripts.globals().set("NovaHDView", number < 100 ? 0 : 1);  // not for the title and the menu
    engine->scripts.globals().set("NovaHDQuality", 3);
    if (!engine->world.step()) return false;
    test::CanvasesByName::begin();
    engine->picture.draw(clock.microseconds());
    return engine->hd_view.on();
}

std::string Tour::where() const {
    const RoomModel* const room = engine->hd_view.parts().rooms.current();
    return name + ":" + (room ? std::to_string(room->index) : "?");
}

void Tour::walk(Findings& all) {
    int64_t last = kFirst + kRooms * kEach;
    for (int64_t number = 0; number < last; number++) {
        const bool is_there = step(number);
        if (number == kFirst) {
            const Value floor = engine->scripts.globals().get("Level");
            const int rooms = floor.structure() ? static_cast<int>(floor.structure()->get("RoomCount").real()) : 0;
            check(rooms > 0, name + " has rooms");
            last = kFirst + std::min(rooms, kRooms) * kEach;
        }
        if (is_there && number >= kFirst && (number - kFirst) % kEach == kSettled) look(all, true);
    }
}

void Tour::fight(Findings& all) {
    constexpr int64_t kPace = 16;
    for (int64_t number = 0; number < kFirst + kFight; number++) {
        if (step(number) && number >= kFirst && number % kPace == 0) look(all, false);
    }
}

void Tour::appear(Findings& all) {
    int newest = 0;
    for (int64_t number = 0; number < kFirst + static_cast<int64_t>(objects.size()) * kStays; number++) {
        const int64_t after = number - kFirst;
        if (after >= 0 && after % kStays == 0) {
            // Whoever has come since the first of them goes again.
            if (after == 0) engine->world.lists.each(kAll, [&](Instance& instance) { newest = std::max(newest, static_cast<int>(instance.id)); });
            std::vector<Instance*> gone;
            engine->world.lists.each(kAll, [&](Instance& instance) {
                if (static_cast<int>(instance.id) > newest) gone.push_back(&instance);
            });
            for (Instance* const instance : gone) engine->world.destroy(*instance, false);
            engine->world.finish_events();
        }
        if (step(number) && after >= 0 && (after % kStays == 8 || after % kStays == 16 || after % kStays == 26)) look(all, false);
    }
}

void Tour::look_around(Findings& all) {
    for (int64_t number = 0; number < kOnPhone; number++) {
        if (step(number) && number >= kFirst && (number - kFirst) % kReady == kReady - 1) look_at_borders(all);
    }
    // The game's picture lies at its top, and below that are its buttons.
    window.show_game_in({0, 70, 540, 405});
    engine->picture.set_window(540, 405);
    engine->picture.set_whole({540, 1200, 0, 70});
    for (int64_t number = kOnPhone; number < kOnPhone + kOpen / 2 * kEach; number++) {
        if (step(number) && (number - kOnPhone) % kEach == kSettled) look_beside(all);
    }
    // Then it is turned. The first picture shows as much of the land to the left as to the right.
    window.show_game_in({240, 0, 720, 540});
    engine->picture.set_window(1200, 540);
    engine->picture.set_whole({1200, 540, 0, 0});
    const bool is_drawn = step(kOnPhone + kOpen / 2 * kEach);
    const TiltedCamera::Sides sides = engine->hd_view.parts().scene.camera.sides();
    all.is_turned = is_drawn && sides.left > 80 && std::fabs(sides.left - sides.right) < 1;
}

void Tour::look(Findings& all, bool at_rooms) {
    const std::string there = where();
    all.pictures++;
    look_at_kinds(all, there);
    look_at_canvas(all, there);
    std::vector<Owner> bodies;
    const HdView::Parts parts = engine->hd_view.parts();
    for (const Stand& stand : parts.stands) bodies.push_back(stand.type->shines() ? Owner{} : body_of(stand));
    all.lamps.look_at_movers(parts, drawing.graphics, bodies, there, [&](const Stand& stand) { return name_of(stand); });
    all.lamps.look_at_rooms(parts, drawing.graphics, there);
    if (at_rooms) all.lamps.look_at_walls(parts, there);
    if (at_rooms) all.lamps.look_at_doors(parts, drawing.graphics, there);
    if (at_rooms) look_at_rooms(all, there);
    if (at_rooms) look_again(all, there);
}

// The same picture once more, after numbers that belong nowhere. What changes with them had not got its own. Whatever only gets ready meanwhile, like a room beside this one, does not
// go back in the picture after that.
void Tour::look_again(Findings& all, const std::string& there) {
    const auto again = [&] {
        test::CanvasesByName::begin();
        engine->picture.draw(clock.microseconds());
        std::vector<uint8_t> pixels(static_cast<size_t>(kWidth * kHeight * 4));
        drawing.graphics.read(0, {0, 0, kWidth, kHeight}, pixels.data());
        return pixels;
    };
    const std::vector<uint8_t> before = again(), first = again();
    test::leave_shade_behind(drawing.graphics);
    const std::vector<uint8_t> second = again(), third = again();
    int other = 0, x = 0, y = 0;
    for (int i = 0; i < kWidth * kHeight; i++) {
        const auto differs = [&](const std::vector<uint8_t>& one) {
            const size_t at = static_cast<size_t>(i) * 4;
            return std::abs(one[at] - first[at]) + std::abs(one[at + 1] - first[at + 1]) + std::abs(one[at + 2] - first[at + 2]) > 6;
        };
        if (differs(before) || !differs(second) || differs(third)) continue;
        other++, x += i % kWidth, y += i / kWidth;
    }
    if (!other) return;
    all.left++;
    all.where_left = there + ", " + std::to_string(other) + " pixels of the window around" + at(x / other, y / other);
    if (std::getenv("TELL")) printf("left behind: %s\n", all.where_left.c_str());
}

// Why nothing on a floor has to say where something is. nullptr: it has to.
const char* excuse_of(const Stand& stand, const RoomModels& rooms, bool floats) {
    if (stand.type->kind != ThingType::kStanding || stand.is_painted()) return "is no thing that stands";
    if (stand.hung) return "hangs on a wall";
    if (stand.is_up() && (!floats || stand.cell.width == 0)) return "lies on something";
    if (stand.gate && stand.inside > 0) return "is in a door";
    if (stand.twin) return "is a part of the room";
    if (stand.type->held) return "is in a hand";
    if (stand.wading.deep > 0) return "stands in water";
    if (!stand.form && (stand.touch.half <= 0 || stand.figure.seen < 0.5f)) return "is not seen";
    if (stand.form && stand.cell.width == 0) return "is beside the picture";
    if (!rooms.has_floor(stand.touch.x, stand.spot.foot)) return "is over a hole";
    if (stand.type->shines()) return "shines";
    return nullptr;
}

void Tour::look_at_kinds(Findings& all, const std::string& there) {
    const HdView::Parts parts = engine->hd_view.parts();
    for (const Stand& stand : parts.stands) {
        Kind& kind = all.kinds[name_of(stand)];
        AirMarks::Mark mark;
        if (AirMarks::find(parts.scene.bodies(), stand, mark)) {
            kind.marks++;
        } else if (const char* const excuse = excuse_of(stand, parts.rooms, name_of(stand) == kFloats)) {
            kind.excused++;
            kind.excuse = excuse;
        } else if (stand.has_shadow() && stand.touch.air <= AirMarks::kStarts) {
            kind.shadows++;
        } else {
            kind.silent++;
            kind.where = there + at(stand.x, stand.y) + (stand.touch.air > AirMarks::kStarts ? " in the air" : "");
        }
    }
}

Owner Tour::body_of(const Stand& stand) const {
    const HdView::Parts parts = engine->hd_view.parts();
    Owner body;
    body.casts = stand.has_shadow() && !stand.twin;
    body.lower = body.casts && stand.low;
    body.upper = body.casts && !stand.low;
    if (stand.form) {
        if (stand.cell.width == 0) return {};
        const SolidThings::Hull& hull = parts.scene.bodies().hull(stand);
        body.x = stand.left + stand.spot.aside + static_cast<double>(hull.x);
        body.y = stand.spot.y + static_cast<double>(hull.y);
        body.wide = static_cast<double>(hull.wide);
        body.deep = static_cast<double>(hull.deep);
        body.tall = static_cast<double>(hull.tall);
        body.before_x = body.x, body.before_y = body.y + body.deep;
        const std::vector<SolidFaces::Foot>& feet = parts.scene.bodies().feet(stand);
        for (const SolidFaces::Foot& foot : feet) {
            const double x = stand.left + stand.spot.aside + foot.x, y = stand.spot.y + foot.y;
            if (&foot == &feet.front() || y + foot.deep > body.before_y) body.before_x = x, body.before_y = y + foot.deep;
            body.wide = std::max(body.wide, std::fabs(x - body.x) + foot.wide);
            body.deep = std::max(body.deep, std::fabs(y - body.y) + foot.deep);
        }
    } else {
        const Rectangle part = drawing.graphics.extent_of(stand.drawing).part;
        const double lowest = stand.wading.deep > 0 ? stand.spot.foot - stand.wading.deep : stand.touch.y - stand.touch.air;
        body.x = stand.touch.x + stand.spot.aside;
        body.y = stand.spot.y + stand.touch.y - stand.spot.foot;
        body.wide = std::max({stand.touch.half, stand.touch.x - static_cast<double>(part.left), static_cast<double>(part.right) - stand.touch.x});
        body.deep = std::clamp(stand.touch.half * 0.5, 2.0, 10.0);
        body.tall = std::max(lowest - static_cast<double>(part.top), 1.0) * kSolidRise;
        body.before_x = body.x, body.before_y = body.y + 1;
    }
    AirMarks::Mark mark;
    if (AirMarks::find(parts.scene.bodies(), stand, mark)) {
        body.mark_x = mark.x, body.mark_y = mark.y, body.mark_half = mark.half, body.mark_deep = mark.deep;
        body.lower = body.lower || mark.on_lower;
        body.upper = body.upper || mark.on_upper;
    }
    return body;
}

// Whether a place lies on the way of a shadow that goes so far from a foot.
bool is_on_way(double x, double y, const Owner& body, double across, double down, double soft) {
    const double long_way = std::hypot(across, down), part = long_way > 0 ? std::clamp(((x - body.x) * across + (y - body.y) * down) / (long_way * long_way), 0.0, 1.0) : 0;
    constexpr int kAround = 8;
    // A wide body is not round, so the ways of its edges count as well.
    for (int i = -kAround; i <= kAround; i++) {
        const double beside = std::clamp(part + i * 0.125, 0.0, 1.0);
        if (std::fabs(x - body.x - across * beside) <= body.wide + 3 + soft * beside && std::fabs(y - body.y - down * beside) <= body.deep + 3 + soft * beside) return true;
    }
    return false;
}

// A branch outside a window or a creature swimming overhead has no body in the room.
// Its shade must match the same moment on a separate canvas, in the main light alone.
std::vector<uint8_t> shade_from_above(const HdView::Parts& parts, Graphics& graphics, const ShaderSet& shaders, int width, int height) {
    std::vector<uint8_t> pixels;
    const auto before = graphics.settings();
    int canvas = 0;
    const auto begin = [&] {
        if (canvas) return;
        canvas = graphics.add_surface(width, height);
        graphics.set_target(canvas);
        graphics.set_colour_writes(true, true, true, true);
        graphics.set_blending(true);
        graphics.clear(0);
    };
    parts.rooms.each([&](const RoomModel& model) {
        const Sunlight& light = parts.lighting.room(model.index).sunlight;
        for (int i = 0; i < light.count; i++) {
            const RoomWindow& window = light.panes[i].window;
            if (window.style != RoomWindow::kBreach) continue;
            begin();
            FloorPair::each(parts.scene.atlas, [&](bool upper) {
                FloorPair::use(graphics, parts.scene.atlas, upper);
                const LeafField field = leaf_field_of(light, window, upper ? 0 : static_cast<float>(kLowerFloor));
                parts.scene.shadows().leaves().draw(field, parts.lighting.time());
            });
        }
    });
    if (parts.lighting.passing_shade.strength > 0) {
        begin();
        FloorPair::each(parts.scene.atlas, [&](bool upper) {
            FloorPair::use(graphics, parts.scene.atlas, upper);
            parts.lighting.passing_shade.draw(graphics, shaders);
        });
    }
    if (canvas) {
        graphics.reset_target();
        pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
        graphics.read(canvas, {0, 0, width, height}, pixels.data());
        graphics.remove_texture(canvas);
        graphics.set_settings(before);
    }
    return pixels;
}

void Tour::look_at_canvas(Findings& all, const std::string& there) {
    const HdView::Parts parts = engine->hd_view.parts();
    if (parts.lighting.rain()) return;  // the storm has shadows of another kind
    Graphics& graphics = drawing.graphics;
    const int canvas = parts.scene.shadows().canvas(), width = graphics.width(canvas), height = graphics.height(canvas);
    if (width <= 0 || height <= 0) return check(false, there + ": there is no canvas with shadows");
    std::vector<uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    graphics.read(canvas, {0, 0, width, height}, pixels.data());
    const auto overhead = shade_from_above(parts, graphics, engine->hd_view.shaders(), width, height);
    std::vector<Owner> bodies;
    for (const Stand& stand : parts.stands) bodies.push_back(body_of(stand));
    const Rectangle& seen = parts.scene.atlas.above;
    for (const bool upper : {false, true}) {
        if (upper && parts.scene.atlas.floors() < 2) break;
        const FloorPair::Mapping on = parts.scene.shadows().mapping(parts.scene.atlas, upper);
        const auto number = [](float value) { return static_cast<double>(value); };
        const auto pixel_of = [&](double x, double y) -> const uint8_t* {
            const int column = static_cast<int>((number(on.numbers[0]) + x * number(on.numbers[2])) * width), row = static_cast<int>((number(on.numbers[1]) + y * number(on.numbers[3])) * height);
            return column < 0 || row < 0 || column >= width || row >= height ? nullptr : &pixels[(static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(column)) * 4];
        };
        // The floor is darkest right beside a foot, and below what is in the air.
        for (size_t i = 0; i < bodies.size(); i++) {
            const Owner& body = bodies[i];
            const Stand& stand = parts.stands[i];
            if (!(upper ? body.upper : body.lower) || stand.figure.seen < 0.99f || (stand.touch.air > AirMarks::kStarts && stand.touch.air < 5)) continue;
            const bool flies = body.mark_half > 0, has_foot = !flies && body.casts && stand.touch.air <= 0.5 && (stand.form || stand.touch.half > 0);
            if (!flies && (!has_foot || stand.type->shines())) continue;  // A flame lights the floor below it.
            const double x = flies ? body.mark_x : body.before_x, y = flies ? body.mark_y : body.before_y;
            if (x < number(seen.left) + 12 || x > number(seen.right) - 12 || y < number(seen.top) + 12 || y > number(seen.bottom) - 12) continue;
            // The mark of a boomerang has its shape, and there may be floor in its middle.
            const int around = AirMarks::lies(stand) ? static_cast<int>(std::max(body.mark_half, body.mark_deep)) : 3;
            int darkest = 0;
            for (int row = -around; row <= around; row++) {
                for (int column = -around; column <= around; column++) {
                    if (const uint8_t* const pixel = pixel_of(x + column, y + row)) darkest = std::max<int>(darkest, pixel[0]);
                }
            }
            const int least = flies ? 200 : 110;
            if (darkest >= least) continue;
            all.pale++;
            all.where_pale = name_of(stand) + " in " + there + at(x, y) + " has only " + std::to_string(darkest) + " of 255";
            if (std::getenv("TELL")) printf("pale: %s\n", all.where_pale.c_str());
        }
        // Whatever is dark has an owner in the way of a light.
        constexpr int kEachPlace = 2, kDark = 44;
        for (double y = std::ceil(number(seen.top)) + 0.5; y < number(seen.bottom); y += kEachPlace) {
            for (double x = std::ceil(number(seen.left)) + 0.5; x < number(seen.right); x += kEachPlace) {
                const uint8_t* const pixel = pixel_of(x, y);
                if (!pixel || (pixel[0] < kDark && pixel[3] < kDark)) continue;
                const Lighting::Room& room = parts.lighting.room_at(x, y);
                const Slant& fall = room.main.fall;
                bool main = pixel[3] < kDark, near = pixel[0] < kDark;
                for (const Owner& body : bodies) {
                    if (main && near) break;
                    if (!(upper ? body.upper : body.lower)) continue;
                    if (body.casts && !main) main = is_on_way(x, y, body, static_cast<double>(fall.across) * body.tall, static_cast<double>(fall.down) * body.tall, static_cast<double>(fall.soft) * body.tall + 2);
                    if (near) continue;
                    constexpr double kAround = 10;
                    near = (body.casts && std::fabs(x - body.x) <= body.wide + kAround && std::fabs(y - body.y) <= body.deep + kAround) ||
                        (body.mark_half > 0 && std::fabs(x - body.mark_x) <= body.mark_half + 1 && std::fabs(y - body.mark_y) <= body.mark_deep + 1);
                    for (int lamp = 0; lamp < Lamps::kShadows && !near && body.casts; lamp++) {
                        const Lamp& fire = parts.lighting.lamps().at(lamp);
                        const double across = body.x - static_cast<double>(fire.x), down = body.y - static_cast<double>(fire.y), far = std::max(std::hypot(across, down), 1.0), length = body.tall / kSolidRise * 1.1;
                        near = fire.sum() > 0 && is_on_way(x, y, body, across / far * length, down / far * length, 0.2 * body.tall + 2);
                    }
                }
                if (!main && !overhead.empty()) main = overhead[static_cast<size_t>(pixel - pixels.data()) + 3] == pixel[3];
                if (main && near) continue;
                all.stray++;
                all.where_stray = there + at(x, y) + (upper ? " on the upper floor" : " on the lower floor") + (main ? "" : ", of the main light") + (near ? "" : ", of all light");
                if (std::getenv("TELL")) printf("stray: %s, %d %d %d %d\n", all.where_stray.c_str(), pixel[0], pixel[1], pixel[2], pixel[3]);
            }
        }
    }
}

// What stands still, in the room that the hero is in.
void Tour::look_at_rooms(Findings& all, const std::string& there) {
    const HdView::Parts parts = engine->hd_view.parts();
    const RoomModel* const model = parts.rooms.current();
    if (!model || model->index == seen_room || parts.lighting.room(model->index).rain) return;
    seen_room = model->index;
    all.rooms++;
    const Slant fall = Lighting::fall_in(*model, parts.lighting.room(model->index).dark, parts.lighting.hour_in(*model));
    for (const HeightMap* const heights : {&model->heights.lower, &model->heights.upper}) {
        if (heights->rises.empty() || !heights->any || (fall.across == 0 && fall.down == 0)) continue;
        RoomShadeBuilder builder(*heights, fall);
        while (builder.step()) {}
        const ShadeCompared compared = compare_shade(*heights, fall, builder.take(), 7);
        all.apart = std::max(all.apart, compared.apart);
        if (compared.without_owner + compared.missing <= compared.places / 400 && compared.apart < 0.03) continue;
        all.twisted++;
        all.where_twisted = there + at(compared.x, compared.y) + ": " + std::to_string(compared.without_owner) + " places are dark for no reason and " + std::to_string(compared.missing) + " lack their shade, of " + std::to_string(compared.places) +
            ", and the rest is " + std::to_string(compared.apart) + " apart";
        if (std::getenv("TELL")) printf("twisted: %s\n", all.where_twisted.c_str());
    }
}

// Nobody sees where a room of the village ends: on both sides of its border is the same light. That goes for all that are close to the picture.
void Tour::look_at_borders(Findings& all) {
    const HdView::Parts parts = engine->hd_view.parts();
    const ShadeMaps& shades = parts.scene.shades();
    const RoomModel* const model = parts.rooms.current();
    if (!model || !model->place.is_outdoors || shades.needs(*model)) return;
    const bool lower = model->heights.upper.rises.empty();
    struct Side {
        double x, y, along_x, along_y, out_x, out_y;
    };
    for (const Side& side : {Side{model->left, model->top, 1, 0, 0, -0.5}, Side{model->left, model->bottom, 1, 0, 0, 0.5}, Side{model->left, model->top, 0, 1, -0.5, 0}, Side{model->right, model->top, 0, 1, 0.5, 0}}) {
        const double length = side.along_x > 0 ? model->right - model->left : model->bottom - model->top, middle_x = side.x + side.along_x * length / 2, middle_y = side.y + side.along_y * length / 2;
        constexpr int kThin = 4;  // The shadow of a post that stands at the border may end there by itself.
        int places = 0, cut = 0, row = 0;
        for (double way = 0.5; way < length; way++) {
            const double x = side.x + side.along_x * way, y = side.y + side.along_y * way;
            const RoomModel* const other = parts.rooms.room_at(x + side.out_x, y + side.out_y);
            if (!other || !other->place.is_outdoors || shades.needs(*other)) continue;
            places++;
            const bool differs = std::fabs(shades.light_at(x - side.out_x, y - side.out_y, lower, 0) - shades.light_at(x + side.out_x, y + side.out_y, lower, 0)) > 0.5f;
            row = differs ? row + 1 : 0;
            cut += row > kThin;
        }
        if (places) all.borders.emplace(middle_x, middle_y);
        if (places && std::getenv("TELL")) printf("border: %s%s, %d of %d places are cut\n", where().c_str(), at(middle_x, middle_y).c_str(), cut, places);
        if (cut * 50 <= places) continue;
        all.cut++;
        all.where_cut = where() + at(middle_x, middle_y) + ": " + std::to_string(cut) + " of " + std::to_string(places) + " places";
        if (std::getenv("TELL")) printf("cut: %s\n", all.where_cut.c_str());
    }
}

// Wherever the window shows the floor of a room under the open sky, that room is there.
void Tour::look_beside(Findings& all) {
    constexpr double kApart = 8;
    const HdView::Parts parts = engine->hd_view.parts();
    const TiltedCamera& camera = parts.scene.camera;
    const std::vector<Level::Room> open = parts.rooms.level().open_rooms();
    for (double down = kApart / 2; down < camera.height(); down += kApart) {
        for (double across = kApart / 2; across < camera.width(); across += kApart) {
            const TiltedCamera::Place place = camera.place_at(across, down, 0);
            const bool is_in_room = std::any_of(open.begin(), open.end(), [&](const Level::Room& room) { return place.x >= room.x && place.x < room.right() && place.y >= room.y && place.y < room.bottom(); });
            if (!is_in_room) continue;
            all.shown++;
            const RoomModel* const room = parts.rooms.room_at(place.x, place.y);
            if (room && room->present > 0) continue;
            all.missing++;
            all.where_missing = where() + at(place.x, place.y);
        }
    }
}

void Tour::finish() {
    engine->world.stop();
    engine->picture.stop();
    ModelFiles::stop();
    engine.reset();
    drawing.stop();
    input.stop();
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) return printf("test_view_owners REFERENCE FOLDER [FLOOR ... | fights | things]\n"), 0;
    if (!test::open_context(kWidth, kHeight, false, false)) return 1;
    std::vector<int> floors;
    const bool every = count == 3;
    bool fights = every, things = every;
    for (int i = 3; i < count; i++) {
        const std::string_view word = arguments[i];
        if (word == "fights") fights = true;
        else if (word == "things") things = true;
        else floors.push_back(std::atoi(arguments[i]));
    }
    for (int floor = 1; every && floor <= kFloors; floor++) floors.push_back(floor);
    Findings all;
    for (const int floor : floors) {
        std::string commands = "2 play 0\n16 floor " + std::to_string(floor) + "\n300 safe\n";
        for (int room = 0; room < kRooms; room++) {
            const int64_t when = kFirst + room * kEach;
            commands += std::to_string(when) + " room " + std::to_string(room) + "\n" + std::to_string(when + 2) + " doors 1\n" + std::to_string(when + 4) + " doors 0\n";
        }
        Tour tour;
        tour.name = std::to_string(floor);
        if (!tour.start(arguments[1], arguments[2], commands, false)) return 1;
        tour.walk(all);
        tour.finish();
    }
    for (const auto& [floor, room, begins] : kFights) {
        if (!fights) break;
        Tour tour;
        tour.name = std::to_string(floor);
        const std::string commands = "2 play 0\n16 floor " + tour.name + "\n200 safe\n200 room " + room + "\n" + begins;
        if (!tour.start(arguments[1], arguments[2], commands, false)) return 1;
        tour.fight(all);
        tour.finish();
    }
    if (things) {
        Tour tour;
        tour.name = "6";
        if (!tour.start(arguments[1], arguments[2], "2 play 0\n16 floor 6\n300 safe\n320 room 3\n350 clear\n360 place 282 262\n", true)) return 1;
        tour.appear(all);
        tour.finish();
    }
    const bool has_village = std::find(floors.begin(), floors.end(), kVillage) != floors.end();
    if (has_village) {
        std::string commands = "2 play 0\n16 floor " + std::to_string(kVillage) + "\n300 safe\n";
        for (int room = 0; room < kOpen; room++) {
            const std::string when = std::to_string(kFirst + room * kReady), then = std::to_string(kFirst + room * kReady + 2);
            commands += when + " room " + std::to_string(room) + "\n" + then + " place 256 " + (room < kOpen / 2 ? "400" : "112") + "\n";
        }
        for (int room = 0; room < kOpen / 2; room++) {  // where the lower ones begin at the lower edge of a phone
            const int64_t when = kOnPhone + room * kEach;
            commands += std::to_string(when) + " room " + std::to_string(room) + "\n" + std::to_string(when + 2) + " place 256 230\n";
        }
        Tour tour;
        tour.name = std::to_string(kVillage);
        if (!tour.start(arguments[1], arguments[2], commands, false)) return 1;
        tour.look_around(all);
        tour.finish();
    }
    int told = 0;
    for (const auto& [name, kind] : all.kinds) {
        if (std::getenv("TELL")) printf("%-34s %4d shadows, %4d marks, %4d %s%s\n", name.c_str(), kind.shadows, kind.marks, kind.excused, kind.excuse.c_str(), kind.silent ? (", " + std::to_string(kind.silent) + " without, " + kind.where).c_str() : "");
        told += kind.shadows + kind.marks > 0;
        const bool needs_none = std::find(std::begin(kNeedNone), std::end(kNeedNone), name) != std::end(kNeedNone);
        check(kind.silent == 0 || needs_none, name + " stands there without a shadow, " + std::to_string(kind.silent) + " times, the last one in " + kind.where);
    }
    check(all.pale == 0, std::to_string(all.pale) + " times a foot or a mark was not dark, the last one of " + all.where_pale);
    check(all.stray == 0, std::to_string(all.stray) + " places were dark without an owner, the last one in " + all.where_stray);
    all.lamps.tell();
    check(all.twisted == 0, std::to_string(all.twisted) + " floors have wrong shadows of what stands still, the last one in " + all.where_twisted);
    check(all.cut == 0, std::to_string(all.cut) + " times shadows ended at the border of two rooms, the last time in " + all.where_cut);
    check(all.left == 0, "in " + std::to_string(all.left) + " rooms something had its light from what was drawn last, at last in " + all.where_left);
    for (const auto& [name, times] : test::CanvasesByName::wrong) check(false, name + " was not the same canvas for all shaders, " + std::to_string(times) + " times");
    check(all.borders.size() == (has_village ? 7 : 0), "between six rooms in two rows are seven borders, and it has seen " + std::to_string(all.borders.size()));
    check(all.missing == 0 && (all.shown > 0) == has_village, "of " + std::to_string(all.shown) + " places in the village that a phone shows " + std::to_string(all.missing) + " have no room, the last one in " + all.where_missing);
    check(all.is_turned == has_village, "the first picture after a phone was turned shows the land on both sides");
    printf("%d pictures of %d rooms, %d kinds of things with a shadow or a mark. What stands still is at most %.3f from slow rays.\n", all.pictures, all.rooms, told, all.apart);
    test::close_context();
    return result();
}
