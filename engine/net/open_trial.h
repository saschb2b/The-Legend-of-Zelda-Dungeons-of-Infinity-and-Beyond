// The offline harness supplies an already connected, private IPv4 loopback socket.
// No port is opened or looked up by the game. Nothing here signs in to Epic.
#pragma once

#include "net/open_game.h"

namespace beyond::dungeon {

enum class TestMessage : uint32_t { kJoin, kMembers, kRelay, kLeave, kDecline, kTransfer, kMark, kRetire };
constexpr unsigned kTrialBytes = kPacket + 8;

class Trial final : public OpenGame {
public:
    static int socket_from_parent();
    bool enter(int socket, unsigned row, bool willing);
    void leave() override;
    void mark(uint32_t point) override { send(TestMessage::kMark, point); }
    void step(Pose pose) override;

private:
    int socket_ = -1;
    unsigned retiring_ = 0;
    void send(TestMessage kind, uint32_t value, const Packet& body = {});
    void receive(const Packet& message);
};

}  // namespace beyond::dungeon
