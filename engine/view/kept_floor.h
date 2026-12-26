// The floor in front of the castle, where every adventure begins, as the title shows it before there is a game: the tiles of its two fields
// (kept_tiles.h) and who stands there. A Level can read all that instead of the game's own data, and then every part of the view takes this
// for the floor on which the player is. Both fields are one room here, because one sees them at once.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "draw/drawing.h"
#include "script/instance.h"
#include "script/names.h"
#include "view/room_cells.h"
#include "world/layers.h"

namespace beyond {

class World;

class KeptFloor {
public:
    // Both have to stay as long as this.
    KeptFloor(World& world, Drawing& drawing);

    // Makes the maps and those who stand there, as soon as the drawing knows its pictures. Nothing the second time.
    void open();

    static constexpr int kColumns = 32, kRows = 128, kRooms = 2;  // tiles, and rooms of the game, one before the other
    static constexpr double kLeft = 768, kTop = 512, kRight = kLeft + kColumns * kTile, kBottom = kTop + kRows * kTile;
    static constexpr double kWallX = 936, kWallY = 584;          // the foot of the cracked place in the castle's wall
    static constexpr double kWestLine = 632, kEastLine = 584;    // and that of the wall at both sides of the floor
    static constexpr double kHeroX = 896, kHeroY = 1494;         // where he stands when the player can move him

    static std::vector<uint32_t> tiles(int map);                          // of RoomTiles::Map, row by row. Empty for one without any
    TileMapThing* find_map(int map) const { return maps_[map].get(); }        // nullptr for one of these
    Instance* first(int object) const;                                        // or nullptr
    const Value* global(Name name) const { return name == light_ ? &is_light_ : nullptr; }
    std::vector<Door> holes() const;                                          // in the wall

    // All but the hero, whom the scripts draw, and the night.
    const std::vector<Instance*>& scenery() const { return scenery_; }

    void put_hero(double x, double y, const Value& light);  // with his light there, as his LanternPlace says it in the game
    // The game's lightning: how many steps are left until it strikes, -1 if it does not, and whether it does so now.
    void set_night(int wait, bool strikes);
    // Whether somebody has blown a hole into it. The bushes before it went as well.
    void open_wall(bool is_open);
    bool is_wall_open() const { return is_wall_open_; }

private:
    Instance* make(const char* object, double x, double y);

    World& world_;
    Drawing& drawing_;
    const Name light_;
    Value is_light_;
    std::unique_ptr<TileMapThing> maps_[RoomTiles::kMaps];
    std::vector<Ref<Instance>> things_;
    std::vector<Instance*> scenery_;
    Instance *hero_ = nullptr, *night_ = nullptr, *wall_ = nullptr;
    bool is_wall_open_ = false;
};

}  // namespace beyond
