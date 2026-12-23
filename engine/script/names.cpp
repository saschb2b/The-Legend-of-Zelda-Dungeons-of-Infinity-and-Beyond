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
    // One that stands in the C++ code can still have the number that it got in an earlier game.
    if (text.name == 0 || text.name >= texts_.size() || texts_[text.name]->view() != text.view()) text.name = static_cast<uint32_t>(number(text.view()));
    return Name{text.name};
}

}  // namespace beyond
