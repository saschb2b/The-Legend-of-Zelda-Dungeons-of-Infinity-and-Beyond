# devkitARM r68 with libctru, CMake's Nintendo3DS toolchain and 3dstools.
FROM devkitpro/devkitarm@sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5
COPY sdl2.sh /tmp/
RUN sh /tmp/sdl2.sh -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/3DS.cmake
COPY 3ds.sh /tmp/
RUN sh /tmp/3ds.sh
