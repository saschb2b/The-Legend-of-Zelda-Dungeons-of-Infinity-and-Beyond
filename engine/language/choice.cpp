#include "language/choice.h"

#include <algorithm>

namespace beyond {

namespace {

std::string tidy(std::string_view name) {
    std::string result(name.substr(0, name.find_first_of(".@")));
    for (char& sign : result) {
        if (sign == '_') sign = '-';
        else if (sign >= 'A' && sign <= 'Z') sign = static_cast<char>(sign - 'A' + 'a');
    }
    return result;
}

}  // namespace

std::string_view base_of_language(std::string_view language) { return language.substr(0, language.find_first_of("-_.@")); }

std::string choose_language(const std::vector<std::string>& wanted, const std::vector<std::string>& there) {
    for (const std::string& name : wanted) {
        const std::string whole = tidy(name);
        const std::string_view base = base_of_language(whole);
        const auto find = [&there](const auto& fits) {
            const auto place = std::find_if(there.begin(), there.end(), [&fits](const std::string& one) { return fits(tidy(one)); });
            return place == there.end() ? std::string() : *place;
        };
        const std::string exact = find([&](const std::string& one) { return one == whole; });
        if (!exact.empty()) return exact;
        if (base == "zh") {
            // An explicit script wins over the territory, as in zh-Hans-HK.
            const std::string tag = whole + "-";
            const auto has = [&](const char* part) { return tag.find(part) != tag.npos; };
            const bool traditional = has("-hant-") || (!has("-hans-") && (has("-tw-") || has("-hk-") || has("-mo-")));
            const std::string script = find([&](const std::string& one) { return one == (traditional ? "zh-hant" : "zh-hans"); });
            if (!script.empty()) return script;
        }
        for (const std::string& found : {find([&](const std::string& one) { return one == base; }),
                                         find([&](const std::string& one) { return base_of_language(one) == base; })}) {
            if (!found.empty()) return found;
        }
    }
    return {};
}

}  // namespace beyond
