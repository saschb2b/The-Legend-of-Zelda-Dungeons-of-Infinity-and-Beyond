# 64-bit Windows. Everything the program needs is inside the .exe.
# The image names a snapshot of its packages. Taken from there they are the same next year.
FROM debian:trixie@sha256:db311a288aef4e4e0a3c2c1de9a948150774c7a16ac449fc117c899faff8902c
RUN sed -i -E '/^# (http:.*)/{s//Check-Valid-Until: no\nURIs: \1/;n;d}' /etc/apt/sources.list.d/debian.sources \
 && apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=5 install -y --no-install-recommends \
    gcc-mingw-w64-x86-64 g++-mingw-w64-x86-64 mingw-w64-tools cmake make pkg-config python3 ca-certificates curl \
 && rm -rf /var/lib/apt/lists/*
COPY windows.cmake /opt/toolchain.cmake
COPY sdl2.sh /tmp/sdl2.sh
RUN sh /tmp/sdl2.sh -DCMAKE_TOOLCHAIN_FILE=/opt/toolchain.cmake
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=5 install -y --no-install-recommends nsis && rm -rf /var/lib/apt/lists/*
# With these the linker leaves three libraries to the first call of one of their functions. windows/late.c belongs to them
RUN mkdir /opt/late && cd /opt/late && for name in version winhttp winmm; do \
      { echo "LIBRARY $name.dll"; echo EXPORTS; \
        x86_64-w64-mingw32-nm /usr/x86_64-w64-mingw32/lib/lib$name.a | sed -n 's/.* I __imp_//p' | sort -u; } > $name.def \
      && x86_64-w64-mingw32-dlltool --input-def $name.def --output-delaylib lib$name.a || exit 1; done
