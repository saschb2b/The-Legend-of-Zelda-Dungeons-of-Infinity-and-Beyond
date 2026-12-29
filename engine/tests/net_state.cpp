// A small room without files or a display. The player can always take it back after a broken copy.
#include "core/zip.h"
#include "language/keys.h"
#include "library/said.h"
#include "library/whole_state.h"
#include "script/packed.h"
#include "script/text.h"
#include "tests/net_room.h"

using namespace beyond;

namespace {

using Block = WholeState::Block;

void back_home() {
    TestEngine test;
    Engine& engine = net_room(test);
    Packer plans(engine.memory);
    const auto start = plans.begin();
    for (int i = 0; i < 500; i++) plans.add_number(i);
    plans.end_array(start, 500);
    auto& globals = engine.scripts.globals();
    globals.set("Plans", plans.open());
    WholeState::Packs kept;
    std::string error;
    const auto home = WholeState::pack(engine, error, &kept);
    check(!home.empty() && kept.size() == 1, "kept the plans");
    globals.get("Plans").array()->values.clear();
    check(!WholeState::unpack(engine, home, error), "no plans left in play");
    if (!WholeState::unpack(engine, home, error, kept)) return check(false, "going home: " + error);
    kept.clear();
    const auto& values = globals.get("Plans").array()->values;
    check(values.size() == 500 && values.back().real() == 499, "the menu still has its plans");
}

void words() {
    TestEngine test;
    Engine& engine = net_room(test);
    const int key = text::play_shop_offer;
    const auto item = say(engine, text::play_machine_pop);
    const auto offer = say(engine, key, {{value::item, item}, {value::count, 15}});
    auto& globals = engine.scripts.globals();
    globals.set("Plain", Value(offer.text()->view()));
    globals.set("Offer", offer);
    std::string error;
    const auto packed = WholeState::pack(engine, error);
    globals.set("Offer", {});
    if (!WholeState::unpack(engine, packed, error)) return check(false, "copy the price: " + error);
    const auto& copy = globals.get("Offer");
    const auto& plain = globals.get("Plain");
    check(plain.text() && plain.text()->view() == offer.text()->view() && text_number(plain) == -1, "the same words without a price of their own");
    check(text_number(copy) == key && copy.text()->view() == offer.text()->view() && copy.text()->origin() == offer.text()->origin(),
          "what the machine sells and for how much");
    const std::string from(offer.text()->origin());

    const auto broken = [&](std::string_view bad) { check(say_from_copy(engine, bad).is_undefined(), "refuse a broken message"); };
    broken(std::string(sizeof(int), '\xff'));
    broken(std::string_view(from).substr(0, 3));
    broken(std::string_view(from).substr(0, sizeof(int) + 1));
    broken(std::string_view(from).substr(0, from.size() - 1));
    std::string bad = from;
    bad[sizeof(int) + 1] = '\xff';
    broken(bad);
    bad = from;
    bad.replace(sizeof(int) + 2, sizeof(uint32_t), sizeof(uint32_t), '\xff');
    broken(bad);
    Value nested = item;
    for (int n = 0; n < 8; n++) nested = say(engine, key, {{value::item, nested}});
    broken(nested.text()->origin());
}

void try_game() {
    TestEngine test;
    Engine& engine = net_room(test);
    std::string error;
    const auto sum = WholeState::sum(engine);
    const auto packed = WholeState::pack(engine, error);
    check(!packed.empty(), "pack: " + error);
    if (packed.empty()) return;
    const auto restore = [&]() {
        const bool good = WholeState::unpack(engine, packed, error);
        check(good && WholeState::sum(engine) == sum, "read the game back: " + error);
        return good;
    };
    if (!restore()) return;
    Block damaged = packed;
    for (size_t n = 0; n < 100000; n++) {
        const size_t at = n % packed.size();
        damaged[at] ^= static_cast<uint8_t>(1u << (n / packed.size() % 8));
        if (WholeState::unpack(engine, damaged, error)) return check(false, "flipped byte");
        damaged[at] = packed[at];
        if (WholeState::unpack(engine, Block(packed.begin(), packed.begin() + static_cast<ptrdiff_t>(at)), error)) return check(false, "short game");
    }
    // Go past the checksum, too. Some changes make another valid game.
    Block plain;
    if (!unzip({packed.data(), packed.size() - 4}, plain)) return check(false, "compressed game");
    for (auto& byte : plain) {
        byte ^= 1;
        Block changed = zip({plain.data(), plain.size()}, Packing::kQuick);
        byte ^= 1;
        const uint32_t crc = crc32({changed.data(), changed.size()});
        for (int i = 0; i < 4; i++) changed.push_back(static_cast<uint8_t>(crc >> (8 * i)));
        WholeState::unpack(engine, changed, error);
        if (!restore()) return;
    }
}

}  // namespace

int main() {
    back_home();
    words();
    try_game();
    return result();
}
