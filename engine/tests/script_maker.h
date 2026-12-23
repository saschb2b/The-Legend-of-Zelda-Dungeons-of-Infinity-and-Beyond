// Puts small games together for tests: functions in GameMaker's instructions, the way tools/bytecode.py prints them.
//
//     Maker maker;
//     maker.add("gml_Script_half", 1, R"(
//             push.v argument.argument0
//             pushi.e 2
//             div.i.v
//             ret.v)");
//     const Game& game = maker.finish();
//
// Jumps go to labels, which stand in a line of their own: `b.d end` … `end:`. `push.i @end` pushes the address of one. The
// other forms of variables stand behind them, as in `push.v self.list (array_push)`.
#pragma once

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "data/game.h"

namespace beyond {

class Maker {
public:
    void add(const std::string& name, int arguments, std::string_view lines) {
        Game::Code code;
        code.name = keep(name);
        code.start = static_cast<uint32_t>(game_.file.size());
        code.arguments = arguments;
        std::map<std::string, uint32_t> labels;
        std::vector<std::pair<uint32_t, std::string>> jumps;
        const auto address = [&] { return static_cast<uint32_t>(game_.file.size()) - code.start; };
        while (!lines.empty()) {
            const size_t end = std::min(lines.find('\n'), lines.size());
            const std::string line = trimmed(lines.substr(0, end));
            lines.remove_prefix(std::min(end + 1, lines.size()));
            if (line.empty()) continue;
            if (line.back() == ':') labels[line.substr(0, line.size() - 1)] = address();
            else if (const std::string label = put(line); !label.empty()) jumps.emplace_back(last_, label);
        }
        for (const auto& [at, label] : jumps) {
            const uint32_t place = at - code.start, target = labels.at(label);
            if (game_.file[at + 3] == 0xC0) set(at + 4, target);
            else set(at, static_cast<uint32_t>(game_.file[at + 3]) << 24 | (((target - place) / 4) & 0x7FFFFF));
        }
        code.size = address();
        if (name.substr(0, 11) == "gml_Script_") game_.scripts.push_back({code.name, static_cast<int>(game_.codes.size()), false});
        game_.codes.push_back(code);
    }

    // The maker has to stay as long as the game is used.
    const Game& finish() {
        for (Game::Code& code : game_.codes) code.bytecode = {game_.file.data() + code.start, code.size};
        game_.references.resize(game_.file.size() / 4 + 1, 0);
        return game_;
    }

private:
    std::string_view keep(const std::string& text) { return texts_.emplace_back(text); }
    static std::string trimmed(std::string_view text) {
        const size_t first = text.find_first_not_of(" "), last = text.find_last_not_of(" ");
        return first == text.npos ? "" : std::string(text.substr(first, last - first + 1));
    }
    void put_word(uint32_t word) {
        for (int n = 0; n < 4; n++) game_.file.push_back(static_cast<uint8_t>(word >> 8 * n));
    }
    void set(size_t at, uint32_t word) {
        for (size_t n = 0; n < 4; n++) game_.file[at + n] = static_cast<uint8_t>(word >> 8 * n);
    }
    void refer(int reference) {
        game_.references.resize(last_ / 4 + 1, 0);
        game_.references[last_ / 4] = reference;
    }

    // The place of something in a list, where it is added if it is new.
    template <typename List, typename Make>
    static int place_in(List& list, std::string_view name, Make&& make) {
        for (size_t n = 0; n < list.size(); n++) {
            if (list[n].name == name) return static_cast<int>(n);
        }
        list.push_back(make());
        return static_cast<int>(list.size() - 1);
    }
    void refer_to_function(const std::string& name) {
        refer(-1 - place_in(game_.functions, name, [&] {
            Game::Function function;
            function.name = keep(name);
            return function;
        }));
    }
    void refer_to_variable(const std::string& name, int scope) {
        // The same name can stand for a local variable here and one of an instance there.
        for (size_t n = 0; n < game_.variables.size(); n++) {
            if (game_.variables[n].name == name && game_.variables[n].scope == scope) return refer(static_cast<int>(n) + 1);
        }
        Game::Variable variable;
        variable.name = keep(name);
        variable.scope = scope;
        for (const char* own : {"x", "y", "alarm", "id", "argument", "argument0", "argument1", "argument_count", "undefined"}) {
            if (name == own && scope == -1) variable.id = -6;
        }
        game_.variables.push_back(variable);
        refer(static_cast<int>(game_.variables.size()));
    }

