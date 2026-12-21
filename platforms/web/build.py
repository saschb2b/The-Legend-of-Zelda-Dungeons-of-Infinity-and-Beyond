"""Build the local browser runner from pinned gmRunner source. No game data is linked."""
import argparse
import base64
import json
import shutil
import subprocess
from pathlib import Path

from portable import verify_file
from platforms.build_runner import edit, unpack

HERE = Path(__file__).resolve().parent


def copy_controls(folder):
    """Use the same touch controls in the local player and on Pages."""
    shutil.copyfile(HERE / 'touch.js', folder / 'touch.js')
    glyphs = HERE.parents[1] / 'assets/buttons'
    output = folder / 'buttons'
    output.mkdir(exist_ok=True)
    for name in ('LICENSE.txt', 'manifest.json'):
        shutil.copyfile(glyphs / name, output / name)
    # file:// pages cannot load other local files as CSS masks in Chrome.
    # Embed the original PNG bytes so the glyphs also paint on the first frame.
    css = (HERE / 'touch.css').read_text()
    for entry in json.loads((glyphs / 'manifest.json').read_text()):
        path = glyphs / entry['file']
        token = f'url(buttons/{path.name})'
        if token in css:
            verify_file(path, entry['sha256'])
            image = base64.b64encode(path.read_bytes()).decode('ascii')
            css = css.replace(token, f'url(data:image/png;base64,{image})')
    (folder / 'touch.css').write_text(css)


