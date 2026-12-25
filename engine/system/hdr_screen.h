// The way of a picture to a display with HDR, where a colour can be brighter than white.
//
// OpenGL cannot say that to a display here, Vulkan can. So OpenGL draws the finished picture into memory that both can use, and Vulkan copies it to
// the display, in the same window. Vulkan's library is looked for while the program runs. If it or anything else is missing, open() gives the reason,
// and the picture goes to the window in the ordinary way as before (screen.h).
//
// The picture has 10 bits for each colour and is what a display with HDR10 takes: the curve called PQ, which gives each brightness in candelas for
// a square metre a number of its own, and the wide colours of ITU-R BT.2020 (both in ITU-R BT.2100). Its upper row comes first, so OpenGL has to
// draw it upside down.
//
// Two pictures take turns. While OpenGL draws one, Vulkan may still copy the other. Neither waits for the other in the program, only in the chip.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "system/shared_opengl.h"
#include "system/vulkan.h"

struct SDL_Window;

namespace beyond {

class HdrScreen {
public:
    // Everything here needs the window's OpenGL context and leaves its bound texture changed.
    //
    // False with a reason if this window or this chip cannot do it, or if HDR is switched off. With `ordinary`, for tests, the display gets the
    // colours of the window as they are, 8 bits each.
    bool open(SDL_Window* window, bool ordinary, std::string& reason);
    // Afterwards the window shows again what OpenGL gave it last. So that has to be a picture of now, or an old one flashes up.
    void close();
    bool is_open() const { return device_ != nullptr; }

    // The texture to draw the next picture into. It has the size of the window. 0 if there is no way any more, then reason() says why.
    uint32_t begin();
    // Shows what was drawn there with the display's next refresh, and waits like Window::swap(): until the picture before this one is on the display.
    // False if that is not possible any more.
    bool show();
    // The same picture once more, for a display that is faster than the game. It costs a copy, but nothing is drawn.
    bool show_again();

    // Says how bright the brightest spot and the whole of a picture become, and the colours of the display that they were made for. Displays may use
    // that to fit in what they cannot do. Without a word they get what the system says for ordinary pictures. Only call it when something changes.
    void announce(const vulkan::HdrMetadata& metadata);

    int width() const { return static_cast<int>(size_.width); }
    int height() const { return static_cast<int>(size_.height); }
    const std::string& reason() const { return reason_; }
    // For the log: what copies, what the display gets, and in what steps.
    std::string description() const;
    // How long the chip took for the last copy that is known, in milliseconds.
    double copy_time() const { return copy_time_; }

private:
    static constexpr int kPictures = 2;

    // A picture in memory that OpenGL and Vulkan share.
    struct Shared {
        vulkan::Image image = 0;
        vulkan::Memory memory = 0;
        vulkan::Semaphore drawn = 0, copied = 0;       // OpenGL gives the first signal, Vulkan the second
        vulkan::CommandBuffer give_back = nullptr;
        uint32_t texture = 0, gl_memory = 0, gl_drawn = 0, gl_copied = 0;
        bool is_vulkans = false;                       // OpenGL may not touch it
    };
    // What a copy needs until the chip has done it.
    struct Copy {
        vulkan::CommandBuffer commands = nullptr;
        vulkan::Semaphore place_free = 0;
        vulkan::Fence done = 0;
        bool timed = false;
    };

    bool fail(const char* what, int answer = 0);
    bool load_vulkan();
    bool make_instance();
    bool make_surface();
    bool find_chip();
    bool find_format();
    bool make_device();
    bool make_swapchain();
    void drop_swapchain();
    bool make_pictures();
    bool share(Shared& picture);
    void drop_pictures();
    bool make_semaphore(vulkan::Semaphore& semaphore, bool shared);
    bool follow_window();
    bool take_place(uint32_t& place, bool& shown);
    bool copy_to(uint32_t place, const Shared& picture, bool drawn_now);
    void read_time(Copy& copy);

    SDL_Window* window_ = nullptr;
    bool ordinary_ = false;
    std::string reason_;
    SharedOpenGl opengl_;
    vulkan::Functions vulkan_;
    vulkan::Instance instance_ = nullptr;
    vulkan::Surface surface_ = 0;
    vulkan::PhysicalDevice chip_ = nullptr;
    std::string chip_name_;
    float period_ = 0;                                 // nanoseconds in a step of a time stamp
    uint32_t family_ = 0;
    bool can_wait_ = false;                            // for a picture until it is on the display
    vulkan::SurfaceFormat format_ = {};
    vulkan::Device device_ = nullptr;
    vulkan::Queue queue_ = nullptr;
    vulkan::CommandPool pool_ = 0;
    vulkan::QueryPool times_ = 0;

    vulkan::Swapchain swapchain_ = 0;
    vulkan::Extent2D size_ = {};
    int window_width_ = 0, window_height_ = 0;         // that SDL gave when the swapchain was made
    std::vector<vulkan::Image> places_;                // the swapchain's images
    std::vector<vulkan::Semaphore> ready_;             // one for each: its picture is complete
    bool stale_ = false;                               // the swapchain does not suit the window any more
    uint64_t shown_ = 0;                               // the number of the last picture that went to this swapchain
    vulkan::HdrMetadata metadata_;
    bool announced_ = false;

    Shared pictures_[kPictures];
    Copy copies_[kPictures];
    int next_ = 0, last_ = -1;                         // which picture comes next, and which was shown last
    uint32_t copy_ = 0;
    double copy_time_ = 0;
};

}  // namespace beyond
