#include "app/film.h"

#include <cerrno>
#include <cstring>

#include "core/log.h"
#include "system/platform.h"
#include "system/real_files.h"

namespace beyond {

bool Film::start(std::string& error) {
    if (options_.file.empty()) return true;
    if (options_.file == "-") {
        file_ = take_standard_output();
        error = "there is no standard output for a film";
    } else {
        file_ = open_to_write(options_.file, error);
        error = "the film " + options_.file + " cannot be written: " + error;
    }
    return file_ != nullptr;
}

bool Film::wants(int64_t step) const {
    return file_ && step >= options_.first && step <= options_.last && (step + waited_ - options_.first) % options_.every == 0;
}

bool Film::wait(int64_t step, int sixtieths) {
    if (options_.file.empty()) return true;
    if (!file_ || step < options_.first || step > options_.last) return false;
    waited_ += sixtieths;
    return true;
}

void Film::add(const Pixels& picture) {
    if (width_ == 0) {
        width_ = picture.width;
        height_ = picture.height;
        const std::string whole = std::to_string(60 * (between_ + 1)), rate = options_.every == 1 ? whole : whole + "/" + std::to_string(options_.every);
        log_line("beyond: the film is for ffmpeg -f rawvideo -pixel_format rgba -video_size %dx%d -framerate %s -i %s", width_, height_,
                 rate.c_str(), options_.file.c_str());
    }
    if (picture.width != width_ || picture.height != height_) {
        log_line("beyond: the film ends here, because the picture now has %d x %d pixels", picture.width, picture.height);
    } else if (fwrite(picture.rgba.data(), 1, picture.rgba.size(), file_) != picture.rgba.size()) {
        log_line("beyond: the film ends here, because writing failed: %s", strerror(errno));
    } else {
        return;
    }
    stop();
}

void Film::stop() {
    if (file_ && fclose(file_) != 0) log_line("beyond: the end of the film is missing: %s", strerror(errno));
    file_ = nullptr;
}

}  // namespace beyond
