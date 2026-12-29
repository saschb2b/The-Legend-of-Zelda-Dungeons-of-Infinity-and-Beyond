#include "view/chance.h"
#include "view/furniture.h"
#include "view/model_files.h"

namespace beyond {

namespace {

// The covers and pillow in each set were fitted together. Keep the
// frame and mattress, then pick the bedding once for the whole bed.
void make_bed(Modeller& to, ModelFiles::Name bed, int seed) {
    const int choice = 1 + static_cast<int>(3 * chance(seed, 1, 192));
    ModelFiles::put(to, bed, 0, [choice](std::string_view part) {
        if (part.substr(0, 6) == "quilt " || part.substr(0, 7) == "pillow ") return part.back() - '0' == choice;
        return true;
    });
}

void add_made_bed(Modeller& to, int seed) { make_bed(to, ModelFiles::kBlueBed, seed); }
void add_turned_down_bed(Modeller& to, int seed) { make_bed(to, ModelFiles::kOpenBed, seed); }
void add_low_bed(Modeller& to, int seed) { make_bed(to, ModelFiles::kLowBed, seed); }

constexpr VillageBody kBeds[] = {{50, 80, add_made_bed, 16, 28, 17.5, 20, false}, {54, 80, add_turned_down_bed, 16, 28, 17.5, 20, false}, {58, 80, add_low_bed, 16, 20.6, 17.5, 19.4, false}};

}  // namespace

const VillageBody* find_bed(int column, int row) {
    for (const VillageBody& bed : kBeds) {
        if (bed.column == column && bed.row == row) return &bed;
    }
    return nullptr;
}

}  // namespace beyond
