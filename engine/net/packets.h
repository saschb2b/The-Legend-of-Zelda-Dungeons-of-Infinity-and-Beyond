// One game, one line to each guest. Only the host decides who plays in a step.
#pragma once

#include <memory>
#include <string>

#include "net/sets.h"
#include "net/wire.h"

namespace beyond {

class Packets {
public:
    using Block = std::vector<uint8_t>;
    using Buttons = Hands;
    using Outfit = std::shared_ptr<const Block>;
    static constexpr size_t kOutfitSheet = 128 * 448 * 4, kOutfitPalette = 4 * 15 * 4;
    static constexpr size_t kLimit = 32 * 1024 * 1024;

    Packets(std::unique_ptr<Wire> wire, bool host, double now, int guest = 1, int most = 4);
    void add(int guest, std::unique_ptr<Wire> wire, double now);
    void part(int guest);
    bool connected(int guest) const { return lines_[guest].wire != nullptr; }
    void step(double now, bool defer_if_ready = false);  // seconds. Also when the game cannot go on
    bool flush(double now);  // sends fresh buttons or state pieces right after a step
    bool gone() const { return gone_; }
    bool silent() const;
    bool other_version() const { return version_; }
    bool wants_game() const;
    void resend_game();  // the host has retried a room with all the friends
    void give_game(Block bytes);
    bool has_game() const;
    Block take_game();

    // Off at first. An empty picture with yes lets others show theirs. Invalid sizes turn sharing off.
    bool share_outfit(bool yes, Block picture = {});
    // The local selection, or a complete picture from a friend. Keep the handle while drawing it.
    Outfit outfit(int seat) const;
    int place() const { return place_; }
    void name(int i, const std::string& value);
    const std::string& name(int i) const { return names_[i]; }
    void tell(uint32_t word) { word_ = word; }
    uint32_t told() const { return current().word; }
    bool ready() const;
    bool behind() const { return !host_ && lines_[0].playing && frame_ + 1 < lines_[0].frame && ready(); }
    bool catching_up() const { return !host_ && lines_[0].playing && frame_ + 1 < lines_[0].frame && (!plays(place_) || away(place_)); }
    bool plays(int i) const { return (current().places & (1u << i)) != 0; }
    bool away(int i) const { return (current().away & (1u << i)) != 0; }
    Buttons held(int i) const { return current().hands[i]; }
    void finish(Buttons here);
    uint32_t frame() const { return frame_; }
    void new_room() { slow_until_ = frame_ + 120; }
    int delay() const { return delay_; }
    void compare(uint32_t sum);
    bool differs() const { return differs_; }

private:
    static constexpr uint32_t kHistory = 4096, kPiece = 1024, kBatch = 22;
    struct Sum { uint32_t frame = 0, value = 0; };
    struct Line {
        std::unique_ptr<Wire> wire;
        double heard = 0, sent = -1, next = 0, echo_at = 0, measured = 0;
        uint32_t names = 0, echo = 0, round = 0, start = 0, frame = 0, end = 0, offered = 0;
        std::shared_ptr<Block> game;
        std::vector<double> pieces;  // last sent in seconds, or 0 if known
        size_t first = 0;
        bool needs = false, playing = false, sleeping = false;
        Sum other;
    };
    Line lines_[4];  // at a guest only line 0, to the host
    bool host_, gone_ = false, version_ = false, differs_ = false, started_ = false;
    int place_, most_, delay_ = 2, want_delay_ = 2;
    double now_, next_change_ = 0, shrink_at_ = -1;
    uint32_t frame_ = 0, end_ = 2, slow_until_ = 120, word_ = 0;
    uint8_t places_ = 1, away_ = 0;
    std::string names_[4];
    uint32_t names_version_ = 1;
    std::vector<StepSet> steps_{kHistory};
    Sum ours_{};

    const StepSet& current() const { return steps_[frame_ % kHistory]; }
    struct Pictures;
    std::shared_ptr<Pictures> pictures_;
    void forget_outfits(int index);
    void read_outfit(int index, Bytes packet);
    void send_outfits();

    void begin(int index, uint32_t round, uint32_t start, size_t size);
    bool read(int index, Bytes packet);
    void send(Line& line, Block& packet);
    bool send_game(int index);
    void send_buttons(int index);
    bool transmit(int index, double now, bool fresh_only);
    bool available(uint32_t frame, int except) const;
    void plan(uint32_t frame);
    void withdraw(int index, bool gone);
    double farthest(int except) const;
    void adapt(double trip);
    void check(Line& line);
};

}  // namespace beyond
