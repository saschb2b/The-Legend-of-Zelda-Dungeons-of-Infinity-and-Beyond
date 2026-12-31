// The Vita file branches on a Linux host. The test starts in an empty temporary directory and owns both simulated volumes.
#include <filesystem>
#include <string>
#include <vector>

#include "system/app_folder.h"
#include "system/real_files.h"
#include "system/vita.h"

int main() {
    using namespace beyond;
    namespace fs = std::filesystem;
    static_assert(kRenamesInSteps);
    std::string error;
    const auto write = [&](const std::string& path, const std::string& text) {
        return write_file(path, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error);
    };
    const auto has = [](const std::string& path, const std::string& text) {
        std::vector<uint8_t> bytes;
        return read_file(path, bytes) && std::string(bytes.begin(), bytes.end()) == text;
    };

    auto folder = find_app_folder({});
    if (!folder.given_by_system || folder.path != kVitaFolder || folder.saves != folder.path + "/savedata") return 1;
    if (!make_folder("ux0:data/beyond/savedata", error) || !write("ux0:data/beyond/savedata/Users", "neighbour")) return 2;
    if (!rename_places_of_beta(folder).empty() || !has("ux0:data/beyond/savedata/Users", "neighbour")) return 3;
    const std::string saves = folder.saves + "/Users", media = folder.path + "/zeldadoi.port";
    if (!make_folder(folder.saves, error) || !write(saves, "first") || !write(saves, "second") || !write(media, "installed")) return 4;
    if (!make_folder("app0:", error) || !write("app0:/eboot.bin", "before") || !write("app0:/eboot.bin", "after")) return 5;
    const auto after = find_app_folder({});
    if (after.saves != folder.saves || !has(saves, "second") || !has(media, "installed")) return 6;

    // Power lost after moving the old file aside and before moving the new file into place.
    if (!write(saves + ".new", "third") || !rename_file(saves, saves + ".before", error)) return 7;
    end_renames(folder.saves, true);
    if (!has(saves, "third") || fs::exists(saves + ".before") || fs::exists(saves + ".new")) return 8;
    if (!rename_file(saves, saves + ".before", error)) return 9;
    end_renames(folder.saves, true);
    if (!has(saves, "third") || !has(media, "installed")) return 10;
    return 0;
}
