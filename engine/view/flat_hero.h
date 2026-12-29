// A hero of our own in the game's flat picture: he is drawn of its large pixels there like everybody else, from the same body in 3D (hero_figure.h). So whatever he
// wears and does in the rooms he wears and does here, too.
#pragma once

#include <array>
#include <memory>

#include "draw/graphics.h"
#include "view/hero_figure.h"
#include "view/hero_motion.h"
#include "view/heroes.h"

namespace beyond {

class Names;
class World;

class FlatHero {
public:
    FlatHero(Graphics& graphics, World& world, Names& names) : graphics_(graphics), world_(world), sprites_(names) {}

    // Draws him onto a surface of HeroFigure::kPage pixels, as the game shows this hero with this one of its sprites. False if he is none of ours or cannot be drawn.
    // `passed`: steps since the last time
    bool draw(int surface, int hero, const char* name, int sprite, double picture, double x, double y, bool is_lit, int passed);

private:
    struct One {
        explicit One(Graphics& graphics) : figure(graphics) {}
        HeroFigure figure;
        HeroMoment shown;
        int shut_eyes = 0;
        int surface = 0, waits = 0;  // where he is, and the steps until he goes on in what the game shows with one picture only
    };
    Graphics& graphics_;
    World& world_;
    HeroSprites sprites_;
    std::array<std::unique_ptr<One>, Heroes::kMost> ones_;  // Nobody else has any.
};

}  // namespace beyond
