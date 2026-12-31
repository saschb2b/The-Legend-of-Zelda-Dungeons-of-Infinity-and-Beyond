// The service delivers membership notices and packets in whichever order the test chooses.
// No SDK library, settings, clock or connection is needed.
#pragma once

#include "net/epic_room.h"
#include "tests/system_checks.h"

#include <algorithm>
#include <cstring>

namespace beyond::epic::test {

struct Device {
    struct Packet {
        EOS_ProductUserId sender;
        uint8_t channel;
        std::vector<uint8_t> bytes;
    };
    std::deque<Packet> inbox;
    int accepted = 0, kicked = 0, closed = 0;

    static Device& device(EOS_ProductUserId id) { return *reinterpret_cast<Device*>(id); }
    Sdk fake;
    std::shared_ptr<Room> link = std::make_shared<Room>("", fake);
    std::unique_ptr<Meeting> game = meeting(link);

    explicit Device(const char* name, Device* host = nullptr) {
        fake.P2P_AcceptConnection = [](auto, const auto* options) {
            device(options->RemoteUserId).accepted++;
            return Result::EOS_Success;
        };
        fake.P2P_CloseConnection = [](auto, const auto*) { return Result::EOS_Success; };
        fake.Lobby_KickMember = [](auto, const auto* options, auto, auto) { device(options->TargetUserId).kicked++; };
        fake.Lobby_DestroyLobby = [](auto, const auto* options, auto, auto) { device(options->LocalUserId).closed++; };
        fake.Lobby_LeaveLobby = [](auto, const auto* options, auto, auto) { device(options->LocalUserId).closed++; };
        fake.P2P_SendPacket = [](auto, const auto* options) {
            auto& target = device(options->RemoteUserId);
            const auto* data = static_cast<const uint8_t*>(options->Data);
            target.inbox.push_back({options->LocalUserId, options->Channel, {data, data + options->DataLengthBytes}});
            return Result::EOS_Success;
        };
        fake.P2P_ReceivePacket = [](auto, const auto* options, auto* sender, auto* socket, auto* channel, auto* data, auto* size) {
            auto& target = device(options->LocalUserId);
            if (target.inbox.empty()) return Result::EOS_NotFound;
            const auto& packet = target.inbox.front();
            *sender = packet.sender;
            *socket = target.link->socket;
            *channel = packet.channel;
            *size = static_cast<uint32_t>(packet.bytes.size());
            if (*size) std::memcpy(data, packet.bytes.data(), *size);
            target.inbox.pop_front();
            return Result::EOS_Success;
        };
        link->me = reinterpret_cast<EOS_ProductUserId>(this);
        link->name = name;
        link->lobby = "test";
        link->code = {{4, 8, 1, 0}};
        link->now = 0;
        link->most = 4;
        link->host = !host;
        link->state = host ? State::kJoining : State::kOpen;
        if (host) {
            auto& owner = link->peers[0];
            owner.id = host->link->me;
            owner.state = State::kJoining;
        }
    }

    void notice(const Device& who, EOS_ELobbyMemberStatus status) {
        EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo event{};
        event.LobbyId = "test";
        event.TargetUserId = who.link->me;
        event.CurrentStatus = status;
        link->changed(event);
    }

