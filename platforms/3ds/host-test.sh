#!/bin/bash
# Linux, SDL 2 and Clang. Build only the portable libraries with the 3DS surface and mixer settings.
set -eu
out=$1
cmake -S engine -B "$out" -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang \
    -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS_DEBUG=-O0 -DCMAKE_CXX_FLAGS='-D__3DS__ -DSDL_MAIN_HANDLED' \
    -DBEYOND_SDL_FLAT=ON -DBEYOND_SDL_PAGES_MB=12
cmake --build "$out" --target test_draw_sdl_flat test_data_sheets test_sound_mixer test_sound_threads --parallel "${JOBS:-1}"
"$out/test_draw_sdl_flat"
"$out/test_data_sheets"
"$out/test_sound_mixer"
"$out/test_sound_threads"
clang++ -std=c++17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -Iengine -DBEYOND_SDL_FLAT -DBEYOND_SDL_PAGES_MB=12 \
    $(sdl2-config --cflags) tests/platforms/3ds_surfaces.cpp "$out"/lib{draw,data,core}.a $(sdl2-config --libs) -o "$out/test-3ds-surfaces"
"$out/test-3ds-surfaces"
