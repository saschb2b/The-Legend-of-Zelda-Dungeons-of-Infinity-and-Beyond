    // Keep the thumb clusters against the safe edges and the entry path clear.
    double s = std::min(w, h);
    double key = std::min(h * 0.145, w * 0.075);
    if (w < h) key = w * 0.145;
    double rb = key * 0.5, d = key * 0.91, R = key * 1.36;
    double left = std::max(w * 0.024, inset[0]), right = w - std::max(w * 0.024, inset[2]);
    double bottom = h - std::max(s * 0.03, inset[3]);
    double top = std::max(s * 0.025, inset[1]) + key * 0.36;
    double mid = (inset[0] + w - inset[2]) / 2;
    double fx = right - d - rb, fy = bottom - d - rb;
    double sy = bottom - key * 0.36;
    double spacing = key * 0.78 + std::min(w * 0.07, s * 0.165);
    if (w < h) { fy -= key; spacing = key * 0.95; }
    std::vector<Control> all = {
        {-1, left + R, fy, R, ""},
        {GP_FACE1, fx, fy + d, rb, "B"},
        {GP_FACE2, fx + d, fy, rb, "A"},
        {GP_FACE3, fx - d, fy, rb, "X"},
        {GP_FACE4, fx, fy - d, rb, "Y"},
        {GP_SHOULDERL, left + 0.73 * key, top, rb, "L"},
        {GP_SHOULDERR, right - 0.73 * key, top, rb, "R"},
        {GP_SELECT, mid - spacing, sy, key * 0.39, "Select"},
        {GP_START, mid + spacing, sy, key * 0.39, "Start"},
        {GP_STICKR, mid + 0.04 * s, top, key * 0.39, "Status"},
    };
