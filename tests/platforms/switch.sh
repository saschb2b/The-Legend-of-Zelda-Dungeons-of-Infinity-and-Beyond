#!/bin/sh
# Starts the file for the Switch in an emulator, on an SD card with nothing else. The first start ends when the original is there. The
# second one goes into the first field, or on with an adventure, and ends there. Leaves the card, with log.txt on it, and pictures in OUT.
#
#   tests/platforms/switch.sh EMULATOR FILE ORIGINAL OUT
#
# EMULATOR is the folder with the program of Ryubing 1.3.3 for Linux. ORIGINAL is PortMaster's zeldadoi.zip, or - to load it from there.
# SAVES=FOLDER is a folder savedata with an adventure to go on with. Needs Docker. The processor draws, and trees are missing in the
# pictures: engine/docs/PLATFORMS.md says what an emulator cannot show.
set -e
folder=$4/card/switch/dungeons-of-infinity-and-beyond
mkdir -p "$folder" "$4/card/pictures"
cp "$2" "$4/card/switch"
out=$(realpath "$4")
[ "$3" = - ] || cp "$3" "$folder/zeldadoi.zip"
mkdir -p "$folder/savedata"
# In High the emulator does not come to its end
[ -n "$SAVES" ] || printf '[Display]\r\nHD2D="1"\r\nHD2DQuality="1"\r\n' > "$folder/savedata/options.ini"
[ -z "$SAVES" ] || cp "$SAVES"/* "$folder/savedata"
docker build -q -t doi-beyond-try-switch - > /dev/null <<'END'
FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends xvfb ca-certificates libegl1 libgl1 libgl1-mesa-dri libicu72
END
exec docker run --rm --cpus 4 --memory 8g --shm-size 8g -u "$(id -u):$(id -g)" -v "$(realpath "$1"):/emulator:ro" -v "$out:/out" -e HOME=/tmp/home -e FILE="$(basename "$2")" \
    doi-beyond-try-switch nice bash -ec '
mkdir -p "$HOME/.config/Ryujinx"
ln -s /out/card "$HOME/.config/Ryujinx/sdcard"
card=$HOME/.config/Ryujinx/sdcard/switch/dungeons-of-infinity-and-beyond
export DISPLAY=:9 LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe SDL_VIDEO_X11_FORCE_EGL=1 SDL_AUDIODRIVER=dummy
Xvfb :9 -screen 0 1280x720x24 > /dev/null 2>&1 &
sleep 2
play() { # OPTIONS…, which a console has no other way to give
  echo "DO_NOT_TRACK=1 BEYOND_AS_PLAYER=1 --mute $*" > "$card/arguments.txt"
  /emulator/Ryujinx --no-gui --graphics-backend OpenGl --disable-docked-mode --enable-internet-connection "$card/../$FILE" > /out/emulator.txt 2>&1 &
}
play
until [ -f "$card/zeldadoi.port" ]; do kill -0 $!; sleep 1; done
echo "the original is there after $SECONDS seconds"
sleep 15
kill $!
wait $! || :
cp "$card/log.txt" /out/log-first.txt
play --time --steps 700 --input 300:1:306,420:1:426 --shots 290,410,699 --shots-to sdmc:/pictures
until grep -q "^The program ends" "$card/log.txt"; do kill -0 $!; sleep 1; done  # the emulator stays
kill $!
wait $! || :
mv /out/card/pictures/* /out
ls -l "$card" "$card/savedata"
'
