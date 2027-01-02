// Everything there is, in one struct. The functions of the library reach it with call.engine().
//
// The program makes it at the start (app/play.cpp), and tests may do the same: a window that is not open, a drawing without
// OpenGL and files without a folder can be handed over, too. The parts are made from the first to the last and go away in the
// other direction. The world, the picture and the data do not know the engine, they get what they need when they are made.
#pragma once

#include <array>
#include <memory>
#include <unordered_set>
#include <utility>
#include <vector>

#include "core/random.h"
#include "data/game.h"
#include "draw/drawing.h"
#include "library/assets.h"
#include "library/bookmarks.h"
#include "library/data.h"
#include "library/json_files.h"
#include "library/languages.h"
#include "library/options.h"
#include "library/outfits.h"
#include "library/program.h"
#include "library/sound_files.h"
#include "library/page_way.h"
#include "library/sight.h"
#include "net/session.h"
#include "script/memory.h"
#include "script/scripts.h"
#include "sound/mixer.h"
#include "system/clock.h"
#include "system/files.h"
#include "system/input.h"
#include "system/quiet_files.h"
#include "system/stream_overlay.h"
#include "system/window.h"
#include "view/hd_view.h"
#include "view/vista.h"
#include "world/overlay.h"
#include "world/passage.h"
#include "world/picture.h"
#include "world/world.h"

namespace beyond {

namespace dungeon { class OpenGame; }

struct Engine {
    Engine(Game the_game, Drawing& the_drawing, Mixer& the_mixer, Files& the_files, Input& the_input, Window& the_window, Clock& the_clock,
           Languages& the_languages, const Options& the_options)
        : game(std::move(the_game)),
          assets(game),
          scripts(memory, *this),
          random(the_options.seeded ? the_options.seed : 0),
          json_files(memory, the_files, the_options),
          world(game, memory, scripts, the_drawing),
          drawing(the_drawing),
          picture(world, scripts, drawing),
          hd_view(world, drawing, picture),
          vista(world, drawing, hd_view.shaders(), hd_view.choice),
          passage(world, scripts, drawing),
          overlay(world, scripts, drawing),
          mixer(the_mixer),
          files(the_files),
          quiet_files(the_files),
          input(the_input),
          window(the_window),
          clock(the_clock),
          languages(the_languages),
          texts(the_languages.texts),
          options(the_options),
          session(the_options.together_test) {}
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    Game game;
    Assets assets;           // their names
    Memory memory;
    Scripts scripts;
    Random random;           // begins with the seed of --seed or 0, like GameMaker without randomize()
    Data data;               // ds_ lists and the like, buffers, open files
    JsonFiles json_files;    // the large ones, which are read ahead
    World world;             // rooms, instances, events, collisions
    Drawing& drawing;
#if defined(BEYOND_SDL_FLAT)
    Bytes menu_pack{};
    uint64_t menu_pack_size = 0;
    Archive::Read menu_pack_read;
    int menu_scene = -1;
#endif
    std::unordered_set<int> surfaces;  // made by scripts in this game, on this device
    Picture picture;         // how a whole frame is drawn
    HdView hd_view;          // the other way to show a room, which the player can choose
    Vista vista;             // the place of the title and the main menu
    Passage passage;         // a film of our own between two rooms
    Overlay overlay;         // what lies over everything
    Mixer& mixer;
    SoundFiles sound_files;  // that the mixer plays
    Files& files;
    QuietFiles quiet_files;  // of its own beside them, for which nobody waits
    StreamOverlay stream;
    Bookmarks bookmarks;
    Input& input;
    Window& window;
    Clock& clock;
    Languages& languages;
    Texts& texts;            // all words of the game, in the language of the player
    std::vector<Value> said; // those of them that scripts have asked for and that are always the same (library/said.h)
    const Options& options;
    Session session;
    std::shared_ptr<dungeon::OpenGame> open_dungeon;
    bool open_stepped = false;
    void finish_open_dungeon();  // after the scripts have put back the local players, or after the world stops
    Outfits outfits;
    // Both scripts count the same steps from the host's clock, wherever the guest lives.
    struct SharedTime {
        int64_t start = -1, date = 0, steps = 0;
        void begin(int64_t microseconds);
        bool on() const { return start >= 0; }
        int64_t elapsed() const { return start + (steps * 1000000 + 30) / 60; }
    } shared_time;
    AboutProgram about;      // its version, and bringing it up to date
    std::array<PageWay, Seats::kMost> ways;  // where the page of each player is asked to go
    Sight sight;             // the picture of several heroes
};

}  // namespace beyond