    void knock(Device& visitor) {
        notice(visitor, EOS_ELobbyMemberStatus::EOS_LMS_JOINED);
        visitor.link->greet(visitor.link->peers[0]);
    }
};

inline void orders() {
    {
        Device host("Host"), first("One", &host), second("Two", &host);
        host.link->most = 2;
        host.knock(first);
        host.knock(second);
        check(!first.kicked && second.kicked == 1, "only one guest when two can play");
    }
    {
        Device host("Host"), first("One", &host), second("Two", &host);
        host.link->requested(first.link->me);
        host.knock(first);
        host.game->step(1);
        host.game->answer(true);
        first.game->step(1);
        host.game->step(1.1);
        check(host.game->state(1) == State::kTogether, "connected before the session takes the wire");
        host.notice(first, EOS_ELobbyMemberStatus::EOS_LMS_LEFT);
        check(host.game->state(1) == State::kOff, "no unclaimed wire holds a place");
        host.link->requested(second.link->me);
        host.knock(second);
        host.game->step(2);
        check(host.game->friend_name(1) == "Two", "the next guest takes the free place");
    }
    std::array<size_t, 3> order{0, 1, 2};
    do {
        Device host("Host"), first("One", &host), second("Two", &host), third("Three", &host);
        Device* guests[] = {&first, &second, &third};
        auto& game = *host.game;
        for (auto* guest : guests) host.link->requested(guest->link->me);
        std::array<std::unique_ptr<Wire>, 3> admitted;
        int place = 0;
        for (auto n : order) {
            Device& guest = *guests[n];
            host.knock(guest);
            ++place;
            game.step(place);
            check(game.friend_name(place) == guest.link->name && guest.accepted == 1, "membership sets the order");
            if (place == 1) game.answer(true);
            else game.answer(place, true);
            guest.game->step(place);
            game.step(place + 0.1);
            check(game.state(place) == State::kTogether && guest.game->friend_name() == "Host", "one host per guest");
            // As in the running session, take the wire so a lost guest holds their place until part().
            admitted[n] = game.take_wire(place);
            check(admitted[n] != nullptr, "admitted wire");
        }
        // Only the middle guest has sent nothing for thirty seconds.
        for (auto i : {0u, 2u}) host.inbox.push_back({guests[order[i]]->link->me, 0, {2}});
        game.step(33);
        check(game.state(1) == State::kTogether && game.state(2) == State::kFailed && game.state(3) == State::kTogether,
              "only the quiet guest times out");
        for (auto i : {0u, 1u, 2u}) {
            const auto& wire = admitted[order[i]];
            check(wire && wire->state() == (i == 1 ? Wire::State::kClosed : Wire::State::kOpen), "only the quiet wire closes");
        }
        game.leave();
    } while (std::next_permutation(order.begin(), order.end()));
    std::puts("Six arrival orders, one timeout in each, the other lines stay open");
}

inline void four() {
    using Change = EOS_ELobbyMemberStatus;
    Device host("Host"), first("One", &host), second("Two", &host), third("Three", &host);
    auto& game = *host.game;
    const auto code = game.code();
    Device* guests[] = {&first, &second, &third};
    for (auto* guest : guests) host.link->requested(guest->link->me);
    for (auto* guest : guests) {
        check(!guest->accepted, "a socket alone does not let anybody in");
        host.knock(*guest);
        check(guest->accepted == 1, "an early request waits for the lobby");
    }
    game.step(1);
    check(game.state() == State::kKnocking && game.friend_name() == "One", "first knock");
    check(game.state(-1) == State::kOff && !game.take_wire(4) && game.friend_name(0).empty(), "only places one to three");
    Device extra("Two", &host);
    host.notice(extra, Change::EOS_LMS_JOINED);
    check(extra.kicked == 1, "no fifth place");
    for (int i : {3, 1, 2}) {
        check(game.state(i) == State::kKnocking && game.visit(i) == 1, "three separate knocks");
        check(game.friend_name(i) == guests[i - 1]->link->name, "name belongs to place");
        game.answer(i, true);
        check(game.state(i) == State::kJoining && !game.take_wire(i), "wait for receipt");
        guests[i - 1]->game->step(1);
    }
    game.step(2);
    std::unique_ptr<Wire> up[3], down[3];
    for (int i = 0; i < 3; ++i) {
        auto& guest = *guests[i]->game;
        check(game.state(i + 1) == State::kTogether && guest.state() == State::kTogether, "each guest admitted");
        up[i] = guest.take_wire();
        down[i] = game.take_wire(i + 1);
        check(up[i] && down[i] && !guest.take_wire() && !game.take_wire(i + 1), "one wire at each end");
        if (!up[i] || !down[i]) return;
        const auto byte = static_cast<uint8_t>(i + 2);
        up[i]->send(&byte, 1);
        down[i]->send(&byte, 1);
    }
    std::vector<uint8_t> bytes;
    game.step(2.1);
    for (int i = 0; i < 3; ++i) {
        guests[i]->game->step(2.1);
        for (auto* wire : {up[i].get(), down[i].get()}) {
            check(wire->take(bytes) && bytes.size() == 1 && bytes.front() == i + 2 && !wire->take(bytes), "no crossed wires");
        }
    }
    std::puts("Three simultaneous knocks, three separate lines in both directions");
    host.notice(second, Change::EOS_LMS_LEFT);
    check(game.state(2) == State::kFailed && game.friend_name(2) == "Two", "gone until part");
    check(down[1]->state() == Wire::State::kClosed && game.state() == State::kTogether, "only the middle line closed");
    game.part(2);
    check(game.state(2) == State::kOff && game.visit(2) == 1, "the middle place is free");
    host.knock(extra);
    host.link->requested(extra.link->me);
    game.step(2.2);
    check(game.visit(2) == 2 && game.friend_name(2) == "Two" && extra.accepted == 1, "same name, new knock");
    game.answer(2, false);
    check(game.state(2) == State::kOff && extra.kicked == 2, "refusal leaves room for another");
    Device replacement("Four", &host);
    host.knock(replacement);
    game.step(2.3);
    check(game.visit(2) == 3 && game.friend_name(2) == "Four" && game.friend_name(3) == "Three", "lowest free place");
    game.answer(2, true);
    replacement.game->step(2.3);
    game.step(2.4);
    auto next = game.take_wire(2);
    check(next && game.code().things == code.things && game.state(2) == State::kTogether, "same code");
    const uint8_t test = 2;
    down[1]->send(&test, 1);
    host.inbox.push_back({second.link->me, 0, {2}});
    game.step(2.5);
    check(next && !next->take(bytes), "late packet from the previous guest");
    check(down[1]->state() == Wire::State::kClosed && replacement.inbox.empty(), "the old wire cannot reach the replacement");
    std::puts("The middle place fills again under the same code, old wire closed");
    host.inbox.push_back({replacement.link->me, 0, {}});
    up[2]->send(&test, 1);
    game.step(3.5);
    check(game.state(2) == State::kFailed && replacement.kicked == 1, "bad packet closes one line");
    check(down[0]->state() == Wire::State::kSilent && down[2]->state() == Wire::State::kOpen && down[2]->take(bytes), "independent clocks");
    game.part(2);
    game.part(1);
    check(first.kicked == 1 && game.state(3) == State::kTogether, "saying goodbye to one leaves the other playing");
    game.leave();
    check(host.closed == 1 && game.state() == State::kOff && down[2]->state() == Wire::State::kClosed, "host closes all");
    third.notice(host, Change::EOS_LMS_CLOSED);
    check(third.game->why() == Why::kGone && up[2]->state() == Wire::State::kClosed, "guest loses its host");
    std::puts("Separate clocks, separate departures, one goodbye from the host");
}

}  // namespace beyond::epic::test
