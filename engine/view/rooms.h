// The rooms on screen as raised models (room_builder.h).
//
// Mostly there are one or two: the one that the player is in, and during a change the next one. But sometimes the camera flies over a
// whole floor, and then every room that it sees needs a model. All of them lie in the same room of the engine.
//
// Besides these it has rooms that are ready and wait: those that the player can come to next, and those that he has left. What builds them long
// before he comes is workshop.h.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/answers.h"
#include "view/camera.h"
#include "view/grit.h"
#include "view/level.h"
#include "view/matter.h"
#include "view/quality.h"
#include "view/room_builder.h"
#include "view/sheet.h"
#include "view/tile_pictures.h"
#include "view/wall_pictures.h"

namespace beyond {

class World;

class RoomModels {
public:
    // `kept` is for the Level.
    RoomModels(World& world, Graphics& graphics, const KeptFloor* kept = nullptr);

    // Before a picture with its upper left corner here: the rooms that are needed, built anew if their tiles have changed. These are sure to be there
    // then: all in the picture, complete; or only the one that the player is in, perhaps an old one (RoomModel::is_old); or none, as long as nobody sees
    // them. The workshop builds all others and paints the floors.
    enum class Sure { kComplete, kPresent, kNoRoom };
    void update(double x, double y, Sure sure = Sure::kComplete, int passed = 1);  // steps since the last picture
    // Instead of that for a kept floor, which is shown as a whole: builds a portion of it. False if nothing was left to do.
    bool prepare();
    // The first room on a software surface. On the New 3DS the next one can follow a piece at a time.
    const RoomModel* outline();
#if defined(__3DS__)
    const RoomModel* outline_at(int index) const { return find(index); }
    bool matches_outline(const RoomModel& model) const;
    std::unique_ptr<RoomBuilder> start_outline(int index);
    const RoomModel* finish_outline(std::unique_ptr<RoomBuilder> builder);
    void drop_outline(const RoomModel& model);
    void release_ground_picture(const RoomModel& room, bool upper);
    void release_relief_bake(const RoomModel& room);
    void release_bake(const RoomModel& room);
#endif
    // The same for the first room of an adventure, before there is a game that has it: that is the one in the south of this floor. The first update()
    // finds it there, or takes it away.
    bool expect(World& world, const KeptFloor& kept);
    // And for the player's room in a game that has made its floor, but has not been drawn yet.
    bool expect_here();
    void learn(const RoomModels& other) {
        pictures_ = other.pictures_;
        if (!grit_) grit_ = other.grit_;
    }  // that has read them already
    void clear();
    // How much there is to draw of what stands in them. A change takes all models away, but where the shapes are the same the floors stay painted.
    void use(const Fineness& fine);
    bool has_leaves() const { return fine_.leaves; }
    void see_plants_from(const PlantSight& sight) { sight_ = sight; }  // before the first model
    // The window shows so much more than the game's picture on each side. Under the open sky the next rooms are there, too. Indoors nobody sees anything of
    // them before he goes there.
    void see_beside(const TiltedCamera::Sides& more) {
        beside_ = more;
        reach_ = TiltedCamera::reach_of(more);
    }
    // And in a moment it may show so much. Every room is built for both, so that none has to be built anew when that happens.
    void reserve(const TiltedCamera::Sides& more) { reserved_ = more; }
    // A model that belongs to no room of the game, which stays until clear().
    void show(std::unique_ptr<RoomModel> model);
    // While the last pass of a slide draws only one room. Light and shadows have already been drawn for both.
    void show_only(const RoomModel* room) const { only_ = room; }
    void slide(bool on) { slides_ = on; }
    bool slides() const { return slides_; }
    // Calls `visit(room)` for all rooms in the picture. Of two rooms the one further north comes first: the walls of the other hide the
    // way between them.
    template <typename Visit>
    void each(Visit&& visit) const {
        if (only_) return visit(*only_);
        for (const std::unique_ptr<RoomModel>& room : models_) {
            if (room->present > 0) visit(static_cast<const RoomModel&>(*room));
        }
    }
    // The same for those that are only near, too.
    template <typename Visit>
    void each_model(Visit&& visit) const {
        for (const std::unique_ptr<RoomModel>& room : models_) visit(static_cast<const RoomModel&>(*room));
    }
    int count() const;                                               // of these
    Rectangle seen() const;                                          // around all of them
    // So large the flat pictures have to be for an eye that goes around the player: as the largest closed room of the floor together with the next one behind a
    // door, and so they stay while he goes from one to another. Under the open sky it sees more rooms than there can be pictures of.
    Size laid_around(int most) const;
    bool is_open_to_sky(const Level::Room& place) const;             // whether an eye that goes around sees all other rooms from there that are, too
    bool has_lava() const;                                           // whether one of them has some
    const RoomModel* current() const { return find(level_.here()); }  // or nullptr
    const RoomModel* next() const { return find(level_.next()); }     // to which the camera is on its way, or nullptr
    int place() const { return level_.floor() * 1000 + level_.here(); }  // another number for every room of the game
    int floor() const { return is_expected_ ? models_.front()->floor : level_.floor(); }
    // A window that shows more than the game's picture shows the whole of a room that comes or goes. How much light is on what is at a place there, and how
    // much of that is to be seen at all: the game brings everybody who is in the next room when one sets out for it, and takes those away who are in the old
    // one when one has arrived, so there they come and go softly on that way. On the way from hall to hall they do so in every window (Passing).
    struct Shown {
        float light = 1, there = 1;
    };
    Shown shown_at(double x, double y) const;
    // Whether a place lies beside the game's picture in a room that one is not on the way to. The game draws what is there as well, because it never shows it.
    bool is_elsewhere(double x, double y) const;
    const Level& level() const { return level_; }
    const Grit& grit() const {
        if (!grit_) grit_ = std::make_shared<Grit>();
        return *grit_;
    }  // the noise of all floors

