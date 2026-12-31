// Scripts ask during a step. Only once the last event has returned can the world
// be replaced, or written without losing the remainder of an event.
#include "app/play.h"

#include <utility>

#include "core/log.h"
#include "library/engine.h"
#include "net/packets.h"
#include "view/read.h"

namespace beyond {

void Play::bookmark() {
    Engine& engine = *engine_;
    auto& book = engine.bookmarks;
    const auto action = std::exchange(book.action, Bookmarks::Action::kNone);
    const auto tell = [&](const char* name, const Value& value) {
        const int script = engine.scripts.find_function(name);
        if (script < 0) return;
        auto* caller = engine.world.lists.first(find_object(engine.game, "oGame"));
        if (!caller) caller = engine.world.lists.first(find_object(engine.game, "oMenu"));
        if (caller) engine.scripts.call(Value::reference(Thing::kScript, script), caller, caller, {value});
    };
    std::string error;
    if (action == Bookmarks::Action::kSave) {
        const bool saved = !engine.files.is_sealed() && book.write(engine, error);
        if (!saved) log_line("Adventure: save failed: %s", error.c_str());
        book.card.clear();
        tell("NovaTrail_Written", Value(saved));
        return;
    }

    auto kept = std::move(book.local);
    auto game = std::move(book.game);
    // Reject a failed read without leaving half of a restored dungeon in the menu.
    WholeState::Packs packs;
    const auto before = WholeState::pack(engine, error, &packs);
    bool loaded = false;
    if (!before.empty()) {
        loaded = take_game(game, false, error);
        if (!loaded) {
            std::string why;
            own_packs_ = std::move(packs);
            const bool back = take_game(before, false, why);
            own_packs_.clear();
            if (!back) {
                log_line("Adventure: cannot restore the menu: %s", why.c_str());
                engine.world.end(3);
                return;
            }
        }
    }
    if (!loaded) {
        log_line("Adventure: cannot resume: %s", error.c_str());
        tell("NovaTrail_Failed", kept);
        return;
    }
    if (book.consume && !engine.files.remove(book.file, error)) log_line("Adventure: %s", error.c_str());
    if (!online_) engine.shared_time = {};
    else engine.sight.only = engine.session.place();
    room_ = engine.world.room.number;
    unsettled_ = engine.memory.unsettled();
    tell("NovaTrail_Back", kept);
    if (auto* packets = engine.session.packets()) packets->resend_game();
}

}  // namespace beyond
