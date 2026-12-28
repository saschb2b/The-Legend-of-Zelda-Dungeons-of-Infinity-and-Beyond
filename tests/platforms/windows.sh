#!/bin/sh
# Starts the package for Windows in Wine as a player does. It is unpacked into OUT, and leaves log.txt and pictures there.
#
#   tests/platforms/windows.sh PACKAGE ORIGINAL OUT [SIZE]
#
# ORIGINAL is PortMaster's zeldadoi.zip, or - to load it from there. SIZE is that of the screen, 1280x720 if it is not given. Needs Docker.
# With SAVES=FOLDER, a folder savedata, it goes on with these saves. The processor draws, so Wine says nothing about the drivers and the speed
# of a real PC. IMAGE=NAME takes another image that has wine and xvfb.
set -e
mkdir -p "$3/My games"
out=$(realpath "$3")
unzip -qo "$1" -d "$out/My games/$(basename "$1" .zip)"
[ "$2" = - ] || cp "$2" "$(dirname "$(find "$out/My games" -name '*.exe')")/zeldadoi.zip"
if [ -z "$IMAGE" ]; then
  IMAGE=doi-beyond-try-windows
  docker build -q -t $IMAGE - > /dev/null <<'END'
FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends wine wine64 xvfb ca-certificates libgl1-mesa-dri libgnutls30
END
fi
exec docker run --rm --cpus 3 --memory 4g -u "$(id -u):$(id -g)" -v "$out:/out" ${SAVES:+-v "$(realpath "$SAVES"):/saves:ro"} \
    -e HOME=/tmp/home -e SIZE="${4:-1280x720}" -e WINEDEBUG=-all -e DO_NOT_TRACK=1 -e BEYOND_AS_PLAYER=1 "$IMAGE" nice bash -ec '
mkdir "$HOME"
program=$(find "/out/My games" -name "*.exe")
cd "$(dirname "$program")"
play() { wine "$program" "$@"; }
export DISPLAY=:9
Xvfb :9 -screen 0 "${SIZE}x24" > /dev/null 2>&1 &
sleep 2
wine wineboot -i > /dev/null 2>&1
home=$(winepath -u "$(wine cmd /c "echo %USERPROFILE%" | tr -d "\r")")
data="$home/AppData/Roaming/Dungeons of Infinity and Beyond"
[ ! -d savedata ] || data=.
if [ -d /saves ]; then mkdir "$data"; cp -r /saves "$data/savedata"; fi
echo "version $(play --version)"
play --online || true
# An update inside of the game only brings the program. What else is in the package it has to put beside itself, byte for byte
mkdir "$HOME/alone"
cp "$program" "$HOME/alone/game.exe"
wine "$HOME/alone/game.exe" --version > /dev/null
find . -name "*.dll" -o -path "./licenses/*" -type f | sort | while read -r file; do
  cmp "$file" "$HOME/alone/$file" && echo "the program brings $file" || echo "BAD  the program alone has no $file"
done
play &
for ((second = 0; second < 300; second++)); do
  [ ! -f "$data/zeldadoi.port" ] || break
  sleep 1
done
echo "the original was there after $second seconds"
sleep 15
wineserver -k
cp "$data/log.txt" /out/log-first.txt
# Where a processor draws, the game chooses Low by itself, but not when it is hidden
[ -d /saves ] || printf "[Display]\r\nHD2D=\"1\"\r\nHD2DQuality=\"1\"\r\n" > "$data/savedata/options.ini"
play --time --hidden --steps 1000 --input 300:1:306,420:1:426,540:1:546,660:1:666 --shots 60,290,500,999 --shots-to Z:/out || echo "exit $?"
cp "$data/log.txt" /out
ls -l . "$data" "$data/savedata"
'
