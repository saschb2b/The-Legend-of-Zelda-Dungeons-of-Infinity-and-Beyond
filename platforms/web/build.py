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
    edit(host, 'while (!quit) {', 'while (!quit) {\n        emscripten_sleep(0);')
    edit(host, 'if (wait > 0.002) SDL_Delay(static_cast<Uint32>((wait - 0.001) * 1000));',
         'if (wait > 0.002) emscripten_sleep(static_cast<unsigned>(wait * 1000));')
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
    # Some effects send an empty vector array. WebGL rejects a zero-count
    # uniform2fv call, while desktop GL treats it as a no-op.
    edit(renderer, 'uint32_t type = uniformType(shader, location);',
         'if (count <= 0) return;\n    uint32_t type = uniformType(shader, location);')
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
