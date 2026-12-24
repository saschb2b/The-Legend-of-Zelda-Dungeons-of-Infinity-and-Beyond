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
