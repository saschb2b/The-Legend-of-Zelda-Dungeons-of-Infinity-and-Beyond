// Who comes to the village only at some time of the year (season.h): bees at its bushes at midsummer, fireflies between its trees and hedges as soon as it is dark there, and three bats over
// a roof in the last days of October. All of them are small, keep away from everybody and mean nothing, like the rest of the quiet life (life.h).
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/chance.h"
#include "view/lighting.h"
#include "view/particle_drawing.h"
#include "view/particles.h"
#include "view/rooms.h"
#include "view/things.h"

namespace beyond {

class SeasonLife {
public:
    explicit SeasonLife(const RoomModels& rooms) : rooms_(rooms) {}

    void clear();
    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        const std::vector<Stand>& stands;
        float much = 1;  // of everything, in this quality
    };
    void enter(const RoomModel& room, const Now& now);
    void step(const Now& now);  // one of the game's
    void draw(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const;

private:
    // One stays around a place, and shines for a while again and again.
    struct Firefly {
        Particle home;
        float own = 0;                // tells it from others, from 0 to 1
        float light(int clock) const;  // now, from 0 to 1
    };
    // Something in bloom, or a place on it
    struct Blossom {
        float x = 0, y = 0, z = 0;
        Particle::Depth depth;  // of a bee that visits it. Whatever has its place further north than `row` is behind that one.
    };
    struct Bee {
        static constexpr int kScenery = -1;
        int bush = kScenery;    // the instance that it visits. The others visit hedges and trees.
        Blossom last, next;     // between these two it is now,
        float on = 0;           // so many steps since it came to the first one
        float there = 0;        // comes and goes
        float x = 0, y = 0, z = 0, way = 1, own = 0;
    };
    struct Bat {
        float x = 0, y = 0, z = 0;
        float roll = 0, beat = 0;
    };
    // The middle of their way over one roof, and how far that goes from there
    struct Bats {
        bool are_here = false;
        float x = 0, y = 0, z = 0, across = 0, down = 0;
        float ground = 0;  // the height of what lies around that house
    };
    static constexpr int kBats = 3;

    bool is_green(const RoomModel& room, const Particle& place) const;  // whether something grows beside it, and no water is near
    void bring_fireflies(const RoomModel& room, const Now& now);
    bool is_free(const Particle& place, const std::vector<Stand>& stands) const;
    void bring_bats(const RoomModel& room);
    void find_blossoms(const RoomModel& room);
    void send_bees(const Now& now);
    void send_one(const Now& now);
    Blossom blossom_of(const Stand& bush);        // any of a bush that one can take away,
    Blossom blossom_near(const Blossom& last);    // and of the others one that is not far from another
    Bat bat_at(int which) const;  // now. Nobody has to remember where one is.
    void draw_fireflies(const Now& now, std::vector<Particle>& shown) const;
    static bool is_bush(const Stand& stand);
    static void draw_bee(const Bee& one, const Colour& light, int clock, std::vector<ParticleDrawing::Piece>& pieces);
    static void draw_bat(const Bat& one, const Colour& light, std::vector<ParticleDrawing::Piece>& pieces);

    const RoomModels& rooms_;
    std::vector<Firefly> fireflies_;
    std::vector<Blossom> blossoms_;  // some of those on hedges and trees
    std::vector<Bee> bees_;
    Bats bats_;
    int clock_ = 0;
    Dice dice_;
};

}  // namespace beyond
