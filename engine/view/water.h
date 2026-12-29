// Water, blood and lava. This view takes the shape of the game's own tiles of them and finds how far every place in it is from the shore.
// Water lies on a floor, whose relief paints its surface and the bed below it (water_shaders.h). Lava is drawn before the lower floor and
// shines through where that is open. The tiles themselves are never seen.
//
// The canvas shows more of the room than the picture, so it stays as it is until the camera has gone some way. The next one lies further on in that way, and
// a part of it is painted in each picture until then: while the camera goes from room to room all of it would be too much for one.
#pragma once

#include <algorithm>
#include <bitset>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/look.h"
#include "view/particles.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/sheet.h"
#include "view/sheet_way.h"

namespace beyond {

struct LiquidLook {
    float deep[4];     // the colour of its depth, by which one knows its falls, and how much it shines by itself
    float shallow[4];  // its light colour, and how much silt lies in its corners
    float web[4];      // that of light on it, and whether its edge is of hewn stone
    float stream[4];   // so far it runs in a step to the east and to the south, how rough it is, and how much foam it has
    float on;          // how much brighter it is than the floor around it where the room is dark
    float takes[8] = {};   // so much of red, green and blue light loses in every pixel of it, and how deep it is: at its edge, and far from there
    float ground[4] = {};  // the colour of what lies on its bed, and which picture of the fine structures shows it. 0: the floor of the room goes on below it
    float lit[4] = {};     // how much the net of light on its bed is, how wide its meshes are, how bright the water itself, and how bright the bed
    float stones = 1.2f;   // how far its edge follows the stones of the floor where it lies free (free_pools.h)
    bool has_bed() const { return ground[3] > 0; }
};
// Every place has a water of its own, also that of the title, which is on no floor of the game.
constexpr int kTitlePlace = -1;
const LiquidLook& look_of(Liquid liquid, int floor, bool outdoors);

class Water {
public:
    // Side by side on the canvas, each of them like a picture of the atlas: what lies on both floors, and the lava below them.
    enum Place { kOnLower, kOnUpper, kLava, kPlaces };

    Water(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open(const Size& part);  // that of the flat pictures
    void close();

    // At the beginning of a picture. `version` is another one whenever a room has changed.
    void begin(const Atlas& atlas, uint32_t version);
    // Whether the shapes are wanted in this picture, and those that a map shows (RoomTiles::Map).
    bool wants_shapes() const { return begins_; }
    void see_shapes() const;  // looks at the part of the room that they are wanted of
    void add(int map, const Graphics::Recording& tiles) { shapes_.push_back({place_of(map), tiles}); }
    // Water that is not made of tiles, like the pond of the village's caves.
    void add_pond(bool upper, const Rectangle& place, Liquid liquid);
    // What the game draws over it, like blocks that are sunk into the floor. There it is open.
    void add_plate(bool upper, const Rectangle& place);
    // `is_busy`: something else is painted in this picture, too, that need not be painted in every one. Then this waits if it can.
    void draw(bool is_busy);
    // Rings run on it from legs and from what falls in. In the best qualities they are waves of its surface: they bend what one sees in it, and are not
    // drawn as particles.
    static bool is_wave(const Particle& particle) { return particle.shape == Particle::kRing && particle.seed == Particle::kWave; }
    bool carries(const Particle& particle) const { return is_wave(particle) && is_at(particle.x, particle.y); }
    void follow(const std::vector<Particle>& particles);
    void put_waves(bool upper) const;  // for the present shader
    // The lava of all rooms in the picture.
    void draw_lava(const Frame& frame) const;

    // What lies on a floor of a room, and how it looks there.
    Liquid liquid_of(const RoomModel& room, bool upper) const;
    const LiquidLook& look_in(const RoomModel& room, bool upper) const;
    int canvas() const { return canvases_[kShores]; }
    // Whether any of it, with its softest edge, lies on that canvas between two rows of the world. Ground without it need not ask how far the next shore is.
    bool reaches(bool upper, double top, double bottom) const;
    bool has_pond(bool upper) const { return pond_.liquid != Liquid::kNone && pond_.upper == upper; }
    bool is_dry() const { return clear_; }  // none was near the last picture
    // A place in the room times the last two plus the first two is its place there, from 0 to 1.
    FloorPair::Mapping mapping(Place place) const;

private:
    // The shape, the same with soft and with very soft edges, which need fewer pixels, and what is made of all three.
    enum Canvas { kShapes, kWideAcross, kWide, kSoftAcross, kSoft, kShores, kCanvases };
    int width() const { return kPlaces * part_.width; }
    static constexpr int kCoarse[kCanvases] = {1, 4, 4, 2, 2, 1};  // so many pixels of the room are one of it
    // The parts of the canvas that a liquid reaches. Most rooms have little of it.
    static constexpr int kPart = 32, kMost = 36;  // pixels, and so many of them side by side at most
    int columns() const { return part_.width / kPart; }
    int rows() const { return (part_.height + kPart - 1) / kPart; }
    using Parts = std::bitset<kPlaces * kMost * kMost>;
    static size_t number_of(int place, int row, int column) { return static_cast<size_t>((place * kMost + row) * kMost + column); }
    bool is_at(float x, float y) const;
    static Place place_of(int map) { return map == RoomTiles::kLava || map == RoomTiles::kFloorLower ? kLava : map == RoomTiles::kWaterLower ? kOnLower : kOnUpper; }
    Parts find_parts() const;
    std::vector<int> rooms_in(const Rectangle& part) const;
    bool is_past(const Atlas& canvas) const { return across_.is_past(canvas.above.left) || down_.is_past(canvas.above.top); }
    float lasts() const { return std::min(across_.lasts(atlas_.above.left), down_.lasts(atlas_.above.top)); }
    void draw_shapes();
    void paint_part();
    void draw_canvases(Canvas first, Canvas last);
    void draw_parts(Canvas from, Canvas to);
    struct Shape {
        Place place;
        Graphics::Recording tiles;
    };
    struct Patch {
        bool upper = false;
        Rectangle place;
        Liquid liquid = Liquid::kNone;
        bool operator==(const Patch& other) const {
            return upper == other.upper && liquid == other.liquid && place.left == other.place.left && place.top == other.place.top &&
                place.right == other.place.right && place.bottom == other.place.bottom;
        }
    };

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int canvases_[kCanvases] = {};
    Size part_;                  // of each of the pictures side by side on them
    Atlas atlas_;                // the part of the room on them
    uint32_t version_ = 0;
    bool stale_ = true, clear_ = false;
    Parts parts_;                // of the canvas as it is now
    // The next one. First its shape is painted, with the softest edges, then the other soft ones, and then the shores, which are made of all that.
    static constexpr int kParts = 3;
    int done_ = 0;               // of these
    bool begins_ = false;        // in this picture, if that has time for it
    Atlas ahead_;
    Parts parts_ahead_;
    std::vector<int> rooms_there_;  // RoomModel::serial of those on it
    SheetWay across_, down_;
    std::vector<Shape> shapes_;  // of this picture
    Patch pond_, drawn_pond_;
    std::vector<Patch> plates_, drawn_plates_;
    static constexpr int kWaves = 8;      // so many at a time on every floor
    float waves_[2][4 * kWaves] = {};     // where the middle of each is, how wide it is and how high, the highest first
};

}  // namespace beyond
