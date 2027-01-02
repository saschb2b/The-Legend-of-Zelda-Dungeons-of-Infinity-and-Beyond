#include "data/media.h"

#include "core/sha256.h"
#include "data/base_tables.h"

namespace beyond {
namespace {

// Byte positions in the two game.droid files. Stop at IEND on each sheet, before any padding.
// The tables in the pack give the checksum of each part, the same at either position.
struct Part {
    enum Kind { kSheet, kMasks, kSound } kind;
    size_t number, december_2024, december_2026, size;
};
constexpr Part kParts[] = {
    {Part::kSheet, 0, 3640320, 7368576, 2183},
    {Part::kSheet, 1, 3642624, 7370880, 656836},
    {Part::kSheet, 2, 4299520, 8027776, 2569},
    {Part::kSheet, 3, 4302208, 8030464, 9935},
    {Part::kSheet, 4, 4312192, 8040448, 21089},
    {Part::kSheet, 5, 4333312, 8061568, 21583},
    {Part::kSheet, 6, 4354944, 8083200, 20467},
    {Part::kSheet, 7, 4375424, 8103680, 20505},
    {Part::kSheet, 8, 4396032, 8124288, 18714},
    {Part::kSheet, 9, 4414848, 8143104, 21145},
    {Part::kSheet, 10, 4436096, 8164352, 20687},
    {Part::kSheet, 11, 4456832, 8185088, 20893},
    {Part::kSheet, 12, 4477824, 8206080, 19613},
    {Part::kSheet, 13, 4497536, 8225792, 9381},
    {Part::kSheet, 14, 4507008, 8235264, 14223},
    {Part::kSheet, 15, 4521344, 8249600, 20024},
    {Part::kSheet, 16, 4541440, 8269696, 58883},
    {Part::kSheet, 17, 4600448, 8328704, 84165},
    {Part::kSheet, 18, 4684672, 8412928, 108860},
    {Part::kSheet, 19, 4793600, 8521856, 118458},
    {Part::kSheet, 20, 4912128, 8640384, 114744},
    {Part::kMasks, 65, 18488, 18504, 104},
    {Part::kMasks, 66, 18692, 18708, 104},
    {Part::kMasks, 67, 18896, 18912, 60},
    {Part::kMasks, 112, 24136, 24152, 1},
    {Part::kMasks, 196, 32732, 32748, 860},
    {Part::kMasks, 314, 45920, 45936, 32},
    {Part::kMasks, 449, 62540, 62560, 120},
    {Part::kMasks, 523, 70848, 70868, 4},
    {Part::kMasks, 701, 89160, 89180, 48},
    {Part::kMasks, 702, 89316, 89336, 120},
    {Part::kMasks, 703, 89544, 89564, 60},
    {Part::kMasks, 704, 89712, 89732, 120},
    {Part::kMasks, 705, 89940, 89960, 60},
    {Part::kMasks, 706, 90108, 90128, 128},
    {Part::kMasks, 707, 90344, 90364, 60},
    {Part::kMasks, 708, 90512, 90532, 144},
    {Part::kMasks, 709, 90764, 90784, 72},
    {Part::kMasks, 710, 90944, 90964, 152},
    {Part::kMasks, 711, 91204, 91224, 72},
    {Part::kMasks, 712, 91384, 91404, 152},
    {Part::kMasks, 713, 91644, 91664, 72},
    {Part::kMasks, 714, 91824, 91844, 180},
    {Part::kMasks, 715, 92112, 92132, 180},
    {Part::kMasks, 716, 92388, 92408, 72},
    {Part::kSound, 0, 5026916, 8757360, 5489},
    {Part::kSound, 1, 5032420, 8762856, 5431},
    {Part::kSound, 2, 5037860, 8768292, 5414},
    {Part::kSound, 3, 5043284, 8773712, 5528},
};

bool load_tables_from(Archive& archive, const Archive::Read& read, size_t size, Game& game, std::string& error) {
    const auto table = [&](const std::string& name, std::vector<uint8_t>& data) {
        const auto* entry = archive.find("base/" + name);
        return entry && entry->size <= 1024 * 1024 && archive.read(*entry, data, error);
    };
    if (!read || (size != 5048816 && size != 8779240)) {
        error = "the pictures and sounds are missing or from another version";
        return false;
    }
    game.from_tables = true;
    game.sprites.resize(876);
    game.shaders.resize(10);
    game.filters.resize(4);
    for (const Part& part : kParts) {
        auto& bytes = game.made.emplace_back(part.size);
        if (!read(size == 5048816 ? part.december_2024 : part.december_2026, bytes.data(), bytes.size())) {
            error = "cannot read the pictures and sounds";
            return false;
        }
        const Bytes data{bytes.data(), bytes.size()};
        if (part.kind == Part::kSheet) {
            auto& page = game.textures.emplace_back();
            page.file = data;
            if (!read_png_size(data, page.width, page.height)) {
                error = "damaged picture sheet " + std::to_string(part.number);
                return false;
            }
        } else if (part.kind == Part::kMasks) {
            game.sprites[part.number].masks = data;
        } else {
            game.audio.push_back(data);
        }
    }
    return BaseTables(game, table).read(error);
}

}  // namespace

bool load_tables(Bytes pack, const Archive::Read& read, size_t size, Game& game, std::string& error) {
    Archive archive;
    return archive.open(pack, error) && load_tables_from(archive, read, size, game, error);
}

bool load_tables(uint64_t pack_size, const Archive::Read& pack_read, const Archive::Read& read, size_t size, Game& game, std::string& error) {
    Archive archive;
    return archive.open(pack_size, pack_read, error) && load_tables_from(archive, read, size, game, error);
}

bool check_media(std::string_view name, Bytes data, std::string& error) {
    static constexpr struct {
        std::string_view name, checksum;
    } files[] = {
        {"audiogroup1.dat", "d19accb5180deb245164ae74c8f112916ea1234f7db26e16106d830fba6208f5"},
        {"audiogroup2.dat", "06a035cd39691fc23a167ecb75b4df96e751a4cd80403a46cc588f9cec12ba72"},
        {"data/controller_db/controllerblacklist.csv", "ad72f174d082b391c01fee86fd4fe03a52f24f105919644174b8671890a5e548"},
        {"data/controller_db/controllertypes.csv", "632eb7eea672a5e5d62c62efca5865a20302b9bb84d0a6eab055851f86a9d94b"},
    };
    for (const auto& file : files) {
        if (file.name != name) continue;
        Sha256 sum;
        sum.add(data);
        if (sum.finish() == file.checksum) return true;
        break;
    }
    error = std::string(name) + " is damaged or from another version";
    return false;
}

}  // namespace beyond
