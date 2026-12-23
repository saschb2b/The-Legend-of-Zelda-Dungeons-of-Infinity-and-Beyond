# 64-bit Windows. Everything the program needs is inside the .exe.
FROM debian:trixie
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    gcc-mingw-w64-x86-64 g++-mingw-w64-x86-64 mingw-w64-tools cmake make pkg-config python3 ca-certificates curl \
 && rm -rf /var/lib/apt/lists/*
COPY windows.cmake /opt/toolchain.cmake
COPY sdl2.sh /tmp/sdl2.sh
RUN sh /tmp/sdl2.sh -DCMAKE_TOOLCHAIN_FILE=/opt/toolchain.cmake