def webgl(renderer):
    header = renderer.with_suffix('.h')
    # The game submits the same uniforms per sprite. Only cross the WebGL
    # boundary when their value changes. Keep each program's own state.
    edit(header, '    void useProgram(Program& p);', """
    void useProgram(Program& p);
    uint32_t boundProgram_ = 0;
    void bindProgram(uint32_t id);""")
    edit(header, 'struct Program {', '''struct Program {
        std::unordered_map<int, std::vector<float>> uniforms;''')
    edit(renderer, """    if (!shaderValid(shader) || location < 0) return;
    flush();
    Program& p = programs_[shader];
    UseProgram(p.id);""", """    if (!shaderValid(shader) || location < 0 || count <= 0 || components <= 0) return;
    Program& p = programs_[shader];
    const size_t n = static_cast<size_t>(components) * count;
    auto& previous = p.uniforms[location];
    if (previous.size() == n && !std::memcmp(previous.data(), values, n * sizeof(float))) return;
    previous.assign(values, values + n);
    flush();
    bindProgram(p.id);""")
    edit(renderer, 'void Renderer::useProgram(Program& p) {\n    UseProgram(p.id);', """
void Renderer::bindProgram(uint32_t id) {
    if (id == boundProgram_) return;
    UseProgram(id);
    boundProgram_ = id;
}

void Renderer::useProgram(Program& p) {
    bindProgram(p.id);""")
    for expr in ['p.id', 'programs_[shader_].id', 'programs_[shader].id']:
        edit(renderer, f'UseProgram({expr});', f'bindProgram({expr});')

    # The world is drawn at 4x and then reduced again. On touch devices
    # rasterize these passes at 2x, retaining half-pixel steps, logical
    # coordinates, texture UVs, the full-size backbuffer and native HUD.
    edit(renderer, '#include "GL.h"', '#include "GL.h"\n#include <emscripten.h>')
    edit(header, 'struct Target {', 'struct Target {\n        int scale = 1;')
    edit(header, '    bool enabled_ = false, gles_ = false;', """
    int scale() const { return target_ < 0 ? 1 : targets_[target_].scale; }
    bool enabled_ = false, gles_ = false;""")
    edit(renderer, '    t.live = true;', """
    t.live = true;
    if (((w == 1600 && h == 900) || (w == 1024 && h == 896)) &&
        EM_ASM_INT({ return navigator.maxTouchPoints > 0; })) {
        t.scale = 2;
        w /= 2;
        h /= 2;
    }""")
    edit(renderer, 'DEPTH_COMPONENT16, t.w, t.h);', 'DEPTH_COMPONENT16, t.w / t.scale, t.h / t.scale);')
    edit(renderer, '    Viewport(x, gy, w, h);', """
    const int s = scale();
    Viewport(x / s, gy / s, w / s, h / s);""")
    edit(renderer, '    Scissor(x, targetFlipped_ ? y : targetH_ - y - h, w, h);', """
    const int s = scale();
    Scissor(x / s, (targetFlipped_ ? y : targetH_ - y - h) / s, (w+s-1) / s, (h+s-1) / s);""")
    edit(renderer, '    ReadPixels(x, gy, w, h, RGBA, UNSIGNED_BYTE, rgba);', """
    if (scale() == 2) {
        const int ox = x & 1, oy = gy & 1;
        const int cols = (w + ox + 1) / 2, rows = (h + oy + 1) / 2;
        std::vector<uint8_t> pixels(4 * cols * rows);
        ReadPixels((x-ox)/2, (gy-oy)/2, cols, rows, RGBA, UNSIGNED_BYTE, pixels.data());
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                int offset = ((j + oy) / 2) * cols + (i + ox) / 2;
                std::memcpy(rgba + 4*(j*w+i), pixels.data() + 4*offset, 4);
            }
        return;
    }
    ReadPixels(x, gy, w, h, RGBA, UNSIGNED_BYTE, rgba);""")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source-zip', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    source = unpack(output / 'src', args.source_zip)
    # Use the same core and SDL host as the desktop runner. A single thread keeps
    # the local player independent of cross-origin isolation and SharedArrayBuffer.
    cmake = source / 'CMakeLists.txt'
    edit(cmake, 'find_package(SDL2 CONFIG QUIET)', '''
add_executable(player ${HOST_SOURCES} src/platform/sdl/TargetDesktop.cpp)
target_link_libraries(player PRIVATE gmcore)
target_compile_options(player PRIVATE -sUSE_SDL=2)
target_link_options(player PRIVATE -sUSE_SDL=2 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=8388608
  -sSINGLE_FILE=1 -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,callMain -lidbfs.js
  -sGL_ENABLE_GET_PROC_ADDRESS=1)
if(BROWSER_JSPI)
    target_link_options(player PRIVATE -sJSPI=1)
else()
    target_link_options(player PRIVATE -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=262144)
endif()
return()
find_package(SDL2 CONFIG QUIET)''')
    edit(source / 'src/runtime/Graphics.cpp',
         'size_t workers = std::max(1u, std::min(4u, std::thread::hardware_concurrency()));',
         'size_t workers = 1;')
    # WASM has no native .incbin assembler. The patch draws with the game's own fonts.
    edit(source / 'src/util/BuiltinFonts.cpp', '#if defined(GMR_FONT_DIR)', '#if 0')
    host = source / 'src/platform/sdl/Main.cpp'
    # CSS fits the canvas to the browser. A deferred SDL fullscreen request on
    # the first tap would resize the drawing surface underneath the controls.
    edit(host, 'flags |= SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;', '''
        ww = platform.dispW = 1280;
        wh = platform.dispH = 720;
        platform.fs_ = platform.fixedWindow = true;''')
    # The browser lays out the controls outside the canvas where space permits.
    # Route its buttons through gmRunner's normal mappings, including short taps
    # between frames. The last two bits request the runner menu and a virtual pad.
    edit(host, '        if (input.menu.open) {  // the in-game menu: the game waits, silent, under it', """
        constexpr int webKeys[] = {GP_FACE2, GP_FACE1, GP_FACE3, GP_FACE4, GP_SHOULDERL, GP_SHOULDERR,
                                   GP_SELECT, GP_START, GP_PADU, GP_PADD, GP_PADL, GP_PADR, GP_STICKR};
        const int touch = EM_ASM_INT({
            return Module['readTouch']($0, $1);
        }, int(input.menu.open), int(input.physicalPad()));
        auto& pad = rt->input.pads[0];
        if ((touch & (1 << 14)) && !pad.connected) {
            pad.connected = true;
            pad.name = "Touch controls";
        }
        for (int i = 0; i < int(sizeof(webKeys) / sizeof(webKeys[0])); ++i)
            input.buttons.press(*rt, Buttons::kOnScreen, webKeys[i], (touch & (1 << i)) != 0);
        if (!(touch & (1 << 14)) && !input.pads[0] && pad.name == "Touch controls")
            pad = Input::Pad();
        if ((touch & (1 << 13)) && !input.menu.open) input.menu.show(*rt);
        if (input.menu.open) {""")
    # SDL's virtual touch pad has no motors. Route the same game events
    # to the browser's active controller or the phone's vibration API.
    platform = source / 'src/platform/sdl/SdlPlatform.cpp'
    edit(platform, '#include <algorithm>', '#include <algorithm>\n#include <emscripten.h>')
    edit(platform, """    if (!pads || pad < 0 || pad >= static_cast<int>(pads->size()) || !(*pads)[pad]) return;
    auto motor = [](double v) { return static_cast<Uint16>(std::clamp(v, 0.0, 1.0) * 0xFFFF); };
    // GameMaker's vibration lasts until changed; SDL's runs for at most this long.
    SDL_GameControllerRumble((*pads)[pad], motor(left), motor(right), 0xFFFF);""", """    EM_ASM({
        Module['rumble']($0, $1, $2);
    }, pad, left, right);""")
    shutil.copyfile(HERE / 'Startup.h', source / 'src/Startup.h')
    edit(host, '#include <SDL.h>', '#include <SDL.h>\n#include "../../Startup.h"')
    vm = source / 'src/vm/VM.cpp'
    edit(vm, '#include "VM.h"', '#include "VM.h"\n#include "../Startup.h"')
    edit(vm, '    while (pc < n) {', '    while (pc < n) {\n        browser::yieldDuringStartup(1);')
    reader = source / 'src/runtime/lib/JsonLib.cpp'
    edit(reader, '#include <cmath>', '#include <cmath>\n#include <charconv>\n#include "../../Startup.h"')
    parse = '    Value parse(JsonReader& r, uint8_t* mark) {'
    edit(reader, parse, parse + '\n        browser::yieldDuringStartup(4);')
    # Most room values are small integers. Avoid WASM's software long-double
    # conversion for them. Preserve strtod for -0, fractions, exponents and
    # out-of-range numbers, as well as the original error handling.
    edit(reader, '        double d = strtod(start, &end);', """
        if (browser::opening) {
            int value;
            auto [next, error] = std::from_chars(start, s.c_str() + s.size(), value);
            if (error == std::errc{} && (value != 0 || *start != '-') &&
                (*next == ',' || *next == ']' || *next == '}')) {
                p += static_cast<size_t>(next - start);
                return value;
            }
        }
        double d = strtod(start, &end);""")
    edit(host, '        double t = platform.now();', """
        if (browser::opening && rt->room >= 0 && dw->rooms[rt->room].name != "Room_Init") {
            browser::opening = false;
            EM_ASM({ Module['onGameReady'](); });
        }
        double t = platform.now();""")
    # Yield once per iteration, including early exits for menus and focus.
    # A slow draw must not enqueue a burst of catch-up steps between paints.
    edit(host, 'while (!quit) {', """
    unsigned sleepMs = 0;
    while (!quit) {
        emscripten_sleep(sleepMs);
        sleepMs = 0;""")
    edit(host, """            double wait = nextFrame - platform.now();
            if (wait > 0.002) SDL_Delay(static_cast<Uint32>((wait - 0.001) * 1000));
            while (platform.now() < nextFrame) {
            }
            if (platform.now() - nextFrame > 0.25) nextFrame = platform.now();  // fell far behind: resync""", """
            const double now = platform.now();
            if (nextFrame < now - period) nextFrame = now;
            if (nextFrame > now) sleepMs = static_cast<unsigned>((nextFrame - now) * 1000);""")
    # WebGL 1 validates loop bounds at compile time. Walk at most one texture
    # height while keeping the pixel shader's original early exit.
    renderer = source / 'src/render/Renderer.cpp'
    edit(renderer, '        return out + body;', '''
        const std::string loop = "for(float i = corner.y; i < u_Uvs.w; i+=u_pixelSize.y ){";
        size_t row = body.find(loop);
        if (row != std::string::npos)
            body.replace(row, loop.size(), "for(int row=0; row<4096; ++row){"
                "float i=corner.y+float(row)*u_pixelSize.y; if(i>=u_Uvs.w)break;");
        return out + body;''')
    webgl(renderer)
    # Native WebAssembly exceptions avoid a JS round trip on the interpreter's
    # hot path. Older browsers need Asyncify and its compatible exception ABI.
    for name, jspi, exceptions in [('player-jspi', 'ON', '-fwasm-exceptions'), ('player', 'OFF', '-fexceptions')]:
        build = output / ('build-' + name)
        subprocess.run(['emcmake', 'cmake', '-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release',
                        '-DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON', '-DBROWSER_JSPI=' + jspi,
                        '-DCMAKE_CXX_FLAGS=' + exceptions], check=True)
        subprocess.run(['cmake', '--build', build, '--target', 'player', '-j4'], check=True)
        shutil.copyfile(build / 'player.js', output / (name + '.js'))
    shutil.copyfile(HERE / 'index.html', output / 'index.html')
    copy_controls(output)


if __name__ == '__main__':
    main()
