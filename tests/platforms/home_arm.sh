#!/bin/bash
# The guest for home.sh. Only his saves are writable. Both programs use the host's loopback interface.
set -eu
[ "$1" = --saves ]
saves=$(realpath "$2")
original=$(realpath "${!#}")
shift 2
exec docker run --rm --init --network host --cpus 3 --memory 4g -u "$(id -u):$(id -g)" -e HOME=/tmp \
    -v "$PWD/build/processors/arm:/arm:ro" -v "$saves:/saves" -v "$original:/original:ro" \
    -e SDL_AUDIODRIVER=dummy -e LIBGL_ALWAYS_SOFTWARE=1 -e LP_NUM_THREADS=2 doi-beyond-try-handheld \
    bash -ec 'export DISPLAY=:9; Xvfb :9 -screen 0 640x480x24 >/dev/null 2>&1 & sleep 1
              exec qemu-aarch64 /arm --saves /saves "$@" /original' bash "${@:1:$#-1}"
