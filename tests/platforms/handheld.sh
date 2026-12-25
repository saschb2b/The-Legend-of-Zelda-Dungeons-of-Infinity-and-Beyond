#!/bin/sh
# Installs the package for handhelds with PortMaster and starts it as a device does, through its start script, on an emulated 64-bit ARM
# processor. The libraries are those of Debian 11, older than on any device. The first start ends when the original is there, in the way of
# Select + Start. Then PortMaster installs the package over it once more, and the second start goes into the first field and ends there.
# Leaves pictures of the screen, and what PortMaster, the script and the game wrote.
#
#   tests/platforms/handheld.sh PACKAGE ORIGINAL OUT [SIZE [SECONDS]]
#
# ORIGINAL is PortMaster's zeldadoi.zip, or - to load it from there. SIZE is that of the screen, 640x480 if it is not given. Needs Docker.
# The emulated processor also draws, so this says nothing about speed and takes a quarter of an hour, SECONDS at most.
set -e
package=$(realpath "$1") name=$(basename "$1") original=$2 size=${4:-640x480} seconds=${5:-1500}
mkdir -p "$3"
out=$(realpath "$3")
[ "$original" = - ] || cp "$original" "$out/zeldadoi.zip"
docker build -q -t doi-beyond-try-handheld - < "$(dirname "$0")/handheld.Dockerfile" > /dev/null
exec docker run --rm --init --cpus 3 --memory 4g -u "$(id -u):$(id -g)" -v "$package:/$name:ro" -v "$out:/out" -e HOME=/tmp -e DO_NOT_TRACK=1 -e PACKAGE="$name" \
    -e SIZE="$size" -e SECONDS_LEFT="$seconds" doi-beyond-try-handheld nice bash -c '
cd /roms/ports
game=dungeonsofinfinityandbeyond script="Dungeons of Infinity and Beyond.sh" mistakes=0
check() { # WHAT COMMAND…
  if "${@:2}" > /dev/null; then echo "ok   $1"; else echo "BAD  $1"; mistakes=$((mistakes + 1)); fi
}
install() { # Afterwards a script with the name of the program starts it on the emulated processor
  python3 PortMaster/harbourmaster --offline --quiet install "/$PACKAGE" >> /out/portmaster.txt 2>&1
  check "PortMaster installs it" grep -q "\"status\": \"Installed\"" $game/port.json
  check "PortMaster has it in its list" grep -qix -- "- $PACKAGE" <(python3 PortMaster/harbourmaster --offline --quiet ports 2>&1 | tee -a /out/portmaster.txt)
  mv $game/beyond.aarch64 $game/beyond.aarch64.arm
  printf "#!/bin/sh\nexec qemu-aarch64 ./beyond.aarch64.arm \"\$@\" \$STEPS\n" > $game/beyond.aarch64
}
install
mkdir $game/savedata
printf "[Display]\r\nHD2D=\"1\"\r\nHD2DQuality=\"1\"\r\n" > $game/savedata/options.ini
[ ! -f /out/zeldadoi.zip ] || mv /out/zeldadoi.zip $game
export DISPLAY=:9 SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=3
Xvfb :9 -screen 0 ${SIZE}x24 > /dev/null 2>&1 &
sleep 2
openbox &  # without it the window has no focus, and the menus wait
bash "$script" &
until [ -f $game/zeldadoi.port ]; do kill -0 $! || exit 1; sleep 1; done
import -window root /out/first-start.png
pkill -f "^qemu-aarch64 ./beyond"
wait $!
echo "The original was there after $SECONDS seconds."
check "Select + Start ends the game and its script" grep -q "The program ends" $game/log.txt
cp $game/log.txt /out/log-first.txt
cp $game/start.txt /out/start-first.txt
cp -r $game/savedata /tmp/saves
install
check "The saves are the same after a new installation" diff -r /tmp/saves $game/savedata
export STEPS="--steps 145 --input 40:1:44,65:1:69,90:1:94"
bash "$script" &
for ((second = 0; second < SECONDS_LEFT; second += 20)); do
  sleep 20
  kill -0 $! 2> /dev/null || break
  import -window root "/out/after-$((second + 20)).png"
done
check "The second start plays and ends by itself" grep -q "^ *Title: .* pictures a second" $game/log.txt  # the forest is seen for too short a time
cp -r $game/log.txt $game/start.txt $game/savedata /out
ls -lR $game > /out/files.txt
exit $((mistakes > 0))
'
