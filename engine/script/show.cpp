// Prints translated code for people, and translates everything at once to see whether it can be done.
#include <algorithm>
#include <cstdio>
#include <map>
#include <numeric>
#include <set>

#include "script/bytecode.h"
#include "script/convert.h"
#include "script/interpreter.h"

namespace beyond {

namespace {

const char* const op_names[] = {
#define BEYOND_OP(name, meaning) #name,
    BEYOND_OPS(BEYOND_OP)
#undef BEYOND_OP
};
const char* const op_meanings[] = {
#define BEYOND_OP(name, meaning) meaning,
    BEYOND_OPS(BEYOND_OP)
#undef BEYOND_OP
};

class Printer {
public:
    Printer(const Program& program, const Routine& routine) : program_(program), routine_(routine) {}

    // The meaning of an instruction with everything filled in.
    std::string line(size_t number) const {
        const Instruction& i = routine_.instructions[number];
        const Op op = routine_.notes[number].op;
        std::string text;
        for (const char* at = op_meanings[static_cast<int>(op)]; *at;) {
            const char* end = at;
            while ((*end >= 'a' && *end <= 'z') || (*end >= 'A' && *end <= 'Z') || *end == '_') end++;
            if (end == at) {
                text += *at++;
                continue;
            }
            text += word({at, static_cast<size_t>(end - at)}, i, op, number);
            at = end;
        }
        return text;
    }

private:
    std::string word(std::string_view word, const Instruction& i, Op op, size_t number) const {
        const auto constant = [](Kind kind, int64_t whole) {
            const Slot slot = slot_of(kind, whole);
            return to_text(as_value(slot));
        };
        const bool has_name = op >= Op::kGetSelf && op <= Op::kSetStatic;
        if (word == "a") return place(i.a);
        if (word == "b") return op == Op::kMakeMethod ? (i.b == 0 ? "self" : "nobody") : place(i.b);
        if (word == "c") return place(i.more.c);
        if (word == "d") return place(i.more.d);
        if (word == "K") return constant(static_cast<Kind>(i.b), i.whole);
        if (word == "REAL") return to_text(Value(i.real));
        if (word == "TEXT") return '"' + std::string(i.text->view()) + '"';
        if (word == "NAME" && has_name) return name_of(i, op);
        if (word == "B") return std::string(program_.game->objects[static_cast<size_t>(i.b)].name);
        if (word == "N") return std::to_string(op == Op::kCallScript || op == Op::kCallFunction || op == Op::kNew ? i.more.c : i.more.number);
        if (word == "JUMP") return "-> " + std::to_string(static_cast<int>(number) + i.more.number);
        if (word == "NEAR") return "-> " + std::to_string(static_cast<int>(number) + i.b);
        if (word == "SCRIPT") return std::string(program_.routines[static_cast<size_t>(i.more.number)].name);
        if (word == "FUNCTION") return program_.functions[static_cast<size_t>(i.more.number)].name;
        return std::string(word);
    }

    std::string name_of(const Instruction& i, Op op) const {
        const size_t number = static_cast<size_t>(i.more.number);
        if (op == Op::kGetGlobal || op == Op::kLendGlobal || op == Op::kSetGlobal) return std::string(program_.globals.name(number));
        if (op == Op::kGetStatic || op == Op::kLendStatic || op == Op::kSetStatic) return std::string(routine_.origin.statics->name(number));
        const bool has_index = op == Op::kGetSelfOwnElement || op == Op::kGetMemberOwnElement || op == Op::kSetSelfOwnElement || op == Op::kSetMemberOwnElement;
        return std::string(program_.memory.names.text(Name{has_index ? static_cast<uint32_t>(i.more.number) : i.cache.name}));
    }

    std::string place(int number) const {
        if (number < 0) return "argument" + std::to_string(-1 - number);
        if (number < routine_.locals) return std::string(program_.memory.names.text(routine_.local_names[static_cast<size_t>(number)]));
        return "r" + std::to_string(number);
    }

