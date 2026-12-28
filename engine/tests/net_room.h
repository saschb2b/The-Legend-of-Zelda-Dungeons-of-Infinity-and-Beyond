// A room for the online tests. No game files, graphics or sound device.
#pragma once

#include "tests/library_engine.h"

namespace beyond {

inline Engine& net_room(TestEngine& test) {
    Game game;
    game.rooms.emplace_back();
    auto& object = game.objects.emplace_back();
    object.parent = -100;
    object.sprite = -1;
    test.engine = std::make_unique<Engine>(std::move(game), test.drawing, test.mixer, test.files, test.input, test.window, test.clock, test.languages, test.options);
    Engine& engine = *test.engine;
    engine.scripts.load(engine.game);
    engine.scripts.set_instances(engine.world);
    engine.world.room.number = 0;
    engine.world.create(0, 100, 50, 0).set("Health", 10);
    engine.scripts.globals().set("Rupees", 7);
    engine.shared_time = {1200000, 123456789, 30};
    return engine;
}

}  // namespace beyond
