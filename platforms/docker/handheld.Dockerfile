# 64-bit ARM Linux for handhelds with PortMaster. Debian 11's SDL2 (2.0.14) and glibc are older than what their systems have, so one
# program runs on all of them. SDL2 is not in the package, every system brings its own.
# debian/eol is Debian's image of a release past its support. Its packages come from the snapshot it was made from.
FROM debian/eol:bullseye
RUN sed -i -e 's/^deb /# deb /' -e 's/^# deb \(http:\/\/snapshot\)/deb [check-valid-until=no] \1/' /etc/apt/sources.list \
 && dpkg --add-architecture arm64 && apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    crossbuild-essential-arm64 cmake make pkg-config python3 libsdl2-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
COPY handheld.cmake /opt/toolchain.cmake