    // One instruction. Gives the label that it needs the address of, if it does.
    std::string put(const std::string& line) {
        const size_t space = std::min(line.find(' '), line.size());
        const std::string name = line.substr(0, std::min(line.find('.'), space)), rest = trimmed(line.substr(space));
        const std::string kinds = line.substr(std::min(name.size(), space), space - std::min(name.size(), space));
        static const std::map<std::string, uint32_t> kCodes = {
            {"conv", 0x07}, {"mul", 0x08}, {"div", 0x09}, {"rem", 0x0A}, {"mod", 0x0B}, {"add", 0x0C}, {"sub", 0x0D}, {"and", 0x0E}, {"or", 0x0F},
            {"xor", 0x10}, {"neg", 0x11}, {"not", 0x12}, {"shl", 0x13}, {"shr", 0x14}, {"cmp", 0x15}, {"pop", 0x45}, {"pushi", 0x84},
            {"dup", 0x86}, {"callv", 0x99}, {"ret", 0x9C}, {"exit", 0x9D}, {"popz", 0x9E}, {"b", 0xB6}, {"bt", 0xB7}, {"bf", 0xB8},
            {"pushenv", 0xBA}, {"popenv", 0xBB}, {"push", 0xC0}, {"pushloc", 0xC1}, {"pushglb", 0xC2}, {"pushbltn", 0xC3}, {"call", 0xD9}};
        static const std::map<std::string, int> kNewer = {
            {"pushaf", -2}, {"popaf", -3}, {"pushac", -4}, {"setowner", -5}, {"isstaticok", -6}, {"setstatic", -7}, {"savearef", -8},
            {"restorearef", -9}, {"isnullish", -10}};
        last_ = game_.file.size();
        if (kNewer.count(name) > 0) return put_word(0xFF0F0000u | static_cast<uint16_t>(kNewer.at(name))), "";

        const uint32_t code = kCodes.at(name);
        uint32_t word = code << 24;
        for (size_t n = 0; 2 * n + 1 < kinds.size(); n++) word |= static_cast<uint32_t>(std::string("dfilbvs????????e").find(kinds[2 * n + 1])) << (16 + 4 * n);
        const char kind = kinds.size() > 1 ? kinds[1] : 'v';
        const int number = atoi(rest.c_str() + (rest[0] == '#'));
        if (code >= 0xB6 && code <= 0xBB) {
            put_word(rest == "leave" ? code << 24 | 0xF00000 : word);
            return rest == "leave" ? "" : rest;
        }
        if (name == "cmp") {
            const std::vector<std::string> signs = {"<", "<=", "==", "!=", ">=", ">"};
            for (uint32_t n = 0; n < signs.size(); n++) {
                if (signs[n] == rest) word |= (n + 1) << 8;
            }
            put_word(word);
        } else if (name == "call") {
            put_word(word | static_cast<uint32_t>(atoi(rest.c_str() + rest.find('#') + 1)));
            put_word(0);
            refer_to_function(rest.substr(0, rest.find(' ')));
        } else if (name == "pop" || (code >= 0xC0 && code <= 0xC3 && kind == 'v')) {
            put_variable(word, rest);
        } else if (code == 0xC0 && kind == 's') {
            put_word(word);
            put_word(static_cast<uint32_t>(game_.strings.size()));
            game_.strings.push_back(keep(rest.substr(1, rest.size() - 2)));
        } else if (code == 0xC0 && kind == 'd') {
            const double real = strtod(rest.c_str(), nullptr);
            uint32_t words[2];
            memcpy(words, &real, sizeof real);
            put_word(word), put_word(words[0]), put_word(words[1]);
        } else if (code == 0xC0 && kind == 'l') {
            const int64_t whole = strtoll(rest.c_str(), nullptr, 10);
            put_word(word), put_word(static_cast<uint32_t>(whole)), put_word(static_cast<uint32_t>(whole >> 32));
        } else if (code == 0xC0 && kind == 'i') {
            put_word(word);
            put_word(static_cast<uint32_t>(number));
            if (rest[0] == '@') return rest.substr(1);
            if (rest.substr(0, 4) == "gml_") refer_to_function(rest);
        } else {
            put_word(word | static_cast<uint16_t>(number));  // pushi, dup, callv and those without an operand
        }
        return "";
    }

    // "self.NAME (form)"
    void put_variable(uint32_t word, const std::string& text) {
        const size_t dot = text.find('.'), space = std::min(text.find(' '), text.size());
        const std::string scope = text.substr(0, dot), name = text.substr(dot + 1, space - dot - 1), form = text.substr(space);
        static const std::map<std::string, int> kScopes = {{"self", -1}, {"other", -2}, {"global", -5}, {"builtin", -6}, {"local", -7}, {"stacktop", -9}, {"argument", -15}, {"static", -16}};
        static const std::map<std::string, uint32_t> kForms = {{"", 0xA0}, {" (normal)", 0xA0}, {" (array)", 0x00}, {" (array_push)", 0x10}, {" (stacktop)", 0x80}, {" (array_pop)", 0x90}};
        const int number = kScopes.count(scope) > 0 ? kScopes.at(scope) : atoi(scope.c_str() + 6);  // "object12"
        put_word(word | static_cast<uint16_t>(number));
        put_word(kForms.at(form) << 24);
        refer_to_variable(name, number == -5 || number == -7 || number == -16 ? number : -1);
    }

    Game game_;
    std::deque<std::string> texts_;  // what the names in the game point to
    size_t last_ = 0;                // where the last instruction begins
};

}  // namespace beyond
