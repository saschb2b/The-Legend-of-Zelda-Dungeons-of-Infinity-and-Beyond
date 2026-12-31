// The offline harness supplies an already connected, private IPv4 loopback socket.
// No port is opened or looked up by the game. Nothing here signs in to Epic.
#pragma once

#include "net/open_peer.h"

namespace beyond::dungeon {

enum class TestMessage : uint32_t { kJoin, kMembers, kRelay, kLeave, kDecline, kTransfer, kMark, kRetire };
constexpr unsigned kTrialBytes = kPacket + 8;

class Trial {
public:
    static int socket_from_parent();
    bool enter(int socket, unsigned row, bool willing);
    void leave();
    void mark(unsigned point) { send(TestMessage::kMark, point); }
    void step(Pose pose);
    Peer player;
    bool stopped = false, previous_seal = false;

private:
    int socket_ = -1;
    bool leaving_ = false;
    unsigned retiring_ = 0;
    void send(TestMessage kind, uint32_t value, const Packet& body = {});
    void receive(const Packet& message);
};

}  // namespace beyond::dungeon
