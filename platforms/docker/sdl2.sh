#!/bin/sh
# Builds SDL2 as a static library into /opt/sdl2, or as the options say into PREFIX. Its parts for X11, Wayland, PulseAudio and ALSA
# look for the system's libraries when the program starts, so none of them has to be there. Its Java classes for Android come along.
# https://github.com/libsdl-org/SDL, zlib licence.
set -e
VERSION=2.32.10
SHA256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
PREFIX=${PREFIX:-/opt/sdl2}
command -v sha256sum > /dev/null || sha256sum() { shasum -a 256 "$@"; } # a Mac
cd /tmp
curl -fsSL -o sdl2.tar.gz "https://github.com/libsdl-org/SDL/releases/download/release-$VERSION/SDL2-$VERSION.tar.gz"
echo "$SHA256  sdl2.tar.gz" | sha256sum -c -
tar xzf sdl2.tar.gz
cmake -S SDL2-$VERSION -B sdl2 -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF "$@"
cmake --build sdl2 -j"$(getconf _NPROCESSORS_ONLN)"
cmake --install sdl2
cp -r SDL2-$VERSION/android-project/app/src/main/java "$PREFIX/java"
rm -rf sdl2 sdl2.tar.gz SDL2-$VERSION
