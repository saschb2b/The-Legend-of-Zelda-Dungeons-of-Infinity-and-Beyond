#include "net/home.h"

#if !defined(__EMSCRIPTEN__) && !defined(BEYOND_OFFLINE)
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cstring>
#include <deque>
#include <random>
#include <utility>

#include <SDL_platform.h>
#include <SDL_timer.h>

#include "net/broadcast.h"
#include "net/home_packet.h"
#include "net/nearby.h"
#ifdef __ANDROID__
#include "system/activity.h"
#elif defined(__SWITCH__)
#include "system/switch.h"
#endif

namespace beyond {

namespace {

#ifdef _WIN32
using Socket = SOCKET;
using Count = int;
constexpr Socket kNone = INVALID_SOCKET;
using Length = int;
#else
using Socket = int;
using Count = size_t;
constexpr Socket kNone = -1;
using Length = socklen_t;
#endif

sockaddr_in address(uint32_t ip, uint16_t port) {
    sockaddr_in where{};
    where.sin_family = AF_INET;
    where.sin_addr.s_addr = htonl(ip);
    where.sin_port = htons(port);
    return where;
}

bool same(const sockaddr_in& a, const sockaddr_in& b) {
    return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}

using namespace home;

struct Visitor {
    sockaddr_in address{};
    int64_t number = 0;
};

struct Peer : Visitor {
    Meeting::State state = Meeting::State::kOff;
    std::string name;
    double since = -1;
    bool taken = false;
    std::deque<std::vector<uint8_t>> waiting;
};

std::string read_name(Bytes message) {
    return {reinterpret_cast<const char*>(message.data + kGreeting), message.size - kGreeting};
}

struct HomePort {
    using State = Meeting::State;
    using Why = Meeting::Why;
    Socket socket = kNone;
    int most = 0;
    bool host = false;
    uint16_t port = 0;
    double now = 0;
    std::shared_ptr<Peer> peers[4];
    unsigned visits[4]{};
    struct Past { Visitor who; Kind reply; };
    std::deque<Past> refused;
    Why why = Why::kNothing;
    uint32_t rules = 0;
    std::array<uint8_t, kHeader> header{};
    std::string name;
#ifdef _WIN32
    mutable Attempts attempts;
    WSADATA data{};
    bool started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#endif

#ifdef __IPHONEOS__
    std::unique_ptr<Bonjour> service;
#else
    Networks networks;
    double question = 0;
#endif
    bool listening = false;
    void listen(bool on) {
        if (listening == on) return;
        listening = on;
#ifdef __IPHONEOS__
        if (!on) service.reset();
        else if (port == kPort) service = publish(host);
#elif defined(__ANDROID__)
        Activity activity;
        if (const auto method = activity.find("listenForFriends", "(Z)V"))
            activity.java->CallVoidMethod(activity.self, method, on ? JNI_TRUE : JNI_FALSE);
#endif
    }

    ~HomePort() {
        listen(false);
#ifdef _WIN32
        if (socket != kNone) closesocket(socket);
        if (started) WSACleanup();
#else
        if (socket != kNone) close(socket);
#endif
    }

    bool open(bool invites, bool loop, uint16_t where, const std::string& who) {
        host = invites;
        port = where;
#ifdef _WIN32
        if (!started) return false;
#elif defined(__SWITCH__)
        if (!switch_network()) return false;
#endif
        socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (socket == kNone) return false;
#ifdef _WIN32
        u_long on = 1;
        if (ioctlsocket(socket, FIONBIO, &on) != 0) return false;
#else
        if (fcntl(socket, F_SETFL, O_NONBLOCK) < 0) return false;
#endif
        uint16_t local_port = host ? port : 0;
#ifdef __IPHONEOS__
        if (!host && !loop && port == kPort) local_port = kVisitor;
#else
        if (!host && !loop) {
            const int yes = 1;
            if (setsockopt(socket, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&yes), sizeof yes) != 0) return false;
        }
#endif
        const auto local = address(loop ? INADDR_LOOPBACK : INADDR_ANY, local_port);
        if (bind(socket, reinterpret_cast<const sockaddr*>(&local), sizeof local) != 0) return false;
        if (!loop) listen(true);
        for (const char c : who) {
            if (name.size() == kName) break;
            if (c >= ' ' && c <= '~') name.push_back(c);
        }
        if (name.empty()) name = "Friend";
        std::memcpy(header.data(), &kMagic, 4);
        header[4] = kWireVersion;
        return true;
    }

