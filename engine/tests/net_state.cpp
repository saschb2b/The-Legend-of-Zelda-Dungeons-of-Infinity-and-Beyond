// A small room without files or a display. The player can always take it back after a broken copy.
#include <cstdint>
#include <string_view>

#include "core/zip.h"
#include "draw/gl.h"
#include "language/keys.h"
#include "library/said.h"
#include "library/whole_state.h"
#include "script/packed.h"
#include "script/text.h"
#include "tests/net_room.h"

using namespace beyond;

namespace {

using Block = WholeState::Block;

namespace stub_gl {

uint32_t next_id = 1;

template <typename Pointer>
struct Noop;
template <typename Result, typename... Args>
struct Noop<Result(BEYOND_GL_CALL*)(Args...)> {
    static Result BEYOND_GL_CALL call(Args...) { return Result{}; }
};
template <typename... Args>
struct Noop<void(BEYOND_GL_CALL*)(Args...)> {
    static void BEYOND_GL_CALL call(Args...) {}
};

template <typename Pointer>
void* as_pointer(Pointer fn) {
    return reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(fn));
}

uint32_t BEYOND_GL_CALL check_framebuffer(uint32_t) { return gl::kFramebufferComplete; }
uint32_t BEYOND_GL_CALL make_id() { return next_id++; }
uint32_t BEYOND_GL_CALL make_shader(uint32_t) { return next_id++; }
void BEYOND_GL_CALL gen_ids(int count, uint32_t* ids) {
    for (int i = 0; i < count; i++) ids[i] = next_id++;
}
void BEYOND_GL_CALL get_integer(uint32_t what, int* value) {
    *value = what == gl::kMaxTextureSize ? 2048 : what == gl::kMaxTextures ? 16 : what == gl::kMaxCornerTextures ? 4 : 0;
}
void BEYOND_GL_CALL get_program(uint32_t, uint32_t what, int* value) { *value = what == gl::kLinkStatus ? 1 : 0; }
GlText BEYOND_GL_CALL get_text(uint32_t what) {
    return reinterpret_cast<GlText>(what == gl::kVersion ? "OpenGL ES 2.0" : "");
}

void* find(const char* name) {
    const std::string_view one = name;
    if (one == "glCheckFramebufferStatus") return as_pointer(check_framebuffer);
    if (one == "glCreateProgram") return as_pointer(make_id);
    if (one == "glCreateShader") return as_pointer(make_shader);
    if (one == "glGenBuffers" || one == "glGenFramebuffers" || one == "glGenTextures") return as_pointer(gen_ids);
    if (one == "glGetIntegerv") return as_pointer(get_integer);
    if (one == "glGetProgramiv") return as_pointer(get_program);
    if (one == "glGetString") return as_pointer(get_text);
#define BEYOND_STUB_GL(result, function, arguments) \
    if (one == "gl" #function) return as_pointer(Noop<result(BEYOND_GL_CALL*) arguments>::call);
    BEYOND_GL_FUNCTIONS(BEYOND_STUB_GL)
#undef BEYOND_STUB_GL
    return nullptr;
}

}  // namespace stub_gl

void room_clock() {
    TestEngine host_test;
    Engine& host = net_room(host_test);
    std::string error;
    if (!host.drawing.start(host.game, stub_gl::find, error)) return check(false, "start host drawing: " + error);
    host.picture.start(320, 240);
    host.picture.draw(60000000);
    check_same(host.picture.time(), int64_t{0}, "host starts the room clock at 0");
    host.picture.draw(60375000);
    check_same(host.picture.time(), int64_t{375000}, "host advances the room clock");
    const Block packed = WholeState::pack(host, error);
    check(!packed.empty(), "pack host room clock: " + error);

    TestEngine guest_test;
    Engine& guest = net_room(guest_test);
    if (!guest.drawing.start(guest.game, stub_gl::find, error)) return check(false, "start guest drawing: " + error);
    guest.picture.start(320, 240);
    if (!WholeState::unpack(guest, packed, error)) return check(false, "unpack onto guest: " + error);
    // The guest started after the host, so its process clock is smaller than the host's first frame time.
    guest.picture.draw(5000000);
    check_same(guest.picture.time(), int64_t{375000}, "guest keeps the room time on its own clock");
    guest.picture.draw(5125000);
    check_same(guest.picture.time(), int64_t{500000}, "guest advances from the unpacked room time");

    // Even when the guest started less ago than the room has been open, room time stays positive and moves on.
    host.picture.draw(70000000);
    const Block older = WholeState::pack(host, error);
    if (!WholeState::unpack(guest, older, error)) return check(false, "unpack older room: " + error);
    guest.picture.draw(100000);
    check_same(guest.picture.time(), int64_t{10000000}, "guest younger than room age keeps room time");
    guest.picture.draw(225000);
    check_same(guest.picture.time(), int64_t{10125000}, "guest younger than room age advances");

    // Unpacking a saved snapshot much later (going home) resumes from the saved room time without jumping.
    if (!WholeState::unpack(guest, packed, error)) return check(false, "unpack home snapshot: " + error);
    guest.picture.draw(90000000);
    check_same(guest.picture.time(), int64_t{375000}, "going home resumes the saved room time");
    guest.picture.draw(90100000);
    check_same(guest.picture.time(), int64_t{475000}, "going home advances normally");

    // Opening a new room starts its clock anew, and a backward clock step never produces a negative room time.
    guest.world.room.drawn = false;
    guest.picture.draw(90200000);
    check_same(guest.picture.time(), int64_t{0}, "a new room resets the room clock");
    guest.picture.draw(90100000);
    check(guest.picture.time() >= 0, "a backward clock never yields a negative room time");

    guest.picture.stop();
    guest.drawing.stop();
    host.picture.stop();
    host.drawing.stop();
}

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
    room_clock();
    words();
    try_game();
    return result();
}
