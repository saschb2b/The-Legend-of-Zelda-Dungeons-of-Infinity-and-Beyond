#!/bin/sh
# Convert the sign and first page already in this checkout to indexed LiveArea pictures. Only needed when they change.
set -eu
cd "$(dirname "$0")/../.."
picture() {
    ffmpeg -y -v error -threads 1 -filter_complex_threads 1 -i "$1" -filter_complex \
        "$2,split[a][b];[a]palettegen=transparency_color=07131c:reserve_transparent=$3[palette];[b][palette]paletteuse=dither=bayer" \
        -frames:v 1 -threads 1 -pix_fmt pal8 -compression_level 9 "platforms/vita/$4.png"
}
picture platforms/browser/icon-512.png scale=128:128:flags=lanczos 0 icon0
picture game/setup/scene.png scale=-1:500:flags=lanczos,crop=840:500 0 bg0
picture game/setup/title.png 'scale=280:-1:flags=lanczos,format=rgba,pad=280:158:(ow-iw)/2:(oh-ih)/2:color=black@0' 1 startup
