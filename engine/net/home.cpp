#include "net/home.h"

#if !defined(__EMSCRIPTEN__) && !defined(__SWITCH__)
#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cstring>
#include <utility>

#include <SDL_timer.h>

#include "core/bytes.h"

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

// Every datagram names the invitation and this particular knock. A late answer from last time does not count.
enum Kind : uint8_t { kKnock, kWait, kYes, kNo, kWrong, kBusy, kGame, kLeft };
constexpr size_t kHeader = 18, kName = 12, kMost = 1100;
constexpr uint32_t kMagic = 0x59444e42;

struct SocketPair {
    Socket socket = kNone;
    sockaddr_in peer{};
    std::array<uint8_t, kHeader> header{};
    std::string name;
    bool closed = false;
#ifdef _WIN32
    WSADATA data{};
    bool started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#endif

    ~SocketPair() {
#ifdef _WIN32
        if (socket != kNone) closesocket(socket);
        if (started) WSACleanup();
#else
        if (socket != kNone) close(socket);
#endif
    }

    bool open(bool host, bool loop, uint16_t port, const std::string& who) {
#ifdef _WIN32
        if (!started) return false;
#endif
        socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (socket == kNone) return false;
#ifdef _WIN32
        u_long on = 1;
        if (ioctlsocket(socket, FIONBIO, &on) != 0) return false;
#else
        if (fcntl(socket, F_SETFL, O_NONBLOCK) < 0) return false;
#endif
        if (!host && !loop) {
            const int yes = 1;
            if (setsockopt(socket, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&yes), sizeof yes) != 0) return false;
        }
        const auto local = address(loop ? INADDR_LOOPBACK : INADDR_ANY, host ? port : 0);
        if (bind(socket, reinterpret_cast<const sockaddr*>(&local), sizeof local) != 0) return false;
        for (const char c : who) {
            if (name.size() == kName) break;
            if (c >= ' ' && c <= '~') name.push_back(c);
        }
        if (name.empty()) name = "Friend";
        std::memcpy(header.data(), &kMagic, 4);
        header[4] = kWireVersion;
        return true;
    }

    void send(Kind kind, const uint8_t* bytes = nullptr, size_t size = 0) const {
        if (size > kMost || closed) return;
        uint8_t packet[kHeader + kMost];
        std::memcpy(packet, header.data(), kHeader);
        packet[5] = kind;
        if (kind == kKnock || kind == kWait || kind == kYes) {
            size = name.size();
            bytes = reinterpret_cast<const uint8_t*>(name.data());
        }
        if (size) std::memcpy(packet + kHeader, bytes, size);
        sendto(socket, reinterpret_cast<const char*>(packet), static_cast<Count>(kHeader + size), 0, reinterpret_cast<const sockaddr*>(&peer), sizeof peer);
    }

    uint8_t received[kHeader + kMost + 1]{};
    bool take(sockaddr_in& from, Bytes& message) {
        Length length = sizeof from;
        const auto size = recvfrom(socket, reinterpret_cast<char*>(received), sizeof received, 0, reinterpret_cast<sockaddr*>(&from), &length);
        if (size < 0) return false;
        message = {received, static_cast<size_t>(size)};
        return true;
    }

    bool ours(Bytes message) const {
        return message.size >= kHeader && message.u32(0) == kMagic && std::memcmp(received + 6, header.data() + 6, kHeader - 6) == 0;
    }
};

class HomeWire final : public Wire {
public:
    HomeWire(std::shared_ptr<SocketPair> link, bool host) : link_(std::move(link)), host_(host) {}
    void step(double) override {}
    void send(const uint8_t* bytes, size_t size) override { link_->send(kGame, bytes, size); }
    State state() const override { return link_->closed ? State::kClosed : State::kOpen; }
    bool take(std::vector<uint8_t>& packet) override {
        sockaddr_in from{};
        Bytes message;
        for (int n = 0; n < 16 && link_->take(from, message); n++) {
            if (!same(from, link_->peer) || !link_->ours(message) || message.u8(4) != kWireVersion) continue;
            if (message.u8(5) == kKnock && host_) link_->send(kYes);  // the answer was lost
            if (message.u8(5) == kLeft) link_->closed = true;
            if (message.u8(5) != kGame) continue;
            if (message.size > kHeader + kMost) {
                link_->closed = true;
                return false;
            }
            packet.assign(message.data + kHeader, message.data + message.size);
            return true;
        }
        return false;
    }

private:
    std::shared_ptr<SocketPair> link_;
    bool host_;
};