    void send(const Visitor& peer, Kind kind, const uint8_t* bytes = nullptr, size_t size = 0) const {
        send(peer.address, peer.number, kind, bytes, size);
    }
    void send(const sockaddr_in& peer, int64_t number, Kind kind, const uint8_t* bytes = nullptr, size_t size = 0) const {
        if (size > kMost) return;
        uint8_t packet[kHeader + kMost];
        std::memcpy(packet, header.data(), kHeader);
        packet[5] = kind;
        std::memcpy(packet + 10, &number, 8);
        size_t first = kHeader;
        if (kind == kKnock || kind == kWait || kind == kYes) {
            std::memcpy(packet + kHeader, &rules, 4);
            first = kGreeting;
            size = name.size();
            bytes = reinterpret_cast<const uint8_t*>(name.data());
        }
        if (size) std::memcpy(packet + first, bytes, size);
        write(peer, packet, first + size);
    }

    void write(const sockaddr_in& peer, const void* bytes, size_t size) const {
        const auto sent = sendto(socket, static_cast<const char*>(bytes), static_cast<Count>(size), 0, reinterpret_cast<const sockaddr*>(&peer), sizeof peer);
#ifdef _WIN32
        const bool denied = sent == SOCKET_ERROR && WSAGetLastError() == WSAEACCES;
        if (listening && !host && peer.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) attempts.add(denied);
#else
        (void)sent;
#endif
    }

    // A reply only tells us where to knock. The code, name and host's answer are still needed.
    void discover() {
#ifndef __IPHONEOS__
        if (!listening || port != kPort || now < question) return;
        question = now + (host ? 1 : 0.4);
        const auto group = address(0xe00000fb, 5353);
        const auto& local = networks.destinations(now).local;
        bool asked = false;
        for (auto ip : local) {
            const auto own = address(ip, 0).sin_addr;
            if (setsockopt(socket, IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char*>(&own), sizeof own) != 0) continue;
            write(group, kQuestion, sizeof kQuestion);
            asked = true;
        }
        if (asked) {
            const auto any = address(INADDR_ANY, 0).sin_addr;
            setsockopt(socket, IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char*>(&any), sizeof any);
        } else write(group, kQuestion, sizeof kQuestion);
#endif
    }

    void found(const sockaddr_in& from, Bytes message) const {
        if (!listening || port != kPort) return;
#ifdef __IPHONEOS__
        if (host || from.sin_port != htons(port) || message.size != sizeof kHere ||
            std::memcmp(message.data, kHere, sizeof kHere)) return;
#else
        if (from.sin_port != htons(5353) || !nearby(message, host)) return;
        if (host) return write(address(ntohl(from.sin_addr.s_addr), kVisitor), kHere, sizeof kHere);
#endif
        send(address(ntohl(from.sin_addr.s_addr), port), peers[0]->number, kKnock);
    }

    uint8_t received[1500]{};
    // Every wire reads from this socket. Leave packets for the other guests in their own queues.
    void receive() {
        sockaddr_in from{};
        for (int n = 0; n < 128; n++) {
            Length length = sizeof from;
            const auto size = recvfrom(socket, reinterpret_cast<char*>(received), sizeof received, 0, reinterpret_cast<sockaddr*>(&from), &length);
            if (size < 0) {
#ifdef _WIN32
                // One guest has closed the port, or one packet was too long. Others can still be waiting.
                const int error = WSAGetLastError();
                if (error == WSAECONNRESET || error == WSAEMSGSIZE) continue;
#endif
                break;
            }
            const Bytes message{received, static_cast<size_t>(size)};
            if (!valid(message, header.data() + 6)) {
                found(from, message);
                continue;
            }
            const auto kind = message.u8(5);
            const auto number = message.i64(10);
            if (host && kind == kKnock) {
                knock(from, number, message);
                continue;
            }
            Peer* peer = nullptr;
            for (auto& one : peers) {
                if (one && one->number == number && same(one->address, from)) peer = one.get();
            }
            if (!host && peers[0] && peers[0]->state != State::kTogether && peers[0]->state != State::kFailed) {
                auto& one = *peers[0];
                if (from.sin_port != htons(port) || one.number != number || (one.state == State::kJoining && !peer)) continue;
                if (kind == kGame || kind == kKnock || (kind == kLeft && one.state != State::kJoining)) continue;
                if (kind == kWrong || message.u8(4) != kWireVersion || ((kind == kYes || kind == kWait) && message.u32(kHeader) != rules)) why = Why::kOtherVersion;
                else if (kind == kLeft) why = Why::kGone;
                else if (kind == kNo) why = Why::kRefused;
                else if (kind == kBusy) why = Why::kFull;
                else if (kind == kYes || kind == kWait) {
                    listen(false);
                    one.address = from;
                    one.state = kind == kYes ? State::kTogether : State::kJoining;
                    one.name = read_name(message);
                }
                if (why != Why::kNothing) one.state = State::kFailed;
                continue;
            }
            if (!peer || message.u8(4) != kWireVersion) continue;
            if (kind == kLeft) {
                if (host && !peer->taken) {
                    for (int i = 1; i < most; ++i) if (peers[i].get() == peer) part(i);
                } else peer->state = State::kFailed;
                continue;
            }
            if (peer->state == State::kTogether && kind == kGame && peer->waiting.size() < 128)
                peer->waiting.emplace_back(message.data + kHeader, message.data + message.size);
        }
    }

