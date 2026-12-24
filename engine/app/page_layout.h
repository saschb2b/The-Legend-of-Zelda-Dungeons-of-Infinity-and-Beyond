// Where everything lies on the first page (app/first_page.h), for windows of any size and form. All places are pixels of the window.
#pragma once

#include "draw/graphics.h"

namespace beyond {

struct Size {
    int width = 0, height = 0;
};

struct PageLayout {
    float scene_scale = 1;           // pixels for each one of the picture behind everything
    float scene_x = 0, scene_y = 0;  // its upper left corner. It covers the whole window and more
    bool beside = false;             // the name and the text are at the left of the gate, otherwise above and below it
    Area title;
    // The column with the text: its middle, and how wide a line may be. The line stands above the bar and what is below it below.
    int middle = 0, column = 0;
    Area bar;
    int gap = 0;                     // between the bar and the text
    int line_scale = 1, detail_scale = 1;  // pixels for each one of the letters
    int bottom = 0;                  // text may reach down to here
    float unit = 1;                  // as large as those of our other pages (game/scripts/NovaUI.gml)
};

// `safe` is the window without what a notch or round corners take of it. `scene` and `title` are the sizes of the two pictures.
PageLayout lay_out_page(Size window, const Area& safe, Size scene, Size title);

}  // namespace beyond
