"""Build the local browser runner from pinned gmRunner source. No game data is linked."""
import argparse
import shutil
import subprocess
from pathlib import Path

from platforms.build_runner import edit, unpack

HERE = Path(__file__).resolve().parent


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
  -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=131072 -sGL_ENABLE_GET_PROC_ADDRESS=1)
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
    # Match the patch's A (east, confirm) and B (south, back) prompts.
    pad = source / 'src/platform/sdl/TouchPad.cpp'
    edit(pad, 'fy + d, rb, "A"', 'fy + d, rb, "B"')
    edit(pad, 'fx + d, fy, rb, "B"', 'fx + d, fy, rb, "A"')
    edit(host, '#include <SDL.h>', '#include <SDL.h>\n#include <emscripten.h>')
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
    build = output / 'build'
    subprocess.run(['emcmake', 'cmake', '-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release',
                    '-DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON', '-DCMAKE_CXX_FLAGS=-fexceptions'], check=True)
    subprocess.run(['cmake', '--build', build, '--target', 'player', '-j4'], check=True)
    shutil.copyfile(build / 'player.js', output / 'player.js')
    shutil.copyfile(HERE / 'index.html', output / 'index.html')


if __name__ == '__main__':
    main()
