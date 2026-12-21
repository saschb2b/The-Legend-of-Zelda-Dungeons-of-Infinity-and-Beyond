void TouchPad::draw(Renderer& r, int w, int h) {
    if (!visible) return;
    if (!controlsTexture || painterOwner != &r) {
        int width, height, channels;
        auto pixels = stb::loadImage(controlsPng, sizeof(controlsPng), &width, &height, &channels, 4);
        if (!pixels) return;
        controlsTexture = r.createTexture(width, height, pixels);
        stb::freeImage(pixels);
        painterOwner = &r;
    }
    const uint32_t now = SDL_GetTicks();
    r.setFiltering(true);
    r.setTexture(controlsTexture);
    // Each tile is 256px. The atlas has ten idle buttons, ten lit buttons,
    // then a 3x3 grid for the direction indicator, with neutral in the middle.
    auto tile = [&](const Control& c, int index, double size, double alpha) {
        if (alpha <= 0) return;
        const float u = (index % 8) / 8.f, v = (index / 8) / 4.f;
        const float u1 = u + 0.125f, v1 = v + 0.25f;
        const float l = c.x - size / 2, t = c.y - size / 2, right = l + size, bottom = t + size;
        const uint32_t color = packColor(0xffffff, alpha);
        Vertex vertices[] = {{l,t,0,color,u,v}, {right,t,0,color,u1,v}, {right,bottom,0,color,u1,v1},
                             {l,t,0,color,u,v}, {right,bottom,0,color,u1,v1}, {l,bottom,0,color,u,v1}};
        r.add(Renderer::TRIANGLES, vertices, 6);
    };
    constexpr int keys[] = {GP_FACE2, GP_FACE1, GP_FACE3, GP_FACE4, GP_SHOULDERL,
                            GP_SHOULDERR, GP_SELECT, GP_START, GP_STICKR};
    for (const auto& c : layout(w, h, inset, buttons ? buttons->maps[0].onScreen : nullptr)) {
        const bool pad = c.button < 0;
        int button = c.button, idle, active;
        double size;
        if (pad) {
            const int dx = int(down[GP_PADR]) - int(down[GP_PADL]);
            const int dy = int(down[GP_PADD]) - int(down[GP_PADU]);
            idle = 24;
            active = idle + dx + 3 * dy;
            button = GP_PADU;
            for (int b : kDpadButtons)
                if (down[b] || (!down[button] && (now - changed[b]) < (now - changed[button]))) button = b;
            size = 2 * c.r * 256 / (2.72 * 72);
        } else {
            idle = int(std::find(std::begin(keys), std::end(keys), button) - std::begin(keys));
            active = idle + 10;
            size = c.r * 256 / ((idle < 6 ? 0.5 : 0.39) * 72 * 1.65);
        }
        // Only the visual eases. Releasing a finger stops movement immediately.
        const bool held = down[button];
        const double t = animated[button] ? std::min(1.0, (now - changed[button]) / (held ? 45.0 : 180.0)) : 1;
        const double tail = (1 - t) * (1 - t);
        const double light = held ? 1 - tail : tail;
        const double compress = held ? light : tail * (1 - 4 * t);
        size *= 1 - (pad ? 0.02 : 0.06) * compress;
        const double opacity = 0.48 + 0.52 * light;
        tile(c, held ? active : idle, size, opacity);
    }
    r.setFiltering(false);
}
