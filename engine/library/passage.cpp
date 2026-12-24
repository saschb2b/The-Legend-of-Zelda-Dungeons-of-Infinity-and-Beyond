// A film between two rooms of the game (world/passage.h). The game has scripts with these names, and these functions take their places.
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

Value begin(Call& call) {
    call.engine().passage.begin(call[0], call[1], call[2]);
    return {};
}

Value end(Call& call) {
    call.engine().passage.end();
    return {};
}

Value stood(Call& call) { return call.engine().passage.stood(); }

const Function passage_functions[] = {
    {"NovaPassage_Begin", 3, 3, begin},
    {"NovaPassage_End", 0, 0, end},
    {"NovaPassage_Stood", 0, 0, stood},
};

}  // namespace

void add_passage_functions(Scripts& scripts) { scripts.add(passage_functions); }

}  // namespace beyond
