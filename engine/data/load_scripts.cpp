// Texts, bytecode, and the names of variables and functions in it.
#include "data/loader.h"

namespace beyond {

void Loader::strings() {
    for (const uint32_t at : list(enter("STRG").at, 5)) {
        const size_t size = file_.u32(at);
        if (!file_.has(size_t{at} + 4, size) || file_.u8(at + 4 + size) != 0) return wrong("a text does not fit", at);
        game_.strings.emplace_back(reinterpret_cast<const char*>(file_.data + at + 4), size);
    }
}

void Loader::codes() {
    const std::vector<uint32_t> starts = list(enter("CODE").at, 20);
    game_.first_code = chunk_.begin;
    game_.references.assign((chunk_.end - chunk_.begin) / 4, 0);
    game_.codes.reserve(starts.size());
    for (const size_t at : starts) {
        Cursor in = cursor(at);
        Game::Code code;
        code.name = text(in);
        code.size = in.bits();
        code.locals = in.in.u16(in.next(2));
        const uint16_t arguments = in.in.u16(in.next(2));
        code.arguments = arguments & 0x7FFF;
        code.flag = arguments >> 15 != 0;
        const size_t start = in.at + static_cast<size_t>(in.in.i32(in.at));  // relative to this very place
        in.skip(4);
        code.offset = in.bits();
        if (start < chunk_.begin || !in.in.has(start, code.size) || code.offset > code.size || (start - chunk_.begin) % 4 != 0) {
            return wrong("a script has no place", at);
        }
        code.start = static_cast<uint32_t>(start);
        code.bytecode = file_.part(start, code.size);
        game_.codes.push_back(code);
    }
}

// Follows a chain through the bytecode: each instruction that names a variable or function has a second word, and its low
// 27 bits are the distance to the next instruction that names the same one.
void Loader::refer(size_t first, uint32_t uses, int32_t reference) {
    for (size_t at = first; uses > 0; --uses) {
        const size_t place = (at - game_.first_code) / 4;
        if (at < game_.first_code || at % 4 != 0 || place >= game_.references.size() || game_.references[place] != 0) {
            return wrong("a chain of names is broken", at);
        }
        game_.references[place] = reference;
        at += file_.u32(at + 4) & 0x07FFFFFF;
    }
}

void Loader::variables() {
    Cursor in = enter("VARI");
    in.skip(12);
    game_.variables.reserve((chunk_.end - chunk_.begin) / 20);
    while (in.in.has(in.at, 20) && good()) {
        Game::Variable variable;
        variable.name = text(in);
        variable.scope = in.whole();
        variable.id = in.whole();
        variable.uses = in.bits();
        variable.first = in.whole();
        refer(static_cast<uint32_t>(variable.first), variable.uses, static_cast<int32_t>(game_.variables.size()) + 1);
        game_.variables.push_back(variable);
    }
}

void Loader::functions() {
    Cursor in = enter("FUNC");
    game_.functions.resize(count(in, 12));
    int32_t reference = 0;
    for (Game::Function& function : game_.functions) {
        function.name = text(in);
        function.uses = in.bits();
        function.first = in.whole();
        // This address is that of the second word.
        refer(static_cast<uint32_t>(function.first) - size_t{4}, function.uses, --reference);
        if (!good()) return;
    }
}

void Loader::scripts() {
    for (const size_t at : list(enter("SCPT").at, 8)) {
        Cursor in = cursor(at);
        Game::Script script;
        script.name = text(in);
        const uint32_t code = in.bits();
        script.code = static_cast<int>(code & 0x7FFFFFFF);
        script.constructor = code >> 31 != 0;
        game_.scripts.push_back(script);
    }
    game_.start_codes = numbers(enter("GLOB").at);
}

}  // namespace beyond
