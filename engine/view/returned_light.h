// What walls, carpets, patches of sun and lava give back of their light, for whoever draws a room (light_net.h): the side that looks there is lighter and has their
// colour. Floors, walls and bodies read it from the canvas of the shadows (kReturned in floor_light_shaders.h), and whoever moves gets it from a copy here.
//
// It takes the place of a part of the light from everywhere, so a room is as light as without it: a little darker far from all light, and lighter beside it.
//
// The net of a room is made in small steps before the player comes there, and the workshop says when (workshop.h). Every light has a share of its own, which is
// multiplied with what that light is in this picture. So a fire flickers together with all that comes back from it, and one that goes out takes that along. As long
// as nobody would see a difference nothing is added up again.
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/lamps.h"
#include "view/light_net.h"
#include "view/lighting.h"
#include "view/quality.h"
#include "view/rooms.h"

namespace beyond {

class ReturnedLight {
public:
    ReturnedLight(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms) {}

    void open(Quality quality, const Atlas& atlas);  // Only the two best have any.
    void resize(const Atlas& atlas);                 // whose pictures have another size now
    void close();

    // --- For the workshop --------------------------------------------------------------------------------------------
    void look_at_rooms();                     // before a picture, once its rooms are known: some are gone
    bool needs(const RoomModel& room) const;  // whether a room has none, or only that of what it was before
    // Goes on with it, for so long, but at least one step. It is counted in what that takes on a PC, in thousandths of a millisecond (spare_time.h).
    // Gives what it took.
    float work_on(const RoomModel& room, const Lighting& lighting, float time);
    static constexpr float kStep = 100;
    size_t bytes_of(const RoomModel& room) const;

    // --- For the picture ---------------------------------------------------------------------------------------------
    // Adds up what comes back in this part of the engine's room, once its light is known. So many steps have passed since the last picture.
    void begin(const Lighting& lighting, const Rectangle& seen, int passed);
    void leave() { is_empty_ = true; }  // or the picture shows none of the rooms
    // Draws what it has of a part of the floors over a rectangle.
    void show(LightNet::Face face, const Rectangle& seen, const Rectangle& to) const;
    // So much of the light from everywhere it takes the place of in a room, whether there is any, and whether lava is a part of it.
    struct Taken {
        Colour light;
        float there = 0;
        bool burns = false;
    };
    Taken taken(int index) const;
    // What comes back to a place in this picture: for what is level there, and for what faces the east, the south and the west.
    using Faces = std::array<Colour, LightNet::kFaces>;
    Faces at(double x, double y) const;
    void put(double x, double y) const;  // the same for the present shader, which lights somebody who stands there
    void put_none() const;

private:
    // A light that gives something back, and how it falls. A lamp is known by its place.
    struct Light {
        // The main light, that from windows, the same in the morning (hour_rooms.h), what shines by itself, and lamps
        enum Kind : uint8_t { kKey, kSun, kMorning, kOwn, kLamp };
        Kind kind = kKey;
        float x = 0, y = 0, z = 0, reach = 0;
        bool is_broad = false;
        bool is_at(const Light& other) const { return kind == other.kind && x == other.x && y == other.y && z == other.z; }
        bool is_like(const Light& other) const { return is_at(other) && std::fabs(reach - other.reach) <= kAlike * other.reach; }
        static constexpr float kAlike = 0.25f;  // some reach further and less far all the time
    };
    static Light light_of(const Lamp& lamp) { return {Light::kLamp, lamp.x, lamp.y, lamp.z, lamp.reach, lamp.broad}; }
    static constexpr size_t kMostLights = 32;  // that are kept of a room
    // What comes back of one, in these parts of 1: of every row in a part of the net the first of `LightNet::kValues` numbers for all columns, then the second one
    // and so on. All sums are kept like that, too, because a processor adds up four or eight numbers side by side at once.
    static constexpr float kOne = 8192;
    struct Share {
        Light light;
        float there = 1;
        LightNet::Part part{};
        std::vector<uint16_t> values;
        Colour mean;
        float most = 0;      // of these
        Colour lit;          // by its lamps, in this picture
        Colour much, shown;  // of it in this picture, and when all of them were added up
    };
    // One in hand. It falls and comes back. What is no lamp falls once more and comes back again.
    struct Shining {
        Shining() = default;
        Shining(const Light& light, const LightNet& net);
        Light light;
        LightNet::Part part{};  // that gets any of it
        int row = 0, stage = 0;
        std::vector<Colour> patches;
        std::vector<float> values, first;
    };
    struct Next {
        enum Stage { kMeasure, kPaint, kLink, kEdges, kLights };
        Next(int columns, int rows, float x, float y) : net(columns, rows, x, y) {}
        int serial = 0, stage = kMeasure, row = 0;
        LightNet net;
        Lighting::Room how;
        Sunlight sun, morning;    // through the windows
        std::vector<Colour> own;  // what shines by itself
        bool burns = false;       // some of that is lava
        std::vector<Light> lights;
        Shining shining;
        std::vector<Share> shares;
    };
    struct Kept {
        int index = -1, floor = -1;  // of the room
        int serial = 0;              // of the model that this was made from
        std::unique_ptr<LightNet> net;
        std::vector<Share> shares;
        std::unique_ptr<Next> next;
        Shining shining;             // a lamp that is new here
        bool shines = false, burns = false;
        float there = 0;             // one that comes late appears softly
        bool is_new = true;
        Colour taken;
        float strength = 1, open = 1, shown_open = 1;
        Colour mean;  // of all that comes back in this picture
    };
    // That of a light, or of one at the same place, that reaches nearly as far.
    static Share* find_share(std::vector<Share>& shares, const Light& light);
    static bool can_have(const RoomModel& room);
    const Kept* find(int floor, int index) const;
    Kept& look_at(const RoomModel& room);
    void step(Kept& kept, const RoomModel& room);
    void paint(Next& next, const RoomModel& room, int row) const;
    struct Seen {
        Colour paint;
        float burns = 0;  // so much of it is lava
    };
    Seen look_at_tile(const Next& next, const RoomModel& room, int column, int row) const;
    static bool go_on(const LightNet& net, Shining& shining, const Lighting::Room* how, const std::vector<Colour>* own, int cells);
    static Share pack(const LightNet& net, Shining& shining);
    static bool is_lit(const Lamp& lamp) { return lamp.sum() > 0 && (lamp.fixed || lamp.broad); }  // and stands still
    void follow_lamps(Kept& kept, const RoomModel& room, const Lighting& lighting);
    float weigh(Kept& kept, const Lighting::Room& light, const Lighting& lighting, int passed) const;
    void add_up(Kept& kept);
    void add(const Share& share, const LightNet::Part& seen);
    void fill();

    Graphics& graphics_;
    const RoomModels& rooms_;
    bool is_on_ = false;
    // The faces side by side, each half of what it means. A graphics processor may still draw with the last one or two of these, and nobody shall wait for that.
    static constexpr int kInTurn = 3;
    int textures_[kInTurn] = {}, turn_ = 0;
    std::vector<Kept> kept_;
    // Of a part of the engine's room: this many cells, from these on. A few more than the pictures of the floors show.
    int columns_ = 0, rows_ = 0, column_ = 0, row_ = 0;
    bool is_empty_ = true;
    uint32_t version_ = 0, shown_version_ = 0;  // of the shares
    std::vector<int> now_, shown_;              // which rooms are in the picture, and where, now and when all was added up
    std::vector<float> sum_, cells_, between_;  // of what comes back: in the picture, in the net of one room, and between two rows of that
    std::vector<uint32_t> pixels_;
};

}  // namespace beyond