    void knock(const sockaddr_in& from, int64_t number, Bytes message) {
        if (message.u8(4) != kWireVersion || message.u32(kHeader) != rules) return send(from, number, kWrong);
        for (const auto& past : refused) {
            if (past.who.number == number && past.who.address.sin_port == from.sin_port) return send(from, number, past.reply);
        }
        int free = 0;
        for (int place = 1; place < most; place++) {
            auto& peer = peers[place];
            if (!peer) {
                if (!free) free = place;
                continue;
            }
            // A guest on this machine knocks over both loopback and broadcast.
            if (peer->number != number || peer->address.sin_port != from.sin_port) continue;
            if (!same(peer->address, from)) return;
            peer->since = now;
            if (peer->state == State::kFailed) return send(from, number, kNo);
            return send(from, number, peer->state == State::kTogether ? kYes : kWait);
        }
        if (!free) return send(from, number, kBusy);
        auto& peer = peers[free];
        peer = std::make_shared<Peer>();
        peer->address = from;
        peer->number = number;
        peer->name = read_name(message);
        peer->since = now;
        peer->state = State::kKnocking;
        ++visits[free];
        send(from, number, kWait);
    }

    void part(int place, Kind reply = kNo) {
        auto peer = std::move(peers[place]);
        if (!peer) return;
        if (host) {
            if (refused.size() == 8) refused.pop_front();
            refused.push_back({{peer->address, peer->number}, reply});
        }
        if (peer->state == State::kKnocking) send(*peer, reply);
        if (peer->state == State::kTogether || peer->state == State::kJoining) send(*peer, kLeft);
        peer->state = State::kFailed;
        peer->waiting.clear();
    }
};

class HomeWire final : public Wire {
public:
    HomeWire(const std::shared_ptr<HomePort>& port, std::shared_ptr<Peer> peer) : port_(port), peer_(std::move(peer)) {}
    void step(double) override {}
    void send(const uint8_t* bytes, size_t size) override {
        if (auto port = port_.lock(); port && bytes && size && peer_->state == Meeting::State::kTogether) port->send(*peer_, kGame, bytes, size);
    }
    State state() const override {
        return !port_.expired() && peer_->state == Meeting::State::kTogether ? State::kOpen : State::kClosed;
    }
    bool take(std::vector<uint8_t>& packet) override {
        auto port = port_.lock();
        if (!port || state() == State::kClosed) return false;
        if (peer_->waiting.empty()) port->receive();
        if (state() == State::kClosed || peer_->waiting.empty()) return false;
        packet = std::move(peer_->waiting.front());
        peer_->waiting.pop_front();
        return true;
    }

private:
    std::weak_ptr<HomePort> port_;
    std::shared_ptr<Peer> peer_;
};

class HomeMeeting : public Meeting {
public:
    HomeMeeting(uint16_t port, bool loop, uint32_t rules) : port_(port), loop_(loop), rules_(rules) {}
    bool at_home() const override { return true; }
    bool online() const override { return false; }
    void invite(const std::string& name, int most, const Code* shared) override {
        if (!begin(true, name)) return;
        line_->most = std::clamp(most, 2, 4);
        if (shared) code_ = *shared;
        else {
            std::random_device draw;
            for (auto& thing : code_.things) thing = static_cast<uint8_t>(draw() % 12);
        }
        tell_code();
    }
    void join(const Code& code, const std::string& name) override {
        if (!begin(false, name)) return;
        code_ = code;
        tell_code();
        auto& host = line_->peers[0];
        host = std::make_shared<Peer>();
        host->number = static_cast<int64_t>(SDL_GetPerformanceCounter());
        host->state = State::kLooking;
    }
    void step(double now) override {
        if (!line_) return;
        line_->now = now;
#ifdef _WIN32
        const bool knocks = !line_->host && now >= next_;
#endif
        line_->discover();
#ifdef __IPHONEOS__
        if (line_->service && line_->service->denied() && state() != State::kTogether) return fail(Why::kPermission);
#endif
        if (!line_->host) {
            auto& host = *line_->peers[0];
            if (host.since < 0) host.since = now;
            const bool looks = host.state == State::kLooking;
            if ((looks || host.state == State::kJoining) && now >= next_) {
                if (now - host.since >= (looks ? 5 : 60)) return fail(looks ? Why::kNoGame : Why::kNoAnswer);
                if (looks) {
                    host.address = address(INADDR_LOOPBACK, port_);
#ifdef __IPHONEOS__
                    if (line_->service) {
                        const auto ip = line_->service->next();
                        if (ip) host.address = address(ip, port_);
                    }
#else
                    if (!loop_) {
                        line_->send(host, kKnock);
                        for (const auto ip : line_->networks.destinations(now).addresses) line_->send(address(ip, port_), host.number, kKnock);
                        host.address = address(INADDR_BROADCAST, port_);
                    }
#endif
                }
                line_->send(host, kKnock);
                next_ = now + 0.25;
            }
        }
        line_->receive();
#ifdef _WIN32
        if (knocks && state() == State::kLooking) {
            if (!line_->networks.looking() && line_->attempts.blocked()) return fail(Why::kBlocked);
            line_->attempts = {};
        }
#endif
        if (!line_->host && line_->peers[0]->state == State::kFailed) return fail(line_->why == Why::kNothing ? Why::kGone : line_->why);
        for (int i = 1; i <= 3; i++)
            if (state(i) == State::kKnocking && now - line_->peers[i]->since > 10) answer(i, false);
    }
    void answer(bool yes) override { answer(first(State::kKnocking), yes); }
    void answer(int guest, bool yes) override {
        if (state(guest) != State::kKnocking) return;
        if (!yes) return part(guest);
        auto& peer = *line_->peers[guest];
        peer.state = State::kTogether;
        line_->send(peer, kYes);
    }
    void leave() override {
        if (line_) for (int i = 0; i <= 3; i++) line_->part(i);
        line_.reset();
        why_ = Why::kNothing;
    }
    void full(int guest) override { if (state(guest) == State::kKnocking) line_->part(guest, kBusy); }
    void part(int guest) override { if (is_guest(guest)) line_->part(guest); }
    State state() const override {
        if (!line_) return why_ == Why::kNothing ? State::kOff : State::kFailed;
        if (!line_->host) return line_->peers[0]->state;
        if (first(State::kTogether)) return State::kTogether;
        return first(State::kKnocking) ? State::kKnocking : State::kOpen;
    }
    State state(int guest) const override { return is_guest(guest) ? line_->peers[guest]->state : State::kOff; }
    unsigned visit(int guest) const override { return line_ && guest > 0 && guest <= 3 ? line_->visits[guest] : 0; }
    Why why() const override { return line_ ? line_->why : why_; }
    Code code() const override { return code_; }
    std::string friend_name() const override {
        if (!line_) return {};
        if (!line_->host) return line_->peers[0]->name;
        return friend_name(first(state()));
    }
    std::string friend_name(int guest) const override { return is_guest(guest) ? line_->peers[guest]->name : ""; }
    std::unique_ptr<Wire> take_wire() override {
        if (state() != State::kTogether) return {};
        return line_->host ? take_wire(first(State::kTogether)) : take(0);
    }
    std::unique_ptr<Wire> take_wire(int guest) override {
        return state(guest) == State::kTogether ? take(guest) : nullptr;
    }

private:
    const uint16_t port_;
    const bool loop_;
    const uint32_t rules_;
    std::shared_ptr<HomePort> line_;
    Why why_ = Why::kNothing;
    Code code_{};
    double next_ = 0;

