// What controllers and the lists of handhelds say: system/controller_kinds.cpp, system/steam_reports.cpp.
#include "system/controller_kinds.h"

#include "system/steam_reports.h"
#include "tests/fuzz/input.h"

namespace beyond {

void fuzz_controllers(Bytes file) {
    Pieces in(file);
    ControllerFacts facts;
    facts.type = in.byte() % 24;
    facts.maker = static_cast<int>(in.number() & 0xFFFF);
    facts.product = static_cast<int>(in.number() & 0xFFFF);
    facts.is_wireless = in.byte() % 2 != 0;
    facts.reader = static_cast<ControllerFacts::Reader>(in.byte() % 4);
    facts.listed = static_cast<ControllerFacts::Listed>(in.byte() % 5);
    facts.is_built_in = in.byte() % 2 != 0;
    const auto text = [&](size_t most) {
        const size_t size = in.byte() % most;
        return std::string(in.text(size));
    };
    facts.name = text(256);
    facts.mapping = text(256);
    const std::string handheld = text(20), guid(in.text(32));
    const size_t report_size = in.byte();
    const Bytes report = in.bytes(report_size);
    const std::string list(in.text(in.left()));

    const ControllerKind kind = kind_of(facts);
    must(static_cast<int>(kind) >= 0 && static_cast<int>(kind) < kControllerKinds, "a controller is of a known kind");
    must(name_of(kind) != nullptr, "every kind has a name");
    for (const int place : places_of(facts)) must(place >= 0 && place < 4, "a button lies in one of four places");
    for (int face = 0; face < 4; face++) {
        for (const bool by_place : {false, true}) {
            const int place = place_of(face, kind, by_place);
            must(place >= 0 && place < 4 && face_at(place, kind, by_place) == face, "every button can be found");
        }
    }
    is_built_in(facts, handheld, true);
    is_no_controller(facts.name, 3, 2, 0);
    must(without_number(facts.name).size() <= facts.name.size(), "a name does not get longer");
    find_in_list(list, guid);
    must(lines_for_linux(list).size() <= list.size() + 1, "a list does not get longer");
    // The report lies at the end of its memory, so that nobody can read behind it unnoticed.
    const std::vector<uint8_t> exact(report.data, report.data + report.size);
    read_steam_report(exact.data(), exact.size());
}

}  // namespace beyond
