// Doors from inside the room. Keep the two halves together and count all faces of both, including the ones at the ends.
#include <algorithm>
#include <cmath>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/door_frames.h"
#include "view/gate_arch.h"
#include "view/gate_vault.h"
#include "view/room_cells.h"

using namespace beyond;

int main() {
    AllAround::set(true);
    for (const int direction : {-1, 1}) {
        for (const bool across : {false, true}) {
            RoomCells cells;
            cells.doorways.resize(2);
            Door& door = cells.doorways[0].door;
            door.across = across ? direction : 0;
            door.down = across ? 0 : direction;
            Door& hidden = cells.doorways[1].door;
            hidden = door;
            hidden.secret = true;
            RoomTiles tiles;
            fit_gates(cells, tiles, {});
            check(door.gate == 48 && !hidden.gate, "a secret has no gate and changes no neighbour");
            hidden.secret = false;
            hidden.veiled = true;
            fit_gates(cells, tiles, {});
            check(door.gate == 48 && !hidden.gate, "a curtain hides its door completely");
            const Rectangle beside = across ? Rectangle{0, 39, 24, 55} : Rectangle{39, 0, 55, 24};
            fit_gates(cells, tiles, {beside});
            check(door.gate == 44, "the largest gate that fits beside a pot");
            tiles.chests.push_back(across ? Rectangle{0, 32, 24, 48} : Rectangle{32, 0, 48, 24});
            fit_gates(cells, tiles, {});
            check(door.gate == 32, "a chest against a post keeps the ordinary frame");
        }
    }
    RoomCells tall;
    tall.doorways.resize(1);
    Door& below = tall.doorways[0].door;
    below.x = 112;
    below.y = 40;
    below.down = -1;
    below.lower = true;
    tall.hangings.push_back({nullptr, WallFrame::kNorth, false, 0, 16, 2, 32, 24});
    fit_gates(tall, {}, {});
    check(below.gate == 32, "the carving above the lower wall stays clear of the cornice");
    for (const bool fine : {false, true}) {
        std::vector<Corner> body;
        const ModelSpace space{{}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        std::vector<Corner> plain;
        Modeller model(space, fine, body), original(space, fine, plain);
        // A seam through a corner in the setting of a jewel must close even when seen from the side.
        model.cord({{2, 0}, {8, 0}, {10, 2}, {10, 8}, {8, 10}, {2, 10}, {0, 8}, {0, 2}}, 4, 0.75, {}, true);
        check(!body.empty() && std::all_of(body.begin(), body.end(), [&](const Corner& c) {
            return std::count_if(body.begin(), body.end(), [&](const Corner& other) {
                return std::abs(c.x - other.x) < 0.001 && std::abs(c.y - other.y) < 0.001 && std::abs(c.z - other.z) < 0.001;
            }) == 4;
        }), "four faces meet at every corner of the rim, including the join");
        body.clear();
        for (Modeller* door : {&original, &model}) {
            build_door_piers(*door, {});
            build_door_lintel(*door, {});
        }
        enlarge_gate(space.place({16, 0, 0}), body, kGateSize);
        check(plain.size() == body.size() && std::equal(plain.begin(), plain.end(), body.begin(), [](const Corner& a, const Corner& b) {
            return std::abs(16 + (a.x - 16) * kGateSize - b.x) < 0.001 && std::abs(a.y * kGateSize - b.y) < 0.001 &&
                   std::abs(a.z * kGateSize - b.z) < 0.001;
        }), "the same door enlarged about its foot");
        const size_t arch = body.size() / 2;
        for (int kind = 0; kind < 12; kind++) {
            for (const bool lower : {false, true}) {
                for (const DoorLook look : {DoorLook::kFramed, DoorLook::kExit, DoorLook::kBlown}) {
                    body.clear();
                    const DoorFrame frame_of_floor{kind, look, lower};
                    build_door_piers(model, frame_of_floor);
                    build_door_lintel(model, frame_of_floor);
                    plain = body;
                    enlarge_gate(space.place({16, 0, 0}), body, kGateSize);
                    check(!body.empty() && std::equal(plain.begin(), plain.end(), body.begin(), [](const Corner& a, const Corner& b) {
                        return a.colour == b.colour && a.u == b.u && a.v == b.v &&
                            std::abs(16 + (a.x - 16) * kGateSize - b.x) < 0.001 && std::abs(a.z * kGateSize - b.z) < 0.001;
                    }), "the posts, lintel and plate keep their shape and colours on both storeys of every floor");
                }
            }
        }
        body.clear();
        const WallFrame frame(WallFrame::kNorth, 0, 0, Door::kWide, Door::kDeep);
        build_gate_vault(frame, 40, true, fine, body, kGateSize);
        // Two outer casings, each with four strips around the mouth and two on either side while the camera rises.
        const size_t vault = body.size() / 2 + 2 * 8 * 2 * (fine ? 5 : 1);
        const auto crown = std::max_element(body.begin(), body.end(), [](const Corner& a, const Corner& b) { return a.z < b.z; });
        check(crown != body.end() && crown->z >= 56 && crown->z <= 64, "the middle of the vault stands above the lintels");
        check(std::all_of(body.begin(), body.end(), [](const Corner& c) {
            return c.z < 1 || c.z >= gate_high(kGateSize) || std::abs(c.x) >= kGateHalf;
        }), "no stone in his way");
        std::vector<Corner> half;
        build_gate_vault(frame, 40, false, fine, half, kGateSize);
        check(body.size() == half.size() * 2 && std::equal(half.begin(), half.end(), body.begin(), [](const Corner& a, const Corner& b) {
            return a.x == b.x && a.y == b.y && a.z == b.z && a.u == b.u && a.v == b.v;
        }), "the near half does not change when the other room wakes");
        std::vector<Corner> broken;
        build_gate_vault(frame, 64, true, fine, broken, 1.0, true);
        check(!broken.empty() && broken.size() < body.size() && std::none_of(broken.begin(), broken.end(), [](const Corner& c) {
            return c.z == 4.25 || c.z == 6;
        }), "no bench or rib through a broken wall");
        std::printf("%s: %zu triangles in the portal, %zu in the chamber\n", fine ? "High" : "Low", arch, vault);
        check(vault <= (fine ? 2500u : 500u), "the vault fits");
    }
    AllAround::set(false);
    return result();
}