    // Calls `draw(room, part)` for every room in the picture and all parts of its relief in one pass that reach between two rows.
    template <typename Draw>
    void each_part(Relief::Pass pass, double top, double bottom, Draw&& draw) const {
        each_drawn([&](const RoomModel& room) {
            for (const Relief::Part& part : room.relief.parts) {
                if (part.pass == pass && part.bottom >= top && part.top <= bottom) draw(room, part);
            }
        });
    }

    bool has_part(Relief::Pass pass, double top, double bottom) const {
        bool found = false;
        each_part(pass, top, bottom, [&](const RoomModel&, const Relief::Part&) { found = true; });
        return found;
    }

    // Whether any room in the picture has that floor. In a tall one that is the lower one alone.
    bool has_floor(bool upper) const {
        bool found = false;
        each([&](const RoomModel& room) { found = found || (upper ? !room.relief.tall : room.relief.tall || room.relief.below); });
        return found;
    }

    // As long as one of these is there, each_part(), each_props() and each_meadow() leave out the rooms that an eye behind the player does not see (camera.h). Under
    // the open sky the nearest come first, so that nothing is worked out of what they hide.
    class Watched {
    public:
        Watched(const RoomModels& rooms, const TiltedCamera& camera);
        // Or all but those that are `wanted`
        template <typename Wanted>
        Watched(const RoomModels& rooms, const TiltedCamera& camera, Wanted&& wanted) : rooms_(rooms) {
            if (!camera.is_around()) return;
            rooms.watched_.clear();
            rooms.each([&](const RoomModel& room) {
                if (wanted(room)) rooms.watched_.push_back(&room);
            });
            rooms.is_watched_ = true;
        }
        ~Watched() { rooms_.is_watched_ = false; }
        Watched(const Watched&) = delete;
        Watched& operator=(const Watched&) = delete;

    private:
        const RoomModels& rooms_;
    };

