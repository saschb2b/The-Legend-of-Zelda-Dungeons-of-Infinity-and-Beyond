#!/bin/bash
# In a container of Debian 12: the compiler of Mesa for Mali chips as a program of its own
set -e
cd /work
trap 'chown -R "$OWNER" /work' EXIT
apt-get update -qq
apt-get install -y -qq --no-install-recommends ca-certificates dpkg-dev build-essential meson ninja-build pkg-config bison flex python3-mako python3-setuptools libdrm-dev libexpat1-dev zlib1g-dev libzstd-dev libelf-dev libudev-dev libegl-dev libgles-dev > apt.txt 2>&1
sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/debian.sources
apt-get update -qq
[ -d mesa ] || { apt-get source -qq mesa >> apt.txt 2>&1; mv mesa-*/ mesa; }
cd mesa
[ -d out ] || meson setup out -Dbuildtype=release -Dgallium-drivers=panfrost -Dvulkan-drivers= -Dplatforms= -Dglx=disabled -Degl=enabled -Dgbm=enabled -Dgles1=disabled -Dgles2=enabled -Dllvm=disabled -Dtools=panfrost,drm-shim -Dvalgrind=disabled -Dlibunwind=disabled > ../setup.txt 2>&1
nice ninja -j3 -C out > ../ninja.txt 2>&1
DESTDIR=/work/install ninja -C out install >> ../ninja.txt 2>&1
cd /work
mkdir -p lib
for name in libEGL.so.1 libGLESv2.so.2 libglapi.so.0 libgbm.so.1 panfrost_dri.so libpanfrost_noop_drm_shim.so; do
    file=$(find install -name "$name" -print -quit)
    cp -L "$file" "lib/$name"
done
cc -O2 /source/ask.c -lEGL -lGLESv2 -o lib/ask