    const Program& program_;
    const Routine& routine_;
};

}  // namespace

std::string Scripts::show(int code) {
    Routine& routine = program_->routines[static_cast<size_t>(code)];
    if (routine.native) return std::string(routine.name) + " has C++ code\n";
    if (!interpreter_->prepare(routine)) {
        const std::string message = error_.message;
        clear_error();
        return message + '\n';
    }
    const Game::Code& original = program_->code(routine);
    std::string text = std::string(original.name) + ": " + std::to_string(routine.registers) + " registers, " + std::to_string(routine.locals) + " of them local variables, " +
                       std::to_string(routine.counted_locals) + " can hold something counted, " + std::to_string(routine.arguments) + " arguments\n";

    // The bytes of a function can hold those of the functions declared inside of it, each behind a jump that leaps over it.
    std::set<uint32_t> inner;
    for (const Game::Code& other : program_->game->codes) {
        if (other.start == original.start && other.offset != original.offset) inner.insert(other.offset);
    }

    // The new instructions stand below the one that they come from.
    std::multimap<uint32_t, size_t> by_address;
    for (size_t n = 0; n < routine.instructions.size(); n++) by_address.emplace(routine.notes[n].address, n);
    const Printer printer(*program_, routine);
    char start[60];
    const uint32_t last_address = by_address.rbegin()->first;
    for (uint32_t at = original.offset; at <= last_address;) {
        const bool is_end = at == original.size;
        const Original instruction = is_end ? Original() : read_original(*program_->game, original, at);
        snprintf(start, sizeof start, "%9u  ", static_cast<unsigned>(original.start + at));  // as in tools/bytecode.py
        text += start + (is_end ? "the end" : text_of(*program_->game, instruction)) + '\n';
        const auto [first, last] = by_address.equal_range(at);
        for (auto entry = first; entry != last; ++entry) {
            const Note& note = routine.notes[entry->second];
            snprintf(start, sizeof start, "%33s%5zu  ", "", entry->second);
            text += start + printer.line(entry->second);
            if (note.flags & Note::kUsesUpFirst) text += ", uses up the first";
            if (note.flags & Note::kUsesUpSecond) text += ", uses up the second";
            if (!routine.live[note.live].empty()) {
                text += ", owns";
                for (const int16_t place : routine.live[note.live]) text += " r" + std::to_string(place);
            }
            text += '\n';
        }
        if (is_end) break;
        at += instruction.size;
        if (instruction.code == Code::kJump && inner.count(at) > 0) at = instruction.target;
    }
    return text;
}

std::vector<std::string> Scripts::translate_all() {
    std::vector<std::string> errors;
    for (Routine& routine : program_->routines) {
        if (routine.native || interpreter_->prepare(routine)) continue;
        errors.push_back(error_.message);
        clear_error();
    }
    return errors;
}

void Scripts::count(bool on) { interpreter_->count(on); }

uint64_t Scripts::counted() const {
    const std::vector<uint64_t>& counts = interpreter_->counts();
    return std::accumulate(counts.begin(), counts.end(), uint64_t{0});
}

std::string Scripts::counts() const {
    struct Line {
        uint64_t count, calls;
        std::string_view name;
    };
    std::vector<Line> instructions, functions, library;
    for (size_t n = 0; n < interpreter_->counts().size(); n++) instructions.push_back({interpreter_->counts()[n], 0, op_names[n]});
    for (const Routine& routine : program_->routines) functions.push_back({routine.steps, routine.calls, routine.name});
    for (size_t n = 0; n < interpreter_->call_counts().size(); n++) library.push_back({interpreter_->call_counts()[n], 0, program_->functions[n].name});

    std::string text;
    const double sum = static_cast<double>(std::max<uint64_t>(counted(), 1));
    const auto print = [&](const char* title, std::vector<Line>& lines) {
        std::stable_sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.count > b.count; });
        text += title;
        for (const Line& line : lines) {
            if (line.count == 0) break;
            char number[100];
            int length = snprintf(number, sizeof number, "%12llu", static_cast<unsigned long long>(line.count));
            if (&lines == &instructions) length += snprintf(number + length, 20, " %5.1f%%", 100 * static_cast<double>(line.count) / sum);
            if (&lines == &functions) length += snprintf(number + length, 40, " %9llu", static_cast<unsigned long long>(line.calls));
            text.append(number, static_cast<size_t>(length)).append("  ").append(line.name) += '\n';
        }
    };
    print("how often each instruction ran\n", instructions);
    print("instructions and calls of the game's functions\n", functions);
    print("calls of the library's functions\n", library);
    return text;
}

}  // namespace beyond