    // Of tall rooms, whose walls rise from the lower floor, everything on that floor is drawn later than in others.
    enum Which { kEvery, kPlain, kTall };
    static bool counts(const RoomModel& room, Props::Group group, Which which) {
        return which == kEvery || group >= Props::kOnUpper || room.relief.tall == (which == kTall);
    }
    // What rises over the walls of a hall (upper_storey.h) hides all that lies behind it. So the way from one hall to another leads through the dark, and nothing
    // is ever cut off that has light: what rises in the old one goes out before anything is seen of the new one, and then its black shapes dissolve. Both rooms
    // hang in the dark, with the passage between them. Of the old one nothing is left when what rises in the new one gets its light.
    struct Passing {
        float room = 1;               // how much light there is in a room,
        float above = 1, around = 1;  // on what rises over its walls, and on the solid stone around it,
        float rises = 1;              // and how much of what rises is there,
        static Passing after(double way);  // when so much of the way leads away from it: 0 to 1
    };
    static double way(const Level::Room& from, const Level::Room& to, double x, double y);  // of the game's picture with its corner here, from 0 to 1
    // Calls `draw(room, range)` for the scenery of a group whose feet lie between two rows.
    template <typename Draw>
    void each_props(Props::Group group, Which which, double from, double to, Draw&& draw, Props::Kind kind = Props::kBodies) const {
        each_drawn([&](const RoomModel& room) {
            if (!counts(room, group, which)) return;
            const Props::Range range = room.props.between(group, from, to, kind);
            if (range.count > 0) draw(room, range);
        });
    }
    bool has_props(Props::Group group, Which which, double from, double to, Props::Kind kind = Props::kBodies) const {
        bool found = false;
        each_props(group, which, from, to, [&](const RoomModel&, const Props::Range&) { found = true; }, kind);
        return found;
    }

    // The same for what grows on the ground there.
    template <typename Draw>
    void each_meadow(Meadow::Layer layer, Which which, double from, double to, Draw&& draw) const {
        each_drawn([&](const RoomModel& room) {
            if (!room.meadow_mesh || !counts(room, layer == Meadow::kOnLower ? Props::kOnLower : Props::kOnUpper, which)) return;
            const Props::Range range = room.meadow.between(layer, from, to);
            if (range.count > 0) draw(room, range);
        });
    }
    bool has_meadow(Meadow::Layer layer, Which which, double from, double to) const {
        bool found = false;
        each_meadow(layer, which, from, to, [&](const RoomModel&, const Props::Range&) { found = true; });
        return found;
    }

    // --- Questions about places --------------------------------------------------------------------------------------
    bool has_hole() const { return !holes_.empty(); }  // whether somebody has blown the castle's wall open
    const RoomModel* room_at(double x, double y) const;  // or nullptr
    double height_at(double x, double y, bool lower) const;
    double floor_at(double x, double y) const;  // of the floor on which somebody stands there, also in the way through a wall
    double ground_at(double x, double y, bool lower) const;  // how high sand or a carpet lies over that
    bool has_floor(double x, double y) const;  // false over holes and deep water, as the game sees it
    bool is_low(double x, double y) const;     // whether only the lower floor is there
    float dust_at(double x, double y, bool low) const;  // how much of it lies on that floor, from 0 to 1
    Liquid liquid_at(double x, double y) const;  // the water there,
    bool has_liquid(double x, double y) const { return liquid_at(x, y) != Liquid::kNone; }  // and whether there is some
    bool has_liquid(const Rectangle& part, bool lower) const;  // whether a rectangle overlaps water tiles on that floor
    bool is_ground(const Rectangle& part, bool lower) const;  // whether we have painted all of a floor there (ground_painter.h)
    bool is_covered(double x, double y, bool lower) const;  // whether tiles hide what stands on a floor in the flat picture
    bool hides(const Rectangle& part, float depth) const;   // and whether those before a layer hide every pixel of a part
    Matter::Kind matter_at(double x, double y, bool lower) const;  // what a floor is made of
    bool is_wall(double x, double y) const;    // also in the south of a room, where the model has none that would hide it
    bool is_closed(double x, double y) const;  // there is a wall, or what lies behind the walls at the end of a room, or no room
    // Where the model has what the flat picture shows on a wall. False if there is none.
    bool find_place(double x, double y, bool lower, Walls::Place& place) const;
    bool find_foot(double x, double y, bool lower, Walls::Place& foot) const;  // the point of the floor beside such a wall
    // For an eye that goes around him: he stands half of his width before a wall, or some of him would be in it. The game lets him go on where the flat picture
    // shows the side of that. In a way through a wall he goes in the middle, more or less. False where he can stay.
    bool stand_off(double x, double y, bool lower, Walls::Place& place) const;
    bool find_spot(double x, double y, bool lower, Spot& spot) const;
    bool find_roof(double x, double y, Spot& spot) const;
    bool is_dark(double x, double y) const;
    bool is_below_roof(double x, double y) const;
    bool has_shape(ThingShape shape, double left, double foot, bool lower) const;  // whether a piece of scenery with it stands exactly there
    bool is_on_stairs(double x, double y) const;
    // How much of the main light walls and scenery keep from something that stands there, from 0 to 1. Its shadows fall so far across and
    // down for every pixel of height.
    double shade_at(double x, double y, bool lower, double across, double down) const;
    // The way through a wall in which a place lies, and how deep. nullptr if it is in none.
    const Door* find_way(double x, double y, double& deep) const;
    const std::vector<Door>& doors() const { return doors_; }  // of the rooms that are awake, but not where only another player is
    bool find_frame(const Door& door, WallFrame& frame) const;  // the piece of a wall that it takes. False if there is none
    // The room and the piece of its wall where something hangs. nullptr if there is no wall.
    const RoomModel* find_hung(const WallPicture& picture, double left, double top, WallFrame& frame) const;
    // The place between the two flames of a light on a wall of this room whose lamp the game has there. False if it is another lamp.
    bool find_flames(const RoomModel& room, double x, double y, Vector& between) const;
    // How much of the top edge of a room is a wall, as far as a picture shows it that starts at this place.
    static double closed(const RoomModel& room, double x);
    static double rim(const RoomModel& room) { return std::clamp(closed(room, room.left) * 2 - 0.5, 0.0, 1.0); }

