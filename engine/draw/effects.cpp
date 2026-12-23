#include "draw/effects.h"

#include <algorithm>
#include <initializer_list>
#include <iterator>

#include "core/format.h"
#include "draw/drawing.h"

namespace beyond {

namespace {

// A filter is described as JSON. All that matters are the objects in its list "parameters", and those hold no other objects.
// So these look for a name in the text of one object and take what stands behind it.
std::string_view behind(std::string_view object, std::string_view name) {
    const size_t at = object.find("\"" + std::string(name) + "\"");
    if (at == std::string_view::npos) return {};
    const size_t begin = object.find_first_not_of(" \t\r\n:", at + name.size() + 2);
    return begin == std::string_view::npos ? std::string_view() : object.substr(begin);
}

std::string_view text_behind(std::string_view object, std::string_view name) {
    const std::string_view text = behind(object, name);
    return text.empty() || text[0] != '"' ? std::string_view() : text.substr(1, text.find('"', 1) - 1);
}

// One number, or a list of them in brackets. Gives how many.
int numbers_behind(std::string_view object, std::string_view name, float numbers[Effect::kMostNumbers]) {
    std::string_view text = behind(object, name);
    int count = 0;
    while (count < Effect::kMostNumbers) {
        text.remove_prefix(std::min(text.find_first_not_of(" \t\r\n[,"), text.size()));
        bool found = false;
        const double number = leading_number(text, found);
        if (!found) break;
        numbers[count++] = static_cast<float>(number);
        text.remove_prefix(std::min(text.find_first_of(",]}"), text.size()));
        if (text.empty() || text[0] != ',') break;
    }
    return count;
}

template <typename Entries>
int number_of(const Entries& entries, std::string_view name) {
    const auto found = std::find_if(entries.begin(), entries.end(), [&](const auto& entry) { return entry.name == name; });
    return found == entries.end() ? -1 : static_cast<int>(found - entries.begin());
}

}  // namespace

void Effect::set(std::string_view name, const float* numbers, int count) {
    for (Setting& setting : settings) {
        if (setting.name != name || setting.sprite >= 0) continue;
        std::copy_n(numbers, std::min(count, setting.count), setting.numbers);
    }
}

Effect Drawing::make_effect(std::string_view filter, const std::vector<Game::Property>& settings) const {
    Effect effect;
    const int number = number_of(game_->filters, filter);
    if (number < 0) return effect;
    effect.shader = number_of(game_->shaders, std::string(filter) + "_shader");

    std::string_view text = game_->filters[static_cast<size_t>(number)].definition;
    text.remove_prefix(std::min(text.find("\"parameters\""), text.size()));
    for (size_t begin; (begin = text.find('{')) != std::string_view::npos;) {
        const std::string_view object = text.substr(begin, text.find('}', begin) - begin);
        text.remove_prefix(begin + object.size());
        Effect::Setting setting;
        setting.name = text_behind(object, "name");
        setting.count = std::max(numbers_behind(object, "default", setting.numbers), numbers_behind(object, "defaults", setting.numbers));
        float timed[Effect::kMostNumbers] = {};
        setting.timed = numbers_behind(object, "convertValueToTimeModulated", timed) > 0 && timed[0] > 0;
        if (text_behind(object, "type") == "sampler") {
            setting.sprite = number_of(game_->sprites, text_behind(object, "default"));
            const std::string_view options = text_behind(object, "options");
            if (options.find("filter") != std::string_view::npos) setting.sampling |= Graphics::kFiltered;
            if (options.find("repeat") != std::string_view::npos) setting.sampling |= Graphics::kRepeated;
        }
        effect.settings.push_back(setting);
    }

    // A setting with several numbers stands in the list of a layer once for each of them.
    std::vector<int> taken(effect.settings.size());
    for (const Game::Property& from : settings) {
        const int place = number_of(effect.settings, from.name);
        if (place < 0) continue;
        Effect::Setting& setting = effect.settings[static_cast<size_t>(place)];
        int& next = taken[static_cast<size_t>(place)];
        bool found = false;
        if (setting.sprite >= 0) setting.sprite = number_of(game_->sprites, from.value);
        else if (next < setting.count) setting.numbers[next++] = static_cast<float>(leading_number(from.value, found));
    }
    return effect;
}

void Drawing::apply(const Effect& effect, double seconds) {
    const Area port = graphics.port();
    if (!graphics.is_surface(graphics.target()) || port.width < 1 || port.height < 1 || !graphics.shader_works(effect.shader)) return;
    const int before = graphics.add_surface(port.width, port.height);
    graphics.copy(before, 0, 0, graphics.target(), port);

    const Rectangle seen = graphics.visible();
    const int shader = graphics.shader();
    const bool blending = graphics.blending();
    constexpr Graphics::MatrixKind kKinds[] = {Graphics::kView, Graphics::kProjection, Graphics::kWorld};
    Matrix kept[std::size(kKinds)];
    for (const auto kind : kKinds) {
        kept[kind] = graphics.matrix(kind);
        graphics.set_matrix(kind, {});
    }
    graphics.set_blending(false);
    graphics.set_shader(effect.shader);

    const auto set = [&](std::string_view name, std::initializer_list<float> numbers) {
        graphics.set_uniform(graphics.find_uniform(effect.shader, name), numbers.begin(), numbers.size());
    };
    const float width = static_cast<float>(port.width), height = static_cast<float>(port.height);
    set("gm_pSurfaceDimensions", {width, height});
    set("gm_pSurfaceTexelSize", {1 / width, 1 / height});
    set("gm_pCamOffset", {seen.left * width / (seen.right - seen.left), seen.top * height / (seen.bottom - seen.top)});
    set("gm_pTime", {static_cast<float>(seconds)});
    for (const Effect::Setting& setting : effect.settings) {
        if (const Sprite* sprite = find_sprite(setting.sprite)) {
            const int texture = sprite->pictures[0].texture;
            const float wide = static_cast<float>(graphics.width(texture)), high = static_cast<float>(graphics.height(texture));
            graphics.set_stage(graphics.find_sampler(effect.shader, setting.name), texture, setting.sampling);
            set(std::string(setting.name) + "TexelSize", {1 / wide, 1 / high});
            continue;
        }
        float numbers[Effect::kMostNumbers];
        for (int i = 0; i < setting.count; i++) {
            numbers[i] = setting.timed ? static_cast<float>(setting.numbers[i] * seconds) : setting.numbers[i];
        }
        graphics.set_uniform(graphics.find_uniform(effect.shader, setting.name), numbers, static_cast<size_t>(setting.count));
    }
    quad(before, {-1, -1, 1, 1}, {0, 0, 1, 1}, {});  // some of the shaders take the corners as they are, for the whole port

    graphics.set_shader(shader);
    graphics.set_blending(blending);
    for (const auto kind : kKinds) graphics.set_matrix(kind, kept[kind]);
    graphics.remove_texture(before);
}

}  // namespace beyond