    bool is_guest(int guest) const { return line_ && guest > 0 && guest <= 3 && line_->peers[guest]; }
    int first(State wanted) const {
        for (int i = 1; i <= 3; i++) if (state(i) == wanted) return i;
        return 0;
    }
    std::unique_ptr<Wire> take(int place) {
        auto& peer = line_->peers[place];
        if (std::exchange(peer->taken, true)) return {};
        return std::make_unique<HomeWire>(line_, peer);
    }
    bool begin(bool host, const std::string& name) {
        leave();
        next_ = 0;
        line_ = std::make_shared<HomePort>();
        line_->rules = rules_;
        if (line_->open(host, loop_, port_, name)) return true;
        fail(Why::kNoConnection);
        return false;
    }
    void tell_code() { std::memcpy(line_->header.data() + 6, code_.things.data(), 4); }
    void fail(Why reason) {
        leave();
        why_ = reason;
    }
};

class LoopMeeting final : public HomeMeeting {
public:
    explicit LoopMeeting(uint32_t rules) : HomeMeeting(43876, true, rules) {}
};

}  // namespace

std::unique_ptr<Meeting> home_meeting(uint16_t port, uint32_t rules) { return std::make_unique<HomeMeeting>(port, false, rules); }
std::unique_ptr<Meeting> loop_meeting(uint32_t rules) { return std::make_unique<LoopMeeting>(rules); }

}  // namespace beyond
#else
namespace beyond {
std::unique_ptr<Meeting> home_meeting(uint16_t, uint32_t) { return {}; }
std::unique_ptr<Meeting> loop_meeting(uint32_t) { return {}; }
}  // namespace beyond
#endif
