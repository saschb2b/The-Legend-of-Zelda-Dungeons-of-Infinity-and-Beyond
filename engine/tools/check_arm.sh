#!/bin/sh
# Compares pictures with the recordings on what these were made with: a 64-bit ARM processor and Mesa 22.3, that is Debian 12. There
# every pixel is the same, on a PC some differ (known.json).
#
#   engine/tools/check_arm.sh REFERENCE BUILD CASE …    check_arm.sh .build/reference .build/arm pictures screens/menu
#
# REFERENCE is the folder of docs/TESTS.md, BUILD a folder for the program and for what the cases write. Needs Docker, and a network
# the first time. The processor is emulated: `pictures` takes some minutes, one of `screens` ten minutes to two hours. JOBS says how
# many run at the same time, 4 if it is not set. Each needs 450 MB of memory.
set -e
engine=$(cd "$(dirname "$0")/.." && pwd)
reference=$(cd "$1" && pwd)
mkdir -p "$2"
build=$(cd "$2" && pwd)
shift 2
docker build -q -t beyond-check-arm - > /dev/null <<'END'
FROM debian:bookworm-slim
RUN dpkg --add-architecture arm64 && apt-get update && apt-get install -y --no-install-recommends cmake ninja-build python3 python3-pil \
    qemu-user g++-aarch64-linux-gnu libsdl2-dev:arm64 libegl-dev:arm64 libgles-dev:arm64 libgles2:arm64 libegl-mesa0:arm64 libgl1-mesa-dri:arm64
END
exec docker run --rm --network none -u "$(id -u):$(id -g)" -v "$engine:/engine:ro" -v "$engine/../game/text:/game/text:ro" -v "$reference:/reference:ro" -v "$build:/build" \
    -e HOME=/tmp -e PYTHONDONTWRITEBYTECODE=1 -e SDL_VIDEODRIVER=offscreen -e SDL_AUDIODRIVER=dummy -e LIBGL_ALWAYS_SOFTWARE=1 \
    -e JOBS="${JOBS:-4}" beyond-check-arm sh -ec '
arm=aarch64-linux-gnu
cmake -S /engine -B /build -G Ninja -DBEYOND_SCRIPTS= -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DCMAKE_LIBRARY_ARCHITECTURE=$arm \
    -DCMAKE_C_COMPILER=$arm-gcc -DCMAKE_CXX_COMPILER=$arm-g++ -DSDL2_DIR=/usr/lib/$arm/cmake/SDL2 > /build/cmake.log
ninja -C /build -j $JOBS beyond > /build/build.log || { tail -20 /build/build.log; exit 1; }
printf "#!/bin/sh\nexec qemu-aarch64 /build/beyond \"\$@\"\n" > /build/beyond-arm
chmod +x /build/beyond-arm
exec python3 /engine/tools/check.py --reference /reference --program /build/beyond-arm --keep /build/check --limit 14400 --jobs $JOBS "$@"' sh "$@"
