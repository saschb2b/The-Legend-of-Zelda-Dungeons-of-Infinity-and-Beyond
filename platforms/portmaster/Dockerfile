# Cross compiler for PortMaster handhelds: Debian 10 for its glibc 2.28, which is older than any
# current handheld firmware's (ArkOS has 2.30). SDL2 is only linked against; the device brings its own.
FROM debian:buster@sha256:58ce6f1271ae1c8a2006ff7d3e54e9874d839f573d8009c20154ad0f2fb0a225
RUN sed -i 's|deb.debian.org|archive.debian.org|g; s|security.debian.org|archive.debian.org|g; /buster-updates/d' /etc/apt/sources.list \
 && dpkg --add-architecture arm64 \
 && apt-get -o Acquire::Check-Valid-Until=false update \
 && apt-get install -y --no-install-recommends make cmake pkg-config g++-aarch64-linux-gnu libsdl2-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
ENV PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig HOME=/tmp
COPY aarch64.cmake /