    // --- The tile maps -----------------------------------------------------------------------------------------------
    const TileSet* tile_set() const {
        const TileMapThing* const any = maps_[RoomTiles::kDecor] ? maps_[RoomTiles::kDecor] : maps_[RoomTiles::kFloor];
        return any ? &any->map.set() : nullptr;
    }
    const TilePictures& pictures() const { return pictures_; }  // of it, once there is one
    // Calls `visit(map, place)` for every tile of a liquid in a part of the rooms.
    template <typename Visit>
    void each_liquid(const Rectangle& seen, Visit&& visit) const {
        const auto tiles_to = [](double way, int most) { return std::clamp(static_cast<int>(std::ceil(way / kTile)), 0, most); };
        each([&](const RoomModel& room) {
            const Level::Room& place = room.place;
            const int left = tiles_to(seen.left - place.x - kTile, place.columns), right = tiles_to(seen.right - place.x, place.columns);
            const int top = tiles_to(seen.top - place.y - kTile, place.rows), bottom = tiles_to(seen.bottom - place.y, place.rows);
            for (const int map : {RoomTiles::kWalls, RoomTiles::kWaterLower, RoomTiles::kWater, RoomTiles::kLava, RoomTiles::kFloorLower}) {
                if (map == RoomTiles::kFloorLower && room.lava.right <= room.lava.left) continue;
                for (int row = top; row < bottom; row++) {
                    for (int column = left; column < right; column++) {
                        if (!choose_liquid(&shares_[map], place.column + column, place.row + row, tile(map, place.column + column, place.row + row))) continue;
                        const float x = static_cast<float>(place.x + column * kTile), y = static_cast<float>(place.y + row * kTile);
                        visit(map, Rectangle{x, y, x + kTile, y + kTile});
                    }
                }
            }
        });
    }
    // The number of one that shapes a room (RoomTiles::Map), -1 for another.
    int number_of(const TileMapThing& map) const;
    uint32_t version() const { return version_; }  // another one whenever the shares are others
    // Scenery is drawn into two pictures, so that nothing hides a part of it: what stands on furniture and what is over the player lies in
    // the second one. Whole pieces are in the first. The rest is without all of it, and there the floor goes on. It is also without tufts
    // of grass and liquids, which this view makes by itself.
    enum Share { kFirst, kSecond, kRest, kLiquid };
    TileChoice share(int map, Share share) const {
        constexpr decltype(TileChoice::choose) kChoices[] = {&choose_first, &choose_second, &choose_rest, &choose_liquid};
        return {&shares_[map], kChoices[share], version_};
    }
    // What a share has at a place of its map. 0 for nothing.
    uint32_t shown_tile(int map, Share share, int column, int row) const {
        const uint32_t there = tile(map, column, row);
        const TileChoice choice = this->share(map, share);
        return there ? choice.choose(choice.self, column, row, there) : 0;
    }
    const TileMap* tile_map(int map) const { return maps_[map] ? &maps_[map]->map : nullptr; }
    uint32_t changes() const { return changes_; }  // another number whenever one of their tiles is another one
    const Sheet& sheet() const { return sheet_; }

