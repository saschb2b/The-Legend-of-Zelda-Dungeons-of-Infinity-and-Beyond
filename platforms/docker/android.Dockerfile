# Android with 64-bit ARM and x86-64: Google's compiler, SDL2 as a library of its own for both, and what makes an app out of them.
# The image names a snapshot of its packages. Taken from there they are the same next year.
FROM debian:trixie@sha256:db311a288aef4e4e0a3c2c1de9a948150774c7a16ac449fc117c899faff8902c
RUN sed -i -E '/^# (http:.*)/{s//Check-Valid-Until: no\nURIs: \1/;n;d}' /etc/apt/sources.list.d/debian.sources \
 && apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=5 install -y --no-install-recommends \
    cmake make pkg-config python3 openjdk-21-jdk-headless ca-certificates curl unzip zip \
 && rm -rf /var/lib/apt/lists/*
COPY android.sh /tmp/android.sh
RUN sh /tmp/android.sh
COPY sdl2.sh /tmp/sdl2.sh
# Its Java classes and the library belong together. SDL2 asks for no pages of 16 KiB by itself, and would offer its copy of the C++
# library to the program.
RUN for abi in arm64-v8a x86_64; do \
      PREFIX=/opt/sdl2/$abi sh /tmp/sdl2.sh -DSDL_SHARED=ON -DSDL_STATIC=OFF -DANDROID_ABI=$abi -DANDROID_PLATFORM=android-24 \
        -DCMAKE_TOOLCHAIN_FILE=/opt/ndk/build/cmake/android.toolchain.cmake \
        "-DCMAKE_SHARED_LINKER_FLAGS=-Wl,-z,max-page-size=16384 -Wl,--exclude-libs,ALL" || exit 1; \
    done
