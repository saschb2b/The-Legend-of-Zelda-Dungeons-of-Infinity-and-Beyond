#!/bin/bash
# The guest for home.sh. Only his saves are writable. Both programs use the host's loopback interface.
set -eu
[ "$1" = --saves ]
saves=$(realpath "$2")
original=$(realpath "${!#}")
shift 2
exec docker run --rm --init --network host --cpus 3 --memory 4g -u "$(id -u):$(id -g)" -e HOME=/tmp \
    -v "$PWD/build/processors/arm:/arm:ro" -v "$saves:/saves" -v "$original:/original:ro" \
    -e SDL_VIDEODRIVER=offscreen -e SDL_AUDIODRIVER=dummy -e LIBGL_ALWAYS_SOFTWARE=1 -e LP_NUM_THREADS=2 doi-beyond-processors \
    qemu-aarch64 /arm --saves /saves "${@:1:$#-1}" /original
