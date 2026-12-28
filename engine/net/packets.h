// The same steps on both devices. A new copy of the game starts a new round at step 0.
// The host sends it in pieces. Once both have it, each sends the buttons of one hero.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "core/bytes.h"
#include "net/wire.h"

namespace beyond {

class Packets {
public:
    using Block = std::vector<uint8_t>;
    struct Buttons {
        uint32_t down = 0;
        int16_t x = 0, y = 0, right_x = 0, right_y = 0;
        bool operator==(const Buttons& b) const { return down == b.down && x == b.x && y == b.y && right_x == b.right_x && right_y == b.right_y; }
    };
    static constexpr size_t kLimit = 32 * 1024 * 1024;

    Packets(std::unique_ptr<Wire> wire, bool host, double now);
    void step(double now);  // seconds. Also when the game cannot go on
    bool gone() const { return gone_; }
    bool silent() const { return now_ - heard_ >= 0.5; }
    bool other_version() const { return version_; }
    bool wants_game() const { return host_ && needs_game_; }
    void give_game(Block bytes);
    bool has_game() const { return !host_ && !game_.empty() && first_ == pieces_.size(); }
    Block take_game();

    bool ready() const;  // the buttons of the next step are there
    Buttons held(int hero) const;
    void finish(Buttons here);  // the next step has run
    uint32_t frame() const { return frame_; }
    void new_room() { slow_until_ = frame_ + 120; }
    int delay() const { return delay_; }
    void compare(uint32_t sum);  // after every 60 steps
    bool differs() const { return differs_; }

private:
    static constexpr uint32_t kHistory = 32, kPiece = 1024;
    std::unique_ptr<Wire> wire_;
    bool host_, gone_ = false, version_ = false, needs_game_, playing_ = false, differs_ = false;
    double now_, heard_, sent_ = -1, echo_at_ = 0, measured_ = 0, next_change_ = 0;
    uint32_t echo_ = 0, round_ = 0;
    Block game_;
    std::vector<double> pieces_;  // last sent in seconds, or 0 if known
    size_t first_ = 0;
    struct History {
        std::array<Buttons, kHistory> buttons{};
        uint32_t end = 2;  // everybody begins with two steps at rest
    };
    History here_, there_;
    uint32_t frame_ = 0, theirs_ = 0, slow_until_ = 1;
    int delay_ = 2;
    struct Sum { uint32_t frame = 0, value = 0; };
    Sum ours_{}, other_{};

    void begin(uint32_t round, size_t size);
    bool read(Bytes packet);
    void send(Block& packet);
    void send_game();
    void send_buttons();
    void check();
};

}  // namespace beyond
