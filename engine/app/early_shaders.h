// All shaders of the program in a context where nobody draws with them, so that they are ready when somebody does (app/head_start.h): those of our pages,
// which lie in the pack, those of the view and those of the title. They have the texts that the game's own will have, or nobody could use them.
#pragma once

#include <deque>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "draw/drawing.h"
#include "view/first_uses.h"
#include "view/grove.h"
#include "view/heights.h"
#include "view/horizon.h"
#include "view/shader_set.h"
#include "view/vista.h"

namespace beyond {

class EarlyShaders {
public:
    // Needs a current OpenGL context, like all that follows. False if there is nothing to be had.
    bool start(Bytes pack, bool bright);
#ifdef __APPLE__
    bool try_one(int which);  // one small shader, up to and including the first picture
#endif
    void stop() {
        uses_.stop();
        graphics().stop();
    }
    // The bytes of every program are kept for another context. False if this driver does not give them out.
    bool keep(const std::string& version) { return graphics().keep_programs({}, version, true) == Graphics::Keeping::kHere; }

    // Whether it says that it gives them out, and then does not.
    bool gives_none() const;

    // The full list, including the pages and (when depths are available) Behind Link, without submitting any of it to the driver.
    std::vector<int> for_start(Quality quality, bool bright, bool around = false);
    // Pure-CPU hash of all shader sources in this build and pack, so routine updates without shader changes keep their cache.
    static std::string fingerprint(Bytes pack, bool bright);

    // A portion of what a quality needs. False if all of that is there.
    bool work(Quality quality, bool title = false);
    bool work_around(Quality quality);
    // And when all of that is there: lets them draw for the first time, for about so many seconds (view/first_uses.h). False if all have.
    bool use(Quality quality, FirstUses::Place place, double seconds);
    bool use_around(Quality quality, double seconds);
    const FirstUses::Done& used() const { return uses_.done(); }
    // Whether nothing can be done now but wait, because the driver works on the side.
    bool waits() const { return drawing_.graphics.count_under_way() > 0; }
    // Somebody else has the time until the next portion.
    void pause() { shaders_.pause(); }
    // Goes on with what it has there, and begins nothing else. False if there is nothing.
    bool finish() { return graphics().finish_shaders(); }

    Graphics& graphics() { return drawing_.graphics; }
    const ShaderSet& shaders() const { return shaders_; }

private:
    void ask_for(Quality quality, bool title) { shaders_.ask_for(quality, Vista::shaders_of(heights_, grove_, quality), title); }

    std::deque<std::string> texts_;   // Graphics only keeps views of them
    Drawing drawing_;                 // It has no game, only what holds the shaders
    ShaderSet shaders_{drawing_.graphics, false};
    Heights heights_{drawing_, shaders_, -1};
    Grove grove_{drawing_.graphics, shaders_};
    Horizon horizon_{drawing_, shaders_, -1};
    FirstUses uses_{drawing_.graphics};
};

}  // namespace beyond
