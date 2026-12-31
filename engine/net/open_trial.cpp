#include "net/open_trial.h"

#include <cstdlib>

#if defined(__linux__) && !defined(__ANDROID__)
#include <arpa/inet.h>
#include <sys/socket.h>
#endif

namespace beyond::dungeon {

int Trial::socket_from_parent() {
#if defined(__linux__) && !defined(__ANDROID__)
    const char* number = std::getenv("BEYOND_OPEN_TRIAL_FD");
    if (!number || !*number) return -1;
    char* end = nullptr;
    long descriptor = std::strtol(number, &end, 10);
    if (*end || descriptor < 3 || descriptor > 65535) return -1;
    const auto fd = static_cast<int>(descriptor);
    int type = 0;
    socklen_t size = sizeof(type);
    if (getsockopt(fd, SOL_SOCKET, SO_TYPE, &type, &size) || type != SOCK_DGRAM) return -1;
    sockaddr_in peer{};
    size = sizeof(peer);
    if (getpeername(fd, reinterpret_cast<sockaddr*>(&peer), &size) || size != sizeof(peer) ||
        peer.sin_family != AF_INET || ntohl(peer.sin_addr.s_addr) != INADDR_LOOPBACK) return -1;
    return fd;
#else
    return -1;
#endif
}

void Trial::send(TestMessage kind, uint32_t value, const Packet& body) {
    Write out;
    out.put(static_cast<uint32_t>(kind));
    out.put(value);
    out.data.insert(out.data.end(), body.begin(), body.end());
#if defined(__linux__) && !defined(__ANDROID__)
    ::send(socket_, out.data.data(), out.data.size(), MSG_DONTWAIT);
#endif
}

bool Trial::enter(int socket, unsigned row, bool willing) {
    if (socket < 0 || row >= std::size(kRows)) return false;
    socket_ = socket;
    send(TestMessage::kJoin, row | (willing ? 256u : 0u));
    return true;
}

void Trial::leave() {
    if (stopped || leaving_) return;
    if (player.serving() && player.roster().members.size() > 1) {
        leaving_ = true;
        player.retiring();
    } else {
        send(TestMessage::kLeave, 0);
        player.offline();
        stopped = true;
    }
}

void Trial::receive(const Packet& message) {
    Read in(message);
    const auto kind = static_cast<TestMessage>(in.get());
    const auto alias = in.get();
    if (!in.good) return;
    if (kind == TestMessage::kMembers) {
        Membership roster;
        roster.run = in.get();
        roster.term = in.get();
        roster.revision = in.get();
        roster.owner = in.get();
        roster.committed = in.get();
        for (auto n = in.count(kSeats); n && in.good; --n) {
            const auto who = in.get(), visit = in.get(), willing = in.get();
            if (!who || !visit || willing > 1 || !roster.members.emplace(who, Member{visit, willing == 1}).second) return;
        }
        if (in.done() && player.notice(roster, alias) && leaving_ && !player.serving()) {
            leaving_ = false;
            leave();
        }
    } else if (kind == TestMessage::kRelay) {
        player.receive(alias, Packet(message.begin() + 8, message.end()));
    } else if (kind == TestMessage::kRetire && player.serving()) {
        leave();
    } else if (kind == TestMessage::kDecline) {
        if (player.local()) send(TestMessage::kLeave, 0);
        player.offline();
        stopped = true;
    }
}

void Trial::step(Pose pose) {
    if (stopped) return;
#if defined(__linux__) && !defined(__ANDROID__)
    uint8_t bytes[kTrialBytes + 1];
    for (int i = 0; i < 256; ++i) {
        const auto size = ::recv(socket_, bytes, sizeof(bytes), MSG_DONTWAIT);
        if (size <= 0) break;
        if (size <= kTrialBytes) receive(Packet(bytes, bytes + size));
    }
#endif
    if (stopped) return;
    player.step(pose);
    for (const auto& packet : player.outgoing) send(TestMessage::kRelay, packet.first, packet.second);
    player.outgoing.clear();
    if (const auto next = player.successor()) {
        Write request;
        request.put(player.roster().term);
        send(TestMessage::kTransfer, next, request.data);
    }
    if (player.expired() || (leaving_ && ++retiring_ >= kReturn)) {
        send(TestMessage::kLeave, 0);
        player.offline();
        stopped = true;
    }
}

}  // namespace beyond::dungeon
