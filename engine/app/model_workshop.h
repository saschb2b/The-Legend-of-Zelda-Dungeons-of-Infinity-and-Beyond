// Only for a workshop build, with the stage. Reads one local GLB once a
// second. The engine owns the pack and the room, never the artist's file.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "view/model_files.h"

namespace beyond {

class Files;
struct Game;
struct Engine;
struct Options;
class Keyboard;

class ModelWorkshop {
public:
    bool open(const Options& options, Files& files, const Game& game, std::string& error);
    void step(Engine& engine, Keyboard& keys, double now, int64_t frame);
    void draw(Engine& engine, int width, int height);
    // The waved table stands on the west edge of the village room.
    int offset(int width) const {
        if (!active_) return 0;
        if (name_ == ModelFiles::kTorch) return behind_ ? width / 7 : 0;
        if (name_ == ModelFiles::kWaved) return width / 20;
        if (name_ == ModelFiles::kPegged && behind_) return width / 10;
        return width / 4;
    }
    bool active() const { return active_; }

private:
    bool read(std::string& line);
    ModelFiles::Name name_ = ModelFiles::kChest;
    ModelFiles::Model original_;  // packed version, before any local edits
    std::string path_, title_, line_;
    std::vector<uint8_t> last_;
    double next_ = 0;
    int sprite_ = -1;
    int width_ = 0, height_ = 0, texture_ = 0;
    bool active_ = false, dirty_ = true;
    double angle_ = .45;
    bool far_ = false, behind_ = false, fine_ = true, day_ = true;
};

}  // namespace beyond
