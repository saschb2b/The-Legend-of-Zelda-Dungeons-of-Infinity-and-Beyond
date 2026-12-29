"""Makes another program from engine/tests/view_frame.cpp. It writes every draw of the counted pictures into the file DRAWS: the texts of its shader, its
pixels and corners, and the uniforms it had. steps.py works out from that what the picture takes on a Mali. Where the test has changed, the place in it is
named that this file has to follow."""
import sys
s = open('engine/tests/view_frame.cpp').read()
def put(old, new, n=1):
    global s
    if s.count(old) != n: sys.exit(f'mali: engine/tests/view_frame.cpp has changed, tools/mali/draws.py has to follow. Not found: {old.strip()[:120]}')
    s = s.replace(old, new)
put('''OpenGL real;

''', '''OpenGL real;
std::map<uint32_t, std::string> plain_texts;             // of the shaders, as the program gives them
std::map<uint32_t, std::array<std::string, 2>> halves;  // of a program: for corners and for pixels
std::vector<std::string> told;                           // of every draw that was asked for
FILE* draws_file = nullptr;

// Panfrost tile-preload tracking per render pass (Mesa src/mesa/state_tracker/st_cb_clear.c:is_scissor_enabled/clear_with_quad,
// src/gallium/drivers/panfrost/pan_job.c:panfrost_batch_clear/panfrost_batch_union_scissor/panfrost_batch_to_fb_info,
// src/gallium/drivers/panfrost/pan_cmdstream.c:panfrost_emit_viewport).
struct TargetPass {
    uint32_t fb = 0, tex = 0;
    int width = 0, height = 0;
    bool cleared = false;   // full-target color clear before any draw (batch->clear)
    bool has_draw = false;  // any draw or scissored clear (clear_with_quad)
    std::string first;      // "clear", "clear(clip)", or "draw"
    int minx = 1 << 20, miny = 1 << 20, maxx = 0, maxy = 0;
    std::vector<std::string> shaders;
};
int window_width = 640, window_height = 480;
uint32_t bound_textures[16] = {};
int active_unit = 0;
std::map<uint32_t, TargetPass> open_passes;
std::vector<TargetPass> closed_passes;

void query_target(uint32_t fb, int& width, int& height, uint32_t& tex) {
    if (fb == 0) {
        width = window_width, height = window_height, tex = 0;
        return;
    }
    using GetAttachment = void (*)(uint32_t, uint32_t, uint32_t, int*);
    using GetTexLevel = void (*)(uint32_t, int, uint32_t, int*);
    static const auto get_attachment = reinterpret_cast<GetAttachment>(test::find_function("glGetFramebufferAttachmentParameteriv"));
    static const auto get_tex_level = reinterpret_cast<GetTexLevel>(test::find_function("glGetTexLevelParameteriv"));
    int obj = 0, saved = 0;
    get_attachment(0x8D40, 0x8CE0, 0x8CD1, &obj);  // GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME
    tex = static_cast<uint32_t>(obj);
    get_integers(0x8069, &saved);  // GL_TEXTURE_BINDING_2D
    bind_texture(0x0DE1, tex);
    get_tex_level(0x0DE1, 0, 0x1000, &width);   // GL_TEXTURE_WIDTH
    get_tex_level(0x0DE1, 0, 0x1001, &height);  // GL_TEXTURE_HEIGHT
    bind_texture(0x0DE1, static_cast<uint32_t>(saved));
}

TargetPass& pass_for(uint32_t fb) {
    auto it = open_passes.find(fb);
    if (it != open_passes.end()) return it->second;
    TargetPass& pass = open_passes[fb];
    pass.fb = fb;
    query_target(fb, pass.width, pass.height, pass.tex);
    return pass;
}

void union_box(TargetPass& pass, int x0, int y0, int x1, int y1) {
    x0 = std::clamp(x0, 0, pass.width);
    y0 = std::clamp(y0, 0, pass.height);
    x1 = std::clamp(x1, 0, pass.width);
    y1 = std::clamp(y1, 0, pass.height);
    if (x0 >= x1 || y0 >= y1) return;
    pass.minx = std::min(pass.minx, x0);
    pass.miny = std::min(pass.miny, y0);
    pass.maxx = std::max(pass.maxx, x1);
    pass.maxy = std::max(pass.maxy, y1);
}

void flush_readers() {
    for (int u = 0; u < 16; u++) {
        if (!bound_textures[u]) continue;
        for (auto it = open_passes.begin(); it != open_passes.end(); ) {
            if (it->first != counter.framebuffer && it->second.tex == bound_textures[u]) {
                closed_passes.push_back(std::move(it->second));
                it = open_passes.erase(it);
            } else {
                ++it;
            }
        }
    }
}

void record_clear_pass(uint32_t mask) {
    if (!counter.counting || !(mask & 0x4000)) return;  // GL_COLOR_BUFFER_BIT
    TargetPass& pass = pass_for(counter.framebuffer);
    int sc[4] = {}, cm[4] = {};
    const bool scissor = is_enabled(0x0C11) != 0;  // GL_SCISSOR_TEST
    if (scissor) get_integers(0x0C10, sc);         // GL_SCISSOR_BOX
    get_integers(0x0C23, cm);                      // GL_COLOR_WRITEMASK
    const bool full_mask = cm[0] && cm[1] && cm[2] && cm[3];
    const bool full_scissor = !scissor || (sc[0] <= 0 && sc[1] <= 0 && sc[0] + sc[2] >= pass.width && sc[1] + sc[3] >= pass.height);
    if (!pass.has_draw && full_mask && full_scissor) {
        pass.cleared = true;
        if (pass.first.empty()) pass.first = "clear";
        union_box(pass, 0, 0, pass.width, pass.height);
    } else {
        pass.has_draw = true;
        if (pass.first.empty()) pass.first = scissor ? "clear(clip)" : "clear(mask)";
        if (scissor) union_box(pass, sc[0], sc[1], sc[0] + sc[2], sc[1] + sc[3]);
        else union_box(pass, 0, 0, pass.width, pass.height);
    }
}

void record_draw_pass() {
    if (!counter.counting) return;
    flush_readers();
    TargetPass& pass = pass_for(counter.framebuffer);
    int vp[4] = {}, sc[4] = {};
    get_integers(0x0BA2, vp);                      // GL_VIEWPORT
    const bool scissor = is_enabled(0x0C11) != 0;  // GL_SCISSOR_TEST
    int x0 = vp[0], y0 = vp[1], x1 = vp[0] + vp[2], y1 = vp[1] + vp[3];
    if (scissor) {
        get_integers(0x0C10, sc);                  // GL_SCISSOR_BOX
        x0 = std::max(x0, sc[0]), y0 = std::max(y0, sc[1]);
        x1 = std::min(x1, sc[0] + sc[2]), y1 = std::min(y1, sc[1] + sc[3]);
    }
    union_box(pass, x0, y0, x1, y1);
    pass.has_draw = true;
    if (pass.first.empty()) pass.first = "draw";
    const std::string& sh = programs[counter.program];
    if (std::find(pass.shaders.begin(), pass.shaders.end(), sh) == pass.shaders.end()) pass.shaders.push_back(sh);
}

void track_active_texture(uint32_t texture) {
    if (texture >= 0x84C0 && texture < 0x84C0 + 16) active_unit = static_cast<int>(texture - 0x84C0);
    real.ActiveTexture(texture);
}
void track_bind_texture(uint32_t target, uint32_t texture) {
    if (target == 0x0DE1 && active_unit >= 0 && active_unit < 16) bound_textures[active_unit] = texture;
    real.BindTexture(target, texture);
}

std::string uniforms_of(uint32_t program) {
    using GetProgram = void (*)(uint32_t, uint32_t, int*);
    using GetActive = void (*)(uint32_t, uint32_t, int, int*, int*, uint32_t*, char*);
    using GetPlace = int (*)(uint32_t, const char*);
    using GetValue = void (*)(uint32_t, int, float*);
    static const auto get_program = reinterpret_cast<GetProgram>(test::find_function("glGetProgramiv"));
    static const auto get_active = reinterpret_cast<GetActive>(test::find_function("glGetActiveUniform"));
    static const auto get_place = reinterpret_cast<GetPlace>(test::find_function("glGetUniformLocation"));
    static const auto get_value = reinterpret_cast<GetValue>(test::find_function("glGetUniformfv"));
    int count = 0;
    get_program(program, 0x8B86, &count);
    std::string text;
    for (int i = 0; i < count; i++) {
        char name[200] = "";
        int length = 0, size = 0;
        uint32_t kind = 0;
        get_active(program, static_cast<uint32_t>(i), sizeof name, &length, &size, &kind, name);
        const int parts = kind == 0x1406 ? 1 : kind == 0x8B50 ? 2 : kind == 0x8B51 ? 3 : kind == 0x8B52 ? 4 : kind == 0x8B56 ? 1 : kind == 0x8B57 ? 2 : 0;
        if (parts == 0) continue;
        std::string own = name;
        if (const size_t end = own.find('['); end != own.npos) own.resize(end);
        text += "\\"" + own + "\\":[";
        for (int k = 0; k < size; k++) {
            const int place = get_place(program, size > 1 ? (own + "[" + std::to_string(k) + "]").c_str() : name);
            float value[16] = {};
            if (place >= 0) get_value(program, place, value);
            text += k ? ",[" : "[";
            for (int j = 0; j < parts; j++) text += (j ? "," : "") + std::to_string(value[j]);
            text += "]";
        }
        text += "],";
    }
    if (!text.empty()) text.pop_back();
    return "{" + text + "}";
}

''')