    // --- Rooms that get ready, by the game's numbers for them on this floor -------------------------------------------
    bool is_in_picture(int index) const;
    const RoomModel* find_ready(int index) const { return ready(index); }  // one with its shape, wherever it is. nullptr if there is none
    uint32_t olds() const { return olds_; }          // another number whenever one of them is old from now on, or no longer
    int built() const { return serial_; }            // so many there were since the program began, each new model of the same room counted
    float building_takes(int index);                 // the next step of one without, or of a new one in its place, in thousandths of a millisecond on
    void build(int index);                           //   a PC (spare_time.h), and this does it
    void begin_with(int index, const Rectangle& seen);  // what lies there of its floors is painted first (GroundWork::begin_with),
    int paint(int index, int texels, bool softly);      // a portion of them (GroundWork::step)
    // Those that wait, the one that was left first of all at the beginning
    const std::vector<std::unique_ptr<RoomModel>>& waiting() const { return waiting_; }
    void let_go(const RoomModel& room);              // one of these
    void give_up(const std::vector<int>& but);       // what was begun for all others
    bool has(int floor, int index) const;            // whether there is one, on any floor

private:
    static constexpr double kPictureWidth = 256, kPictureHeight = 224;  // the game's

    void put_aside();
    struct SharedMap {
        const RoomModels* models;
        int number;
    };
    struct Laid {  // what laid_around() depends on
        int floor = -1, rooms = 0, most = 0;
        bool around = false;
        bool operator==(const Laid& other) const { return floor == other.floor && rooms == other.rooms && most == other.most && around == other.around; }
    };

    template <typename Visit>
    void each_drawn(Visit&& visit) const {  // each() for what a picture shows of them
        if (!is_watched_) return each(visit);
        for (const RoomModel* const room : watched_) visit(*room);
    }
    const RoomModel* find(int index) const;
    RoomModel* ready(int index) const;
    double find_shade(double x, double y, bool lower, double across, double down) const;
    bool is_still(RoomModel& model, const Level::Room& place, bool changed);
    bool is_same(RoomModel& model, const Level::Room& place, bool changed);
    TiltedCamera::Sides land() const { return beside_.with(reserved_); }  // for so much beside the game's picture a room is built
    TiltedCamera::Sides beside(const Level::Room& place) const;   // so far beyond the game's picture it can be seen there,
    TiltedCamera::Sides land_at(const Level::Room& place) const;  // and for this there has to be land around it
    bool is_open(int index) const;  // whether it is a room under the open sky
    bool is_near(const Level::Room& place, double margin) const;
    bool is_shown(const RoomModel& model) const;
    bool sees_far(const Level::Room& place) const;
    const RoomModel* neighbour(const RoomModel& room, Relief::Side side) const;  // or nullptr
    void join(RoomModel& room, float passed) const;
    void light_up(bool is_first, float passed);
    void light(RoomModel& room, bool at_once, float passed, float most) const;
    RoomBuilder& builder_of(int index, const Level::Room& place);
    void want(int index, const Level::Room& place, bool whole);
    void fetch(int index, const Level::Room& place);
    void look_after_one();
    std::unique_ptr<RoomModel> finish(int index);
    void put(std::unique_ptr<RoomModel> model);
    bool read_pictures();
    bool build_early(const Level& level, int index);
    static bool paint_early(RoomModel& model);
    static int paint(RoomModel& model, int texels, bool softly);
    void add(std::unique_ptr<RoomModel> model);
    std::unique_ptr<RoomModel> take_out(size_t place);

