// The pages of a program that comes in an AppImage.
//
// Such a program lies in a folder that another process shows. The system reads each of its pages from there when somebody needs it for the first
// time, also in the middle of play. Steam ends both processes at once when the player leaves the game, and so does a computer that shuts down.
// Then the game would crash at the next new page, perhaps before it has saved. So while it starts, it takes all of them into memory of its own.
#pragma once

#include <cstdint>

namespace beyond {

// Begins with that, beside everything else, and from now on hears when the system wants it to end. Does nothing if there is no such folder.
void take_own_pages();
// Waits until all pages are there. Until then the program has nothing to lose: if the folder is gone too early, it just ends.
void wait_for_own_pages();

// Takes every page that comes from a file on this disk (st_dev), whoever uses it in the meantime. 0, or the errno of the first one that did not
// come: EFAULT if it cannot be read, anything else if the system does not allow it. Those stay as they were.
int take_pages_from(uint64_t disk);

}  // namespace beyond