# what the corners and pixels of floors, walls, scenery and plants are like: steps.py settles with these what a corner or a pixel asks of itself
put('''std::string uniforms_of(uint32_t program) {
''', ('''// Four for every quad, also where several quads have some of them in common (engine/draw/shared_corners.h)
template <typename Kind>
std::vector<Kind> corners_of_quads(intptr_t first, uint64_t corners) {
    ORDER
    const size_t count = order.empty() ? static_cast<size_t>(corners) : static_cast<size_t>(*std::max_element(order.begin(), order.end())) + 1;
    std::vector<Kind> each(count), all;
    buffer_part(0x8892, first, static_cast<intptr_t>(count * sizeof(Kind)), each.data());
    if (order.empty()) return each;
    for (size_t at = 0; at + 6 <= order.size(); at += 6) {
        for (size_t k = 0; k < 4; k++) all.push_back(each[order[at + k]]);
    }
    return all;
}

std::string shares_of(uint32_t program, uint64_t corners) {
    const bool body = programs[program] == "body" || programs[program] == "storey", relief = programs[program] == "relief" || programs[program].rfind("relief (", 0) == 0;
    const bool pieces = programs[program] == "particles", plants = programs[program] == "plant";
    if (!body && !relief && !pieces && !plants) return "{}";
    static const auto get_attribute = reinterpret_cast<void (*)(uint32_t, uint32_t, int*)>(test::find_function("glGetVertexAttribiv"));
    static const auto get_pointer = reinterpret_cast<void (*)(uint32_t, uint32_t, void**)>(test::find_function("glGetVertexAttribPointerv"));
    static const auto get_integer = reinterpret_cast<void (*)(uint32_t, int*)>(test::find_function("glGetIntegerv"));
    static const auto get_place = reinterpret_cast<int (*)(uint32_t, const char*)>(test::find_function("glGetUniformLocation"));
    static const auto get_value = reinterpret_cast<void (*)(uint32_t, int, float*)>(test::find_function("glGetUniformfv"));
    int buffer = 0, stride = 0, bound = 0;
    void* first = nullptr;
    get_attribute(0, 0x889F, &buffer), get_attribute(0, 0x8624, &stride), get_pointer(0, 0x8645, &first), get_integer(0x8894, &bound);
    if (pieces && stride == 20 && buffer) {
        struct Two { float x, y; uint8_t c[4]; float u, v; };
        bind_buffer(0x8892, static_cast<uint32_t>(buffer));
        const std::vector<Two> all = corners_of_quads<Two>(reinterpret_cast<intptr_t>(first), corners);
        bind_buffer(0x8892, static_cast<uint32_t>(bound));
        std::map<int, double> of;
        double sum = 0;
        for (size_t q = 0; q + 3 < all.size(); q += 4) {
            double own = 0;
            for (size_t k = 0; k < 4; k++) own += all[q + k].x * all[q + (k + 1) % 4].y - all[q + (k + 1) % 4].x * all[q + k].y;
            of[static_cast<int>(std::fmod(std::floor(all[q].u * 0.5f), 16.0f))] += std::abs(own), sum += std::abs(own);
        }
        std::string text;
        for (const auto& [shape, own] : of) text += (text.empty() ? "\\"shape " : ",\\"shape ") + std::to_string(shape) + "\\":" + std::to_string(own / std::max(sum, 1e-9));
        return "{" + text + "}";
    }
    if (stride != 24 || !buffer) return "{}";
    struct One { float x, y, z; uint8_t c[4]; float u, v; };
    bind_buffer(0x8892, static_cast<uint32_t>(buffer));
    const std::vector<One> all = corners_of_quads<One>(reinterpret_cast<intptr_t>(first), corners);
    bind_buffer(0x8892, static_cast<uint32_t>(bound));
    const auto value = [&](const std::string& name, float (&to)[16]) {
        std::fill(to, to + 16, 0.0f);
        if (const int place = get_place(program, name.c_str()); place >= 0) get_value(program, place, to);
    };
    float matrix[16], stands[16], lean[16], at[8][16], lit[8][16], patch[12][16];
    value("gm_Matrices[4]", matrix), value("ToScreen", matrix), value("Stands", stands), value("Lean", lean);
    for (int i = 0; i < 8; i++) value("LampAt[" + std::to_string(i) + "]", at[i]), value("LampColour[" + std::to_string(i) + "]", lit[i]);
    for (int i = 0; i < 12; i++) value("Patches[" + std::to_string(i) + "]", patch[i]);
    const auto lamps_at = [&](float x, float y, float z) {
        int n = 0;
        for (int i = 0; i < 8; i++) n += lit[i][3] > 0 && std::hypot(at[i][0] - x, at[i][1] - y, at[i][2] - z) * at[i][3] < 1;
        return n;
    };
    const auto patches_at = [&](float x, float y) {
        int n = 0;
        for (int i = 0; i < 12 && patch[i][3] > 0; i++) n += std::hypot(patch[i][0] - x, patch[i][1] - y) * patch[i][2] < 1;
        return n;
    };
    if (plants) {
        // A card of the meadow takes another way through the shader than the net of a tree or a bush, and lies at its root until that unfolds it.
        double cards = 0, cards_in = 0, nets_in = 0;
        const size_t quads = all.size() / 4;
        for (size_t q = 0; q < quads; q++) {
            const bool card = all[q * 4].v < 0;
            float left = 9, right = -9, top = 9, bottom = -9;
            for (int k = 0; k < 4; k++) {
                const One& c = all[q * 4 + static_cast<size_t>(k)];
                const float wide = card ? (std::fmod(c.u, 64.0f) / 8 + 2) * (k == 1 || k == 2 ? 1.0f : -1.0f) : 0.0f, up = !card ? std::floor(c.u / 8192) : k < 2 ? 0.0f : std::fmod(std::floor(c.u / 64), 128.0f) / 8;
                const float x = c.x + stands[0] + lean[0] * up + wide, y = c.y + stands[1] + lean[1] * up, z = c.z + stands[2] + lean[2] * up;
                const float w = matrix[3] * x + matrix[7] * y + matrix[11] * z + matrix[15];
                if (w <= 0) continue;
                const float px = (matrix[0] * x + matrix[4] * y + matrix[8] * z + matrix[12]) / w, py = (matrix[1] * x + matrix[5] * y + matrix[9] * z + matrix[13]) / w;
                left = std::min(left, px), right = std::max(right, px), top = std::min(top, py), bottom = std::max(bottom, py);
            }
            const bool in = right >= -1 && left <= 1 && bottom >= -1 && top <= 1;
            cards += card, cards_in += card && in, nets_in += !card && in;
        }
        // Cards have four corners each, and nets the rest.
        const double n = std::max<double>(static_cast<double>(corners), 1), others = std::max(static_cast<double>(quads) - cards, 1.0);
        return "{\\"cards\\":" + std::to_string(4 * cards / n) + ",\\"cards in\\":" + std::to_string(4 * cards_in / n) + ",\\"nets in\\":" + std::to_string((1 - 4 * cards / n) * nets_in / others) + "}";
    }
    std::map<std::string, double> sums;
    double seen = 0, area = 0, asks = 0, lends = 0;
    const size_t quads = all.size() / 4, step = std::max<size_t>(quads / 1200, 1);
    size_t looked = 0;
    for (size_t q = 0; q < quads; q += step, looked++) {
        float px[4], py[4], left = 9, right = -9, top = 9, bottom = -9;
        for (int k = 0; k < 4; k++) {
            const One& c = all[q * 4 + static_cast<size_t>(k)];
            const float flags = c.c[3], rise = body && std::fmod(std::floor(flags / 32), 2.0f) > 0.5f ? c.c[2] : 0.0f;
            const float x = c.x + stands[0] + lean[0] * rise, y = c.y + stands[1] + lean[1] * rise, z = c.z + stands[2] + lean[2] * rise;
            const float w = matrix[3] * x + matrix[7] * y + matrix[11] * z + matrix[15];
            px[k] = (matrix[0] * x + matrix[4] * y + matrix[8] * z + matrix[12]) / w, py[k] = (matrix[1] * x + matrix[5] * y + matrix[9] * z + matrix[13]) / w;
            left = std::min(left, px[k]), right = std::max(right, px[k]), top = std::min(top, py[k]), bottom = std::max(bottom, py[k]);
        }
        if (right < -1 || left > 1 || bottom < -1 || top > 1) continue;
        seen++;
        double own = 0;
        for (int k = 0; k < 4; k++) own += px[k] * py[(k + 1) % 4] - px[(k + 1) % 4] * py[k];
        const double shown = (std::min(right, 1.0f) - std::max(left, -1.0f)) * (std::min(bottom, 1.0f) - std::max(top, -1.0f)) / std::max((right - left) * (bottom - top), 1e-9f);
        own = std::abs(own) / 2 * shown;
        area += own;
        const One& c = all[q * 4];
        if (body) {
            const float flags = c.c[3], kind = std::fmod(flags, 32.0f), card = std::fmod(std::floor(flags / 32), 2.0f), lies = std::fmod(std::floor(flags / 64), 2.0f);
            const bool plain = c.v >= 32768, painted = c.u >= 98304, lent = !painted && plain && stands[0] == 0 && stands[1] == 0 && stands[2] == 0;
            const bool soft = kind == 26 && flags >= 128, dim = kind == 26 || (kind == 4 && flags >= 128);
            sums["painted"] += painted && !dim, sums["lent"] += lent && !dim, sums["soft"] += soft, sums["dim"] += dim, sums["windy"] += lies * card > 0.5f;
            sums["area dim"] += dim * own, sums["area leaves"] += (kind == 12) * own, sums["area tiled"] += (kind == 13) * own;
            sums["area moss"] += (flags >= 128 && plain && kind == 0) * own;
            for (int k = 0; k < 4; k++) {
                const One& e = all[q * 4 + static_cast<size_t>(k)];
                const float rise = card > 0.5f ? e.c[2] : 0.0f, x = e.x + stands[0], y = e.y + stands[1], z = e.z + stands[2] + rise;
                if (!dim) sums["lamps"] += lamps_at(x, y, z) / 4.0;
                if (painted || lent || soft) asks += 0.25, sums["patches"] += patches_at(x, y) / 4.0;
                if (lent && !dim) lends += 0.25, sums["patches taken"] += patches_at(e.u - (e.u >= 32768 ? 65536.0f : 0.0f), e.v - 65536.0f) / 4.0;
            }
        } else {
            const float kind = std::floor((c.u + 16384) / 32768), part = std::floor(kind / 2);
            const bool roof = std::fmod(kind, 2.0f) > 0.5f, plain = part > 1.5f;
            const float a = (static_cast<float>(c.c[0]) - 128) / 127, b = (static_cast<float>(c.c[1]) - 128) / 127, up = std::sqrt(std::max(1 - a * a - b * b, 0.0f));
            sums["stones"] += roof;
            const bool level = up >= 0.93f, earth = !plain && level && std::floor((c.v + 1024) / 8192) == 9;  // Matter::kEarth: only there the smallest quality softens the edge of a path
            sums[earth ? std::string("area earth level") : std::string("area ") + (plain ? "plain " : "drawn ") + (level ? "level" : "steep")] += own;
            for (int k = 0; k < 4; k++) {
                const One& e = all[q * 4 + static_cast<size_t>(k)];
                sums["lamps"] += lamps_at(e.x, e.y, e.z) / 4.0;
                if (roof) asks += 0.25, sums["patches"] += patches_at(e.x, e.y) / 4.0;
            }
        }
    }
    std::string text = "{\\"in\\":" + std::to_string(seen / static_cast<double>(std::max<size_t>(looked, 1)));
    for (const auto& [name, sum] : sums) {
        const double of = name == "patches" ? asks : name == "patches taken" ? lends : name.rfind("area", 0) == 0 ? area : seen;
        text += ",\\"" + name + "\\":" + std::to_string(of > 0 ? sum / of : 0.0);
    }
    return text + "}";
}

std::string uniforms_of(uint32_t program) {
''').replace('ORDER', 'const std::vector<uint16_t>& order = counter.order;' if 'std::vector<uint16_t> order;' in s else 'static const std::vector<uint16_t> order;  // each quad has four corners of its own'))
put('''    counter.asked.push_back({query, counter.framebuffer, counter.program});
''', '''    counter.asked.push_back({query, counter.framebuffer, counter.program});
    record_draw_pass();
    told.push_back("\\"corners\\":" + std::to_string(corners) + ",\\"shares\\":" + shares_of(counter.program, corners) + ",\\"uniforms\\":" + uniforms_of(counter.program));
''')
put('''void clear(uint32_t mask) {
    if (counter.counting) {
''', '''void clear(uint32_t mask) {
    record_clear_pass(mask);
    if (counter.counting) {
''')
put('''    TAKE_PLACE(AttachShader, attach_shader)
''', '''    TAKE_PLACE(AttachShader, attach_shader)
    TAKE_PLACE(ActiveTexture, track_active_texture)
    TAKE_PLACE(BindTexture, track_bind_texture)
''')
put('''    const double screen = static_cast<double>(given.width) * given.height;
''', '''    window_width = given.width, window_height = given.height;
    const double screen = static_cast<double>(given.width) * given.height;
''')
put('''        if (is_counted) clear_counters();
''', '''        if (is_counted) { clear_counters(); open_passes.clear(); closed_passes.clear(); }
''')
put('''    const char* const own = text.c_str();
''', '''    plain_texts[shader] = texts[0];
    const char* const own = text.c_str();
''')
put('''    programs[program] = shaders[shader];  // the last one is the fragment shader
''', '''    programs[program] = shaders[shader];  // the last one is the fragment shader
    halves[program][plain_texts[shader].find("gl_FragColor") != std::string::npos] = plain_texts[shader];
''')
put('''            pixels.filled += filled, pixels.reads += reads[i], together += reads[i];
''', '''            pixels.filled += filled, pixels.reads += reads[i], together += reads[i];
            if (!draws_file) draws_file = fopen(getenv("DRAWS"), "w");
            const auto quoted = [](const std::string& text) {
                std::string out;
                for (const char c : text) out += c == '\\n' ? std::string("\\\\n") : c == '"' ? std::string("\\\\\\"") : c == '\\\\' ? std::string("\\\\\\\\") : c == '\\t' ? std::string("\\\\t") : c == '\\r' ? std::string() : std::string(1, c);
                return out;
            };
            static std::map<uint32_t, int> written;
            if (!written[asked.program]++) fprintf(draws_file, "{\\"program\\":%u,\\"view\\":%d,\\"name\\":\\"%s\\",\\"corner\\":\\"%s\\",\\"pixel\\":\\"%s\\"}\\n", asked.program, view, quoted(programs[asked.program]).c_str(), quoted(halves[asked.program][0]).c_str(), quoted(halves[asked.program][1]).c_str());
            fprintf(draws_file, "{\\"of\\":%u,\\"view\\":%d,\\"step\\":%d,\\"target\\":%u,\\"pixels\\":%llu,\\"reads\\":%u,%s}\\n", asked.program, view, static_cast<int>(number), asked.framebuffer, static_cast<unsigned long long>(filled), reads[i], told[i].c_str());
''')
put('''        counter.asked.clear();
''', '''        for (auto& [_, pass] : open_passes) closed_passes.push_back(std::move(pass));
        open_passes.clear();
        if (draws_file) {
            const auto quoted = [](const std::string& text) {
                std::string out;
                for (const char c : text) out += c == '\\n' ? std::string("\\\\n") : c == '"' ? std::string("\\\\\\"") : c == '\\\\' ? std::string("\\\\\\\\") : c == '\\t' ? std::string("\\\\t") : c == '\\r' ? std::string() : std::string(1, c);
                return out;
            };
            for (const TargetPass& pass : closed_passes) {
                if (pass.first.empty()) continue;
                std::string sh;
                for (size_t k = 0; k < pass.shaders.size(); k++) sh += (k ? ",\\"" : "\\"") + quoted(pass.shaders[k]) + "\\"";
                const int x0 = pass.maxx > pass.minx ? pass.minx : 0, y0 = pass.maxy > pass.miny ? pass.miny : 0;
                const int x1 = pass.maxx > pass.minx ? pass.maxx : 0, y1 = pass.maxy > pass.miny ? pass.maxy : 0;
                fprintf(draws_file, "{\\"pass\\":1,\\"view\\":%d,\\"step\\":%d,\\"target\\":%u,\\"width\\":%d,\\"height\\":%d,\\"cleared\\":%d,\\"first\\":\\"%s\\",\\"box\\":[%d,%d,%d,%d],\\"shaders\\":[%s]}\\n",
                        view, static_cast<int>(number), pass.fb, pass.width, pass.height, pass.cleared ? 1 : 0, pass.first.c_str(), x0, y0, x1, y1, sh.c_str());
            }
        }
        closed_passes.clear();
        counter.asked.clear();
        told.clear();
''')
put('for (const bool counts : {false, true}) {', 'for (const bool counts : {true}) {')
put('    for (int view = 0; view <= (given.coarse ? 1 : kQualities); view++) {', '    for (int view = atoi(getenv("VIEW")); view <= atoi(getenv("VIEW")); view++) {')
# a second read behind the way out for empty pixels says how many of the game's own shader are not empty
put('''    const std::string kLast = "enable\\n#endif\\n";
''', '''    replace("\\tgl_FragColor = vec4(DoLighting_Room0(", "\\tif (counted(gm_BaseTexture, v_vTexcoord).a < 0.0) return;\\n\\tgl_FragColor = vec4(DoLighting_Room0(");
    const std::string kLast = "enable\\n#endif\\n";
''')
# every room stands still by the time it is counted: 50 steps after its door, not 10, when the last one still fades
put('constexpr int64_t kEach = 20; ', 'constexpr int64_t kEach = 60; ')
put('const bool counts = number % 20 == 10;', 'const bool counts = is_way ? number % 20 == 10 : (number - kFirst) % kEach == kEach - 10 && number > kFirst;')
# older branches leave out the drawing of most pictures between two counted ones, newer ones draw them all
if 'test::draw_nothing = !counts' in s:
    put('test::draw_nothing = !counts && number % 20 < 6;', 'test::draw_nothing = !counts && !is_way && (number - kFirst) % kEach < 36;')
s = s.replace('#include <', '#include <array>\n#include <', 1)
open(sys.argv[1], 'w').write(s)