    uint32_t tile(int map, int column, int row) const;
    uint32_t tile_at(int map, double x, double y) const;  // in the room
    const PropCell* cell_of(int map, int column, int row) const;
    const PropCell* scenery_of(int map, int column, int row) const;
    uint32_t bare_tile(int map, int column, int row) const;
    bool is_over_lava(int column, int row, uint32_t tile) const;
    static uint32_t choose_first(const void* map, int column, int row, uint32_t tile);
    static uint32_t choose_second(const void* map, int column, int row, uint32_t tile);
    static uint32_t choose_rest(const void* map, int column, int row, uint32_t tile);
    static uint32_t choose_liquid(const void* map, int column, int row, uint32_t tile);

    Graphics& graphics_;
    const Sheet sheet_;
    TilePictures pictures_;
    mutable std::shared_ptr<const Grit> grit_;
    const Level level_;
    const TileMapThing* maps_[RoomTiles::kMaps] = {};
    SharedMap shares_[RoomTiles::kMaps];
    std::vector<std::unique_ptr<RoomModel>> models_;  // from north to south
    std::vector<std::unique_ptr<RoomModel>> waiting_;  // of any floor. Nobody sees them, and only some tiles of theirs may be others now
    std::vector<std::unique_ptr<RoomBuilder>> builders_;  // of those that will be needed soon
    std::unique_ptr<Level> expected_;                 // with a room that the game does not have yet,
    std::unique_ptr<RoomBuilder> early_;              // which is built here before the first update(),
    bool is_expected_ = false;                        // and whether it is among the models
    std::vector<Door> awake_, doors_, holes_;   // the ways out of them: all that are awake, those of the player's own rooms, and what somebody has blown open
    double x_ = 0, y_ = 0;                      // the upper left corner of the picture,
    TiltedCamera::Sides beside_, reach_;        // and what the window shows around it, and how far the floor goes there,
    TiltedCamera::Sides reserved_;              // or what it may show in a moment,
    mutable const RoomModel* only_ = nullptr;
    bool slides_ = false;
    int leaving_ = -1;
    bool is_outside_ = false;                   // whether one is under the open sky, or on the way from there or to there
    std::vector<Level::Room> others_;           // in which other rooms are than those that one is in and goes to
    Mealtime mealtime_;                         // in the houses
    uint32_t changes_ = 0;                      // of all maps when the models were last compared with them
    uint32_t version_ = 0;                      // of the models,
    uint32_t olds_ = 0;                         // and of which of them are old
    // What things that stay where they are have asked for before.
    struct HungAt {
        const WallPicture* picture;
        double left, top;
        uint32_t number() const { return number_of_place(left, top); }
        bool operator==(const HungAt& other) const { return picture == other.picture && left == other.left && top == other.top; }
    };
    struct Hung {
        const RoomModel* room;
        WallFrame frame;
    };
    struct LampAt {
        const RoomModel* room;
        double x, y;
        uint32_t number() const { return number_of_place(x, y); }
        bool operator==(const LampAt& other) const { return room == other.room && x == other.x && y == other.y; }
    };
    struct Flames {
        bool any = false;
        Vector between;
    };
    struct ShadeAt {
        double x, y, across, down;
        bool lower;
        uint32_t number() const { return number_of_place(x, y) + lower; }
        bool operator==(const ShadeAt& other) const {
            return x == other.x && y == other.y && across == other.across && down == other.down && lower == other.lower;
        }
    };
    mutable Answers<HungAt, Hung, 64> hung_;
    mutable Answers<LampAt, Flames, 64> flames_;
    mutable Answers<ShadeAt, double, 1024> shades_;
    mutable Laid laid_;
    mutable Size laid_size_;
    int serial_ = 0;
    Fineness fine_;
    bool around_ = false;                       // they are for an eye that goes around (all_around.h)
    mutable std::vector<const RoomModel*> watched_;  // by Watched
    mutable bool is_watched_ = false;
    PlantSight sight_;
};

}  // namespace beyond
