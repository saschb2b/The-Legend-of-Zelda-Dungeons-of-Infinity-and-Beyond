// All workshop files from this checkout, and failed saves while one is live.
#include "tests/model_pack.h"

#include <algorithm>
#include <cstring>

#include "tests/system_checks.h"
#include "view/all_around.h"
#include "view/models.h"
#include "view/chest.h"
#include "view/thing_shapes.h"

using namespace beyond;

int main() {
    open_models();
    using namespace ModelFiles;
    for (int i = 0; i < kNames; i++) {
        const auto name = static_cast<Name>(i);
        check(get(name).triangles() > 0, path(name) + " has faces");
    }
    for (const bool around : {false, true}) {
        AllAround::set(around);
        for (const bool fine : {true, false}) {
            for (int i = -2; i < 10; i++) {
                std::vector<Corner> made;
                Modeller maker(space_on_floor(0, 0, 0, 0, 0), fine, made);
                put(maker, i == -2 ? kPegged : i == -1 ? kWaved : kSign, i);
                check(!made.empty() && made.size() % 4 == 0, "a complete piece of furniture or carving");
            }
        }
    }
    {
        const auto& torch = get(kTorch);
        for (const bool fine : {false, true}) {
            const auto* cup = torch.part("cup", fine);
            check(cup && !cup->faces.empty() && cup->faces[0].points[0].v > 0 && cup->faces[0].points[0].v < 1, "the cup shows the torch drawing");
        }
        const auto mark = torch_flame();
        check(mark.x == 0 && mark.y == -6 && mark.z == 8, "the fire stands in its bowl");
        auto broken = read_file(std::string(BEYOND_CHECKOUT) + "/game/" + path(kTorch));
        const std::string name = "flame";
        const auto at = std::search(broken.begin(), broken.end(), name.begin(), name.end());
        if (at != broken.end()) *at = 'b';
        std::string why;
        check(!replace(kTorch, view(broken), why) && why.find(name) != std::string::npos && torch_flame().z == mark.z, "keep the old torch if the flame is missing");
    }
    {
        const auto& block = get(kSpikes);
        const auto* drawing = drawing_of(kSpikes);
        check(drawing && drawing->parts.size() == 15, "a base, a cap, a plate and twelve spikes");
        if (drawing) for (const bool fine : {true, false}) {
            for (const auto& name : drawing->parts) {
                const auto* part = block.part(name, fine);
                check(part && !part->faces.empty() && paint(part->faces.front().paint).matter == Matter::kBlade, "a blade surface on " + name);
            }
        }
    }
    const auto chest = read_file(std::string(BEYOND_CHECKOUT) + "/game/" + path(kChest));
    if (chest.empty()) return 1;
    {
        ModelFiles::Model copy, missing;
        std::string why;
        const Bytes bytes{chest.data(), chest.size()};
        check(read_model(bytes, false, palette_of_game(), copy, why) && copy.triangles() == get(kChest).triangles(), "read a separate model");
        check(!read_model(bytes, false, {}, missing, why), "use only the supplied palette");
    }
    // Automatic room detail can be low while the artist edits the detailed lid.
    // Replacing the file must keep the selection, including after F7.
    for (const bool around : {false, true}) {
        AllAround::set(around);
        const auto count_faces = [](bool fine) {
            ShapeFaces shape;
            add_chest(kChestTable[0], 0, shape, fine);
            return shape.seen.size() + shape.behind.size();
        };
        const auto high = count_faces(true);
        preview_detail(kChest, false);
        const auto low = count_faces(false);
        check(high > low && count_faces(true) == low, "F7 changes the room to the light chest");
        preview_detail(kChest, true);
        std::string warning;
        check(replace(kChest, view(chest), warning) && count_faces(false) == high, "the room uses the edited mesh after a save");
    }
    const size_t before = get(kChest).triangles();
    const auto refuse = [&](Bytes bytes) {
        std::string why;
        check(!replace(kChest, bytes, why) && !why.empty() && get(kChest).triangles() == before, "a bad save leaves the good chest in place");
    };
    for (size_t size = 0; size < chest.size(); size = size * 2 + 1) refuse({chest.data(), size});
    for (const auto& change : {std::pair{"\"lid\"", "\"rod\""}, {"\"light\"", "\"wrong\""}, {"\"scene\":0", "\"scene\":9"}, {"\"scenes\"", "\"images\""},
                              {"\"byteOffset\":0", "\"byteOffset\":9"}, {"\"version\":\"2.0\"", "\"version\":\"3.0\""}}) {
        auto wrong = chest;
        const auto at = std::search(wrong.begin(), wrong.end(), change.first, change.first + std::strlen(change.first));
        check(at != wrong.end(), "found the field to damage");
        if (at == wrong.end()) continue;
        std::copy_n(change.second, std::strlen(change.second), at);
        refuse(view(wrong));
    }
    auto damaged = chest;
    const size_t data = 28 + view(chest).u32(12);
    std::fill_n(damaged.data() + data, 4, 255);
    refuse(view(damaged));
    std::string reason;
    check(replace(kChest, view(chest), reason), "the next good save works");
    // A standard Blender export. Six child meshes have local positions and
    // rotations. Some faces are behind the seat's origin, even from above.
    const auto stool = read_file(std::string(BEYOND_CHECKOUT) + "/game/" + path(kStool));
    const auto& plain = get(kStool);
    const auto* seat = plain.part("body", true);
    check(plain.ordinary && seat && seat == plain.part("body", false), "one mesh can serve both levels");
    if (!seat) return 1;
    const auto count = plain.triangles();
    check(count == seat->faces.size() && count > 0, "the legs and pegs travel with the seat");
    AllAround::set(false);
    std::vector<Corner> made;
    Modeller maker(space_on_floor(0, 0, 0, 0, 0), true, made);
    put(maker, kStool);
    check(made.size() == count * 4, "negative depths are visible in a plain model");
    for (const auto& change : {std::pair{"heartwood", "something"}, {"\"material\":0", "\"material\":9"},
                              {"\"children\":[0", "\"children\":[6"}, {"\"mesh\":0", "\"mesh\":9"},
                              {"\"indices\":2", "\"indices\":0"}, {"\"nodes\":[6]", "\"nodes\":[7]"}}) {
        auto wrong = stool;
        const auto at = std::search(wrong.begin(), wrong.end(), change.first, change.first + std::strlen(change.first));
        check(at != wrong.end(), "found the ordinary field to damage");
        if (at == wrong.end()) continue;
        std::copy_n(change.second, std::strlen(change.second), at);
        check(!replace(kStool, view(wrong), reason) && !reason.empty() && get(kStool).triangles() == count,
              "an invalid material, hierarchy or mesh keeps the last good stool");
    }
    check(replace(kStool, view(stool), reason) && reason.empty(), "the repaired stool clears the warning");
    return result();
}
