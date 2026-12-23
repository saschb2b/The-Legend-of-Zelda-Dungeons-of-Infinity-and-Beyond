#include "script/names.h"

namespace beyond {

Names::Names() { texts_.push_back(make_text({})); }  // kNoName

Name Names::number(std::string_view text) {
    const auto found = numbers_.find(text);
    if (found != numbers_.end()) return found->second;
    const Name name{static_cast<uint32_t>(texts_.size())};
    texts_.push_back(make_text(text));
    numbers_.emplace(texts_.back()->view(), name);
    texts_.back()->name = static_cast<uint32_t>(name);
    return name;
}

Name Names::number(const Text& text) {
    if (text.name == 0) text.name = static_cast<uint32_t>(number(text.view()));
    return Name{text.name};
}

}  // namespace beyond