class HomeMeeting : public Meeting {
public:
    HomeMeeting(uint16_t port, bool loop) : port_(port), loop_(loop) {}
    void invite(const std::string& name) override {
        if (!begin(true, name)) return;
        auto number = SDL_GetPerformanceCounter();
        for (auto& thing : code_.things) {
            thing = static_cast<uint8_t>(number % 12);
            number /= 12;
        }
        tell_code();
        state_ = State::kOpen;
    }
    void join(const Code& code, const std::string& name) override {
        if (!begin(false, name)) return;
        code_ = code;
        tell_code();
        const uint64_t knock = SDL_GetPerformanceCounter();
        std::memcpy(link_->header.data() + 10, &knock, 8);
        state_ = State::kLooking;
    }
    void step(double now) override {
        if (!link_ || taken_ || state_ == State::kTogether) return;
        if (since_ < 0) since_ = now;
        if (!host_ && now >= next_) {
            if (now - since_ >= (state_ == State::kLooking ? 5 : 60)) return fail(state_ == State::kLooking ? Why::kNoGame : Why::kNoAnswer);
            if (state_ == State::kLooking) {
                link_->peer = address(INADDR_LOOPBACK, port_);
                if (!loop_) {
                    link_->send(kKnock);
                    link_->peer = address(INADDR_BROADCAST, port_);
                }
            }
            link_->send(kKnock);
            next_ = now + 0.25;
        }
        sockaddr_in from{};
        Bytes message;
        for (int n = 0; n < 32 && link_ && link_->take(from, message); n++) {
            if (message.size < kHeader || message.size > kHeader + kName || message.u32(0) != kMagic ||
                std::memcmp(message.data + 6, link_->header.data() + 6, 4) != 0) continue;
            const auto kind = message.u8(5);
            if (host_) {
                if (kind != kKnock || (state_ == State::kKnocking && (!same(from, link_->peer) || !link_->ours(message)))) continue;
                link_->peer = from;
                std::memcpy(link_->header.data() + 10, message.data + 10, 8);
                if (message.i64(10) == refused_) {
                    link_->send(kNo);
                    continue;
                }
                if (message.u8(4) != kWireVersion) {
                    link_->send(kWrong);
                    continue;
                }
                since_ = now;
                state_ = State::kKnocking;
                link_->send(kWait);
            } else {
                if (from.sin_port != htons(port_) || !link_->ours(message) || (state_ == State::kJoining && !same(from, link_->peer))) continue;
                if (kind == kWrong || message.u8(4) != kWireVersion) return fail(Why::kOtherVersion);
                if (kind == kNo) return fail(Why::kRefused);
                if (kind == kBusy) return fail(Why::kFull);
                if (kind != kYes && kind != kWait) continue;
                link_->peer = from;
                state_ = kind == kYes ? State::kTogether : State::kJoining;
            }
            friend_.clear();
            for (size_t i = kHeader; i < message.size; i++) {
                if (message.data[i] >= ' ' && message.data[i] <= '~') friend_.push_back(static_cast<char>(message.data[i]));
            }
            if (friend_.empty()) friend_ = "Friend";
            if (state_ == State::kTogether) break;
        }
        if (state_ == State::kKnocking && now - since_ > 10) answer(false);
    }
    void answer(bool yes) override {
        if (state_ != State::kKnocking) return;
        link_->send(yes ? kYes : kNo);
        if (!yes) {
            friend_.clear();
            refused_ = Bytes{link_->header.data(), kHeader}.i64(10);
        }
        state_ = yes ? State::kTogether : State::kOpen;
    }
    void leave() override {
        if (link_ && state_ == State::kTogether) {
            link_->send(kLeft);
            link_->closed = true;
        }
        link_.reset();
        state_ = State::kOff;
        why_ = Why::kNothing;
        friend_.clear();
    }
    State state() const override { return state_; }
    Why why() const override { return why_; }
    Code code() const override { return code_; }
    std::string friend_name() const override { return friend_; }
    std::unique_ptr<Wire> take_wire() override {
        if (state_ != State::kTogether || taken_) return {};
        taken_ = true;
        return std::make_unique<HomeWire>(link_, host_);
    }

private:
    const uint16_t port_;
    const bool loop_;
    bool host_ = false, taken_ = false;
    std::shared_ptr<SocketPair> link_;
    State state_ = State::kOff;
    Why why_ = Why::kNothing;
    Code code_{};
    std::string friend_;
    double next_ = 0, since_ = -1;
    int64_t refused_ = 0;

    bool begin(bool host, const std::string& name) {
        leave();
        host_ = host;
        taken_ = false;
        next_ = 0;
        since_ = -1;
        link_ = std::make_shared<SocketPair>();
        if (link_->open(host, loop_, port_, name)) return true;
        fail(Why::kNoConnection);
        return false;
    }
    void tell_code() { std::memcpy(link_->header.data() + 6, code_.things.data(), 4); }
    void fail(Why reason) {
        leave();
        state_ = State::kFailed;
        why_ = reason;
    }
};

class LoopMeeting final : public HomeMeeting {
public:
    LoopMeeting() : HomeMeeting(43876, true) {}
};

}  // namespace

std::unique_ptr<Meeting> home_meeting(uint16_t port) { return std::make_unique<HomeMeeting>(port, false); }
std::unique_ptr<Meeting> loop_meeting() { return std::make_unique<LoopMeeting>(); }

}  // namespace beyond
#else
namespace beyond {
std::unique_ptr<Meeting> home_meeting(uint16_t) { return {}; }
std::unique_ptr<Meeting> loop_meeting() { return {}; }
}  // namespace beyond
#endif
