// What iOS only says in Objective-C, for functions of platform.h, real_files.h and ios.h.
#import <UIKit/UIKit.h>

#include <SDL.h>
#include <SDL_syswm.h>

#include <algorithm>
#include <cmath>

#include "system/ios.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "system/touch_controls.h"

namespace beyond {

// iOS counts in points, and `density` says how many pixels one of them has.
void look_at_screen(TouchScreen& screen) {
    @autoreleasepool {
        SDL_SysWMinfo info;
        SDL_VERSION(&info.version);
        if (!SDL_GetWindowWMInfo(SDL_GL_GetCurrentWindow(), &info)) return;
        const UIEdgeInsets covered = info.info.uikit.window.safeAreaInsets;
        const auto pixels = [&](CGFloat points) { return static_cast<int>(std::lround(points * static_cast<CGFloat>(screen.density))); };
        screen.left = pixels(covered.left), screen.top = pixels(covered.top);
        screen.right = pixels(covered.right), screen.bottom = pixels(covered.bottom);
        screen.still = UIAccessibilityIsReduceMotionEnabled();
    }
}

// It is always a single knock, so a longer one is a stronger one here.
void pulse(double strength) {
    @autoreleasepool {
        static UIImpactFeedbackGenerator* const shaker = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleMedium];
        if (strength <= 0) return;
        [shaker impactOccurredWithIntensity:std::min(strength, 1.0)];
        [shaker prepare];  // the next one is often near
    }
}

std::string name_of_ios() {
    @autoreleasepool {
        UIDevice* const device = UIDevice.currentDevice;
        return std::string(device.userInterfaceIdiom == UIUserInterfaceIdiomPad ? "iPadOS " : "iOS ") + device.systemVersion.UTF8String;
    }
}

void leave_out_of_backups(const std::string& path) {
    @autoreleasepool {
        NSURL* const file = [NSURL fileURLWithFileSystemRepresentation:path.c_str() isDirectory:NO relativeToURL:nil];
        [file setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil];
    }
}

}  // namespace beyond
