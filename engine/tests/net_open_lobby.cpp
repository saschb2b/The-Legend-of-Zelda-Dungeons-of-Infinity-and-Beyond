// The network trial starts this process with a loopback socket. It supplies service
// notices and forwards envelopes. It never simulates, steps or stores a dungeon.
#include "net/open_recovery.h"
#include "net/open_trial.h"

#if defined(__linux__) && !defined(__ANDROID__)
#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>

using namespace beyond::dungeon;

namespace {

using Address = sockaddr_in;
using Time = std::chrono::steady_clock;
using std::chrono::milliseconds;

// Everything that goes out waits equally long, as on a line around the world. So nothing overtakes anything.
struct Line {
    struct Later {
        Time::time_point due;
        Address to;
        Packet packet;
    };
    milliseconds delay{0};
    std::deque<Later> waiting;

    static void post(int fd, const Address& to, const Packet& packet) {
        ::sendto(fd, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
    }

    void send(int fd, const Address& to, Packet packet) {
        if (delay.count() == 0) return post(fd, to, packet);
        waiting.push_back({Time::now() + delay, to, std::move(packet)});
    }

    // How long poll may wait until the next one is due
    int work(int fd) {
        for (; !waiting.empty() && waiting.front().due <= Time::now(); waiting.pop_front()) post(fd, waiting.front().to, waiting.front().packet);
        if (waiting.empty()) return -1;
        return static_cast<int>(std::chrono::duration_cast<milliseconds>(waiting.front().due - Time::now()).count()) + 1;
    }
} line;

struct Row {
    Lobby lobby;
    std::map<Id, Address> peers;
    Recovery recovery;

    void send(int fd, const Address& address, TestMessage kind, Id id, const Packet& body = {}) const {
        Write out;
        out.put(static_cast<uint32_t>(kind));
        out.put(id);
        out.data.insert(out.data.end(), body.begin(), body.end());
        line.send(fd, address, std::move(out.data));
    }

    void announce(int fd) const {
        Write out;
        out.put(lobby.run);
        out.put(lobby.term);
        out.put(lobby.revision);
        out.put(lobby.owner);
        out.put(lobby.committed);
        out.put(static_cast<uint32_t>(lobby.members.size()));
        for (const auto& member : lobby.members) {
            out.put(member.first);
            out.put(member.second.visit);
            out.put(member.second.willing);
        }
        for (const auto& entry : peers) send(fd, entry.second, TestMessage::kMembers, entry.first, out.data);
        std::printf("members %zu term %u\n", peers.size(), lobby.term);
    }

    void join(int fd, Address address, bool willing) {
        const auto who = lobby.join(address.sin_port, willing);
        if (!who) return send(fd, address, TestMessage::kDecline, 0);
        peers.emplace(who, address);
        announce(fd);
    }

    void dispatch(int fd, Id from, TestMessage kind, Id target, const Packet& packet) {
        if (kind == TestMessage::kLeave) {
            if (from == lobby.owner) {
                if (auto next = recovery.successor(lobby)) lobby.promote(from, lobby.term, next);
            }
            lobby.depart(from, lobby.members.at(from).visit);
            peers.erase(from);
            if (!lobby.run) recovery = {};
            if (!lobby.owner) {
                for (const auto& entry : peers) send(fd, entry.second, TestMessage::kDecline, 0);
            }
            return announce(fd);
        }
        if (kind == TestMessage::kMark && from == lobby.owner && target == 3) {
            std::puts("founder paid");
            return;
        }
        if (kind == TestMessage::kMark && from != lobby.owner) {
            std::printf("cut %s\n", target == 1 ? "sale" : "door");
            return;
        }
        if (kind == TestMessage::kRetire && from == lobby.owner) {
            return send(fd, peers.at(from), kind, from);
        }
        if (!peers.count(target)) return;
        Read in(packet);
        if (kind == TestMessage::kTransfer) {
            const auto term = in.get();
            if (in.done() && recovery.successor(lobby, target) && lobby.promote(from, term, target)) announce(fd);
        } else if (kind == TestMessage::kRelay && (from == lobby.owner || target == lobby.owner)) {
            // A lobby mock records which volunteers confirmed loading the copy. Never
            // promote a guest just because its connection outlived somebody else's.
            if (target == lobby.owner) recovery.observe(lobby, from, packet);
            send(fd, peers.at(target), TestMessage::kRelay, from, packet);
        }
    }
};

}  // namespace

// SOCKET RUN [MILLISECONDS]: what the line takes from here to a player
int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) return 2;
    const auto fd = std::atoi(argv[1]);
    if (argc == 4) line.delay = milliseconds(std::atoi(argv[3]));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::array<Row, 3> rows;
    auto seed = static_cast<uint32_t>(std::strtoul(argv[2], nullptr, 10));
    for (auto& row : rows) row.lobby.first_run(seed++);
    for (;;) {
        pollfd news{fd, POLLIN, 0};
        if (::poll(&news, 1, line.work(fd)) < 0) return 1;
        if (!news.revents) continue;
        Address address{};
        socklen_t length = sizeof(address);
        uint8_t bytes[kTrialBytes + 1];
        const auto size = ::recvfrom(fd, bytes, sizeof(bytes), 0, reinterpret_cast<sockaddr*>(&address), &length);
        if (size < 0) return 1;
        if (length != sizeof(address) || address.sin_family != AF_INET || ntohl(address.sin_addr.s_addr) != INADDR_LOOPBACK ||
            size < 8 || size > kTrialBytes) continue;
        const Packet received(bytes, bytes + size);
        Read in(received);
        const auto kind = static_cast<TestMessage>(in.get());
        const auto value = in.get();
        bool found = false;
        for (auto& row : rows) {
            auto sender = std::find_if(row.peers.begin(), row.peers.end(),
                [&](const auto& entry) { return entry.second.sin_port == address.sin_port; });
            if (sender == row.peers.end()) continue;
            row.dispatch(fd, sender->first, kind, value, Packet(received.begin() + 8, received.end()));
            found = true;
            break;
        }
        if (!found && kind == TestMessage::kJoin && (value & 255) < rows.size()) rows[value & 255].join(fd, address, value & 256);
    }
}
#else
int main(int, char**) { return 2; }
#endif
