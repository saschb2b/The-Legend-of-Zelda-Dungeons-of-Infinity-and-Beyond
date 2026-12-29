// The system's choices for the very first title picture.
#import <MediaAccessibility/MediaAccessibility.h>
#import <TargetConditionals.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif

#include "system/platform.h"

namespace beyond {

int calm_picture() {
    @autoreleasepool {
#if TARGET_OS_IOS
        const bool still = UIAccessibilityIsReduceMotionEnabled();
#else
        const bool still = NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
#endif
        int choice = still ? 1 : 0;
#if (TARGET_OS_IOS && defined(__IPHONE_16_4)) || (!TARGET_OS_IOS && defined(__MAC_13_3))
        if (@available(iOS 16.4, macOS 13.3, *)) {
            if (MADimFlashingLightsEnabled()) choice |= 2;
        }
#endif
        return choice;
    }
}

}  // namespace beyond
