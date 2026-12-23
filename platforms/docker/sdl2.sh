#!/bin/sh
# Builds SDL2 as a static library into /opt/sdl2. Its parts for X11, Wayland, PulseAudio and ALSA look for the system's libraries
# when the program starts, so none of them has to be there. https://github.com/libsdl-org/SDL, zlib licence.
set -e
VERSION=2.32.10
SHA256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
cd /tmp
curl -fsSL -o sdl2.tar.gz "https://github.com/libsdl-org/SDL/releases/download/release-$VERSION/SDL2-$VERSION.tar.gz"
echo "$SHA256  sdl2.tar.gz" | sha256sum -c -
tar xzf sdl2.tar.gz
cmake -S SDL2-$VERSION -B sdl2 -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/sdl2 -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF "$@"
cmake --build sdl2 -j"$(nproc)"
cmake --install sdl2
rm -rf sdl2 sdl2.tar.gz SDL2-$VERSION
