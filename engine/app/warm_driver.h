// Some desktop drivers keep their own cache across unrelated contexts. Let one hidden window do the forest and castle while the
// title opens. The real window makes every program itself. Nothing in either context is ever used or changed by the other.
#pragma once

#include <SDL.h>
#include <atomic>
#include <string>
#include <vector>

#include "system/side_context.h"
#include "view/first_uses.h"

namespace beyond {

class ShaderSet;

class WarmDriver {
public:
    WarmDriver() = default;
    ~WarmDriver();
    WarmDriver(const WarmDriver&) = delete;
    WarmDriver& operator=(const WarmDriver&) = delete;

    void start(Graphics& window, ShaderSet& shaders, bool can_be_bright);
    bool matches(const ShaderSet& shaders) const;
    void follow(Graphics& window, ShaderSet& shaders, bool measured, bool expired);
    bool failed() const { return !thread_ || failed_; }
    void stop() { stops_ = true; }
    bool has_left() const { return !thread_ || (left_ && context_.ended()); }
    static double drawing_share(double since);
    double share() const;  // 0 while linking, 1 once the window can go on

private:
    struct Text {
        std::string name, vertex, fragment;
    };
    void prepare(const std::vector<Text>& texts);
    void draw(FirstUses::Place place);
    static int run(void* argument);

    SideContext context_;
    SDL_Thread* thread_ = nullptr;
    std::atomic<bool> linked_{false}, left_{false}, measured_{false}, forest_ready_{false}, stops_{false}, failed_{false};
    double started_ = 0, ready_ = -1;
    Quality quality_ = Quality::kSmallest;
    bool bright_ = false, can_be_bright_ = false;
    std::vector<Text> title_, forest_, rooms_;
    std::vector<int> outside_;  // in the window, picked up when the helper has linked them
    size_t next_ = 0;
    Graphics graphics_;
    std::vector<int> shaders_;
};

}  // namespace beyond
