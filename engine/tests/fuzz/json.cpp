// JSON, at once, in pieces and written again: script/json.cpp. The players in a save, the rooms and the list of releases come in this form.
#include "script/json.h"

#include "tests/fuzz/values.h"

namespace beyond {

void fuzz_json(Bytes file) {
    Pieces in(file);
    const size_t piece = 1 + in.byte();
    const std::string text(in.text(in.left()));
    Memory memory;
    Value value, same;
    std::string error, why;
    const bool good = read_json(memory, *make_text(text), value, error);
    must(good == error.empty(), "there is a reason if the text is no JSON");
    JsonReader reader(memory, text);
    while (reader.read(piece)) {
    }
    must(reader.finish(same, why) == good, "it is the same in pieces");
    if (!good) return;
    size_t most = 100000;
    look_at(value, most);
    std::string written, second;
    if (!write_json(value, false, written)) return;
    Value again;
    must(read_json(memory, *make_text(written), again, error), "what is written can be read");
    must(write_json(again, false, second) && second == written, "it stays the same from then on");
    must(write_json(value, true, second), "it can be written for people");
    must(memory.collect_everything() == 0, "nothing is left in circles");
}

}  // namespace beyond
