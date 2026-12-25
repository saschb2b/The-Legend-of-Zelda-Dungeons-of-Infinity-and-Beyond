# 64-bit Linux for PCs and the Steam Deck. Debian 11's glibc (2.31) is older than that of current distributions. SDL2 is part of
# the program and finds X11, Wayland and the sound system when it starts.
# debian/eol is Debian's image of a release past its support. Its packages come from the snapshot it was made from.
FROM debian/eol:bullseye@sha256:d0294ba97c2993442bb5f9771dcde63b47a332da38cf15ebd02311bd4f11714c
RUN sed -i -e 's/^deb /# deb /' -e 's/^# deb \(http:\/\/snapshot\)/deb [check-valid-until=no] \1/' /etc/apt/sources.list \
 && apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=5 install -y --no-install-recommends \
    build-essential cmake pkg-config python3 ca-certificates curl \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev \
    libxkbcommon-dev libwayland-dev wayland-protocols libegl-dev libgles-dev libgl-dev \
    libdrm-dev libgbm-dev libasound2-dev libpulse-dev libudev-dev libdbus-1-dev \
 && rm -rf /var/lib/apt/lists/*
COPY sdl2.sh /tmp/sdl2.sh
RUN sh /tmp/sdl2.sh
# What makes one file of the package: a program that opens the compressed picture of a folder behind it, and what draws that one
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=5 install -y --no-install-recommends squashfs-tools \
 && rm -rf /var/lib/apt/lists/* \
 && curl -fsSL -o /opt/runtime https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
 && echo "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  /opt/runtime" | sha256sum -c -
