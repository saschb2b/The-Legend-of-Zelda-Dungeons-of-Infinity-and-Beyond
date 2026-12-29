#!/bin/bash
# A whole adventure on two processors. From the root of the checkout:
#   JOBS=3 tests/platforms/home.sh handheld ORIGINAL
#   tests/platforms/home.sh macos ORIGINAL
# ORIGINAL holds zeldadoi.port. The test scripts belong only to these builds.
set -eu
work=$PWD/build/processors
source_tree=$work/source
mkdir -p "$source_tree"
cp -R engine platforms LICENSE "$source_tree/"
python3 engine/tools/stage.py game "$source_tree"
case "$1" in
  handheld)
    python3 "$source_tree/platforms/build.py" handheld
    cp "$source_tree/.build/packages/handheld/beyond" "$work/arm"
    docker build -q -t doi-beyond-processors - <<'IMAGE'
# The same handheld program as in handheld.sh. For a long play use SDL with offscreen video.
FROM debian:bookworm-slim
RUN dpkg --add-architecture arm64 && apt-get update && apt-get install -y --no-install-recommends \
    qemu-user libsdl2-2.0-0:arm64 libegl1:arm64 libgles2:arm64 libegl-mesa0:arm64 libgl1-mesa-dri:arm64 \
    && rm -rf /var/lib/apt/lists/*
IMAGE
    # The package compiler always numbers names and texts from the beginning.
    rm -f "$work/linux/scripts/"{numbers.json,texts.json,made.txt,words.txt}
    python3 engine/tools/scene.py --build "$work/linux" --jobs "${JOBS:-3}" --target beyond
    host=$work/linux/beyond
    pack=$work/linux/stage/beyond.pack
    guest=tests/platforms/home_arm.sh
    export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=2
    ;;
  macos)
    [ "$(uname -m)" = arm64 ]
    (cd "$source_tree" && python3 -c 'from platforms import build; build.compile_on_mac("0.0.0")')
    program=$source_tree/.build/packages/macos/beyond
    lipo -info "$program"
    host=$work/apple
    guest=$work/intel
    lipo "$program" -thin x86_64 -output "$guest"
    lipo "$program" -thin arm64 -output "$host"
    codesign -f -s - "$host"
    codesign -f -s - "$guest"
    pack=-
    export BEYOND_SAMPLE_MAC=1
    set -- "$1" "$2" --do '15 state' --do '60 state' --do '420 state' --do '600 state' --do '1100 state' --do '1500 state' --do '4699 state'
    ;;
  *) exit 2 ;;
esac
exec python3 engine/tests/friends.py "$host" "$pack" "$2" direct --guest-program "$guest" --guest-pack - --join-limit 360 \
    --batch 60 --limit 240 --jobs 1 --seeds 2 --keep "$work/games" "${@:3}"
